#include "story_session.h"
#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/physics/collision_debug_shape.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <fstream>
#include <chrono>

using namespace Piccolo;
using namespace Narusaka;

static void checkShops(Tests::TestWorld& world, CharacterController& walker)
{
    auto& level = *world.level;
    const auto& doors = level.interactions();
    if (doors.size() != 32) throw std::runtime_error("Missing storefronts");
    const auto tick = [&](float dt) {
        level.tick(dt);
        world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
    };
    const auto place = [&](Vector3 p) {
        world.player->getObject().lock()->tryGetComponent(TransformComponent)->setPosition(p);
        world.player->setPosition(p);
        tick(.016f);
        tick(.016f);
    };
    const auto press = [&] {
        world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        tick(.3f);
        world.ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        tick(.3f);
        tick(.016f);
    };
    for (size_t i=0; i<doors.size(); ++i)
    {
        const auto& config = doors.config(i);
        const auto inward = config.m_offset.crossProduct(Vector3::UNIT_Z).normalisedCopy();
        const auto outside = config.m_center-inward*1.26f;
        const auto inside = config.m_center+inward*3.f;
        const auto clear = [&] { return walker.canTraverse(*world.scene,outside,inside); };
        place(outside);
        if (clear() || level.getInteractionPrompt().find("[E]  Open") != 0)
            throw std::runtime_error(config.m_target+": entrance unavailable");
        press();
        if (!clear()) throw std::runtime_error(config.m_target+": aisle obstructed after opening, " + level.getInteractionPrompt());
        if (walker.canTraverse(*world.scene,inside,inside+inward*1.8f))
            throw std::runtime_error(config.m_target+": walked through checkout");
        place(config.m_center);
        press();
        if (!clear()) throw std::runtime_error(config.m_target+": door closed on player");
        place(config.m_center+inward*1.25f);
        press();
        if (clear()) throw std::runtime_error(config.m_target+": cannot shut door from inside");
        press();
        if (!walker.canTraverse(*world.scene,inside,outside))
            throw std::runtime_error(config.m_target+": cannot leave shop");
        place(outside);
        press();
    }
    for (float x : {-2.7f,36.7f})
    {
        const float lane = x < 0 ? -4.3f : 38.3f;
        for (float s : {-1.f,1.f})
            if (!walker.canTraverse(*world.scene,{lane,s*6,0},{lane,s*22,0}) ||
                walker.canTraverse(*world.scene,{lane,s*10.7f,0},{x,s*10.7f,0}))
                throw std::runtime_error("Tree collider missing or sidewalk blocked");
    }
    place({});
}

int main(int argc, char** argv)
{
    if (argc != 3) return 1;
    Tests::TestWorld world(argv[1]);
    world.ctx.m_audio_system = std::make_shared<AudioSystem>(AudioSystem::Output::Offline);
    auto& level = *world.level;
    level.tick(.016f);
    const bool night = std::string(argv[2]) == "night";
    const auto& url = level.getStoryUrl();
    {
        StorySession session(level, url, {});
        const auto& demo = session.demo();
        if (!demo.error().empty()) throw std::runtime_error(demo.error());
        if (level.getTimeOfDay() != argv[2] || demo.story().dateTime() !=
            (night ? "1996-04-06 20:00" : "1996-04-06 16:50"))
            throw std::runtime_error("Wrong market clock");
    }
    StreetDemo demo(level, url, 1996);
    CharacterController walker(Capsule {});
    if (!walker.canTraverse(*world.scene, {}, {36,0,0}) || walker.canTraverse(*world.scene, {3,0,0}, {3,4,0}))
        throw std::runtime_error("Market aisle obstructed or counter missing");
    for (float side : {-1.f,1.f})
    {
        const float gate = 17+side*22;
        if (!walker.canTraverse(*world.scene, {17,0,0}, {17+side*27,0,0}) ||
            walker.canTraverse(*world.scene, {gate,0,0}, {gate,3,0}) ||
            walker.canTraverse(*world.scene, {17+side*27,0,0}, {17+side*29,0,0}) ||
            walker.canTraverse(*world.scene, {10,side*23,0}, {10,side*25,0}))
            throw std::runtime_error("Market gate blocked or missing perimeter collision");
    }
    checkShops(world,walker);
    const auto directory = std::filesystem::temp_directory_path() /
        ("market-save-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    StorySaves saves(directory);
    std::string error;
    if (!saves.save(1,url,demo.story(),level,error)) throw std::runtime_error(error);
    const auto path = directory/"slot1.json";
    std::ifstream file(path);
    auto data = Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),error).object_items();
    file.close();
    data["doors"] = Json::object {};
    std::ofstream(path) << Json(data).dump();
    if (saves.load(1,url,demo.story(),level,error)) throw std::runtime_error("Accepted missing door state");
    data.erase("door_count");
    std::ofstream(path) << Json(data).dump();
    if (!saves.load(1,url,demo.story(),level,error)) throw std::runtime_error(error);
    std::filesystem::remove_all(directory);
    std::vector<CollisionDebugShape> shapes;
    world.scene->collectDebugShapes(shapes);
    if (std::count_if(shapes.begin(),shapes.end(),[](const auto& s){ return s.resident; }) != 96)
        throw std::runtime_error("Missing market residents or duplicate bodies after restart");
    struct Actor { TransformComponent* pose; Vector3 spawn; bool vendor; };
    std::vector<Actor> actors;
    const auto& residents = demo.story().definition()["residents"];
    for (const auto& [id, object] : level.getAllGObjects())
    {
        const auto& name = object->getName();
        if (!residents[name].is_object()) continue;
        auto* pose = object->tryGetComponent(TransformComponent);
        const auto p = pose->getPosition();
        if (!walker.canTraverse(*world.scene, p, p) || !demo.story().canTalk(name))
            throw std::runtime_error("Blocked or silent market actor: " + name);
        actors.push_back({pose, p, name.find("Vendor") == 0});
    }
    demo.tick(level, 0, StreetDemo::Action::Talk);
    if (!demo.talking()) throw std::runtime_error("No conversation at market entrance");
    demo.tick(level, 0, StreetDemo::Action::Talk);
    for (int frame = 0; frame < 60; ++frame)
    {
        demo.tick(level, .1f, StreetDemo::Action::None);
        level.tick(.1f);
        world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc.reset();
    }
    int moving = 0, vendors = 0;
    for (const auto& actor : actors)
    {
        const auto p = actor.pose->getPosition();
        if (!walker.canTraverse(*world.scene, p, p)) throw std::runtime_error("Shopper entered a stall");
        if (actor.vendor)
        {
            ++vendors;
            if (p != actor.spawn) throw std::runtime_error("Unattended counter");
        }
        else if ((p-actor.spawn).length() > .2f) ++moving;
        for (const auto& other : actors)
            if (other.pose != actor.pose && (other.pose->getPosition()-p).length() < .73f)
                throw std::runtime_error("Overlapping market residents");
    }
    if (vendors != 36 || moving < 45) throw std::runtime_error("Market crowd stalled");
    std::cout << vendors << " vendors, " << moving << " moving shoppers\n";
}
