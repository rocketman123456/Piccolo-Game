#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace Piccolo;
namespace fs = std::filesystem;

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void writeLevel(const fs::path& root, std::optional<float> radius)
    {
        Json::object camera {{"fov", 60}, {"vertical_offset", 1}, {"horizontal_offset", 6}};
        if (radius)
            camera["occlusion_fade_radius"] = *radius;
        // From the player along +Y the boom crosses a curtain, glass and finally a wall.
        std::ofstream(root / "test.level.json") << R"({
            "character_name":"Player",
            "objects":[
                {"name":"Player","definition":"base.object.json","instanced_components":[
                    {"$typeName":"CameraComponent","$context":{"camera_res":{"parameter":{
                        "$typeName":"ThirdPersonCameraParameter","$context":)" << Json(camera).dump() << R"(
                    }}}},
                    {"$typeName":"MeshComponent","$context":{"fade_when_obstructing":true,
                        "mesh_res":{"sub_meshes":[{"obj_file_ref":"tile.obj"}]}}}
                ]},
                {"name":"Glass","definition":"box.object.json","instanced_components":[
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"y":2,"z":1}}}},
                    {"$typeName":"MeshComponent","$context":{"fade_when_obstructing":true,
                        "mesh_res":{"sub_meshes":[{"obj_file_ref":"tile.obj"}]}}}
                ]},
                {"name":"Curtain","definition":"base.object.json","instanced_components":[
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"y":1,"z":1}}}},
                    {"$typeName":"MeshComponent","$context":{"fade_when_obstructing":true,
                        "mesh_res":{"sub_meshes":[{"obj_file_ref":"tile.obj"}]}}},
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":false}}
                ]},
                {"name":"Wall","definition":"box.object.json","instanced_components":[
                    {"$typeName":"TransformComponent","$context":{"transform":{"position":{"y":4,"z":1}}}},
                    {"$typeName":"MeshComponent","$context":{"mesh_res":{"sub_meshes":[{"obj_file_ref":"tile.obj"}]}}},
                    {"$typeName":"WorldLayerComponent","$context":{"alternate":true}}
                ]}
            ]
        })";
    }

    void checkSave(float radius)
    {
        auto& ctx = g_runtime_global_context;
        check(ctx.m_world_manager->saveCurrentLevel(), "Could not save occlusion settings");
        Json saved;
        check(ctx.m_asset_manager->loadJson("test.level.json", saved), "Cannot read saved camera fixture");
        const auto& objects = saved["objects"];
        const auto& camera = objects[0]["instanced_components"][0]["$context"]["camera_res"]["parameter"]["$context"];
        const auto& glass  = objects[1]["instanced_components"][1]["$context"]["fade_when_obstructing"];
        const auto& wall   = objects[3]["instanced_components"][1]["$context"]["fade_when_obstructing"];
        check(camera["occlusion_fade_radius"].is_number() && camera["occlusion_fade_radius"].number_value() == radius,
              "Saved camera lost the configured or default fade radius");
        check(glass.bool_value() && wall.is_bool() && !wall.bool_value(), "Saved mesh lost the opt-in fade flag");
        const auto level = ctx.m_world_manager->getCurrentActiveLevel().lock();
        const auto player = level->getGObjectByID(level->getObjectIDs().front()).lock();
        auto* component = player->tryGetComponent(CameraComponent);
        auto res = Reflection::TypeMeta::newMetaFromName("CameraComponent").getFieldByName("m_camera_res");
        auto field = Reflection::TypeMeta::newMetaFromName("CameraComponentRes").getFieldByName("m_parameter");
        auto& parameter = *static_cast<Reflection::ReflectionPtr<CameraParameter>*>(field.get(res.get(component)));
        for (float invalid : {0.f, 180.f})
        {
            parameter->m_fov = invalid;
            Json retained;
            check(!level->save() && ctx.m_asset_manager->loadJson("test.level.json", retained) && retained == saved,
                  "An invalid camera FOV replaced the saved scene");
        }
        check(ctx.m_world_manager->reloadCurrentLevel(), "Cannot reload saved occlusion settings");
    }

    void checkPlay(Level& level, float radius)
    {
        const auto& ids = level.getObjectIDs();
        check(ids.size() == 4, "Missing camera fixture objects");
        const auto  player = level.getGObjectByID(ids[0]).lock();
        const auto* camera = player ? player->tryGetComponent(CameraComponent) : nullptr;
        check(camera != nullptr, "Missing player camera");
        auto& queue = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData();
        g_is_editor_mode = false;
        for (bool alternate : {false, true})
        {
            level.setAlternateLayer(alternate);
            queue = {};
            level.tick(1.f / 60.f);
            check(queue.m_camera_swap_data.has_value(), "Camera did not submit its view");
            const auto& fade = queue.m_camera_swap_data->m_occlusion;
            const auto  eye  = camera->getPosition();
            check(std::abs(eye.x) < 0.001f && std::abs(eye.z - 1.f) < 0.001f &&
                      std::abs(fade.distance - eye.y) < 0.001f && fade.radius == radius,
                  "Occlusion data does not match the actual camera boom");
            if (radius > 0.f)
            {
                check(fade.objects.count(ids[1]) && fade.objects.count(ids[2]) == !alternate &&
                          !fade.objects.count(ids[0]) && !fade.objects.count(ids[3]),
                      "Fade candidates must include visible glass and curtain only");
                check(alternate ? eye.y > 3.5f && eye.y < 3.95f : std::abs(eye.y - 6.f) < 0.001f,
                      "Camera should pass through glass and stop at the solid wall behind it");
            }
            else
                check(fade.objects.empty() && eye.y > 1.5f && eye.y < 1.95f,
                      "Zero radius should restore solid camera collision with glass");

            std::vector<PhysicsHitInfo> hits;
            const auto scene = level.getPhysicsScene().lock();
            check(scene && scene->raycast({0, 0, 1}, {0, 1, 0}, 6.f, hits) && !hits.empty() &&
                      std::abs(hits.front().hit_distance - 1.9f) < 0.01f,
                  "Camera filtering changed ordinary raycasts");
            CharacterController controller(Capsule {});
            const auto          stop = controller.move(Vector3::ZERO, {0, 5, 0});
            check(stop.y > 1.5f && stop.y < 1.7f, "Camera filtering changed character collision with glass");
        }
        if (radius > 0.f)
        {
            const auto glass = level.getGObjectByID(ids[1]).lock();
            auto* pose = glass->tryGetComponent(TransformComponent);
            pose->setScale({1.f, 2.f, 1.f});
            level.tick(1.f / 60.f);
            check(camera->getPosition().y > 3.5f && camera->getPosition().y < 3.95f,
                  "Replaced glass collider obstructed the camera on the scale-change frame");
            std::vector<PhysicsHitInfo> hits;
            check(level.getPhysicsScene().lock()->raycast({0, 0, 1}, {0, 1, 0}, 6.f, hits) &&
                      std::abs(hits.front().hit_distance - 1.8f) < 0.01f,
                  "Scaled glass lost its ordinary collision");
        }
        g_is_editor_mode = true;
        level.tick(0.f);
    }
} // namespace

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("piccolo-occlusion-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root), "Cannot create camera fixture");
    std::ofstream(root / "test.ini") << "BinaryRootFolder=.\nDefaultWorld=test.world.json\n";
    std::ofstream(root / "test.world.json") << R"({"default_level_url":"test.level.json"})";
    std::ofstream(root / "tile.obj") << "v -1 0 -1\nv 1 0 -1\nv 0 0 1\nf 1 2 3\n";
    std::ofstream(root / "base.object.json") << R"({
        "components":[{"$typeName":"TransformComponent","$context":{}}]
    })";
    std::ofstream(root / "box.object.json") << R"({
        "components":[{"$typeName":"RigidBodyComponent","$context":{"rigidbody_res":{
            "actor_type":1,"inverse_mass":0,"shapes":[
                {"geometry":{"$typeName":"Box","$context":{"half_extents":{"x":1,"y":0.1,"z":1}}}}
            ]
        }}}]
    })";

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
    ctx.m_render_system = std::make_shared<RenderSystem>(ctx.m_asset_manager);
    auto& world         = ctx.m_world_manager;
    world               = std::make_shared<WorldManager>();
    world->initialize();

    const std::optional<float> radii[] = {std::nullopt, 0.75f, 0.f};
    for (const auto radius : radii)
    {
        writeLevel(root, radius);
        if (world->getCurrentActiveLevel().expired())
            world->tick(0.f);
        else
            check(world->reloadCurrentLevel(), "Cannot reload camera fixture");
        const float expected = radius.value_or(1.f);
        checkSave(expected);
        auto level = world->getCurrentActiveLevel().lock();
        check(level != nullptr, "Reload lost active level");
        checkPlay(*level, expected);
    }

    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    fs::remove_all(root);
}
