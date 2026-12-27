#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/behavior/behavior_registry.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <GLFW/glfw3.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void writeFixture(const fs::path& root)
    {
        std::ofstream(root / "test.ini") << "BinaryRootFolder=.\nDefaultWorld=test.world.json\n";
        std::ofstream(root / "test.world.json") << R"({"default_level_url":"test.level.json"})";
        std::ofstream(root / "empty.object.json") << R"({"components":[]})";
        std::ofstream(root / "player.object.json") << R"({
            "components":[
                {"$typeName":"TransformComponent","$context":{}},
                {"$typeName":"MotorComponent","$context":{"motor_res":{
                    "move_speed":50,"move_acceleration":100,"max_move_speed_ratio":1,"max_sprint_speed_ratio":1,
                    "controller_config":{"$typeName":"PhysicsControllerConfig","$context":{
                        "capsule_shape":{"half_height":0.3,"radius":0.2}}}
                }}}
            ]
        })";
        std::ofstream(root / "tile.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
        std::ofstream(root / "tile.object.json") << R"({
            "components":[
                {"$typeName":"TransformComponent","$context":{}},
                {"$typeName":"MeshComponent","$context":{"mesh_res":{"sub_meshes":[{"obj_file_ref":"tile.obj"}]}}},
                {"$typeName":"RigidBodyComponent","$context":{"rigidbody_res":{"actor_type":1,"shapes":[
                    {"geometry":{"$typeName":"Box","$context":{"half_extents":{"x":0.5,"y":0.5,"z":0.5}}}}
                ]}}}
            ]
        })";
        std::ofstream(root / "test.level.json") << R"({
            "character_name":"Player",
            "objects":[
                {"name":"Player","definition":"player.object.json"},
                {"name":"A","definition":"tile.object.json","instanced_components":[
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":false}},
                    {"$typeName":"PointLightComponent","$context":{"flux":{"x":100,"y":64,"z":24},"cast_shadows":false}},
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":4}}}}
                ]},
                {"name":"B","definition":"tile.object.json","instanced_components":[
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":true}},
                    {"$typeName":"PointLightComponent","$context":{}},
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":8}}}}
                ]},
                {"name":"Shared","definition":"tile.object.json","instanced_components":[
                    {"$typeName":"PointLightComponent","$context":{}},
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":12}}}}
                ]}
            ],
            "triggers":[
                {"id":"shared","center":{"x":0},"prompt":"Layer A","alternate_prompt":"Layer B","radius":1},
                {"id":"secret","center":{"x":2},"prompt":"B only","alternate_only":true,"radius":1},
                {"id":"gate","center":{"x":8},"radius":1,"target":"B","offset":{"x":2},"duration":0.2,
                 "prompt":"Open","alternate_prompt":"Open B","reverse_prompt":"Close","auto_close_delay":0.5},
                {"id":"inside","center":{"x":6},"radius":1,"target":"B","offset":{"x":2},"duration":0.2,
                 "prompt":"Open inside","reverse_prompt":"Close inside","auto_close_delay":0.5,
                 "clearance":{"x":0.25,"y":0.25,"z":1},"blocked_prompt":"Stand clear"}
            ]
        })";
    }

    bool hit(const Level& level, float x)
    {
        std::vector<PhysicsHitInfo> hits;
        return level.getPhysicsScene().lock()->raycast({x, 0, 3}, {0, 0, -1}, 5.f, hits);
    }

    void checkLayer(const Level& level, bool alternate)
    {
        check(level.isAlternateLayer() == alternate, "Incorrect active layer");
        check(level.interactions().isActive(0, alternate) && level.interactions().isActive(1, alternate) == alternate &&
                  level.interactions().isActive(2, alternate) == alternate,
              "Preview disagrees with active triggers");
        const auto physics = level.getPhysicsScene().lock();
        check(physics && level.getObjectIDs().size() == 4, "Missing physics or objects");
        const auto& lights = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData().m_point_lights;
        check(lights.size() == 2 && lights[0].m_cast_shadows && lights[1].m_cast_shadows == alternate &&
                  lights[0].m_position.x == (alternate ? 8.f : 12.f) && lights[1].m_position.x == (alternate ? 12.f : 4.f) &&
                  lights[1].m_flux == (alternate ? Vector3(100, 100, 100) : Vector3(100, 64, 24)),
              "Point lights disagree with the layer, shadow flags or serialized flux");
        for (size_t i = 1; i <= 3; ++i)
        {
            const auto object = level.getGObjectByID(level.getObjectIDs()[i]).lock();
            check(object != nullptr, "Layer object was destroyed");
            const auto* layer = object->tryGetComponent(WorldLayerComponent);
            check(i == 3 ? !layer : layer && layer->m_alternate == (i == 2), "Incorrect layer assignment");
            const auto* mesh   = object->tryGetComponent(MeshComponent);
            const bool  active = i == 3 || (i == 2) == alternate;
            check(mesh && mesh->isVisible() == active, "Mesh visibility disagrees with layer assignment");
            check(hit(level, 4.f * i) == active, "Physics still exposes a hidden object or omits an active one");
        }
    }

    void inspect(Level& level, float x, const std::string& prompt, const std::string& id)
    {
        auto character = level.getCurrentActiveCharacter().lock();
        check(character != nullptr, "Player is missing");
        character->setPosition({x, .5f, 0});
        auto& input = *g_runtime_global_context.m_input_system;
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        level.tick(0.f);
        check(level.getInteractionPrompt() == prompt, "Incorrect layer prompt");
        const auto& events = level.getInteractionEvents();
        if (id.empty())
            check(events.empty(), "Hidden interaction emitted an event");
        else
            check(events.size() == 1 && events.front().kind == InteractionEvent::Kind::Inspect &&
                      events.front().id == id && events.front().target == prompt,
                  "Incorrect inspect event or unstable trigger ID");
        level.tick(0.f);
        check(level.getInteractionEvents().empty(), "Interaction was delivered more than once");
    }

    void checkDeferredMovement(Level& level)
    {
        const auto shared = level.getGObjectByID(level.getObjectIDs()[3]).lock();
        auto*      pose   = shared->tryGetComponent(TransformComponent);
        auto*      mesh   = shared->tryGetComponent(MeshComponent);
        auto&      queue  = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData();
        level.tick(0.f);
        queue = {};

        // Movement can write the next pose after Transform has already run this frame.
        pose->setPosition({15, 0, 0});
        mesh->tick(0.f);
        check(!queue.m_game_object_resource_desc && hit(level, 12) && !hit(level, 15),
              "A pending movement resubmitted the previous pose or changed collision too early");
        level.tick(0.f);
        const auto& submitted = queue.m_game_object_resource_desc;
        check(submitted && submitted->m_game_object_descs.size() == 1 &&
                  submitted->m_game_object_descs.front().getId() == shared->getID() &&
                  submitted->m_game_object_descs.front().partTransform(0).getTrans().x == 15.f &&
                  hit(level, 15) && !hit(level, 12) && queue.m_point_lights.at(0).m_position.x == 15.f,
              "Mesh, rigid body and point light did not commit the same pending pose");
        queue = {};
        level.tick(0.f);
        check(!queue.m_game_object_resource_desc && pose->getPosition().x == 15.f && hit(level, 15),
              "A committed pose reverted or resubmitted on an idle frame");
        pose->setPosition({16, 0, 0});
        pose->setPosition({15, 0, 0});
        pose->setScale(pose->getScale());
        pose->setRotation(pose->getRotation());
        level.tick(0.f);
        check(!queue.m_game_object_resource_desc && hit(level, 15),
              "Canceled or unchanged writes resubmitted a stationary mesh");

        // Story movement can commit after Render and repeat the same write for the next frame.
        pose->setPosition({12, 0, 0});
        pose->tick(0.f);
        pose->setPosition({12, 0, 0});
        level.tick(0.f);
        mesh->tick(0.f);
        check(queue.m_game_object_resource_desc && queue.m_game_object_resource_desc->m_game_object_descs.size() == 1 &&
                  queue.m_game_object_resource_desc->getNextProcessObject().partTransform(0).getTrans().x == 12.f &&
                  hit(level, 12),
              "A late commit was lost or delivered twice");
    }

    void checkLayerEdits(Level& level)
    {
        ObjectInstanceRes instance;
        instance.m_definition = "tile.object.json";
        instance.m_instanced_components = {
            Json::object {{"$typeName", "WorldLayerComponent"}, {"$context", Json::object {{"alternate", true}}}}};
        const auto id = level.createObject(instance);
        const auto object = level.getGObjectByID(id).lock();
        check(object != nullptr, "Cannot add a layered object");
        auto* mesh = object->tryGetComponent(MeshComponent);
        level.tick(0.f);
        check(!mesh->isVisible() && !hit(level, 0), "New object ignored the current layer");
        object->tryGetComponent(WorldLayerComponent)->m_alternate = false;
        level.tick(0.f);
        check(mesh->isVisible() && hit(level, 0), "Changing layer membership did not update visibility and collision");
        check(level.deleteGObjectByID(id), "Cannot remove a layered object");
        instance.m_instanced_components.clear();
        const auto replacement = level.createObject(instance);
        check(replacement != k_invalid_gobject_id, "Cannot create shared replacement");
        level.setAlternateLayer(true);
        level.tick(0.f);
        check(level.getGObjectByID(replacement).lock()->tryGetComponent(MeshComponent)->isVisible() && hit(level, 0),
              "A shared replacement inherited the deleted object's layer");
        check(level.deleteGObjectByID(replacement), "Cannot remove shared replacement");
        level.setAlternateLayer(false);
        level.tick(0.f);
    }

    void checkSwitchDuringMovement(Level& level)
    {
        // The controller moves five metres along +X in this frame. A is at x=4.
        auto& input = *g_runtime_global_context.m_input_system;
        for (bool alternate : {false, true})
        {
            g_is_editor_mode = false;
            level.setAlternateLayer(alternate);
            input.onKey(GLFW_KEY_A, 0, GLFW_PRESS, 0);
            level.tick(0.1f);
            input.onKey(GLFW_KEY_A, 0, GLFW_RELEASE, 0);
            const float x = level.getCurrentActiveCharacter().lock()->getPosition().x;
            check(alternate ? x > 4.99f : x > 3.f && x < 3.5f,
                  "Motor collided with the wrong layer on the frame of the switch");
            g_is_editor_mode = true;
            level.tick(0.f);
            checkLayer(level, false);
        }
    }

    void checkLayerDoor(Level& level)
    {
        const auto  object = level.getGObjectByID(level.getObjectIDs()[2]).lock();
        const auto* door   = object->tryGetComponent(DoorComponent);
        const auto* mesh   = object->tryGetComponent(MeshComponent);
        const auto* pose   = object->tryGetComponent(TransformComponent);
        check(door && mesh && pose, "Layer door was not bound");
        auto player = level.getCurrentActiveCharacter().lock();
        player->setPosition({8, .1f, 0});
        level.tick(0.f);
        check(level.getInteractionPrompt() == "[E]  Open B", "Alternate door prompt was ignored");
        player->setPosition({8, .1f, 0});
        auto& input = *g_runtime_global_context.m_input_system;
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        level.tick(0.1f);
        check(pose->getPosition().x == 9.f, "Two triggers advanced the same door twice");
        const auto& events = level.getInteractionEvents();
        check(events.size() == 1 && events.front().kind == InteractionEvent::Kind::Opening &&
                  events.front().id == "gate" && events.front().target == "B" &&
                  level.getInteractionPrompt() == "[E]  Close" && door->open() && !hit(level, 8) && hit(level, 9),
              "Opening the layer door did not move the collider or emit its event");
        level.tick(0.1f);
        check(pose->getPosition().x == 10.f && hit(level, 10), "Door did not finish opening on schedule");
        level.tick(0.25f);
        check(door->open() && events.empty(), "Shared door counted its auto-close delay twice");
        level.tick(0.25f);
        check(!door->open() && pose->getPosition().x == 8.f && events.size() == 1 &&
                  events.front().kind == InteractionEvent::Kind::Closing && events.front().id == "gate",
              "Shared door did not auto-close once after its full delay");
        player->setPosition({6, .5f, 0});
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        level.tick(0.2f);
        check(door->open() && events.size() == 1 && events.front().kind == InteractionEvent::Kind::Opening &&
                  events.front().id == "inside" && level.getInteractionPrompt() == "[E]  Close inside" &&
                  pose->getPosition().x == 10.f,
              "The second trigger lost its prompt, event or ability to operate the shared door");
        player->setPosition({6, .1f, 0});
        level.tick(0.6f);
        check(door->open() && events.empty() && level.getInteractionPrompt() == "Stand clear",
              "The first trigger closed the door on a player occupying the second side");
        player->setPosition({8, .1f, 0});
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        level.tick(0.1f);
        check(!door->open() && pose->getPosition().x == 9.f && events.size() == 1 &&
                  events.front().kind == InteractionEvent::Kind::Closing && events.front().id == "gate",
              "Closing from the opposite side lost the initiating trigger or advanced twice");
        player->setPosition({6, .1f, 0});
        level.tick(0.1f);
        check(door->open() && pose->getPosition().x == 10.f && events.size() == 1 &&
                  events.front().kind == InteractionEvent::Kind::Opening,
              "Occupying the opposite side did not reverse the closing door");

        level.setAlternateLayer(false);
        level.tick(1.f);
        check(level.getInteractionEvents().empty() && !mesh->isVisible() && door->open() && !hit(level, 8) &&
                  !hit(level, 10),
              "Hidden door advanced its timer, fired an event or retained collision");
        auto& queue = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData();
        queue       = {};
        level.setAlternateLayer(true);
        level.tick(0.f);
        check(door->open() && mesh->isVisible() && pose->getPosition().x == 10.f && !hit(level, 8) && hit(level, 10),
              "Re-enabled door did not restore collision at its displayed position");
        check(queue.m_point_lights.size() == 2 && queue.m_point_lights.front().m_position == pose->getPosition(),
              "Re-enabled door submitted a stale point light");
        const auto& submitted = queue.m_game_object_resource_desc;
        check(submitted && submitted->m_game_object_descs.size() == 1 &&
                  submitted->m_game_object_descs.front().getId() == object->getID() &&
                  submitted->m_game_object_descs.front().partTransform(0).getTrans().x == 10.f,
              "Re-enabled door submitted a stale render transform");
    }

    void checkBehaviorRules(WorldManager& world, const fs::path& root)
    {
        static int calls = 0;
        auto& registry = BehaviorRegistry::instance();
        check(registry.registerCondition("test_trigger", [](const Json&, const BehaviorContext& context, const Json::object&) {
            return context.event.id == "lever";
        }), "Cannot register a behavior condition");
        check(registry.registerAction("test_record", [](const Json&, const BehaviorContext& context, Json::object&) {
            if (context.event.id == "lever")
                ++calls;
            return true;
        }, {}, {{"count", 1}}), "Cannot register a behavior action");
        const auto menu = registry.presets();
        check(menu["actions"]["test_record"]["count"] == 1 && menu["when"]["test_trigger"]["type"] == "test_trigger",
              "Project behavior parameters were not offered to the rule editor");
        std::ofstream(root / "panel.lua") << R"(
            function on_interact(id, open)
                if id == "panel" then set_bool(GameObject, "WorldLayerComponent.m_alternate", true) end
                return open
            end
        )";
        std::ofstream(root / "test.level.json") << R"({"character_name":"Player","objects":[
            {"name":"Player","definition":"player.object.json"},
            {"name":"Controller","definition":"empty.object.json","instanced_components":[
              {"$typeName":"BehaviourComponent","$context":{"rules":[
                {"on":{"event":"inspect","id":"lever"},
                 "when":[{"type":"flag","name":"used","equals":false},{"type":"layer","alternate":false},
                         {"type":"test_trigger"}],
                 "actions":[{"type":"set_flag","name":"used","value":true},{"type":"wait","seconds":0.25},
                            {"type":"test_record"},{"type":"set_layer","alternate":true}]}
              ]}}
            ]},
            {"name":"Panel","definition":"empty.object.json","instanced_components":[
                {"$typeName":"TransformComponent","$context":{}},
                {"$typeName":"LuaComponent","$context":{"script_file":"panel.lua"}},
                {"$typeName":"WorldLayerComponent","$context":{}},
                {"$typeName":"BehaviourComponent","$context":{"rules":[
                    {"on":{"event":"inspect","id":"panel","target":"Panel"},
                     "actions":[{"type":"set_layer","alternate":true}]}
                ]}}
            ]}],"triggers":[{"id":"lever","center":{"x":0},"radius":1,"prompt":"Pull"},
                            {"id":"panel","center":{"x":4},"radius":1,"prompt":"Panel","target":"Panel"}]})";
        check(world.reloadCurrentLevel(), "Cannot load authored behavior rules");
        auto level = world.getCurrentActiveLevel().lock();
        ObjectInstanceRes invalid;
        invalid.m_definition = "empty.object.json";
        const Json invalid_rule = Json::object {
            {"on", Json::object {{"event", "inspect"}}},
            {"actions", Json::array {Json::object {{"type", "wait"}, {"seconds", -1}}}}};
        invalid.m_instanced_components = {Json::object {
            {"$typeName", "BehaviourComponent"}, {"$context", Json::object {{"rules", Json::array {invalid_rule}}}}}};
        check(level->createObject(invalid) == k_invalid_gobject_id, "Level accepted an invalid behavior wait");
        check(world.saveCurrentLevel() && world.reloadCurrentLevel(), "Behavior rules did not survive save/reload");
        level = world.getCurrentActiveLevel().lock();
        g_is_editor_mode = false;
        level->tick(0.f);
        inspect(*level, 0, "Pull", "lever");
        level->tick(0.125f);
        check(calls == 0 && !level->isAlternateLayer(), "Behavior wait completed too early");
        level->tick(0.125f);
        check(calls == 1 && level->isAlternateLayer(), "Behavior sequence lost its event or skipped actions");
        level->setAlternateLayer(false);
        inspect(*level, 0, "Pull", "lever");
        level->tick(0.25f);
        check(calls == 1 && !level->isAlternateLayer(), "Behavior flag failed to gate a repeated interaction");
        g_is_editor_mode = true;
        level->tick(0.f);
        g_is_editor_mode = false;
        level->tick(0.f);
        inspect(*level, 0, "Pull", "lever");
        level->tick(0.25f);
        check(calls == 2, "Behavior flags leaked across play sessions");
        level->setAlternateLayer(false);
        const auto panel = level->getGObjectByID(level->getObjectIDs().back()).lock();
        level->getCurrentActiveCharacter().lock()->setPosition({4, .5f, 0});
        auto& input = *g_runtime_global_context.m_input_system;
        input.onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
        input.onKey(GLFW_KEY_E, 0, GLFW_RELEASE, 0);
        level->tick(0.f);
        check(panel->tryGetComponent(WorldLayerComponent)->m_alternate && level->isAlternateLayer() &&
                  level->getInteractionEvents().size() == 1 && level->getInteractionEvents().front().id == "panel",
              "Legacy Lua and JSON behavior did not both handle the interaction");
        g_is_editor_mode = true;
        level->tick(0.f);
    }

    void checkPointLights(Level& level)
    {
        auto& swap = g_runtime_global_context.m_render_system->getSwapContext();
        level.tick(0.f);
        const auto& lights = swap.getLogicSwapData().m_point_lights;
        check(lights.empty(), "Reload into an empty level retained point lights");
        check(PointLight {}.calculateRadius() == 0.f &&
                  PointLight {{}, {1.f, std::numeric_limits<float>::infinity(), 0.f}}.calculateRadius() == 0.f &&
                  PointLight {{}, {0.f, 4.f * Math_PI, 0.f}}.calculateRadius() == 1.f,
              "Point light culling radius is invalid");

        ObjectInstanceRes instance;
        instance.m_definition = "empty.object.json";
        auto makeLight = [](int watts, bool shadows) {
            const Json::object flux {{"x", watts}, {"y", 0}, {"z", 0}};
            return Json::object {{"$typeName", "PointLightComponent"},
                                 {"$context", Json::object {{"flux", flux}, {"cast_shadows", shadows}}}};
        };
        instance.m_instanced_components = {makeLight(1, true)};
        check(level.createObject(instance) == k_invalid_gobject_id, "Accepted a point light without a transform");
        instance.m_instanced_components.emplace_back(
            Json::object {{"$typeName", "TransformComponent"}, {"$context", Json::object {}}});
        instance.m_instanced_components[0] = makeLight(-1, true);
        check(level.createObject(instance) == k_invalid_gobject_id, "Accepted a negative radiant flux");

        // More than the former 15-light limit. Retain all shadow requests for camera-dependent selection.
        for (int i = 0; i <= 32; ++i)
        {
            instance.m_instanced_components[0] = makeLight(i, i % 2 == 0);
            check(level.createObject(instance) != k_invalid_gobject_id, "Cannot create a point light");
        }
        level.tick(0.f);
        check(lights.size() == 32, "Point lights were truncated or inactive lights submitted");
        for (int i = 0; i < 16; ++i)
            check(lights[i].m_cast_shadows && lights[i].m_flux.x == 2 * i + 2 && !lights[i + 16].m_cast_shadows &&
                      lights[i + 16].m_flux.x == 2 * i + 1,
                  "Point lights were reordered or shadow requests were lost");

        const auto object = level.getGObjectByID(level.getObjectIDs()[1]).lock();
        auto* light = object->tryGetComponent(PointLightComponent);
        light->m_flux = {5, 6, 7};
        light->m_cast_shadows = true;
        object->tryGetComponent(TransformComponent)->setPosition({2, 3, 4});
        level.tick(0.f);
        check(lights.size() == 32 && lights[0].m_flux == Vector3(5, 6, 7) && lights[0].m_cast_shadows &&
                  lights[0].m_position == Vector3(2, 3, 4),
              "Editor changes did not reach the current point-light snapshot");
        light->m_player_shadow_distance = 10.f;
        level.tick(0.f);
        check(lights.size() == 32 && lights[16].m_flux == Vector3(5, 6, 7) && !lights[16].m_cast_shadows,
              "Player-relative light cast shadows without a character or lost illumination");
        check(level.deleteGObjectByID(object->getID()), "Cannot delete a point light");
        instance.m_instanced_components[0] = makeLight(33, true);
        check(level.createObject(instance) != k_invalid_gobject_id, "Cannot replace a point light");
        level.tick(0.f);
        check(lights.size() == 32 && lights[0].m_flux.x == 2 && lights[16].m_flux.x == 33,
              "Reused entity slot changed hierarchy order");

        swap.swapLogicRenderData();
        check(swap.getRenderSwapData().m_point_lights.size() == 32, "Point lights did not reach the render queue");
        swap.getRenderSwapData() = {};
        while (!level.getObjectIDs().empty())
            check(level.deleteGObjectByID(level.getObjectIDs().back()), "Cannot delete remaining point lights");
        level.tick(0.f);
        swap.swapLogicRenderData();
        check(swap.getRenderSwapData().m_point_lights.empty(), "Deleting all objects retained point lights");
    }
} // namespace

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("piccolo-layers-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root), "Cannot create layer fixture");
    writeFixture(root);

    Reflection::TypeMetaRegister::metaRegister();
    g_is_editor_mode              = true;
    g_editor_tick_component_types = {"TransformComponent", "MeshComponent"};
    auto& ctx                     = g_runtime_global_context;
    ctx.m_logger_system           = std::make_shared<LogSystem>();
    ctx.m_config_manager          = std::make_shared<ConfigManager>();
    ctx.m_config_manager->initialize(root / "test.ini");
    ctx.m_asset_manager   = std::make_shared<AssetManager>();
    ctx.m_input_system    = std::make_shared<InputSystem>();
    ctx.m_physics_manager = std::make_shared<PhysicsManager>();
    ctx.m_physics_manager->initialize();
    // Keep the logic submission queue, without creating a window or GPU backend.
    ctx.m_render_system = std::make_shared<RenderSystem>(ctx.m_asset_manager);
    auto& world         = ctx.m_world_manager;
    world               = std::make_shared<WorldManager>();
    world->initialize();
    world->tick(0.f);
    auto level = world->getCurrentActiveLevel().lock();
    check(level != nullptr, "Layer fixture did not load");
    checkLayer(*level, false);
    checkDeferredMovement(*level);
    checkLayerEdits(*level);

    auto& queue = ctx.m_render_system->getSwapContext().getLogicSwapData();
    queue       = {};
    level->setAlternateLayer(true);
    level->tick(0.f);
    checkLayer(*level, true);
    check(queue.m_game_object_to_delete && queue.m_game_object_to_delete->m_game_object_descs.size() == 1 &&
              queue.m_game_object_to_delete->getNextProcessObject().getId() == level->getObjectIDs()[1] &&
              queue.m_game_object_resource_desc && queue.m_game_object_resource_desc->m_game_object_descs.size() == 1 &&
              queue.m_game_object_resource_desc->getNextProcessObject().getId() == level->getObjectIDs()[2],
          "Layer change did not remove A and submit B");
    queue = {};
    level->tick(0.f);
    check(!queue.m_game_object_to_delete && !queue.m_game_object_resource_desc,
          "Unchanged layer submitted duplicate render work");

    check(world->saveCurrentLevel(), "Could not save layer preview");
    Json saved;
    check(ctx.m_asset_manager->loadJson(level->getLevelResUrl(), saved) &&
              saved["triggers"][0]["id"].string_value() == "shared" &&
              saved["triggers"][0]["alternate_prompt"].string_value() == "Layer B" &&
              saved["triggers"][1]["id"].string_value() == "secret" &&
              saved["triggers"][1]["alternate_only"].bool_value() &&
              saved["triggers"][2]["target"].string_value() == "B" && saved["triggers"][3]["target"].string_value() == "B" &&
              saved["triggers"][3]["id"].string_value() == "inside",
          "Saving dropped trigger metadata");
    check(world->reloadCurrentLevel(), "Cannot reload saved layers");
    level = world->getCurrentActiveLevel().lock();
    check(level != nullptr, "Reload lost active level");
    level->tick(0.f);
    checkLayer(*level, false);

    checkSwitchDuringMovement(*level);
    g_is_editor_mode = false;
    level->tick(0.f);
    inspect(*level, 0, "Layer A", "shared");
    inspect(*level, 2, "", "");
    inspect(*level, 8, "", "");
    level->setAlternateLayer(true);
    inspect(*level, 2, "B only", "secret");
    inspect(*level, 0, "Layer B", "shared");
    checkLayer(*level, true);
    for (bool reload : {false, true})
    {
        g_is_editor_mode = false;
        level->tick(0.f);
        checkLayerDoor(*level);
        check(!world->saveCurrentLevel(), "Play mode wrote the active layer to disk");

        g_is_editor_mode = true;
        if (reload)
        {
            check(world->reloadCurrentLevel(), "Reload with an open door failed");
            level = world->getCurrentActiveLevel().lock();
        }
        level->tick(0.f);
        checkLayer(*level, false);
        check(level->getInteractionPrompt().empty() && level->getInteractionEvents().empty(),
              "Returning to editing retained runtime interaction state");
        level->setAlternateLayer(true);
        level->tick(0.f);
        checkLayer(*level, true);
        const auto gate = level->getGObjectByID(level->getObjectIDs()[2]).lock();
        check(!gate->tryGetComponent(DoorComponent)->open() &&
                  gate->tryGetComponent(TransformComponent)->getPosition().x == 8.f && !hit(*level, 10),
              "Leaving play retained the runtime door transform or collision");
    }

    checkBehaviorRules(*world, root);
    std::ofstream(root / "test.level.json") << R"({"objects":[]})";
    check(world->reloadCurrentLevel(), "Cannot reload an empty level");
    level = world->getCurrentActiveLevel().lock();
    checkPointLights(*level);
    level.reset();
    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    fs::remove_all(root);
}
