#include "street_walk_world.h"
#include "room_runtime.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/story/story_asset.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc!=2) return 1;
    Narusaka::Tests::StreetWalkWorld world(argv[1]);
    auto& level=*world.level;
    Json story,map;
    std::string error;
    if (!loadStoryAsset(level.getStoryUrl(),story,error)) throw std::runtime_error(error);
    if (!world.ctx.m_asset_manager->loadJson(story["minimap"].string_value(),map)) throw std::runtime_error("Missing map");
    const auto& buildings=map["buildings"].array_items();
    const bool market=buildings.size()==32;
    const auto& doors=level.interactions();
    std::set<size_t> remaining;
    for (size_t i=0; i<doors.size(); ++i)
        if (doors.config(i).m_offset.squaredLength()>0) remaining.insert(i);
    if (remaining.size()!=buildings.size() || (!market && buildings.size()!=14)) throw std::runtime_error("Missing entrances");
    const auto actor=world.player->getObject().lock();
    auto* motor=actor->tryGetComponent(MotorComponent);
    const auto* camera=actor->tryGetComponent(CameraComponent);
    auto pos=[&] { return world.player->getPosition(); };
    auto key=[&](int k,bool down) { world.ctx.m_input_system->onKey(k,0,down ? GLFW_PRESS : GLFW_RELEASE,0); };
    std::string door="spawn";
    auto fail=[&](const std::string& reason) {
        const auto p=pos();
        throw std::runtime_error(door+": "+reason+" at "+std::to_string(p.x)+", "+std::to_string(p.y)+", "+std::to_string(p.z));
    };
    world.tick(1.f/30);
    bool playerHouse=false;
    auto step=[&] {
        const auto previous=pos();
        world.tick(1.f/30);
        const auto p=pos();
        // On a 45° slope the capsule needs r*(sqrt(2)-1) above the ramp instead of 3 cm.
        const float stride=std::hypot(p.x-previous.x,p.y-previous.y);
        const float dz=std::abs(previous.z-p.z);
        const auto edge=[](float z){return std::abs(std::remainder(z,12*Narusaka::Room::cell))<.002f;};
        const float limit=playerHouse ? stride+((edge(previous.z)||edge(p.z))?.10f:.003f) : .65f*stride+.031f;
        if (!motor->isGrounded() || dz>limit) fail("Lost footing dz="+std::to_string(dz)+" stride="+std::to_string(stride));
        // Level ticks the camera before Character commits this frame's motor position.
        const auto eye=camera->getPosition()-previous;
        if (!(std::abs(eye.z-1.46f)<.05f && eye.length()<4.7f)) fail("Camera lost player");
    };
    auto walk=[&](bool x,float target) {
        const auto distance=[&] { return target-(x ? pos().x : pos().y); };
        if (std::abs(distance())<.10f) return;
        const int sign=distance()>0 ? 1 : -1;
        const int k=x ? (sign>0 ? GLFW_KEY_W : GLFW_KEY_S) : (sign>0 ? GLFW_KEY_A : GLFW_KEY_D);
        key(k,true);
        const int limit=int(std::abs(distance())*26)+90;
        const float brake=std::min(.19f,std::abs(distance())*.5f);
        for (int i=0; i<limit && sign*distance()>brake; ++i) step();
        key(k,false);
        for (int i=0; i<10; ++i) step();
        if (std::abs(distance())>.13f) fail(std::string("Blocked moving to ")+(x ? "x=" : "y=")+std::to_string(target));
    };
    const auto xy=[](const Json& p) { return Vector3(float(p[0].number_value()),float(p[1].number_value()),0); };
    int rooms=0;
    auto visit=[&](const Json& b) {
        const auto front=xy(b["front"]), right=xy(b["right"]), inward=xy(b["inward"]);
        const auto it=std::find_if(remaining.begin(),remaining.end(),[&](size_t i) {
            return (doors.config(i).m_center-front).length()<1.5f;
        });
        if (it==remaining.end()) fail("Unmatched entrance");
        const auto& config=doors.config(*it);
        remaining.erase(it);
        door=config.m_target;
        std::shared_ptr<GObject> sliding;
        for (const auto& [_,object] : level.getAllGObjects())
            if (object->getName()==door) { sliding=object; break; }
        if (!sliding) fail("Missing sliding door");
        const float entry=(config.m_center-front).dotProduct(right);
        auto across=[&](float u) { const auto p=front+right*u; walk(right.x!=0,right.x ? p.x : p.y); };
        auto along=[&](float v) { const auto p=front+inward*v; walk(inward.x!=0,inward.x ? p.x : p.y); };
        // Stay between the outer shoppers' roaming strip (|y| <= 22.89) and the storefronts.
        const float street=market ? (inward.x ? -3.f : -.79f) : -4.25f-.85f*inward.y;
        // The two recessed shops on each end are reached through the middle of the gate.
        const bool recessed=market && std::abs(front.x-17)>26;
        if (recessed) { walk(false,0); along(street); }
        across(entry);
        along(market && inward.y ? street : -1.25f);
        auto open=[&](bool returning) {
            const auto original = world.player->getRotation();
            const auto d = config.m_center-pos();
            world.player->setRotation(Quaternion(Radian(std::atan2(d.x,-d.y)),Vector3::UNIT_Z));
            // A passing shopper can stand between the player and the handle.
            for (int i=0; i<150; ++i)
            {
                step();
                if (!level.getInteractionPrompt().empty()) break;
            }
            auto* door=sliding->tryGetComponent(DoorComponent);
            // A passing shopper restarts the full idle interval, even after leaving the sweep.
            if (returning)
                for (int i=0; i<30*(config.m_auto_close_delay+config.m_duration)+2 && door->open() && !door->blocked(); ++i)
                    step();
            const auto prompt=level.getInteractionPrompt();
            if (returning && door->open())
            {
                if (!door->blocked() || prompt!=config.m_blocked_prompt) fail("Door failed to auto-close: "+prompt);
            }
            else
            {
                if (prompt.find("[E]  Open")!=0) fail("Expected open prompt, got "+prompt);
                key(GLFW_KEY_E,true);
                step();
                key(GLFW_KEY_E,false);
            }
            for (int i=0; i<17; ++i) step();
            // A player or shopper in the sweep area changes the prompt to “Step clear”.
            const auto slide=sliding->tryGetComponent(TransformComponent)->getPosition()-config.m_center;
            if (!door->open() || (slide-config.m_offset).length()>.01f)
                fail("Door did not open fully");
            world.player->setRotation(original);
        };
        open(false);
        const int floors=b["floors"].int_value();
        const float rise=b["storey"].number_value(), stair=b["stair_x"].number_value();
        const float turn=(b["stair_start"].number_value()+.25f)/2;
        const float landing=(b["stair_end"].number_value()+b["depth"].number_value()-.25f)/2;
        const float aisle=market ? -.25f : stair-1.65f;
        auto floorAt=[&](int floor) { if (std::abs(pos().z-floor*rise)>.015f) fail("Expected floor "+std::to_string(floor+1)); };
        along(turn);
        floorAt(0);
        if (floors==1) { across(aisle); along(landing); floorAt(0); along(turn); }
        for (int i=1; i<floors; ++i)
        {
            across(stair);
            along(landing);
            floorAt(i);
            across(aisle);
            along(turn);
            floorAt(i);
        }
        for (int i=floors-1; i>0; --i)
        {
            along(landing);
            across(stair);
            along(turn);
            floorAt(i-1);
            if (i>1) across(aisle);
        }
        across(entry);
        open(true); // A shopper may still be holding the door open.
        along(street);
        floorAt(0);
        if (recessed)
        {
            walk(false,0);
            // On leaving the southeast shop, pass east of the gate posts and the sheep.
            if (front.x>17 && front.y<0)
            {
                walk(true,40.1f);
                walk(false,-5.3f);
            }
            along(-7.f);
        }
        rooms+=floors;
    };
    if (market)
    {
        // Avoid the six rows of counters and their trees via the paved perimeter.
        walk(true,-4.f);
        for (const auto side : {Vector3(-1,0,0),Vector3(0,1,0),Vector3(1,0,0),Vector3(0,-1,0)})
        {
            if (side.x) walk(true,17+side.x*21);
            else walk(false,side.y*23.21f);
            for (int i=0; i<int(buildings.size()); ++i)
            {
                const auto& b=buildings[side.x>0 || side.y<0 ? buildings.size()-1-i : i];
                if (xy(b["inward"])==side) visit(b);
            }
        }
    }
    else
    {
        walk(false,-.85f);
        for (const auto& b : buildings) visit(b);
        door="SouthBlock3";playerHouse=true;
        Narusaka::RoomCatalog catalog;
        if (!catalog.load(world.ctx.m_asset_manager->getFullPath("asset"))) fail("Catalog");
        auto lot=std::find_if(catalog.rooms.begin(),catalog.rooms.end(),[](const auto& r){return r.plot && r.scene=="street";});
        if (lot==catalog.rooms.end()) fail("Missing plot");
        Narusaka::RoomState preview{*lot,Narusaka::residence(catalog,*lot,true)};
        auto& parts=preview.layout.pieces;
        parts.erase(std::remove_if(parts.begin(),parts.end(),[](const Narusaka::Piece& p){return p.type=="build_roof";}),parts.end());
        Narusaka::Piece turn{"turn","build_stairs","",-1.25f,5,180};
        turn.storey=1;turn.fromBag=true;parts.push_back(turn);
        Narusaka::fillFloor(catalog,preview,2);
        if (auto error=catalog.validate(*lot,preview.layout);!error.empty()) fail(error);
        Narusaka::RoomRuntime runtime;
        if (!runtime.bind(world.level,{},&preview)) fail("Build");
        Vector3 start(lot->x,lot->y+.55f,0);
        world.player->setPosition(start);
        actor->tryGetComponent(TransformComponent)->setPosition(start);
        motor->resetMotion(start);
        world.tick(1.f/30);
        walk(false,lot->y-1);walk(true,lot->x-2);walk(false,lot->y-9);
        if (std::abs(pos().z-lot->height)>.1f) fail("Missing upper landing");
        walk(true,lot->x+1.25f);walk(false,lot->y-1);
        if (std::abs(pos().z-2*lot->height)>.1f) fail("Missing return landing");
        walk(false,lot->y-9);walk(true,lot->x-2);
        walk(false,lot->y-1);walk(true,lot->x);walk(false,lot->y+.55f);
        if (std::abs(pos().z)>.1f) fail("Missing lower landing");
        runtime.detach();
    }
    if (!remaining.empty()) fail("Skipped entrance");
    std::cout << buildings.size() << " doors, " << rooms << " floors walked both ways from spawn using WASD and E\n";
}
