#include "street_demo.h"
#include "test_world.h"
#include "runtime/function/ui/ui_font.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using namespace Piccolo;
using Demo = Narusaka::StreetDemo;

static void check(bool ok, const char* why)
{
    if (!ok) throw std::runtime_error(why);
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    const MapBounds bounds {{0,-20},{100,20}}, screen {{50,100},{350,250}};
    MinimapView fit(bounds,screen,{0,0},1);
    check(fit.project({0,20}).x==50 && fit.project({0,20}).y==115 && fit.project({100,-20}).y==235,
          "World fit must preserve aspect ratio and invert north");
    MinimapView zoom(bounds,screen,{80,0},2);
    check(zoom.project({100,0}).x==350 && !zoom.visible(zoom.project({0,0})), "Camera crossed east edge");
    const auto edge=zoom.edge({80,0},{0,20},10);
    check(std::abs(edge.x-60)<.01f && std::abs(edge.y-132.5f)<.01f, "Goal bearing changed at edge");

    Narusaka::Tests::TestWorld world(argv[1]);
    auto& level = *world.level;
    level.tick(.016f);
    Demo demo(level,level.getStoryUrl(),1996);
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.DisplaySize={1440,900};
    io.IniFilename=nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    loadUIFont(*world.ctx.m_config_manager,19);
    ImDrawList* draw=nullptr;
    const auto frame = [&](Vector3 position, float width, float height, Demo::Action action=Demo::Action::None) {
        world.player->setPosition(position);
        demo.tick(level,0,action);
        ImGui::NewFrame();
        draw=ImGui::GetForegroundDrawList();
        const auto before=draw->GetClipRectMin();
        demo.draw(80,70,width,height);
        check(draw->GetClipRectMin().x==before.x && draw->GetClipRectMin().y==before.y, "Map leaked its scissor");
        ImGui::Render();
        const auto& commands=draw->CmdBuffer;
        ImVec4 map {};
        for (const auto& cmd : commands)
        {
            const auto r=cmd.ClipRect;
            if (!cmd.ElemCount) continue;
            check(r.x>=80 && r.y>=70 && r.z<=80+width && r.w<=70+height, "HUD escaped the scene viewport");
            if (r.x>80 && r.y>70 && r.z<80+width && r.w<70+height) map=r;
        }
        return map;
    };
    const auto local=frame({},1280,720);
    check(local.x>1000 && local.z>local.x+200, "Missing local map");
    auto marker = [&](ImU32 color) {
        ImVec2 p {};
        int n=0;
        for (const auto& v : draw->VtxBuffer)
            if (v.col==color && v.pos.y>70+48 && v.pos.x>1000)
            {
                p.x+=v.pos.x;
                p.y+=v.pos.y;
                ++n;
            }
        check(n!=0,"Missing dynamic map marker");
        return ImVec2(p.x/n,p.y/n);
    };
    const auto gold=IM_COL32(255,190,54,255);
    const auto nao=marker(gold);
    const auto hero=marker(IM_COL32(85,247,210,255));
    check(nao.x>hero.x && nao.y<hero.y, "Wrong initial objective location");
    // Check that moving vertically at the same XY changes the rendered floor number.
    Json district;
    check(world.ctx.m_asset_manager->loadJson(demo.story().definition()["minimap"].string_value(),district),"Missing street map");
    const auto& buildings=district["buildings"].array_items();
    const auto tower=std::find_if(buildings.begin(),buildings.end(),[](const Json& b) { return b["floors"].int_value()==5; });
    check(tower!=buildings.end(),"Missing five-storey landmark");
    const auto floorLabel = [&](int floor) {
        const auto& b=*tower;
        const float y=b["front"][1].number_value()+b["inward"][1].number_value();
        frame({float(b["front"][0].number_value()),y,float(floor*b["storey"].number_value())},1280,720);
        std::vector<float> glyphs;
        for (const auto& v : draw->VtxBuffer)
            if (v.col==IM_COL32(85,247,210,255) && v.pos.x>local.x+35 && v.pos.y<local.y)
            {
                glyphs.push_back(v.uv.x);
                glyphs.push_back(v.uv.y);
            }
        check(!glyphs.empty(),"No floor label inside tower");
        return glyphs;
    };
    const auto ground=floorLabel(0);
    check(floorLabel(4)!=ground && floorLabel(0)==ground,"Floor label did not follow ascent and descent");
    const auto original = world.player->getRotation();
    world.player->setRotation(Quaternion(0,0,0,1));
    frame({2.9f,.25f,0},1280,720,Demo::Action::Talk);
    world.player->setRotation(original);
    // Both the map and scrollable dialogue use a nested scissor. Only the map draws the player arrow.
    check(demo.talking() && std::none_of(draw->VtxBuffer.begin(), draw->VtxBuffer.end(),
          [](const ImDrawVert& v) { return v.col == IM_COL32(85,247,210,255); }), "Map obscured dialogue");
    frame({2.9f,.25f,0},1280,720,Demo::Action::First);
    check(demo.state()=="accepted" && marker(gold).y>hero.y, "Objective did not move to the piano");
    frame({95,21,3.6f},1280,720);
    check(marker(gold).x<local.x+15, "Offscreen piano did not stay on west edge");
    demo.toggleMap();
    const auto full=frame({63,-36,-1.65f},1280,720);
    check(full.z-full.x>2*(local.z-local.x) && std::abs((full.z+full.x)/2-720)<1, "Overview not centered");
    const auto editor=frame({45,25,3.6f},668,445);
    check(editor.z>editor.x+300 && editor.w<70+445-118, "Editor overview lost or covered interaction prompt");
    demo.toggleMap();
    check(frame({15,11,1.8f},668,445).x>500, "Could not return to tracking mode");
    check(frame({},210,114).z==0, "Tiny viewport must not draw the map");
    ImGui::DestroyContext();
    std::cout << "Checked " << level.getTimeOfDay() << " minimap, editor viewport and quest markers\n";
}
