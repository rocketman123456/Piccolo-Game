#include "building_editor.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "room_runtime.h"
#include "room_construction.h"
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
#include "runtime/function/ui/ui_font.h"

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
    const RoomState* plot=nullptr;
    const RoomState* publicRoom=nullptr;
    for (const auto& state : runtime.states())
    {
        const auto& r=state.room;
        buildings.insert(r.building);
        require(!r.source.empty() && catalog.styles.count(r.style) && catalog.presets.count(r.preset),r.id+" unknown preset or source: "+r.preset);
        const auto error=catalog.validate(r,state.layout);
        require(error.empty() && !state.layout.pieces.empty(),r.id+" "+error);
        if (r.plot) {plot=&state;continue;}
        require(std::any_of(r.modules.begin(),r.modules.end(),[](const auto& m){return m.kind=="slab";}) &&
                std::any_of(r.modules.begin(),r.modules.end(),[](const auto& m){return m.kind=="door";})==r.hasDoor(),r.id+" missing structural plan");
        if (r.stairs)
        {
            Layout rear{{{"seat","chair","",r.stairs*(r.w/2-1),r.d-.55f}}, {}};
            require(catalog.validate(r,rear).empty()==(r.d-.55f-catalog.furniture.at("chair").d/2>=r.stairEnd()-.001f),"rear landing clearance: "+r.id);
            rear.pieces.front().y=r.stairEnd()+.7f;
            require(catalog.validate(r,rear).empty(),"reserved landing: "+r.id);
            rear.pieces.front().y=r.stairEnd()-.5f;
            require(!catalog.validate(r,rear).empty(),"occupied stair: "+r.id);
        }
        if (r.editable && !home) home=&state;
        if (!r.editable && !publicRoom) publicRoom=&state;
        auto p=roomLocal(r,worldPose(r,{1,3,.4f,90}));
        require(std::abs(p.x-1)<.001f && std::abs(p.y-3)<.001f && std::abs(p.z-.4f)<.001f && p.angle==90,r.id+" transform");
    }
    const bool market=world.level->getLevelResUrl().find("market")!=std::string::npos;
    require(buildings.size()==(market?32:15) && home && publicRoom,"missing buildings or permissions");
    require(bool(plot)==!market,"wrong plot scene");
    if (plot)
    {
        const auto& lot=plot->room;
        const size_t baseCount=24*40;
        require(plot->layout.pieces.size()==baseCount && std::all_of(plot->layout.pieces.begin(),plot->layout.pieces.end(),[](const Piece& p){return p.type=="build_floor" && !p.storey;}),"missing default ground floor");
        RoomState site=*plot;
        site.layout.pieces.push_back({"bed","bed","",0,5});
        require(catalog.validate(lot,site.layout).empty(),"bed on ground floor");
        site.layout.pieces.erase(site.layout.pieces.begin()+20*24+12);
        require(!catalog.validate(lot,site.layout).empty(),"bed above missing floor tile");
        Layout floating{{{"floor","build_floor","",.125f,.125f},{"roof","build_roof","",.125f,.125f}}, {}};
        floating.pieces.back().storey=1;
        require(catalog.validate(lot,floating).empty(),"unexpected restriction: unsupported second roof");
        Layout patch;
        for (int j=0;j<4;++j) for (int i=0;i<8;++i)
        {
            patch.pieces.push_back({std::to_string(j*8+i),"build_floor","",(i-3.5f)*Room::cell,(j+.5f)*Room::cell});
            require(catalog.validate(lot,patch).empty(),"incremental floor construction");
        }
        require(std::abs(4*catalog.furniture.at("build_floor").w-1)<.001f,"farm scale");
        patch.pieces.push_back({"door","build_door","",0,.125f});
        require(catalog.validate(lot,patch).empty(),"door spanning eight bays");
        patch.pieces.push_back({"wall","build_wall","",Room::cell/2,.125f,90});
        require(!catalog.validate(lot,patch).empty(),"wall overlaps door jamb");
        patch.pieces.back()={"upper","build_floor","",.125f,.125f};patch.pieces.back().storey=1;
        require(catalog.validate(lot,patch).empty(),"upper floor on supported patch");
        patch.pieces.erase(patch.pieces.begin()+4);
        require(!catalog.validate(lot,patch).empty(),"door without supporting tile");
        const auto& slab=catalog.furniture.at("build_floor");
        const auto& stairs=catalog.furniture.at("build_stairs");
        require(lot.height==12*Room::cell && slab.h==Room::cell && slab.h==lot.shell.ceiling && catalog.furniture.at("build_roof").h==slab.h,"slab thickness");
        for (int side:{-1,1})
        {
            const float z=slab.colliders.front().z+(side>0?lot.height:0.f);
            require(std::any_of(stairs.colliders.begin(),stairs.colliders.end(),[&](const Furniture::Collider& b){
                return b.pitch==0 && b.d==Room::cell && b.h==slab.h && std::abs(b.z-z)<.001f && std::abs(side*b.y+b.d/2-stairs.d/2)<.001f;
            }),"stair landing not flush with slab");
        }
        RoomState stack=*plot;
        for (int i=0;i<5;++i)
        {
            Piece box{"box"+std::to_string(i),"crate"};
            catalog.attach(stack,box,{0,5,0,0});
            if (i) require(box.parent==stack.layout.pieces.back().id,"wrong stack support");
            stack.layout.pieces.push_back(box);
            require(catalog.validate(lot,stack.layout).empty()==(i<4),"wrong stack ceiling");
        }
        auto& boxes=stack.layout.pieces;
        boxes.resize(baseCount+3);boxes[baseCount].x=1;
        const auto top=localPose(catalog,lot,stack.layout,boxes.back());
        require(top.x==1 && std::abs(top.z-1.2f)<.001f,"stack did not follow base");
        RoomState restoredStack{lot,{}};
        require(catalog.save(temp/"stack.json",stack) && catalog.read(temp/"stack.json",restoredStack) &&
                sameLayout(stack.layout,restoredStack.layout),"stack reload");
        boxes.back().type="chair";
        require(!catalog.validate(lot,stack.layout).empty(),"ordinary chair stacked");
        boxes.back().type="crate";boxes[baseCount].parent=boxes.back().id;
        require(!catalog.validate(lot,stack.layout).empty(),"cyclic support");
        boxes.erase(boxes.begin()+baseCount);require(!catalog.validate(lot,stack.layout).empty(),"orphaned stack");
        Layout walls{{{"a","build_wall","",.125f,5.125f},{"b","build_wall","",.375f,5.125f,90}}, {}};
        walls.pieces.insert(walls.pieces.begin(),plot->layout.pieces.begin(),plot->layout.pieces.end());
        require(catalog.validate(lot,walls).empty(),"touching wall cells");
        walls.pieces.back().x=.125f;
        require(!catalog.validate(lot,walls).empty(),"crossing walls share a cell");
        walls.pieces.back().y=5;
        require(!catalog.validate(lot,walls).empty(),"wall on grid line");
        walls.pieces.back()={"box","crate","",.625f,5.125f};
        require(catalog.validate(lot,walls).empty(),"flush furniture blocked");
        walls.pieces.back().x=.5f;
        require(!catalog.validate(lot,walls).empty(),"furniture inside wall");
        Layout flight{{{"a","build_stairs","",0,5},{"b","build_stairs","",0,5}}, {}};
        site=*plot;
        require(fillFloor(catalog,site,1),"setup upper support");
        flight.pieces.insert(flight.pieces.begin(),site.layout.pieces.begin(),site.layout.pieces.end());
        openStairwell(catalog,flight,flight.pieces[2*baseCount]);
        const auto flightSize=flight.pieces.size();
        auto& b=flight.pieces.back();
        require(!catalog.validate(lot,flight).empty(),"duplicate flight");
        b.storey=1;
        require(catalog.validate(lot,flight).empty(),"parallel stacked flights");
        b.angle=180;
        require(!catalog.validate(lot,flight).empty(),"interpenetrating returns");
        b.x=2;require(catalog.validate(lot,flight).empty(),"side-by-side return");
        b={"seat","chair","",0,5.25f};
        require(catalog.validate(lot,flight).empty(),"unused space below ramp");
        b.type="cabinet";require(!catalog.validate(lot,flight).empty(),"cabinet through ramp");
        b={"tile","build_floor","",.125f,5.125f};b.storey=1;
        openStairwell(catalog,flight,flight.pieces[flightSize-2]);
        require(flight.pieces.size()==flightSize && !catalog.validate(lot,flight).empty(),"cut hand-laid floor");
        b={"wall","build_wall","",.125f,5.125f};
        require(!catalog.validate(lot,flight).empty(),"wall through ramp");
        for (bool upper:{false,true})
        {
            site.layout=housePlan(lot,upper);
            site.layout.stock=plot->layout.stock;
            auto& parts=site.layout.pieces;
            auto reason=catalog.validate(lot,site.layout);
            require(reason.empty() && mayEdit(*plot,site),"invalid blueprint: "+reason);
            const auto door=std::find_if(parts.begin(),parts.end(),[](const Piece& p){return p.type=="build_door";});
            require(door!=parts.end() && !catalog.blocked(site,{door->x,door->y,0,0},.3f),"solid door opening");
            require(std::any_of(parts.begin(),parts.end(),[](const Piece& p){return p.type=="build_stairs";})==upper,"stairs mismatch");
            if (upper)
            {
                auto noStairs=site.layout;
                auto& list=noStairs.pieces;
                list.erase(std::find_if(list.begin(),list.end(),[](const Piece& p){return p.type=="build_stairs";}));
                require(catalog.validate(lot,noStairs).empty(),"unexpected restriction: shaft roof without staircase");
                for (int n:{0,1})
                {
                    parts.push_back({"seat","chair","",2,n?8.5f:1.5f});parts.back().storey=n;
                    require(catalog.validate(lot,site.layout).empty(),"unexpected restriction: blocked staircase landing");
                    parts.pop_back();
                }
            }
            auto broken=site;
            auto& pieces=broken.layout.pieces;
            const auto base=std::find_if(pieces.begin(),pieces.end(),[](const Piece& p){return p.type=="build_floor" && p.storey==0;});
            require(base!=pieces.end(),"missing floor");
            pieces.erase(base);
            require(!catalog.validate(lot,broken.layout).empty(),"unsupported shell");
            Piece bed{"bed","bed"};bed.storey=upper;bed.fromBag=true;
            parts.push_back(bed);
            bool fit=false;
            for (float y=1.25f;y<lot.d && !fit;y+=.5f) for (float x=-2;x<=2 && !fit;x+=.5f)
            {
                parts.back().x=x;parts.back().y=y;
                fit=catalog.validate(lot,site.layout).empty();
            }
            require(fit && localPose(catalog,lot,site.layout,parts.back()).z==upper*lot.height,"no supported bed");
            RoomState loaded=*plot;
            const auto path=temp/"house.json";
            require(catalog.save(path,site) && catalog.read(path,loaded) && mayRestore(*plot,loaded) && sameLayout(loaded.layout,site.layout),"house save and restore");
        }
    }
    require(catalog.styles.size()>=8,"styles");
    const Room r=home->room;
    {
        Layout mounted{{{"clock","clock","",-r.w/2+1,r.d-r.shell.wall-.135f}}, {}};
        require(!catalog.validate(r,mounted).empty(),"clock on glazing");
        mounted.pieces.front().wallHeight=2.3f;
        require(catalog.validate(r,mounted).empty(),"solid lintel above glass rejected");
        RoomState remodel{r,{{{"wall","build_wall","",0,r.d/2}}, {}}};
        auto& wall=remodel.layout.pieces.front();
        snapBuilding(r,catalog.furniture.at(wall.type),wall);
        Piece clock{"clock","clock"};
        catalog.attach(remodel,clock,{wall.x,wall.y-.25f,1.55f,0});
        remodel.layout.pieces.push_back(clock);
        require(catalog.validate(r,remodel.layout).empty(),"interior mounting in existing home");
        remodel.layout.pieces.front().type="build_window";
        require(!catalog.validate(r,remodel.layout).empty(),"interior glazing accepted clock");
    }
    for (const auto& [preset,_] : catalog.presets)
    {
        if (catalog.templates.count(preset)) continue;
        auto layout=catalog.generate(r,preset,r.style);
        require(catalog.validate(r,layout).empty() && (preset=="empty" || !layout.pieces.empty()),preset);
    }
    {
        Room check=r;
        check.w=10;check.d=11;check.door=0;check.height=3.25f;
        check.modules.clear();
        for (int side : {-1,1})
        {
            check.stairs=side;check.floor=1;
            Layout entry{{{"seat","chair","",-side*3.f,.7f}}, {}};
            require(catalog.validate(check,entry).empty(),"front wall outside door reserved");
            auto& seat=entry.pieces.front();
            seat.x=side*3.9f;seat.y=check.stairStart()-.6f;
            require(catalog.validate(check,entry).empty(),"unexpected restriction: stair approach obstructed");
            seat.x=0;seat.y=.7f;
            require(catalog.validate(check,entry).empty(),"unexpected restriction: blocked ground entrance");
            check.floor=2;
            require(catalog.validate(check,entry,{{0,2,0,0}}).empty(),"phantom upper door");
            seat={"clock","clock","",0,check.shell.wall+.135f,180};
            require(catalog.validate(check,entry).empty(),"upper front wall rejected");
            check.floor=1;
            require(!catalog.validate(check,entry).empty(),"clock across door");
            seat={"light","pendant","",0,.7f};
            require(catalog.validate(check,entry).empty(),"light above door lintel rejected");
        }
        check.stairs=0;
        Layout corner{{{"box","crate","",1.5f,check.shell.doorDepth+.17f,45}}, {}};
        require(catalog.validate(check,corner).empty(),"rotated corner clear of door rejected");
        corner.pieces.front().x=1.25f;
        require(catalog.validate(check,corner).empty(),"unexpected restriction: rotated corner crossing door accepted");
        // 64 cm gap centred at -3.65, between coarse samples -3.7 and -3.5.
        check.w=10.5f;
        Layout gap{{{"a","counter","",-2.33f,5},{"b","counter","",-.33f,5},{"c","counter","",1.67f,5},{"d","counter","",3.67f,5},{"e","cabinet","",-4.47f,5}}, {}};
        require(catalog.validate(check,gap,{{0,7,0,0}}).empty(),"walkable off-grid gap rejected");
        gap.pieces.back().x=-4.4f;
        require(catalog.validate(check,gap,{{0,7,0,0}}).empty(),"aisle width constrained placement");
        RoomState suspended{check,{{{"rack","hanging_shelf","",0,4,90}}, {}}};
        Piece cup{"tea","cup"};
        catalog.attach(suspended,cup,{0,4.1f,0,0});
        suspended.layout.pieces.push_back(cup);
        require(cup.parent=="rack" && catalog.validate(check,suspended.layout).empty() &&
            std::abs(localPose(catalog,check,suspended.layout,cup).z-check.ceilingZ()+.65f)<.001f,"suspended shelf support");
        Layout chair{{{"chair","chair","",0,4}}, {}};
        require(catalog.validate(check,chair,{{.56f,4,0,0}}).empty(),"player standing beside chair rejected");
        require(!catalog.validate(check,chair,{{.54f,4,0,0}}).empty(),"chair inside player accepted");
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
        require(catalog.validate(room,{}).empty(),room.id+" imposed a route");
    }
    const auto top=localPose(catalog,r,test.layout,test.layout.pieces.back());
    require(std::abs(top.y-4.2f)<.001f && top.z>0,"rotated support");
    auto bad=test;
    bad.layout.pieces.back().parent.clear();
    require(!catalog.validate(r,bad.layout).empty(),"floating cup");
    bad=test;
    bad.layout.pieces.push_back({"chair","chair","",x,4});
    require(!catalog.validate(r,bad.layout).empty(),"overlap");
    bad.room.floor=1;
    bad.layout.pieces.back().x=r.door;
    bad.layout.pieces.back().y=.8f;
    require(catalog.validate(bad.room,bad.layout).empty(),"unexpected restriction: door");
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
    {
        RoomState packed {r,{{{"support0","table","",x,4},{"support1","table","",x,6}},{{"cup",99}}}};
        constexpr size_t slots=50;
        auto addCup=[&](size_t i) {
            packed.layout.pieces.push_back({"cup"+std::to_string(i),"cup","support"+std::to_string(i/24),-.625f+.25f*(i%6),-.375f+.25f*((i/6)%4)});
        };
        for (size_t i=0;i+2<slots;++i) addCup(i);
        packed.layout.pieces[1].locked=true;
        require(catalog.validate(r,packed.layout).empty(),"full room rejected because of warehouse stock");
        const auto overflow=temp/"over-capacity.json";
        require(catalog.save(overflow,packed),"dense layout failed to save");
        RoomState migrated {r,{}};
        require(catalog.read(overflow,migrated) && sameLayout(packed.layout,migrated.layout),"dense layout lost on reload");
        std::ifstream in(overflow);std::string error;
        auto legacy=Json::parse(std::string(std::istreambuf_iterator<char>(in),{}),error).object_items();
        legacy["version"]=3;
        std::ofstream(overflow)<<Json(std::move(legacy)).dump();
        migrated.room=packed.room;
        require(!catalog.read(overflow,migrated),"legacy layout accepted");
    }
    auto saved=*home;
    auto lamp=std::find_if(saved.layout.pieces.begin(),saved.layout.pieces.end(),[&](const Piece& p) {return catalog.furniture.at(p.type).action=="switch";});
    require(lamp!=saved.layout.pieces.end(),"no switch in home");
    lamp->on=!lamp->on;
    Piece extra{"bag_clock","clock","",0,r.d-r.shell.wall-.135f};
    extra.fromBag=true;extra.wallHeight=r.ceilingZ()-.45f;
    saved.layout.pieces.push_back(extra);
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
    io.BackendFlags|=ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    loadUIFont(*world.ctx.m_config_manager,18);
    for (int i=0;i<3;++i)
    {
        ImGui::NewFrame();
        require(runtime.draw(0,0,1280,820),"in-game editor");
        ImGui::Render();
    }
    require(ImGui::GetDrawData()->TotalVtxCount>100,"blank decoration controls");
    for (const auto* list : ImGui::GetDrawData()->CmdLists)
        for (const auto& vertex : list->VtxBuffer)
            require(vertex.pos.x<400 || vertex.pos.x>880 || vertex.pos.y<200 || vertex.pos.y>600,"decoration panel covers the player");
    {
        RoomDecor decor;
        RoomState draft {r,{}};
        const auto original=draft.layout;
        auto draw=[&] { ImGui::NewFrame(); const bool save=decor.draw(0,0,1280,820,catalog,draft,{}); ImGui::Render(); return save; };
        decor.setOccupants({{0,4,0,0}});
        decor.aim({0,2.5f,0,0},{0,1,0,0});
        auto press=[&](int key) {decor.key(key);return draw();};
        auto pick=[&](const std::string& id,const std::string& mount="") {
            int index=0;
            for (const auto& [key,f] : catalog.furniture)
            {
                if (key==id) break;
                if (!buildingPart(f) && (mount.empty() || mount==f.mount)) ++index;
            }
            press(GLFW_KEY_B);
            if (mount=="wall") for (int i=0;i<3;++i) press(GLFW_KEY_TAB);
            for (int i=0;i<index/9;++i) press(GLFW_KEY_PAGE_DOWN);
            press(GLFW_KEY_1+index%9);
            require(!decor.browsing() && decor.scene(draft).layout.pieces.back().type==id,"wrong bag item: "+id);
        };
        press(GLFW_KEY_B);
        auto click=[&](float x,float y) {
            io.AddMousePosEvent(x,y);draw();
            io.AddMouseButtonEvent(0,true);draw();io.AddMouseButtonEvent(0,false);draw();draw();
        };
        click(1080,80);
        require(decor.browsing(),"material tab closed inventory");
        click(1070,142);
        require(!decor.browsing() && decor.scene(draft).layout.pieces.back().type=="build_wall","wrong material thumbnail");
        press(GLFW_KEY_H);click(1200,80);click(1070,190);
        require(!decor.browsing() && decor.scene(draft).layout.pieces.size()==1,"click did not take furniture");
        press(GLFW_KEY_ESCAPE);
        auto greenVertices=[](ImU32 color=IM_COL32(74,196,144,255)) {
            std::vector<std::pair<float,float>> result;
            for (const auto* list : ImGui::GetDrawData()->CmdLists)
                for (const auto& v : list->VtxBuffer)
                    if ((v.col & ~IM_COL32_A_MASK)==(color & ~IM_COL32_A_MASK) && (v.col & IM_COL32_A_MASK)) result.emplace_back(v.pos.x,v.pos.y);
            return result;
        };
        decor.reset();decor.aim({0,2.5f,0,0},{0,1,0,0});pick("bed");
        const auto red=IM_COL32(197,76,76,255);
        const auto free=greenVertices(),blocked=greenVertices(red);
        require(!free.empty() && !blocked.empty(),"missing bed clearance");
        for (int grid:{0,1,2})
        {
            const auto points=greenVertices().size()+greenVertices(red).size();
            require(points==4*std::lround(r.w/Room::spacing(grid))*std::lround(r.d/Room::spacing(grid)),"incomplete bed grid");
            press(GLFW_KEY_G);
        }
        decor.aim({1,4,0,0},{1,0,0,0});draw();
        require(greenVertices()==free && greenVertices(red)==blocked,"bed grid followed player");
        press(GLFW_KEY_R);require(greenVertices()==free,"rotation changed free cells");
        decor.reset();decor.setOccupants({{0,4,0,0}});decor.aim({0,2.5f,0,0},{0,1,0,0});
        pick("chair");
        const auto first=greenVertices();
        auto covers=[](const auto& vertices,float top,float bottom) {
            return std::any_of(vertices.begin(),vertices.end(),[&](auto p){return p.second>=top && p.second<bottom;});
        };
        require(covers(first,45,95) && covers(first,220,265),"first frame missing far or near floor");
        decor.aim({0,2.5f,0,0},{1,0,0,0});draw();
        require(greenVertices()==first,"turning shifted placement area");
        decor.aim({0,6,0,0},{1,0,0,0});draw();
        require(greenVertices()==first,"player changed grid");
        decor.aim({0,2.5f,0,0},{0,1,0,0});draw();
        require(greenVertices()==first,"returning changed placement area");
        decor.key(GLFW_KEY_E);draw();
        require(sameLayout(draft.layout,original),"held chair displaced a stationary occupant");
        decor.key(GLFW_KEY_ESCAPE);
        require(!decor.cancelled() && sameLayout(draft.layout,original),"returning held chair closed editor or consumed stock");
        decor.reset();decor.aim({0,2.5f,0,0},{0,1,0,0});pick("chair");
        decor.key(GLFW_KEY_R);decor.key(GLFW_KEY_ENTER);
        require(!draw() && sameLayout(draft.layout,original),"rotating or saving a preview committed the hand");
        decor.key(GLFW_KEY_E);draw();
        require(draft.layout.pieces.size()==1 && draft.layout.stock.empty() && draft.layout.pieces[0].angle==90 &&
                draft.layout.pieces[0].fromBag,"bag placement consumed warehouse stock");
        decor.key(GLFW_KEY_ENTER);
        RoomState reopened{r,{}};
        const auto edited=temp/"rotated-chair.json";
        require(draw() && catalog.save(edited,draft) && catalog.read(edited,reopened) && sameLayout(draft.layout,reopened.layout),
                "confirmed decoration could not be saved and reopened");
        require(mayRestore({r,original},reopened),"bag furniture rejected on restore");
        press(GLFW_KEY_E);require(decor.browsing(),"missing furniture menu");
        press(GLFW_KEY_ESCAPE);require(!decor.cancelled() && sameLayout(draft.layout,reopened.layout),"menu cancel moved furniture");
        press(GLFW_KEY_E);click(1140,130);
        require(draft.layout.pieces.front().angle==180 && draft.layout.pieces.front().y==4,"menu rotation moved chair");
        press(GLFW_KEY_E);press(GLFW_KEY_3);
        decor.aim({0,4.9f,0,0},{0,1,0,0});press(GLFW_KEY_E);
        require(draft.layout.pieces.size()==2 && draft.layout.stock.empty(),"copy required spare stock");
        press(GLFW_KEY_E);press(GLFW_KEY_4);
        require(draft.layout.pieces.size()==1 && draft.layout.stock.empty(),"bag return created warehouse stock");
        press(GLFW_KEY_Z);require(draft.layout.pieces.size()==2,"undo return");
        press(GLFW_KEY_Y);require(draft.layout.pieces.size()==1,"redo return");
        decor.aim({0,2.5f,0,0},{0,1,0,0});press(GLFW_KEY_X);
        require(sameLayout(draft.layout,original),"bag did not round trip");
        draft.room.w=10;draft.room.d=10;draft.room.stairs=0;draft.room.door=0;draft.room.floor=1;
        draft.room.modules.clear();
        draft.room.blocks.clear();
        decor.reset();draft.layout={{{"post","post","",.20f,4.2f}}, {}};
        decor.aim({0,2.5f,0,0},{0,1,0,0});pick("post");
        require(catalog.validate(draft.room,decor.scene(draft).layout).empty(),"test posts overlap geometrically");
        press(GLFW_KEY_E);require(draft.layout.pieces.size()==1,"red corner cell accepted");
        press(GLFW_KEY_LEFT);press(GLFW_KEY_E);require(draft.layout.pieces.size()==2,"all green cells rejected");
        draft.layout={};
        decor.reset();decor.aim({3.25f,4,0,0},{1,0,0,0});pick("sofa");press(GLFW_KEY_R);press(GLFW_KEY_E);
        require(draft.layout.pieces.size()==1 && std::abs(draft.layout.pieces.front().x-4.375f)<.001f,"rotated sofa missed last fitting grid line");
        decor.reset();draft.layout={{{"desk","desk","",0,4,90}}, {}};
        decor.aim({0,3,0,0},{0,1,0,0});pick("register");press(GLFW_KEY_E);
        require(draft.layout.pieces.size()==2 && draft.layout.pieces.back().parent=="desk" &&
                std::abs(draft.layout.pieces.back().x-.375f)<.001f,"item missed rotated desktop grid");
        draft.layout={};
        auto hang=[&](float u,float v,float dx,float dy,float angle,const std::string& id) {
            decor.reset();decor.aim({0,3,0,0},{0,1,0,0});pick(id,"wall");
            const auto n=draft.layout.pieces.size();
            const auto walls=greenVertices();
            for (int face=0;face<4;++face)
                require(covers(walls,63+68*face,107+68*face),"missing wall on first frame");
            press(GLFW_KEY_UP);
            require(walls==greenVertices(),"height adjustment shifted wall areas");
            press(GLFW_KEY_DOWN);
            press(GLFW_KEY_E);require(draft.layout.pieces.size()==n,"floating wall item accepted");
            decor.aim({0,1.7f,0,0},{0,-1,0,0});press(GLFW_KEY_E);
            require(draft.layout.pieces.size()==n,"door accepted hanging");
            decor.aim({u,v,0,0},{dx,dy,0,0});press(GLFW_KEY_DOWN);press(GLFW_KEY_E);
            require(draft.layout.pieces.size()==n+1 && draft.layout.pieces.back().angle==angle &&
                    draft.layout.pieces.back().wallHeight<1.55f,"wall snap or height: "+id);
        };
        hang(-3.25f,5,-1,0,90,"mirror");hang(3.25f,5,1,0,-90,"clock");
        hang(3,1.75f,0,-1,180,"mirror");hang(1,8.25f,0,1,0,"clock");
        reopened={draft.room,{}};
        require(catalog.save(edited,draft) && catalog.read(edited,reopened) && sameLayout(draft.layout,reopened.layout),"lost wall height");
        press(GLFW_KEY_E);press(GLFW_KEY_1);decor.aim({-2,8.25f,0,0},{0,1,0,0});press(GLFW_KEY_E);
        require(draft.layout.pieces.back().x==-2,"hanging could not move along wall");
        press(GLFW_KEY_E);press(GLFW_KEY_3);require(draft.layout.pieces.size()==3,"hanging could not return");
        decor.key(GLFW_KEY_ESCAPE);require(decor.cancelled(),"empty-handed Escape did not close");
        decor.reset();draft.layout={{{"light","lamp","",0,4}},{{"lamp",0}}};
        decor.aim({0,2.5f,0,0},{0,1,0,0});press(GLFW_KEY_E);press(GLFW_KEY_UP);press(GLFW_KEY_UP);press(GLFW_KEY_ENTER);
        require(draft.layout.pieces.front().on && !decor.browsing(),"lamp menu did not toggle light");
        int slot=0;
        for (const auto& [id,f] : catalog.furniture)
        {
            if (buildingPart(f)) continue;
            press(GLFW_KEY_B);
            if (slot && slot%9==0) press(GLFW_KEY_PAGE_DOWN);
            press(GLFW_KEY_1+slot%9);
            const auto& preview=decor.scene(draft).layout;
            require(preview.pieces.size()==2 && preview.pieces.back().type==id && preview.stock==draft.layout.stock,"missing bag variant: "+id);
            press(GLFW_KEY_ESCAPE);++slot;
        }
        if (plot)
        {
            draft=*plot;decor.reset();decor.aim({0,3.5f,0,0},{0,1,0,0});
            const size_t ground=draft.layout.pieces.size();
            pick("crate");press(GLFW_KEY_E);
            int crateSlot=0;
            for (const auto& [id,f]:catalog.furniture)
            {
                if (id=="crate") break;
                if (!buildingPart(f)) ++crateSlot;
            }
            for (int i=1;i<3;++i) {press(GLFW_KEY_B);press(GLFW_KEY_1+crateSlot%9);press(GLFW_KEY_E);}
            require(draft.layout.pieces.size()==ground+3 && draft.layout.pieces.back().parent==draft.layout.pieces[ground+1].id,"crate stack through player preview");
            draft=*plot;decor.reset();decor.aim({0,3.5f,0,0},{0,1,0,0});
            press(GLFW_KEY_H);click(1190,145);press(GLFW_KEY_E);
            require(!decor.browsing() && decor.scene(draft).layout.pieces.back().type=="build_stairs","mouse stair category");
            press(GLFW_KEY_4);require(decor.scene(draft).layout.pieces.back().type=="build_floor","direct material after filtering");
            for (int k:{GLFW_KEY_H,GLFW_KEY_TAB,GLFW_KEY_PAGE_DOWN,GLFW_KEY_RIGHT,GLFW_KEY_E}) press(k);
            require(decor.scene(draft).layout.pieces.back().type=="build_roof","roof category");
            for (int k:{GLFW_KEY_H,GLFW_KEY_PAGE_UP,GLFW_KEY_3,GLFW_KEY_ESCAPE,GLFW_KEY_PAGE_DOWN,GLFW_KEY_DOWN,GLFW_KEY_RIGHT,GLFW_KEY_RIGHT,GLFW_KEY_E}) press(k);
            require(decor.scene(draft).layout.pieces.back().type=="build_stairs" && greenVertices().size()==4*24*40,"stair grid shows only legal centers");
            press(GLFW_KEY_R);require(greenVertices().size()==4*24*40,"rotated stair grid shrank");
            press(GLFW_KEY_E);require(draft.layout.pieces.size()==ground+1,"stair generated a floor");
            press(GLFW_KEY_ESCAPE);decor.aim({-1.45f,5,2.8f,0},{-1,0,0,0});draw();
            require(decor.storey()==1 && !greenVertices().empty() && decor.scene(draft).layout.pieces.back().type=="build_floor" && draft.layout.pieces.size()==ground+1,"no virtual grid near landing");
            press(GLFW_KEY_E);require(draft.layout.pieces.size()==ground+2 && draft.layout.pieces.back().storey==1,"manual upper tile");
            const auto tileId=draft.layout.pieces.back().id;
            press(GLFW_KEY_P);require(draft.layout.pieces.size()==ground+849 && draft.layout.pieces[ground+1].id==tileId,"fill overwrote manual tile or stairwell");
            press(GLFW_KEY_Z);require(draft.layout.pieces.size()==ground+2,"undo fill removed manual tile");
            draft=*plot;decor.reset();decor.aim({0,3.5f,0,0},{0,1,0,0});
            for (int k:{GLFW_KEY_H,GLFW_KEY_6,GLFW_KEY_R,GLFW_KEY_E}) press(k);
            press(GLFW_KEY_F);decor.aim({2,4,draft.room.height,0},{0,1,0,0});draw();
            const auto ghost=decor.scene(draft).layout.pieces.back();
            require(ghost.type=="build_stairs" && ghost.angle==90 && ghost.x==0 && ghost.y==5 && ghost.storey==1,"lost upper flight alignment");
            press(GLFW_KEY_E);require(draft.layout.pieces.size()==ground+2,"second flight refused");
            press(GLFW_KEY_Z);require(draft.layout.pieces.size()==ground+1,"undo staircase");
            press(GLFW_KEY_Y);require(draft.layout.pieces.size()==ground+2,"redo lost stair");
            for (int k:{GLFW_KEY_H,GLFW_KEY_DOWN,GLFW_KEY_DOWN,GLFW_KEY_RIGHT,GLFW_KEY_RIGHT,GLFW_KEY_E}) press(k);
            require(draft.layout.pieces.size()==ground+2,"cleared before confirmation");
            press(GLFW_KEY_E);require(draft.layout.pieces.empty(),"clear confirmation ignored");
            draft=*plot;decor.reset();decor.aim({-2,3.5f,0,0},{0,1,0,0});
            for (int k:{GLFW_KEY_H,GLFW_KEY_1,GLFW_KEY_R,GLFW_KEY_E,GLFW_KEY_E}) press(k);
            auto& parts=draft.layout.pieces;
            require(parts.size()==ground+2 && parts[ground].type=="build_wall" && parts[ground+1].angle==90 &&
                    parts[ground+1].y-parts[ground].y==Room::cell && decor.scene(draft).layout.pieces.size()==ground+3,"wall chain");
            decor.aim({-1,3.5f,0,0},{0,1,0,0});draw();
            const auto& aimed=decor.scene(draft).layout.pieces.back();
            require(std::abs(aimed.x+1)==.125f && aimed.y==parts[ground].y,"walk retained chain offset");
            press(GLFW_KEY_F);
            require(decor.storey()==1 && parts.size()==ground+2 && decor.scene(draft).layout.pieces.back().storey==1,"switch created upper floor");
            press(GLFW_KEY_E);require(parts.size()==ground+2,"wall on virtual grid");
            press(GLFW_KEY_P);
            require(press(GLFW_KEY_ENTER) && parts.size()==ground+962,"saved the next ghost wall");
            press(GLFW_KEY_Z);require(parts.size()==ground+2 && decor.storey()==0,"undo floor");
            press(GLFW_KEY_Y);press(GLFW_KEY_F);require(parts.size()==ground+962,"duplicate automatic floor");
            press(GLFW_KEY_V);decor.aim({0,3.5f,0,0},{0,1,0,0});
            press(GLFW_KEY_H);press(GLFW_KEY_6);press(GLFW_KEY_E);
            require(parts.size()==ground+851 && parts.back().type=="build_stairs","stair did not cut automatic floor");
            press(GLFW_KEY_F);pick("chair");press(GLFW_KEY_E);
            require(parts.size()==ground+851,"chair over stairwell");
            decor.aim({2,3.5f,0,0},{0,1,0,0});press(GLFW_KEY_E);
            require(parts.size()==ground+852 && parts.back().type=="chair" && parts.back().storey==1,"missing upper support");
            for (int i=2;i<=16;++i) {press(GLFW_KEY_F);press(GLFW_KEY_P);}
            require(decor.storey()==15 && parts.size()==ground+852+14*960,"wrong 16 floor cap");
            press(GLFW_KEY_H);press(GLFW_KEY_6);press(GLFW_KEY_E);
            require(parts.size()==ground+852+14*960,"stairs above level 16");
            press(GLFW_KEY_ESCAPE);press(GLFW_KEY_V);press(GLFW_KEY_F);
            decor.aim({0,3.5f,0,0},{0,1,0,0});decor.reset();decor.aim({0,3.5f,15*draft.room.height,0},{0,1,0,0});
            pick("chair");press(GLFW_KEY_E);
            require(parts.back().type=="chair" && parts.back().storey==15,"stair blocked unrelated floor");
            reopened={draft.room,{}};
            require(catalog.save(edited,draft) && catalog.read(edited,reopened) && sameLayout(draft.layout,reopened.layout),"tower reload");
            parts.back().storey=16;require(!catalog.validate(draft.room,draft.layout).empty(),"accepted level 17");
        }
    }
    require(runtime.key(GLFW_KEY_ESCAPE) && runtime.decorating(),"close material bag");
    require(runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal() && !fs::exists(temp/"rooms-v2"),"cancel wrote draft");
    if (plot)
    {
        const auto lot=plot->room;
        place(lot,0,1,0);
        auto buildFrame=[&](){ImGui::NewFrame();runtime.draw(0,0,1280,820);ImGui::Render();};
        require(runtime.key(GLFW_KEY_H),"build mode");buildFrame();buildFrame();
        require(!ImGui::FindWindowByName("住宅建造") && !runtime.decorating(),"unexpected construction window");
        for (int k:{GLFW_KEY_I,GLFW_KEY_H,GLFW_KEY_1,GLFW_KEY_R,GLFW_KEY_E,GLFW_KEY_X,GLFW_KEY_F,GLFW_KEY_H,GLFW_KEY_8,GLFW_KEY_ENTER,GLFW_KEY_Z,GLFW_KEY_Y,GLFW_KEY_ENTER}) {require(runtime.key(k),"build command");buildFrame();}
        RoomState loaded{lot,{}};
        require(!runtime.modal() && catalog.read(temp/"rooms-v2"/(lot.id+".json"),loaded) &&
                std::any_of(loaded.layout.pieces.begin(),loaded.layout.pieces.end(),[](const Piece& p){return p.type=="build_stairs";}),"house not saved");
    }
    place(r,0,2,0);
    const RoomGrid grid(r);
    require(constructionAxis.index(-.01f)==-1 && constructionAxis.index(.25f)==1 &&
            snapCenter(.24f,.75f)==.125f && snapCenter(.24f,1.f)==.25f,"edge aligned snap");
    for (const auto& state : runtime.states())
    {
        const auto& room=state.room;
        if (room.plot) continue;
        const RoomGrid g(room);
        if (room.stairs)
        {
            const int edge=room.stairs<0?2:g.nx-3,j=int(room.stairStart()/Room::cell);
            require(g.allowed(room,edge,j-1,0) && !g.allowed(room,edge,j,0) && !g.allowed(room,edge,j,-1) &&
                    g.allowed(room,edge,int(room.stairEnd()/Room::cell),0),room.id+" incorrect stair cells");
        }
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
    require(runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal() && !fs::exists(temp/"rooms-v2"/(r.id+".json")),"construction cancel");
    require(runtime.key(GLFW_KEY_K) && runtime.modal(),"reopen construction");
    frameBuild(); frameBuild();
    click(450,304);
    const float pitch=528.f/grid.ny;
    const int col=r.stairs<0?grid.nx-1:0;
    const float edge=206+(col+.5f-grid.nx*.5f)*pitch;
    point(edge,580-pitch*.5f); button(true); point(edge,580-pitch*3.5f); button(false);
    click(446,356); click(530,356);
    const auto beforeSave=world.level->getAllGObjects().size();
    fs::create_directories(temp/"rooms-v2"/(r.id+".json"));
    click(660,572);
    require(runtime.modal() && !home->room.custom && beforeSave==world.level->getAllGObjects().size(),"save failure changed world");
    fs::remove(temp/"rooms-v2"/(r.id+".json"));
    click(660,572);
    require(!runtime.modal() && home->room.custom,"construction not applied");
    auto expectedGrid=starter;
    for (int i=0;i<4;++i) expectedGrid[grid.index(col,i,-1)]='W';
    require(home->room.courses==expectedGrid,"drag / undo / redo or entrance alignment");
    bool shellFound=false;
    for (const auto& [_,object] : world.level->getAllGObjects())
        if (object->getName()==r.building+":shell:0") shellFound=true;
    require(shellFound,"missing structural objects");
    RoomState persisted{r,{}};
    require(catalog.read(temp/"rooms-v2"/(r.id+".json"),persisted) && persisted.room.courses==expectedGrid,"construction reload");
    io.DisplaySize={384,312};
    require(runtime.key(GLFW_KEY_K) && runtime.modal(),"reopen built room");
    frameBuild(); frameBuild();
    io.AddMousePosEvent(225,152); frameBuild(); button(true); button(false);
    io.AddMousePosEvent(edge/2,(580-pitch*4.5f)/2); frameBuild(); button(true); button(false);
    io.AddMousePosEvent(244,286); frameBuild(); button(true); button(false);
    expectedGrid[grid.index(col,4,-1)]='W';
    require(runtime.modal() && home->room.courses==expectedGrid && runtime.key(GLFW_KEY_ESCAPE) && !runtime.modal(),"continue to furnishing");
    saved.room=home->room;
    io.DisplaySize={1280,820};
    fs::create_directories(temp/"asset/rooms");
    fs::copy_file(assets/"rooms/catalog.json",temp/"asset/rooms/catalog.json");
    fs::create_directories(temp/"runtime/asset");
    std::ofstream(temp/"test.ini")<<"BinaryRootFolder=runtime\nAssetFolder=asset\n";
    const auto config=world.ctx.m_config_manager;
    world.ctx.m_config_manager=std::make_shared<ConfigManager>();
    world.ctx.m_config_manager->initialize(temp/"test.ini");
    BuildingEditor editor(temp);
    editor.openInstance({},r.id);
    auto frame=[&]()
    {
        ImGui::NewFrame();
        editor.draw(ImGui::DockSpaceOverViewport());
        ImGui::Render();
    };
    for (int i=0;i<4;++i) frame();
    auto* studio=ImGui::FindWindowByName("Building Studio");
    require(studio && studio->DockTabIsVisible && editor.previewReady() && !editor.dirty() && ImGui::GetDrawData()->TotalVtxCount>500,"blank building layout");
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
        return s.room.id==r.id && s.room.courses==expectedGrid && sameLayout(s.layout,saved.layout);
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
    for (float height:{.84f,1.f,1.1f})
    {
        const auto fitted=seats.restPose(*claim,height);
        require(std::abs(fitted.z+.8f*height-at.z-claim->def->seat)<.001f,"scaled seat contact");
    }
    {
        Piece couch{"couch","sofa","",0,5,90};
        RoomActor::Claim sofa{&preview,&couch,&catalog.furniture.at("sofa")};
        auto local=roomLocal(r,seats.restPose(sofa,1));
        require(std::abs(local.x-.09f)<.001f && std::abs(local.y-4.58f)<.001f,"rotated sofa cushion");
        Piece bed{"bed","bed","",0,5,90};
        RoomActor::Claim sleep{&preview,&bed,&catalog.furniture.at("bed")};
        require(std::abs(std::remainder(seats.restPose(sleep,1).angle-r.yaw-270,360.f))<.001f,"head away from pillow");
    }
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
    ImGui::CreateContext();
    auto& seatUI=ImGui::GetIO();
    seatUI.IniFilename=nullptr;
    seatUI.DisplaySize={1280,820};
    loadUIFont(*world.ctx.m_config_manager,18);
    seatUI.BackendFlags|=ImGuiBackendFlags_RendererHasTextures;
    ImGui::NewFrame();
    require(runtime.draw(0,0,1280,820),"missing seat controls");
    ImGui::Render();
    const auto* controls=ImGui::GetDrawData();
    require(controls->TotalVtxCount>30,"blank furniture controls");
    for (const auto* list : controls->CmdLists)
        for (const auto& vertex : list->VtxBuffer)
            require(vertex.pos.y>680,"furniture controls cover the scene");
    const auto seatedAt=demo.story().dateTime();
    require(runtime.key(GLFW_KEY_E) && !demo.seatBusy(r.id,"seat") && demo.story().dateTime()==seatedAt,"stand without resting");
    place(r,x,5.15f,180);
    require(runtime.key(GLFW_KEY_E) && runtime.key(GLFW_KEY_RIGHT) && demo.story().dateTime()==seatedAt,"rest before confirmation");
    const auto hour=demo.story().hourOfDay();
    require(runtime.key(GLFW_KEY_E) && !runtime.modal() && std::abs(demo.story().hourOfDay()-hour-.25)<.001,"confirmed rest");
    auto seatObject=[&]() -> std::shared_ptr<GObject> {
        for (const auto& [_,o] : world.level->getAllGObjects())
            if (o->getName()==r.id+":seat" && o->tryGetComponent(MeshComponent)->isVisible()) return o;
        return {};
    };
    auto edit=[&](int key) {
        if (key) require(runtime.key(key),"decoration input");
        ImGui::NewFrame(); runtime.draw(0,0,1280,820); ImGui::Render();
    };
    place(r,x,4.75f,180);edit(GLFW_KEY_I);edit(GLFW_KEY_I);edit(GLFW_KEY_E);
    require(seatObject() && seatObject()->tryGetComponent(RigidBodyComponent)->getBodyID()!=UINT32_MAX,"menu picked up chair before confirmation");
    edit(GLFW_KEY_E);
    auto carried=seatObject();
    require(carried && carried->tryGetComponent(RigidBodyComponent)->getBodyID()==UINT32_MAX,"held chair blocks movement");
    place(r,x,5,180);edit(0);
    auto* transform=carried->tryGetComponent(TransformComponent);
    transform->tick(0);
    const auto expected=worldPose(r,{x,6.5f,0,0});
    require((transform->getPosition()-Vector3(expected.x,expected.y,expected.z)).length()<.01f,"chair did not follow player");
    edit(GLFW_KEY_E);
    require(seatObject() && seatObject()->tryGetComponent(RigidBodyComponent)->getBodyID()!=UINT32_MAX,"dropped chair lost collision");
    edit(GLFW_KEY_X);require(!seatObject(),"stored chair still visible");
    edit(GLFW_KEY_ESCAPE);require(seatObject() && active().layout.pieces[1].y==6,"cancel lost original chair");
    place(r,x,4.75f,180);edit(GLFW_KEY_I);edit(GLFW_KEY_I);edit(GLFW_KEY_E);
    edit(GLFW_KEY_1);place(r,x,-1,180);require(!runtime.modal() && seatObject(),"leaving room leaked hand");
    ImGui::DestroyContext();
    preview.layout.pieces={{"bed","bed","",x,6}};
    require(runtime.bind(world.level,{},&preview),"bed preview");
    runtime.attach(demo);
    place(r,x,4.6f,180);
    const auto beforeSleep=world.player->getPosition();
    require(runtime.key(GLFW_KEY_E) && demo.seatBusy(r.id,"bed"),"lie down");
    runtime.tick(.016f);
    const float scale=world.player->getObject().lock()->tryGetComponent(MeshComponent)->skinHeightScale();
    require(std::abs(world.player->getPosition().z+.77f*scale-r.z-catalog.furniture.at("bed").seat)<.001f,"hips off mattress");
    require(runtime.key(GLFW_KEY_ESCAPE) && !demo.seatBusy(r.id,"bed") &&
            (world.player->getPosition()-beforeSleep).length()<.001f,"leave bed");
    runtime.detach();
    fs::remove_all(temp);
    std::cout<<buildings.size()<<" buildings: room data, runtime, actor and UI passed\n";
}
