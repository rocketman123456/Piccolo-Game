#include "room_editor.h"
#include "room_runtime.h"
#include "street_demo.h"
#include "runtime/function/framework/object/object.h"
#include "test_world.h"
#include <imgui_internal.h>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <fstream>
#include "runtime/resource/config_manager/config_manager.h"
#include <set>

using namespace Piccolo;
using namespace Narusaka;
namespace fs=std::filesystem;
static void require(bool ok,const std::string& why)
{
    if (!ok) throw std::runtime_error(why);
}

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    Tests::TestWorld world(argv[1]);
    const auto assets=world.ctx.m_config_manager->getAssetFolder();
    const auto temp=fs::temp_directory_path()/("room-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    RoomCatalog catalog;
    require(catalog.load(assets),"catalog");
    const auto initial=world.level->getAllGObjects().size();
    RoomRuntime runtime;
    require(runtime.bind(world.level,temp),"build furniture");
    StreetDemo demo(*world.level,world.level->getStoryUrl(),1996);
    require(demo.error().empty(),demo.error());
    runtime.attach(demo);
    std::set<std::string> buildings;
    const RoomState* home=nullptr;
    const RoomState* publicRoom=nullptr;
    for (const auto& state : runtime.states())
    {
        const auto& r=state.room;
        buildings.insert(r.building);
        require(!r.source.empty() && catalog.styles.count(r.style) && catalog.presets.count(r.preset),r.id+" unknown preset or source: "+r.preset);
        const auto error=catalog.validate(r,state.layout);
        require(error.empty() && !state.layout.pieces.empty(),r.id+" "+error);
        if (r.editable && !home) home=&state;
        if (!r.editable && !publicRoom) publicRoom=&state;
        auto p=roomLocal(r,worldPose(r,{1,3,.4f,90}));
        require(std::abs(p.x-1)<.001f && std::abs(p.y-3)<.001f && std::abs(p.z-.4f)<.001f && p.angle==90,r.id+" transform");
    }
    const bool market=world.level->getLevelResUrl().find("market")!=std::string::npos;
    require(buildings.size()==(market?32:15) && home && publicRoom,"missing buildings or permissions");
    require(catalog.styles.size()>=8,"styles");
    const Room r=home->room;
    for (const auto& [preset,_] : catalog.presets)
    {
        if (catalog.templates.count(preset)) continue;
        auto layout=catalog.generate(r,preset,r.style);
        require(catalog.validate(r,layout).empty() && (preset=="empty" || !layout.pieces.empty()),preset);
    }
    const float x=r.stairs>0?-1.f:1.f;
    RoomState test {r,{{{"base","table","",x,4,90},{"top","cup","base",.2f,0}},{{"chair",1},{"cup",0}}}};
    require(catalog.validate(r,test.layout).empty(),"table support: "+catalog.validate(r,test.layout));
    RoomState structure {r,{}};
    structure.room.blocks.push_back({x,4,0,.25f,.25f,0,0x887766});
    require(!catalog.blocked(structure,{x,4,0,0},.31f) && catalog.validate(structure.room,test.layout).empty(),
            "floor finish obstructed walking or furniture");
    structure.room.blocks.push_back({x,4,.125f,.25f,.25f,.25f,0x887766});
    require(catalog.blocked(structure,{x,4,0,0},.31f) && !catalog.blocked(structure,{x,4,.5f,0},.31f),
            "structural collision ignored height");
    require(!catalog.validate(structure.room,test.layout).empty(),"placed table through partition");
    for (const auto& state : runtime.states())
    {
        auto room=state.room;
        if (!room.stairs) continue;
        room.blocks.push_back({0,room.d-.125f,1.5f,room.w,.25f,3,0x887766});
        room.blocks.push_back({room.stairs*(room.w/2-.125f),room.d/2,1.5f,.25f,room.d,3,0x887766});
        require(catalog.validate(room,{}).empty(),room.id+" perimeter blocked stair landing");
        room.blocks.push_back({0,3,1.5f,room.w,.25f,3,0x887766});
        require(!catalog.validate(room,{}).empty(),room.id+" sealed stair route accepted");
    }
    const auto top=localPose(catalog,r,test.layout,test.layout.pieces.back());
    require(std::abs(top.y-4.2f)<.001f && top.z>0,"rotated support");
    auto bad=test;
    bad.layout.pieces.back().parent.clear();
    require(!catalog.validate(r,bad.layout).empty(),"floating cup");
    bad=test;
    bad.layout.pieces.push_back({"chair","chair","",x,4});
    require(!catalog.validate(r,bad.layout).empty(),"overlap");
    bad.layout.pieces.back().x=r.door;
    bad.layout.pieces.back().y=.8f;
    require(!catalog.validate(r,bad.layout).empty(),"door");
    require(!catalog.validate(r,test.layout,{{x,4,0,0}}).empty(),"occupant");
    bad=test;
    bad.layout.stock["chair"]++;
    require(!mayEdit(test,bad) && !mayRestore(test,bad),"inventory injection");
    test.layout.pieces.back().locked=true;
    bad=test;
    bad.layout.pieces.front().y+=1;
    require(!mayEdit(test,bad),"locked parent");
    RoomState storage {r,{{{"box","cabinet","",x,4}},{{"cup",1}}}};
    auto filled=storage;
    filled.layout.stock.clear();
    filled.layout.pieces.front().contents["cup"]=1;
    require(mayRestore(storage,filled) && !mayEdit(storage,filled),"storage transaction");
    require(catalog.save(temp/"storage.json",filled) && catalog.read(temp/"storage.json",storage) && sameLayout(storage.layout,filled.layout),"lost contents");
    auto saved=*home;
    auto lamp=std::find_if(saved.layout.pieces.begin(),saved.layout.pieces.end(),[&](const Piece& p) {return catalog.furniture.at(p.type).action=="switch";});
    require(lamp!=saved.layout.pieces.end(),"no switch in home");
    lamp->on=!lamp->on;
    auto file=temp/"layout.json";
    require(catalog.save(file,test),"write layout");
    RoomState restored {r,{}};
    require(catalog.read(file,restored) && sameLayout(test.layout,restored.layout),"round trip");
    const auto place=[&](const Room& room,float u,float v,float angle) {
        const auto p=worldPose(room,{u,v,0,angle});
        const Vector3 pos(p.x,p.y,p.z);
        world.player->setPosition(pos);
        world.player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(pos);
        world.player->setRotation(Quaternion(Radian(p.angle*.01745329252f),Vector3::UNIT_Z));
        runtime.tick(.016f);
    };
    place(publicRoom->room,0,2,0);
    require(runtime.key(GLFW_KEY_H) && !runtime.modal(),"public room editable");
    require(runtime.key(GLFW_KEY_K) && !runtime.modal(),"public construction");
    place(r,0,2,0);
    require(runtime.key(GLFW_KEY_H) && runtime.modal(),"edit room");
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    io.DisplaySize={1280,820};
    io.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
    io.BackendFlags|=ImGuiBackendFlags_RendererHasVtxOffset;
    io.Fonts->AddFontDefault();
    unsigned char* pixels; int w,h;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    for (int i=0;i<3;++i)
    {
        ImGui::NewFrame();
        require(runtime.draw(0,0,1280,820),"in-game editor");
        ImGui::Render();
    }
    require(ImGui::GetDrawData()->TotalVtxCount>500,"blank game panel");
    require(runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal() && !fs::exists(temp/"rooms-v2"),"cancel wrote draft");
    const RoomGrid grid(r);
    require(constructionAxis.index(-.01f)==-1 && constructionAxis.index(.25f)==1 &&
            snapCenter(.24f,.75f)==.125f && snapCenter(.24f,1.f)==.25f,"edge aligned snap");
    for (const auto& state : runtime.states())
    {
        const auto& room=state.room;
        const RoomGrid g(room);
        int opening=0;
        for (int i=0;i<g.nx;++i) opening+=!g.allowed(room,i,0,9);
        require(opening==(room.floor==1?8:0) && g.allowed(room,g.nx-1,g.ny-1,12)==room.top &&
                !g.allowed(room,g.nx,0,0),room.id+" door or roof alignment");
    }
    const auto starter=grid.starter(r);
    auto built=r;
    require(grid.compile(catalog,built,starter),"invalid starting shell");
    require(catalog.validate(built,home->layout).empty(),r.id+" shell: "+catalog.validate(built,home->layout));
    auto frameBuild=[&]() {
        ImGui::NewFrame();
        require(runtime.draw(0,0,io.DisplaySize.x,io.DisplaySize.y),"construction document");
        ImGui::Render();
    };
    auto point=[&](float u,float v){io.AddMousePosEvent(256+u,98+v); frameBuild();};
    auto button=[&](bool down){io.AddMouseButtonEvent(0,down); frameBuild();};
    auto click=[&](float u,float v){point(u,v); button(true); button(false);};
    require(runtime.key(GLFW_KEY_K) && runtime.modal(),"open construction");
    frameBuild(); frameBuild();
    require(ImGui::GetDrawData()->TotalVtxCount>grid.nx*grid.ny*4,"missing plan");
    click(700,355);
    require(runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal() && !fs::exists(temp/"rooms-v2"),"construction cancel");
    require(runtime.key(GLFW_KEY_K) && runtime.modal(),"reopen construction");
    frameBuild(); frameBuild();
    click(450,304);
    const float pitch=528.f/grid.ny;
    const int col=r.stairs<0?grid.nx-1:0;
    const float edge=206+(col+.5f-grid.nx*.5f)*pitch;
    point(edge,580-pitch*.5f); button(true); point(edge,580-pitch*3.5f); button(false);
    click(446,356); click(530,356);
    const auto beforeSave=world.level->getAllGObjects().size();
    std::ofstream(temp/"rooms-v2") << "blocked";
    click(660,572);
    require(runtime.modal() && !home->room.custom && beforeSave==world.level->getAllGObjects().size(),"save failure changed world");
    fs::remove(temp/"rooms-v2");
    click(660,572);
    require(!runtime.modal() && home->room.custom,"construction not applied");
    auto expected=starter;
    for (int i=0;i<4;++i) expected[grid.index(col,i,-1)]='W';
    require(home->room.courses==expected,"drag / undo / redo or entrance alignment");
    bool shellFound=false;
    for (const auto& [_,object] : world.level->getAllGObjects())
        if (object->getName()==r.building+":shell:0") shellFound=true;
    require(shellFound,"missing structural objects");
    RoomState persisted{r,{}};
    require(catalog.read(temp/"rooms-v2"/(r.id+".json"),persisted) && persisted.room.courses==expected,"construction reload");
    io.DisplaySize={384,312};
    require(runtime.key(GLFW_KEY_K) && runtime.modal(),"reopen built room");
    frameBuild(); frameBuild();
    io.AddMousePosEvent(225,152); frameBuild(); button(true); button(false);
    io.AddMousePosEvent(edge/2,(580-pitch*4.5f)/2); frameBuild(); button(true); button(false);
    io.AddMousePosEvent(244,286); frameBuild(); button(true); button(false);
    expected[grid.index(col,4,-1)]='W';
    require(runtime.modal() && home->room.courses==expected && runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal(),"continue to furnishing");
    saved.room=home->room;
    io.DisplaySize={1280,820};
    fs::create_directories(temp/"asset/rooms");
    fs::copy_file(assets/"rooms/catalog.json",temp/"asset/rooms/catalog.json");
    fs::create_directories(temp/"runtime/asset");
    std::ofstream(temp/"test.ini")<<"BinaryRootFolder=runtime\nAssetFolder=asset\n";
    const auto config=world.ctx.m_config_manager;
    world.ctx.m_config_manager=std::make_shared<ConfigManager>();
    world.ctx.m_config_manager->initialize(temp/"test.ini");
    RoomEditor editor(temp);
    editor.openInstance({},r.id);
    auto frame=[&]()
    {
        ImGui::NewFrame();
        editor.draw(ImGui::DockSpaceOverViewport());
        ImGui::Render();
    };
    for (int i=0;i<4;++i) frame();
    auto* studio=ImGui::FindWindowByName("Room Studio");
    require(studio && studio->DockTabIsVisible && editor.previewReady() && !editor.dirty() && ImGui::GetDrawData()->TotalVtxCount>500,"blank Room Studio");
    ImGuiWindow* properties=nullptr;
    for (auto* window : ImGui::GetCurrentContext()->Windows)
        if (window->RootWindow==studio && std::string(window->Name).find("Properties")!=std::string::npos) properties=window;
    require(properties,"properties panel");
    auto activate=[&](ImGuiID id){ ImGui::ActivateItemByID(id); frame(); frame(); };
    auto action=[&](const char* label){ activate(ImHashStr(label,0,studio->GetID("RoomPanel"))); };
    activate(properties->GetID("玩家可布置"));
    require(editor.playDraft() && !editor.playDraft()->room.editable,"preview permission");
    action("撤销"); require(!editor.dirty(),"undo");
    action("重做"); require(editor.dirty(),"redo");
    activate(studio->GetID("##template"));
    io.AddInputCharactersUTF8("demo"); frame();
    activate(studio->GetID("另存模板"));
    require(editor.dirty() && fs::exists(temp/"asset/rooms/templates/demo.json"),"save template");
    action("发布");
    require(!editor.dirty() && fs::exists(temp/"runtime/asset/rooms/layouts"/(r.id+".json")),"deploy room");
    RoomCatalog published;
    require(published.load(temp/"asset") && published.templates.count("user.demo") &&
            std::any_of(published.rooms.begin(),published.rooms.end(),[&](const Room& room){return room.id==r.id && !room.editable;}),"published permission");
    world.ctx.m_config_manager=config;
    ImGui::DestroyContext();
    runtime.detach();
    require(world.level->getAllGObjects().size()==initial,"leaked furniture");
    require(catalog.save(temp/"rooms-v2"/(r.id+".json"),saved) && runtime.bind(world.level,temp),"load saved room");
    require(std::any_of(runtime.states().begin(),runtime.states().end(),[&](const auto& s) {
        return s.room.id==r.id && s.room.courses==expected && sameLayout(s.layout,saved.layout);
    }),"saved switch ignored");
    runtime.detach();
    RoomState preview {r,{{{"light","lamp","",x,4},{"seat","chair","",x,6},{"ceiling","pendant","",x,4.3f}}, {}}};
    RoomActor seats;
    std::vector<RoomState> fixture {preview};
    seats.setRooms(&catalog,&fixture);
    const auto at=worldPose(r,{x,5,0,0});
    require(!seats.claim(1,{at.x,at.y,at.z+3}),"claimed another floor");
    const auto claim=seats.claim(1,{at.x,at.y,at.z});
    require(claim && claim->piece->id=="seat" && !seats.claim(2,{at.x,at.y,at.z}),"double reservation");
    seats.release(1);
    require(!seats.seatBusy(r.id,"seat"),"resident did not release seat");
    require(runtime.bind(world.level,{},&preview),"draft preview");
    runtime.attach(demo);
    auto active=[&]() -> const RoomState& {
        for (const auto& s : runtime.states()) if (s.room.id==r.id) return s;
        throw std::runtime_error("room lost");
    };
    require(sameLayout(active().layout,preview.layout),"preview ignored");
    place(r,x,3,180);
    require(runtime.key(GLFW_KEY_TAB) && runtime.key(GLFW_KEY_E) && active().layout.pieces.back().on,"cycle to ceiling light");
    require(runtime.key(GLFW_KEY_TAB) && runtime.key(GLFW_KEY_E) && active().layout.pieces.front().on,"light switch");
    place(r,x,5.15f,180);
    require(runtime.key(GLFW_KEY_E),"seat not reachable");
    require(runtime.modal() && demo.seatBusy(r.id,"seat"),"sit");
    runtime.tick(.016f);
    require(runtime.key(GLFW_KEY_ESCAPE) && !demo.seatBusy(r.id,"seat"),"stand");
    preview.layout.pieces={{"bed","bed","",x,6}};
    require(runtime.bind(world.level,{},&preview),"bed preview");
    runtime.attach(demo);
    place(r,x,4.6f,180);
    const auto beforeSleep=world.player->getPosition();
    require(runtime.key(GLFW_KEY_E) && demo.seatBusy(r.id,"bed"),"lie down");
    runtime.tick(.016f);
    require(std::abs(world.player->getPosition().z+.9f-r.z-.15f-.55f)<.001f,"hips off mattress");
    require(runtime.key(GLFW_KEY_ESCAPE) && !demo.seatBusy(r.id,"bed") &&
            (world.player->getPosition()-beforeSleep).length()<.001f,"leave bed");
    runtime.detach();
    fs::remove_all(temp);
    std::cout<<buildings.size()<<" buildings: room data, runtime, actor and UI passed\n";
}
