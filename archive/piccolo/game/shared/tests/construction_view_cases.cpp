#include "construction_view.h"
#include <stdexcept>

using namespace Narusaka;

void constructionViewCases(const RoomCatalog& catalog,const Room& lot)
{
    auto require=[](bool ok,const char* what){if(!ok)throw std::runtime_error(what);};
    ConstructionCamera cam;
    cam.target={1,5,4,0};cam.centre={330,260};cam.pitch=31;
    for(bool perspective:{false,true}){
        cam.perspective=perspective;auto frame=cam.frame();auto pixel=frame.project(-2,3,6);ImVec2 p;
        require(frame.plane(pixel.xy,6,p) && std::hypot(p.x+2,p.y-3)<.0001f,"upper storey projection did not round-trip");
    }
    cam.pitch=0;ImVec2 p;
    require(!cam.frame().plane(cam.centre,0,p),"horizontal ray hit horizontal plane");

    auto* previous=ImGui::GetCurrentContext();auto* ctx=ImGui::CreateContext();ImGui::SetCurrentContext(ctx);
    struct Cleanup {ImGuiContext *ctx,*previous; ~Cleanup(){ImGui::DestroyContext(ctx);ImGui::SetCurrentContext(previous);}} cleanup{ctx,previous};
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={800,680};io.Fonts->AddFontDefault();
    unsigned char* pixels;int fw,fh;io.Fonts->GetTexDataAsRGBA32(&pixels,&fw,&fh);
    RoomState state{lot,{}};auto& r=state.room;r.plot=false;r.editable=false;r.w=8;r.d=8;r.stairs=0;r.blocks.clear();r.modules.clear();
    r.id="chair-test";
    state.layout.pieces.push_back(Piece{"moving","chair","",0,4});
    RoomState out;ConstructionView view;ImVec2 min,max;bool measure=true;
    auto draw=[&](){ImGui::NewFrame();ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("Construction test",nullptr,ImGuiWindowFlags_NoScrollbar);bool changed=view.draw(catalog,state,out,0,{});
        if(measure){min=ImGui::GetItemRectMin();max=ImGui::GetItemRectMax();}ImGui::End();ImGui::Render();return changed;};
    draw();draw();measure=false;
    ConstructionCamera c;c.target={0,4,r.height*.35f,0};c.centre={(min.x+max.x)/2,(min.y+max.y)/2};
    c.scale=std::min(max.x-min.x,max.y-min.y)/(1+std::hypot(r.w,r.d));
    auto f=c.frame();const float h=catalog.furniture.at("chair").h;const auto center=f.project(0,4,h).xy;
    auto move=[&](ImVec2 m){io.AddMousePosEvent(m.x,m.y);return draw();};
    auto button=[&](bool down){io.AddMouseButtonEvent(0,down);return draw();};
    move(center);require(!button(true) && !button(false),"selecting published an edit");
    auto x=f.project(1,4,h).xy;float len=std::hypot(x.x-center.x,x.y-center.y);
    ImVec2 tip{center.x+34*(x.x-center.x)/len,center.y+34*(x.y-center.y)/len};
    move(tip);require(!button(true),"handle grab published an edit");
    auto delta=f.project(1,5,h).xy;require(!move({tip.x+delta.x-center.x,tip.y+delta.y-center.y}),"drag preview published an edit");
    require(button(false),"X handle did not commit the selected chair");const auto& chair=out.layout.pieces.front();
    require(chair.x==1 && chair.y==4,"X handle allowed sideways movement");
    move(tip);button(true);move({790,670});require(!button(false),"release outside viewport committed a move");
    auto diagonal=f.project(-1,3,h).xy;len=std::hypot(diagonal.x-center.x,diagonal.y-center.y);
    ImVec2 rotation{center.x+34*(diagonal.x-center.x)/len,center.y+34*(diagonal.y-center.y)/len};
    ImVec2 hand;require(f.plane(rotation,h,hand),"rotation grip must be on the object's top plane");
    auto quarter=f.project(-(hand.y-4),4+hand.x,h).xy;
    move(rotation);button(true);move(quarter);require(button(false),"rotation grip did not publish");
    require(out.layout.pieces.front().angle==90,"rotation grip did not turn about the selected centre");

    state={lot,catalog.layout(lot)};
    Piece wall{"support","build_wall_4","",0,5.125f};
    Piece window{"window",windowType(4,4),"",0,5.125f};
    wall.fromBag=window.fromBag=true;
    state.layout.pieces.push_back(wall);state.layout.pieces.push_back(window);
    view.cancel();draw();draw();
    c.target={0,r.d/2,r.height*.35f,0};c.scale=std::min(max.x-min.x,max.y-min.y)/(1+std::hypot(r.w,r.d));
    auto glass=c.frame().project(0,5,1).xy;
    move(glass);button(true);button(false);
    io.AddMouseButtonEvent(1,true);draw();
    require(!move({glass.x,glass.y-14}),"pitch preview committed before release");
    io.AddMouseButtonEvent(1,false);
    require(draw() && out.layout.pieces.back().sill==3 && out.layout.pieces.back().y==window.y,"right drag did not raise selected window");
}
