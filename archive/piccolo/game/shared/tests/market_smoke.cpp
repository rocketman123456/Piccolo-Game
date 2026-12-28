#include "story_session.h"
#include "test_world.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include <set>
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
    const auto& lights = world.ctx.m_render_system->getSwapContext().getLogicSwapData().m_point_lights;
    const auto count = lights.size();
    const auto checkShadows = [&](Vector3 p) {
        place(p);
        bool nearby = false;
        if (!count || lights.size()!=count) throw std::runtime_error("Moving changed market lighting");
        for (const auto& light : lights)
        {
            const bool expected = light.m_position.z<3.f && (light.m_position-p).squaredLength()<=25.f;
            if (light.m_cast_shadows!=expected) throw std::runtime_error("Wrong market shadow range or height");
            nearby |= expected;
        }
        return nearby;
    };
    if (!checkShadows({}) || !checkShadows({17,0,0}) || checkShadows({39,0,0}) || !checkShadows({}))
        throw std::runtime_error("Market shadows did not follow the player");
    ObjectInstanceRes probe;
    probe.m_definition="asset/objects/narusaka/Lamp.object.json";
    probe.m_instanced_components={Json::object{{"$typeName","TransformComponent"},{"$context",Json::object{}}},
        Json::object{{"$typeName","PointLightComponent"},{"$context",Json::object{{"player_shadow_distance",5}}}}};
    const auto id=level.createObject(probe);
    auto object=level.getGObjectByID(id).lock();
    if (!object) throw std::runtime_error("Cannot place shadow probe");
    const auto casts = [&](float x) {
        const Vector3 pos{x,0,4};
        object->tryGetComponent<TransformComponent>()->setPosition(pos);
        tick(0);
        for (const auto& light : lights) if (light.m_position==pos) return light.m_cast_shadows;
        throw std::runtime_error("Shadow cutoff removed illumination");
    };
    if (!casts(3.f) || casts(3.01f) || !casts(2.99f)) throw std::runtime_error("Wrong 3D shadow cutoff");
    level.deleteGObjectByID(id);
    const auto original = world.player->getRotation();
    auto& audio = *world.ctx.m_audio_system;
    std::vector<float> samples(2*36000);
    for (size_t i=0; i<doors.size(); ++i)
    {
        const auto& config = doors.config(i);
        const auto inward = config.m_offset.crossProduct(Vector3::UNIT_Z).normalisedCopy();
        const auto outside = config.m_center-inward*1.26f;
        const auto inside = config.m_center+inward*3.f;
        const auto clear = [&] { return walker.canTraverse(*world.scene,outside,inside); };
        world.player->setRotation(Quaternion(Radian(std::atan2(inward.x,-inward.y)),Vector3::UNIT_Z));
        place(outside);
        if (clear() || level.getInteractionPrompt().find("[E]  Open") != 0)
            throw std::runtime_error(config.m_target+": entrance unavailable");
        audio.setListener(outside, inward);
        const auto doorSounds = [&] {
            int count = 0;
            audio.visitActiveSources([&](const Vector3& p) {
                if ((p-config.m_center).squaredLength() < .01f) ++count;
            });
            return count;
        };
        press();
        if (!clear()) throw std::runtime_error(config.m_target+": aisle obstructed after opening, " + level.getInteractionPrompt());
        if (doorSounds() != 1) throw std::runtime_error(config.m_target+": expected one sound at the doorway");
        const auto checkSound = [&](const char* motion) {
            if (!audio.mix(samples.data(), 36000) ||
                std::none_of(samples.begin(), samples.end(), [](float v) { return std::abs(v) > .001f; }))
                throw std::runtime_error(config.m_target+": silent door "+motion);
            audio.tick();
        };
        checkSound("opening");
        if (walker.canTraverse(*world.scene,inside,inside+inward*1.8f))
            throw std::runtime_error(config.m_target+": walked through checkout");
        place(config.m_center-inward*.1f);
        press();
        if (!clear()) throw std::runtime_error(config.m_target+": door closed on player");
        if (doorSounds()) throw std::runtime_error(config.m_target+": blocked input replayed opening sound");
        world.player->setRotation(Quaternion(Radian(std::atan2(-inward.x,inward.y)),Vector3::UNIT_Z));
        place(config.m_center+inward*1.25f);
        press();
        if (clear()) throw std::runtime_error(config.m_target+": cannot shut door from inside");
        checkSound("closing");
        press();
        if (doorSounds() != 1) throw std::runtime_error(config.m_target+": silent reopening from inside");
        if (!walker.canTraverse(*world.scene,inside,outside))
            throw std::runtime_error(config.m_target+": cannot leave shop");
        world.player->setRotation(Quaternion(Radian(std::atan2(inward.x,-inward.y)),Vector3::UNIT_Z));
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
    world.player->setRotation(original);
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
    // A legacy save can put the pig directly through the outer east gate post.
    for (const auto& [id, object] : level.getAllGObjects())
        if (object->getName()=="Pig")
        {
            auto* pose = object->tryGetComponent(TransformComponent);
            pose->setPosition({39.f,4.31f,0});
            pose->tick(0);
        }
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
    demo.resetAfterLoad(level);
    std::filesystem::remove_all(directory);
    std::vector<CollisionDebugShape> shapes;
    world.scene->collectDebugShapes(shapes);
    if (std::count_if(shapes.begin(),shapes.end(),[](const auto& s){ return s.resident; }) != 204)
        throw std::runtime_error("Missing market residents or duplicate bodies after restart");
    struct Actor { TransformComponent* pose; Vector3 spawn; bool vendor; };
    std::vector<Actor> actors;
    std::set<std::string> animals;
    for (std::string species : {"Cat", "Dog", "Rabbit", "Fox", "Pig", "Sheep"})
    {
        animals.insert(species);
        animals.insert(species+"2");
    }
    struct Pet
    {
        std::string name;
        TransformComponent* pose;
        AnimationComponent* animation;
        uint64_t revision;
        float lastX;
        AxisAlignedBox bounds;
        bool idle {}, walked {}, ran {};
    };
    std::vector<Pet> pets;
    const auto& residents = demo.story().definition()["residents"];
    for (const auto& [id, object] : level.getAllGObjects())
    {
        const auto& name = object->getName();
        if (animals.erase(name))
        {
            auto* animation = object->tryGetComponent(AnimationComponent);
            if (!demo.story().canTalk(name) || !animation || !animation->locomotionEnabled())
                throw std::runtime_error("Invalid market animal: " + name);
            auto* pose = object->tryGetComponent(TransformComponent);
            if (name=="Pig" && pose->getPosition()!=pose->getAuthoredTransform().m_position)
                throw std::runtime_error("Pig stuck at gate after load");
            const auto& part = object->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front();
            const auto meshPath = world.ctx.m_asset_manager->getFullPath(part.m_obj_file_ref);
            const auto& mesh = world.ctx.m_render_system->prepareMesh({meshPath.generic_string()});
            AxisAlignedBox bounds;
            bounds.merge(pose->getScale() * (part.m_transform.getMatrix() * mesh.getMinCorner()));
            bounds.merge(pose->getScale() * (part.m_transform.getMatrix() * mesh.getMaxCorner()));
            pets.push_back({name, pose, animation, animation->poseRevision(), pose->getPosition().x, bounds});
            continue;
        }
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
        shapes.clear();
        world.scene->collectDebugShapes(shapes);
        for (auto& pet : pets)
        {
            const auto p = pet.pose->getPosition();
            const auto rotation = pet.pose->getRotation();
            const auto center = p + rotation * pet.bounds.getCenter();
            const auto body = std::find_if(shapes.begin(),shapes.end(),[&](const auto& s) {
                return s.resident && s.type==CollisionDebugShape::Type::Box && (s.center-center).length()<.001f;
            });
            if (body==shapes.end() || (body->half_extent-pet.bounds.getHalfExtent()).length()>.001f ||
                std::abs(body->rotation.dot(rotation))<.99999f)
                throw std::runtime_error("Collision does not follow animal mesh: "+pet.name);
            CharacterController probe(pet.bounds);
            probe.orientBox(rotation);
            if (!probe.canTraverse(*world.scene,p,p)) throw std::runtime_error("Animal inside building: "+pet.name);
            const float x = p.x;
            const float dx = x - pet.lastX;
            const float gait = pet.animation->gait();
            pet.idle |= dx == 0 && gait < .1f;
            pet.walked |= dx > .05f && std::abs(gait-1.f) < .1f;
            pet.ran |= dx < -.15f && gait > 1.9f;
            pet.lastX = x;
        }
    }
    if (!animals.empty()) throw std::runtime_error("Missing market animal: " + *animals.begin());
    for (const auto& pet : pets)
    {
        const auto species = pet.name.substr(0,pet.name.find('2'));
        const bool patrol = species == "Cat" || species == "Dog" || species == "Fox";
        if (pet.animation->poseRevision() == pet.revision || !pet.idle || pet.walked != patrol || pet.ran != patrol)
            throw std::runtime_error("Invalid market animal motion: " + pet.name);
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
    if (vendors != 36 || actors.size()!=192 || moving < 117) throw std::runtime_error("Market crowd stalled");
    std::cout << vendors << " vendors, " << moving << " moving shoppers\n";
}
