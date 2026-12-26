#include "test_world.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/controller/character_controller.h"
#include <cmath>
#include <iostream>
#include "runtime/function/story/story_asset.h"
#include <set>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    const auto player = world.player;
    const auto object = player->getObject().lock();
    auto* motor = object->tryGetComponent(MotorComponent);
    auto* camera = object->tryGetComponent(CameraComponent);
    auto key = [&](int code, bool down) { world.ctx.m_input_system->onKey(code, 0, down ? GLFW_PRESS : GLFW_RELEASE, 0); };
    auto tick = [&] {
        world.level->tick(1.f / 30.f);
        world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
    };
    auto check = [&](bool ok, const char* message) {
        const auto p = player->getPosition();
        if (!ok)
            throw std::runtime_error(std::string(message) + " at " + std::to_string(p.x) + ", " + std::to_string(p.y) +
                                     ", " + std::to_string(p.z));
    };
    auto jump = [&](float z) {
        key(GLFW_KEY_SPACE, true);
        tick();
        key(GLFW_KEY_SPACE, false);
        float highest = player->getPosition().z;
        for (int i=0; i<40 && !motor->isGrounded(); ++i)
        {
            tick();
            highest = std::max(highest, player->getPosition().z);
        }
        check(highest > z+.4f && motor->justLanded() && std::abs(player->getPosition().z-z)<.015f, "Wrong jump landing");
    };
    auto walk = [&](int direction, float distance) {
        key(direction, true);
        key(GLFW_KEY_LEFT_SHIFT, true);
        const auto start = player->getPosition();
        for (int i=0; i<600 && (player->getPosition()-start).length()<distance; ++i)
        {
            const auto z = player->getPosition().z;
            tick();
            check(motor->isGrounded() && std::abs(player->getPosition().z-z)<.04f, "Lost ground on ramp");
            check(std::abs(camera->getPosition().z-player->getPosition().z-1.46f)<.05f, "Camera lost player height");
        }
        key(direction, false);
        key(GLFW_KEY_LEFT_SHIFT, false);
        for (int i=0; i<18; ++i) tick();
        check((player->getPosition()-start).length()>=distance, "Route blocked");
    };
    tick(); // Enter play mode before positioning the player; entry restores authored poses.
    for (int side : {1,-1})
    {
        const auto lanes = side>0 ? std::vector<int>{15,45,65,95} : std::vector<int>{35,55,85};
        const float height = side>0 ? 3.6f : -1.65f;
        const int out = side>0 ? GLFW_KEY_A : GLFW_KEY_D, back = side>0 ? GLFW_KEY_D : GLFW_KEY_A;
        for (int x : lanes)
        {
            Vector3 start(float(x),0,0);
            motor->resetMotion(start);
            object->tryGetComponent(TransformComponent)->setPosition(start);
            player->setPosition(start);
            tick();
            walk(out,10.f);
            jump(player->getPosition().z);
            walk(out,9.5f);
            check(std::abs(player->getPosition().z-height)<.01f, "Did not reach deck");
            jump(height);
            walk(back,20.f);
            check(std::abs(player->getPosition().z)<.01f && std::abs(player->getPosition().y)<2.f, "Did not return to street");
        }
        const Vector3 a(float(lanes.front()),side*21.f,height), b(float(lanes.back()),side*21.f,height);
        CharacterController controller(Capsule {});
        check(controller.canTraverse(*world.scene,a,b), "Blocked cross-town path");
        check(!controller.canTraverse(*world.scene,a, {a.x-9,a.y,height}), "Open end of walk");
        check(!controller.canTraverse(*world.scene,{a.x,side*9.f,height*.35f},{a.x-3,side*9.f,height*.35f}),
              "Missing ramp guard");
    }
    CharacterController walker(Capsule {});
    check(walker.canTraverse(*world.scene,{45,21,3.6f},{45,28,3.6f}), "Shrine entrance blocked");
    check(walker.canTraverse(*world.scene,{63,-21,-1.65f},{63,-36,-1.65f}) &&
          !walker.canTraverse(*world.scene,{63,-36,-1.65f},{63,-39,-1.65f}), "Pier or end rail missing");
    Json story, map;
    std::string error;
    if (!loadStoryAsset(world.level->getStoryUrl(), story, error)) throw std::runtime_error(error);
    check(world.ctx.m_asset_manager->loadJson(story["minimap"].string_value(), map), "Missing navigation surfaces");
    const auto& locations = story["locations"];
    const auto point = [&](const std::string& id) {
        const auto& p = locations[id]["position"];
        return Vector3(float(p[0].number_value()),float(p[1].number_value()),float(p[2].number_value()));
    };
    // Open all passages together, then check every directed edge against the actual collision scene.
    const auto& interactions = world.level->interactions();
    for (size_t i=0; i<interactions.size(); ++i)
        if (interactions.config(i).m_offset.squaredLength()>0)
        {
            const auto& door = interactions.config(i);
            const auto inward = door.m_offset.crossProduct(Vector3::UNIT_Z).normalisedCopy();
            world.level->requestPassage({door.m_center-inward*.8f, inward, world.scene.get()});
        }
    for (int i=0; i<20; ++i) tick();
    std::set<std::string> reached {"crossing"};
    std::vector<std::string> pending {"crossing"};
    std::vector<PhysicsHitInfo> hits;
    while (!pending.empty())
    {
        const auto id = pending.back();
        pending.pop_back();
        const auto a = point(id);
        for (const auto& link : locations[id]["links"].array_items())
        {
            const auto& dest = link.string_value();
            const auto b = point(dest);
            const auto& back = locations[dest]["links"].array_items();
            if (std::find(back.begin(),back.end(),Json(id)) == back.end() || !walker.canTraverse(*world.scene,a,b))
                throw std::runtime_error("Blocked or one-way route: "+id+" -> "+dest);
            const int steps = int(std::ceil((b-a).length()/.2f));
            for (int j=0; j<steps; ++j)
            {
                const auto p = a+(b-a)*((j+.5f)/steps);
                if (!world.scene->raycast(p+Vector3(0,0,.08f),-Vector3::UNIT_Z,.16f,hits) ||
                    hits.front().hit_normal.z<.9f || std::abs(hits.front().hit_position.z+.03f-p.z)>.01f)
                    throw std::runtime_error("Unsupported route: "+id+" -> "+dest);
            }
            if (reached.insert(dest).second) pending.push_back(dest);
        }
    }
    check(reached.size()==locations.object_items().size(),"Disconnected town location");
    const auto& surfaces=map["navigation"].array_items();
    for (const auto& footprint : map["areas"].array_items())
    {
        const auto& kind=footprint[0].string_value();
        if (kind!="home" && kind!="shop" && kind!="street" && kind!="ramp" && kind!="ridge" && kind!="quay") continue;
        const auto surface=std::find_if(surfaces.begin(),surfaces.end(),[&](const Json& s) {
            return s[0]==footprint[1] && s[1]==footprint[2] && s[2]==footprint[3] && s[3]==footprint[4];
        });
        check(surface!=surfaces.end(),"Missing surface in global navigation overlay");
        const auto& s=*surface;
        auto covered=[&](const Vector3& p) {
            const auto t=(p.y-s[1].number_value())/(s[3].number_value()-s[1].number_value());
            return p.x>=s[0].number_value() && p.x<=s[2].number_value() && t>=-.0001 && t<=1.0001 &&
                   std::abs(p.z-((1-t)*s[4].number_value()+t*s[5].number_value()))<.001;
        };
        bool connected=false;
        for (const auto& id : reached)
            if (covered(point(id)))
                for (const auto& ref : locations[id]["links"].array_items())
                    if (kind!="ramp" || covered(point(ref.string_value()))) connected=true;
        check(connected,"No connected destination on navigation surface");
    }
    std::cout << reached.size() << " connected locations, " << surfaces.size() << " surfaces\n";
    std::cout << "Traversed seven sloped lanes both ways, shrine, high walk and pier\n";
}
