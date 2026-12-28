#include "editor/include/scene_history.h"
#include "editor/include/asset_reload.h"
#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/particle/particle_common.h"
#include "runtime/function/particle/particle_manager.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/res_type/components/motor.h"
#include "runtime/resource/res_type/data/mesh_data.h"

#include <entt/entity/registry.hpp>
#include <GLFW/glfw3.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

static void check(bool success, const char* message)
{
    if (!success)
        throw std::runtime_error(message);
}

static void checkIndexedMesh(const AssetManager& assets)
{
    MeshData mesh;
    mesh.vertex_buffer.resize(4);
    mesh.index_buffer = {2, 0, 1, 2, 1, 3};
    mesh.bind.resize(4);
    for (int i = 0; i < 4; ++i)
    {
        mesh.bind[i].index0  = i + 1;
        mesh.bind[i].index1  = 5;
        mesh.bind[i].weight0 = 3.f;
        mesh.bind[i].weight1 = 1.f;
    }
    const auto load = [&] {
        if (!assets.saveAsset(mesh, "test.mesh.json"))
            throw std::logic_error("Cannot create mesh fixture");
        AxisAlignedBox bounds;
        return RenderResourceBase::loadMeshData(assets, {"test.mesh.json"}, bounds);
    };
    const auto  data   = load();
    const auto& buffer = data.m_skeleton_binding_buffer;
    check(buffer && buffer->m_size == 4 * sizeof(MeshVertexBindingDataDefinition),
          "Indexed draw must have one joint binding per vertex");
    const auto* bindings = static_cast<const MeshVertexBindingDataDefinition*>(buffer->m_data);
    const auto* indices  = static_cast<const uint16_t*>(data.m_static_mesh_data.m_index_buffer->m_data);
    for (size_t i = 0; i < mesh.index_buffer.size(); ++i)
    {
        check(indices[i] == mesh.index_buffer[i], "Triangle indices changed on load");
        const auto& joint = bindings[indices[i]];
        check(joint.m_index0 == indices[i] + 1 && joint.m_weight0 == .75f && joint.m_weight1 == .25f,
              "Shared vertex addressed incorrect joints or unnormalized weights");
    }
    const auto rejected = [&] {
        try
        {
            load();
            return false;
        }
        catch (const std::runtime_error&)
        {
            return true;
        }
    };
    RenderSystem renderer(g_runtime_global_context.m_asset_manager);
    const MeshSourceDesc source {"test.mesh.json"};
    renderer.prepareMesh(source);
    mesh.vertex_buffer[0].px=4;
    load();
    renderer.refreshSkinnedMesh(source,5);
    check(renderer.prepareMesh(source).getMaxCorner().x==4,"Published skinned mesh retained stale bounds");
    mesh.vertex_buffer[0].px=9;
    load();
    bool incompatible=false;
    try { renderer.refreshSkinnedMesh(source,4); }
    catch (const std::runtime_error&) { incompatible=true; }
    check(incompatible && renderer.prepareMesh(source).getMaxCorner().x==4,"Invalid skin replaced a usable mesh");
    mesh.bind.front().index0 = s_mesh_vertex_blending_max_joint_count;
    check(rejected(), "Accepted a joint index outside the shader array");
    mesh.bind.front().index0 = 1;
    mesh.bind.pop_back();
    check(rejected(), "Accepted a partial set of joint bindings");
    mesh.bind.clear();
    check(!load().m_skeleton_binding_buffer, "Unskinned mesh created a zero-length binding buffer");
    mesh.index_buffer.pop_back();
    check(rejected(), "Accepted a partial triangle");
    mesh.index_buffer.push_back(3);
    mesh.index_buffer.front() = 65536;
    check(rejected(), "Vertex index silently wrapped to 16 bits");
}

static void checkMotorOwnership()
{
    struct TrackedConfig : ControllerConfig
    {
        explicit TrackedConfig(int& destroyed) : count(destroyed) {}
        ~TrackedConfig() override { ++count; }
        int& count;
    };

    int destroyed = 0;
    {
        MotorComponentRes source;
        Serializer::read(
            Json::object {
                {"move_speed", 5},
                {"controller_config",
                 Json::object {{"$typeName", "PhysicsControllerConfig"},
                               {"$context", Json::object {{"capsule_shape", Json::object {{"radius", 0.75}}}}}}}},
            source);
        MotorComponentRes copied(source);
        MotorComponentRes assigned;
        assigned.m_controller_config = PICCOLO_REFLECTION_NEW(TrackedConfig, destroyed);
        assigned                     = copied;
        check(destroyed == 1 && source.m_controller_config != copied.m_controller_config &&
                  copied.m_controller_config != assigned.m_controller_config &&
                  Serializer::write(source) == Serializer::write(assigned),
              "Motor configuration copies shared ownership or lost fields");
        copied = MotorComponentRes {};
        check(!copied.m_controller_config && assigned.m_controller_config.getTypeName() == "PhysicsControllerConfig" &&
                  static_cast<PhysicsControllerConfig*>(assigned.m_controller_config)->m_capsule_shape.m_radius == .75f,
              "Clearing a motor configuration damaged a copy");
        copied.m_controller_config = PICCOLO_REFLECTION_NEW(TrackedConfig, destroyed);
    }
    check(destroyed == 2, "Motor resource did not release its controller configuration");
}

static void checkPrefabEdits(Level& level, const fs::path& root)
{
    using Action = ComponentEdit::Action;
    ObjectInstanceRes lamp;
    lamp.m_name = "Prefab probe";
    lamp.m_definition = "prefab.object.json";
    auto definition = [&](int green) {
        std::ofstream(root / lamp.m_definition) << R"({"components":[
            {"$typeName":"TransformComponent","$context":{}},
            {"$typeName":"PointLightComponent","$context":{"flux":{"x":10,"y":)" << green << "}}}]}";
    };
    definition(20);
    auto id = level.createObject(lamp);
    auto object = level.getGObjectByID(id).lock();
    check(!!object, "Cannot create prefab probe");
    auto* light = object->tryGetComponent(PointLightComponent);
    light->m_flux.x = 45;
    light->m_cast_shadows = false;
    object->save(lamp);
    check(lamp.m_instanced_components.size() == 1 && lamp.m_instanced_components[0]["$edit"].array_items().size() == 2,
          "Changing two inherited fields flattened the prefab");
    check(level.deleteGObjectByID(id), "Cannot retire prefab probe");
    definition(70);
    id = level.createObject(lamp);
    object = level.getGObjectByID(id).lock();
    check(object && object->tryGetComponent(PointLightComponent)->m_flux == Vector3(45,70,100) &&
              !object->tryGetComponent(PointLightComponent)->m_cast_shadows, "Patched light lost new definition fields");
    SceneHistory history;
    std::string error;
    definition(72);
    check(reloadSceneAssets(level, {lamp.m_definition}).empty() &&
              object->tryGetComponent(PointLightComponent)->m_flux == Vector3(45,72,100),
          "Refreshing a live definition discarded overrides or retained a stale inherited value");
    const auto* prior = object->tryGetComponent(PointLightComponent);
    check(!level.refreshObjectDefinition(id, Json::object {{"components", Json::array {}}}, error) &&
              object->tryGetComponent(PointLightComponent) == prior && prior->m_flux.x == 45,
          "An orphaned prefab field override partially replaced live components");
    auto command = [&](const char* type, Action action, const Json& path = Json()) {
        return ComponentEdit::execute(level, *object, history, type, action, error, path);
    };
    check(command("PointLightComponent", Action::Revert, Json::array {"flux", "x"}) &&
              object->tryGetComponent(PointLightComponent)->m_flux.x == 10 && !object->tryGetComponent(PointLightComponent)->m_cast_shadows,
          "Reverting one prefab field discarded a sibling override");
    check(history.replay(level, false, id, error) && object->tryGetComponent(PointLightComponent)->m_flux.x == 45,
          "Undo failed to restore inherited field override");
    check(!command("TransformComponent", Action::Remove) && object->hasComponent("TransformComponent"),
          "Removing a required transform broke live composition");
    check(command("PointLightComponent", Action::Remove) && !object->hasComponent("PointLightComponent"), "Cannot suppress inherited light");
    object->save(lamp);
    const auto suppressed = level.createObject(lamp);
    auto copy = level.getGObjectByID(suppressed).lock();
    check(copy && !copy->hasComponent("PointLightComponent") && level.deleteGObjectByID(suppressed), "Reload resurrected a suppressed component");
    check(history.replay(level, false, id, error) && object->tryGetComponent(PointLightComponent)->m_flux.x == 45,
          "Undo failed to restore the suppressed light's override");
    check(command("WorldLayerComponent", Action::Add) && !command("WorldLayerComponent", Action::Add) &&
              history.replay(level, false, id, error) && !object->hasComponent("WorldLayerComponent") &&
              history.replay(level, true, id, error) && object->hasComponent("WorldLayerComponent"), "Instance component history lost its target");
    check(level.deleteGObjectByID(id), "Cannot retire edited prefab");
    lamp.m_instanced_components = {Json::object {{"$typeName","PointLightComponent"}, {"$edit",Json::array {
        Json::object {{"path",Json::array {"unknown"}}, {"value",1}}}}}};
    check(level.createObject(lamp) == k_invalid_gobject_id, "Malformed field path reached a live prefab");
    lamp.m_instanced_components = {Json::object {{"$typeName","PointLightComponent"}, {"$context",Json::object {}}}};
    id = level.createObject(lamp);
    object = level.getGObjectByID(id).lock();
    check(object && object->tryGetComponent(PointLightComponent)->m_flux.x == 100 && level.deleteGObjectByID(id),
          "Legacy whole override incorrectly inherited the definition's flux");

    for (const char* file : {"a.obj", "b.obj", "c.obj"})
        std::ofstream(root / file) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    auto parts = [](std::initializer_list<const char*> files) {
        Json::array result;
        for (auto file : files) result.emplace_back(Json::object {{"obj_file_ref", file}});
        return Json(std::move(result));
    };
    ObjectInstanceRes mesh;
    mesh.m_definition = "prefab-mesh.object.json";
    std::ofstream(root / mesh.m_definition) << R"({"components":[
        {"$typeName":"TransformComponent","$context":{}},
        {"$typeName":"MeshComponent","$context":{"mesh_res":{"sub_meshes":[{"obj_file_ref":"a.obj"},{"obj_file_ref":"b.obj"}]}}}
    ]})";
    const Json path = Json::array {"mesh_res", "sub_meshes"};
    mesh.m_instanced_components = {Json::object {{"$typeName","MeshComponent"}, {"$edit",Json::array {
        Json::object {{"path",path},{"value",parts({"c.obj","b.obj","a.obj"})}}}}}};
    id = level.createObject(mesh);
    object = level.getGObjectByID(id).lock();
    check(object && object->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front().m_obj_file_ref == "c.obj",
          "Prefab arrays did not preserve inserted/reordered mesh parts");
    object->save(mesh);
    const auto& override = mesh.m_instanced_components.front()["$edit"][0];
    check(override["path"] == path && override["value"][2]["obj_file_ref"].string_value() == "a.obj",
          "Array override saved indices instead of the full ordered field");
    auto shrink = Json::object {{"$typeName","MeshComponent"},{"$edit",Json::array {
        Json::object {{"path",path},{"value",parts({"b.obj"})}}}}};
    check(level.setComponentOverride(id, "MeshComponent", shrink, error) &&
              object->tryGetComponent(MeshComponent)->resource().m_sub_meshes.size() == 1 &&
              object->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front().m_obj_file_ref == "b.obj" &&
              level.deleteGObjectByID(id), "Array override resurrected removed mesh parts");
}

static void checkObjectEdits(Level& level, const fs::path& root)
{
    ObjectInstanceRes lamp;
    lamp.m_definition = "lamp.object.json";
    lamp.m_name       = "Lamp";
    const auto definition = root / lamp.m_definition;
    std::ofstream(definition) << R"({"components":[
        {"$typeName":"TransformComponent","$context":{}},
        {"$typeName":"PointLightComponent","$context":{"flux":{"x":10}}}
    ]})";

    std::string error;
    auto        id       = level.createObject(lamp);
    const auto  original = id;
    const auto  creation = ObjectEdit::capture(level, id, true, error);
    check(creation && creation->apply(level, id, false, error) && id == k_invalid_gobject_id &&
              level.getGObjectByID(original).expired(),
          "Undo creation kept the original object alive");
    check(creation->apply(level, id, true, error) && id != original && id != k_invalid_gobject_id,
          "Redo creation did not replace the versioned handle");

    lamp.m_name = "Later";
    const auto later = level.createObject(lamp);
    auto* light = level.getGObjectByID(id).lock()->tryGetComponent(PointLightComponent);
    light->m_flux.x = -1.f;
    check(!ObjectEdit::capture(level, id, false, error) && error.find("PointLightComponent") != std::string::npos &&
              light->m_flux.x == -1.f,
          "Invalid light could be deleted with an unrestorable snapshot");
    light->m_flux.x = 42.f;
    const auto deletion = ObjectEdit::capture(level, id, false, error);
    check(deletion && deletion->apply(level, id, true, error) && id == k_invalid_gobject_id,
          "Delete did not invalidate the history target");
    const auto survivors = level.getObjectIDs();
    fs::rename(definition, root / "hidden.json");
    error.clear();
    check(!deletion->apply(level, id, false, error) && id == k_invalid_gobject_id && !error.empty() &&
              level.getObjectIDs() == survivors && level.getAllGObjects().size() == survivors.size(),
          "Failed undo published an incomplete object or changed the target");
    fs::rename(root / "hidden.json", definition);
    check(deletion->apply(level, id, false, error) && level.getObjectIDs()[survivors.size() - 1] == id &&
              level.getObjectIDs().back() == later && level.getGObjectByID(id).lock()->getName() == "Lamp",
          "Retry did not restore the deleted object at its hierarchy position");
    level.tick(0.f);
    const auto& lights = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData().m_point_lights;
    check(lights.size() == 2 && lights[0].m_flux.x == 42.f && lights[1].m_flux.x == 10.f,
          "Undo deletion lost a light override or changed light submission order");
    check(deletion->apply(level, id, true, error) && level.getObjectIDs() == survivors && level.deleteGObjectByID(later),
          "Redo deletion did not remove the recreated object");

    SceneHistory history;
    id = level.createObject(lamp);
    auto target = history.target(id);
    auto created = ObjectEdit::capture(level, id, true, error);
    check(created.has_value(), "Cannot capture new instance");
    history.record(target, "Create", 0, std::move(*created));
    auto* pose = level.getGObjectByID(id).lock()->tryGetComponent(TransformComponent);
    const auto before = pose->getAuthoredTransform();
    pose->setPosition({4, 2, 1});
    history.record(history.target(id), "Move", 1, TransformEdit {before, pose->getAuthoredTransform()});
    history.markSaved();
    auto removed = ObjectEdit::capture(level, id, false, error);
    check(removed && removed->apply(level, *target, true, error), "Cannot delete instance");
    history.record(target, "Delete", 0, std::move(*removed));
    fs::rename(definition, root / "hidden.json");
    GObjectID selection = k_invalid_gobject_id;
    check(!history.replay(level, false, selection, error) && history.modified() && !history.canRedo() &&
              selection == k_invalid_gobject_id, "Failed restore advanced the cursor or selected a stale entity");
    fs::rename(root / "hidden.json", definition);
    auto position = [&] {
        return level.getGObjectByID(selection).lock()->tryGetComponent(TransformComponent)->getAuthoredTransform().m_position;
    };
    check(history.replay(level, false, selection, error) && selection != id && !history.modified() &&
              position() == Vector3(4, 2, 1), "Retry failed to restore the saved instance");
    check(history.replay(level, false, selection, error) && position() == before.m_position,
          "Undo move could not address the restored entity");
    check(history.replay(level, false, selection, error) && selection == k_invalid_gobject_id && history.modified(),
          "Undo creation must remove the restored object and differ from the saved scene");
    check(history.replay(level, true, selection, error) && history.replay(level, true, selection, error) &&
              position() == Vector3(4, 2, 1) && !history.modified() && history.replay(level, true, selection, error) &&
              selection == k_invalid_gobject_id, "Redo chain targeted a stale instance");
}

int main()
{
    const auto root = fs::temp_directory_path() /
                      ("piccolo-level-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    check(fs::create_directory(root), "Cannot create test directory");
    const auto path = root / "asset/level/test.level.json";
    fs::create_directories(path.parent_path());
    std::ofstream(root / "test.ini")
        << "BinaryRootFolder=.\nDefaultWorld=test.world.json\nGlobalParticleRes=particles.json\n";
    std::ofstream(root / "particles.json") << R"({"emit_gap":6,"emit_count":2,"time_step":0,"max_life":0})";
    std::ofstream(root / "test.world.json") << R"({"default_level_url":"asset/level/test.level.json"})";
    std::ofstream(root / "empty.object.json") << R"({"components":[{"$typeName":"TransformComponent","$context":{}}]})";
    std::ofstream(root / "invalid.object.json") << R"({"components":[{"$typeName":"Vector3","$context":{}}]})";
    std::ofstream(root / "invalid.body.json") << R"({
        "shapes":[{"geometry":{"$typeName":"Vector3","$context":{}}}]
    })";
    // A component declared before its transform must still see the correct initial pose.
    std::ofstream(root / "door.object.json") << R"({
        "components":[
            {"$typeName":"RigidBodyComponent","$context":{"rigidbody_res":{
                "actor_type":1,"inverse_mass":0,"shapes":[{"geometry":{"$typeName":"Box","$context":{}}}]}}},
            {"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":4}}}}
        ]})";
    std::ofstream(path) << R"({
        "character_name":"Player",
        "generated_instances":["Door"],
        "generated_triggers":[{"target":"Door","prompt":"Open","center":{"y":-0.5,"z":7},"offset":{"x":1},"duration":0.2}],
        "objects":[
            {"name":"Player","definition":"empty.object.json","instanced_components":[
                {"$typeName":"TransformComponent","$context":{"transform":{"position":{"z":7}}}}
            ]},
            {"name":"Prop","definition":"empty.object.json"},
            {"name":"Door","definition":"door.object.json"}
        ],
        "triggers":[{"target":"Door","prompt":"Open","center":{"y":-0.5,"z":7},"offset":{"x":1},"duration":0.2}]
    })";

    Reflection::TypeMetaRegister::metaRegister();
    checkMotorOwnership();
    check(ComponentMeta::find("TransformComponent") && !ComponentMeta::find("Vector3"),
          "Component reflection registry includes non-component types");
    g_is_editor_mode = true;
    g_editor_tick_component_types.insert("TransformComponent");
    auto& ctx            = g_runtime_global_context;
    ctx.m_logger_system  = std::make_shared<LogSystem>();
    ctx.m_config_manager = std::make_shared<ConfigManager>();
    ctx.m_config_manager->initialize(root / "test.ini");
    ctx.m_asset_manager = std::make_shared<AssetManager>();
    checkIndexedMesh(*ctx.m_asset_manager);
    ParticleManager particles;
    particles.initialize();
    const auto& settings = particles.getGlobalParticleRes();
    check(settings.m_emit_gap == 6 && settings.m_emit_count == 2 &&
              settings.m_time_step == s_default_particle_time_step && settings.m_max_life >= settings.m_time_step,
          "Invalid particle timing changed emission or left an invalid lifetime");
    RigidBodyComponentRes invalid_body {};
    check(!ctx.m_asset_manager->loadAsset("invalid.body.json", invalid_body),
          "Decoded a reflected vector as a geometry pointer");
    RigidBodyShape shape;
    try
    {
        Serializer::read(Json::object {{"geometry",
                                        Json::object {{"$typeName", "Box"},
                                                      {"$context", Json::object {{"half_extents", "invalid"}}}}}},
                         shape);
        check(false, "Malformed geometry was accepted");
    }
    catch (const SerializationError& error)
    {
        check(shape.m_geometry == nullptr && std::string(error.what()).find("half_extents") != std::string::npos,
              "Failed geometry decode left a dangling pointer or omitted the field name");
    }
    ctx.m_input_system    = std::make_shared<InputSystem>();
    ctx.m_physics_manager = std::make_shared<PhysicsManager>();
    ctx.m_physics_manager->initialize();
    auto& world = ctx.m_world_manager;
    world       = std::make_shared<WorldManager>();
    world->initialize();
    check(!world->reloadCurrentLevel() && !world->saveCurrentLevel(), "Empty world reported a successful write");
    world->tick(0.f);
    auto level = world->getCurrentActiveLevel().lock();
    check(level && level->getObjectIDs().size() == 3, "Test level failed to load");
    auto records = level->getAllGObjects();
    check(records.size() == 3 && !records.empty(), "Object range lost records");
    for (const auto& [entity, object] : records)
        check(level->getGObjectByID(entity).lock() == object, "Object range disagrees with the registry");
    const auto ids    = level->getObjectIDs();
    const auto player = level->getGObjectByID(ids[0]).lock();
    check(player && player->tryGetComponent(TransformComponent) &&
              player->tryGetComponent(TransformComponent)->getPosition().z == 7.f,
          "Definition replaced the instance transform");
    auto door = level->getGObjectByID(ids[2]).lock();
    check(door && door->getName() == "Door", "Object order differs from file order");
    const auto& registry    = level->registry();
    const auto  door_entity = door->entity();
    const auto* door_pose   = door->tryGetComponent(TransformComponent);
    check(door_pose && registry.view<TransformComponent, RigidBodyComponent>().contains(door_entity) &&
              registry.try_get<TransformComponent>(door_entity) == door_pose &&
              registry.try_get<RigidBodyComponent>(door_entity) == door->tryGetComponent(RigidBodyComponent),
          "Typed views and reflected components disagree");
    check(door->getComponents().size() == 3 && registry.all_of<DoorComponent>(door_entity) &&
              registry.try_get<DoorComponent>(door_entity) == door->tryGetComponent(DoorComponent),
          "Legacy trigger has no door component in its entity");
    const auto checkTransforms = [&] {
        size_t count = 0;
        for (auto entity : registry.view<TransformComponent>())
        {
            check(registry.valid(entity), "View contains an invalid entity");
            ++count;
        }
        check(count == level->getObjectIDs().size(), "Unexpected transform population");
    };
    checkTransforms();
    check(!level->canDeleteGObject(ids[0]) && !level->deleteGObjectByID(ids[0]), "Deleted character");
    check(!level->canDeleteGObject(ids[2]) && !level->deleteGObjectByID(ids[2]), "Deleted trigger target");
    auto       deleted        = level->getGObjectByID(ids[1]).lock();
    const auto deleted_entity = deleted->entity();
    check(level->canDeleteGObject(ids[1]) && level->deleteGObjectByID(ids[1]) && !level->deleteGObjectByID(ids[1]),
          "Deletion should succeed exactly once");
    check(!registry.valid(deleted_entity) && !deleted->tryGetComponent(TransformComponent) &&
              deleted->getComponents().empty(),
          "Retained object still exposes deleted components");
    checkTransforms();

    ObjectInstanceRes prop;
    prop.m_name       = "New";
    prop.m_definition = "invalid.object.json";
    check(level->createObject(prop) == k_invalid_gobject_id && level->getObjectIDs().size() == 2,
          "Accepted a reflected type that is not a component");
    prop.m_definition = "empty.object.json";
    const auto id     = level->createObject(prop);
    check(id != k_invalid_gobject_id && level->getObjectIDs() == std::vector<GObjectID> {ids[0], ids[2], id},
          "Unexpected order after deletion and insertion");
    check(!registry.valid(deleted_entity) && !deleted->tryGetComponent(TransformComponent) &&
              registry.try_get<TransformComponent>(door_entity) == door_pose,
          "Recycling an entity revived a stale handle or invalidated a surviving component");
    checkTransforms();
    auto* pose = level->getGObjectByID(id).lock()->tryGetComponent(TransformComponent);
    pose->setPosition({0, 0, 9});
    world->tick(0.f);
    check(pose->getPosition().z == 9.f, "ECS transform system did not commit an editor change");
    g_is_editor_mode = false;
    check(!world->saveCurrentLevel(), "Saved during play");
    g_is_editor_mode = true;
    check(world->saveCurrentLevel(), "Failed to save editor level");
    Json saved;
    check(ctx.m_asset_manager->loadJson(level->getLevelResUrl(), saved) &&
              saved["objects"][1]["name"].string_value() == "Door" &&
              saved["objects"][1]["instanced_components"].array_items().empty() &&
              saved["objects"][2]["name"].string_value() == "New" &&
              saved["objects"][2]["instanced_components"][0]["$edit"][0]["path"] == Json(Json::array {"transform", "position", "z"}) &&
              saved["objects"][2]["instanced_components"][0]["$edit"][0]["value"].number_value() == 9,
          "Unexpected saved order or component overrides");
    check(saved["generated_instances"][0].string_value() == "Door" && saved["triggers"] == saved["generated_triggers"] &&
              saved["triggers"][0]["duration"].number_value() == .2,
          "Saving an instance lost generation ownership or changed an authored trigger");

    auto       original_scene = level->getPhysicsScene();
    const auto hitsDoor       = [&](float x = 4.f) {
        auto                        scene = world->getCurrentActivePhysicsScene().lock();
        std::vector<PhysicsHitInfo> hits;
        return scene && scene->raycast({x, 0, 3}, {0, 0, -1}, 5, hits);
    };
    check(hitsDoor(), "Door missing from original physics scene");
    {
        PropertyEdit widen {"RigidBodyComponent", {{"m_rigidbody_res"}, {"m_shapes", 0}, {"m_geometry", -1, "Box"}, {"m_half_extents"}},
                            Vector3(.5f,.5f,.5f), Vector3(1.5f,.5f,.5f)};
        auto target = door->getID();
        std::string error;
        check(!hitsDoor(5.f) && widen.apply(*level, target, true, error) && hitsDoor(5.f), "Editing box dimensions did not rebuild collision");
        check(widen.apply(*level, target, false, error) && !hitsDoor(5.f) && hitsDoor(), "Undo did not restore box collision");
    }
    std::ofstream(root / "broken.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n";
    std::ofstream(root / "broken.mesh_bind.json") << R"({"vertex_buffer":[{}, {}, {}],"index_buffer":[0,1,2],"bind":[{}]})";
    std::ofstream(root / "broken.mesh.json") << R"({"vertex_buffer":[{}, {}, {}],"index_buffer":[0,1,3]})";
    for (auto broken : {"{",
                        "{}",
                        R"({"objects":[{"definition":"missing.object.json"}]})",
                        R"({"objects":[{"definition":"invalid.object.json"}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"MeshComponent","$context":{
                                "mesh_res":{"sub_meshes":[{"obj_file_ref":"missing.obj"}]}}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"MeshComponent","$context":{
                                "mesh_res":{"sub_meshes":[{"obj_file_ref":"broken.obj"}]}}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"MeshComponent","$context":{
                                "mesh_res":{"sub_meshes":[{"obj_file_ref":"broken.mesh_bind.json"}]}}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"MeshComponent","$context":{
                                "mesh_res":{"sub_meshes":[{"obj_file_ref":"broken.mesh.json"}]}}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"CameraComponent","$context":{}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"CameraComponent","$context":{"camera_res":{"parameter":{
                                "$typeName":"CameraParameter","$context":{}}}}}]}]})",
                        R"({"objects":[],"triggers":[{"center":false}]})",
                        R"({"objects":[],"triggers":[{"radius":1e80}]})",
                        R"({"objects":[],"gravity":{"z":"bad"}})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"Vector3","$context":{}}]}]})",
                        R"({"objects":[{"definition":"empty.object.json","instanced_components":[
                            {"$typeName":"TransformComponent","$context":{"transform":{"scale":{"x":true}}}}]}]})",
                        R"({"objects":[{"definition":"door.object.json","instanced_components":[
                            {"$typeName":"RigidBodyComponent","$context":{"rigidbody_res":{"shapes":{}}}}]}]})",
                        R"({"objects":[{"definition":"door.object.json","instanced_components":[
                            {"$typeName":"RigidBodyComponent","$context":{"rigidbody_res":{"shapes":[
                              {"geometry":{"$typeName":"DoorComponent","$context":{}}}]}}}]}]})",
                        R"({"objects":[{"definition":"door.object.json"}],"triggers":[{"target":"Missing"}]})"})
    {
        std::ofstream(path) << broken;
        check(!world->reloadCurrentLevel() && world->getCurrentActiveLevel().lock() == level &&
                  level->getGObjectByID(id).lock() &&
                  world->getCurrentActivePhysicsScene().lock() == original_scene.lock() && hitsDoor(),
              "Failed reload replaced the active level or physics scene");
    }
    std::ofstream(root / "empty.object.json") << R"({"components":false})";
    std::ofstream(path) << saved.dump();
    check(!world->reloadCurrentLevel() && world->getCurrentActiveLevel().lock() == level && hitsDoor(),
          "Reload reused stale object definitions or replaced the live scene on failure");
    std::ofstream(root / "empty.object.json") << R"({"components":[{"$typeName":"TransformComponent","$context":{}}]})";
    check(world->reloadCurrentLevel() && original_scene.expired() && level->getObjectIDs().empty() && !level->save(),
          "Successful reload retained stale level state");
    check(!level->registry().valid(door_entity) && !door->tryGetComponent(TransformComponent),
          "Unloaded level retained live entity handles");
    // A delayed destructor must not remove a body with the same ID in the replacement scene.
    door.reset();
    world->tick(0.f);
    check(hitsDoor(), "Stale object removed a new physics body");
    level.reset();
    auto restored = world->getCurrentActiveLevel().lock();
    check(restored && restored->getObjectIDs().size() == 3, "Saved objects missing after reload");
    auto restored_prop = restored->getGObjectByID(restored->getObjectIDs()[2]).lock();
    check(restored_prop && restored_prop->tryGetComponent(TransformComponent) &&
              restored_prop->tryGetComponent(TransformComponent)->getPosition().z == 9.f,
          "Edited transform override lost on reload");
    auto restored_door = restored->getGObjectByID(restored->getObjectIDs()[1]).lock();
    g_is_editor_mode   = false;
    ctx.m_input_system->onKey(GLFW_KEY_E, 0, GLFW_PRESS, 0);
    restored->tick(0.25f);
    check(restored_door && restored_door->tryGetComponent(DoorComponent) &&
              restored_door->tryGetComponent(DoorComponent)->open() && !hitsDoor(),
          "Interaction did not move the ECS door and its rigid body");
    g_is_editor_mode = true;
    restored->tick(0.f);
    check(!restored_door->tryGetComponent(DoorComponent)->open() && hitsDoor(),
          "Exiting play did not restore the legacy door");

    const std::string first_url  = restored->getLevelResUrl();
    const std::string second_url = "asset/level/second.level.json";
    std::ofstream(root / second_url) << R"({
        "objects":[{"name":"Crate","definition":"door.object.json","instanced_components":[
            {"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":-6}}}}
        ]}]
    })";
    const std::string broken_url = "asset/level/broken.level.json";
    std::ofstream(root / broken_url) << R"({
        "objects":[{"name":"Crate","definition":"door.object.json"}],"triggers":[{"target":"Missing"}]
    })";
    restored->setAlternateLayer(true);
    const auto old_scene = restored->getPhysicsScene();
    for (const auto& url : {std::string {}, std::string {"missing.level.json"}, broken_url})
        check(!world->switchLevel(url) && world->getCurrentActiveLevel().lock() == restored &&
                  world->getCurrentActivePhysicsScene().lock() == old_scene.lock() && restored->isAlternateLayer() &&
                  restored_door->tryGetComponent(DoorComponent) && hitsDoor(),
              "Failed switch changed the active level, layer or physics");

    // Fail after activation, when the new physics scene and emitter IDs already exist.
    ctx.m_render_system = std::make_shared<RenderSystem>(ctx.m_asset_manager);
    auto& pending = ctx.m_render_system->getSwapContext().getLogicSwapData();
    pending.addTickParticleEmitter(ParticleEmitterIDAllocator::alloc());
    const auto next_id = ParticleEmitterIDAllocator::nextID();
    check(!world->switchLevel(second_url, "missing.global.json") &&
              world->getCurrentActiveLevel().lock() == restored && hitsDoor() && !hitsDoor(-6.f) &&
              world->getCurrentActivePhysicsScene().lock() == old_scene.lock() && restored->isAlternateLayer() &&
              ParticleEmitterIDAllocator::nextID() == next_id && pending.m_emitter_tick_request &&
              pending.m_emitter_tick_request->m_emitter_indices == std::vector<ParticleEmitterID> {next_id - 1},
          "Failed environment switch changed the previous physics or render state");
    const auto old_level = world->getCurrentActiveLevel();
    check(world->switchLevel(second_url) && old_scene.expired() && restored->getObjectIDs().empty() &&
              !restored_door->tryGetComponent(RigidBodyComponent) && !pending.m_emitter_tick_request &&
              ParticleEmitterIDAllocator::nextID() == 0,
          "Switch retained the old physics scene or entity data");
    restored.reset();
    check(old_level.expired(), "World cached an inactive level");
    // The first rigid body in both physics scenes can receive the same scene-local ID.
    world->tick(0.f);
    auto second = world->getCurrentActiveLevel().lock();
    check(second && second->getLevelResUrl() == second_url && second->getObjectIDs().size() == 1 &&
              second->getCurrentActiveCharacter().expired() && !second->isAlternateLayer() &&
              second->interactions().size() == 0 && hitsDoor(-6.f) && !hitsDoor(),
          "Switch lost the new body or leaked state from the previous level");
    Json first_file, second_file;
    check(world->saveCurrentLevel() && ctx.m_asset_manager->loadJson(first_url, first_file) && first_file == saved &&
              ctx.m_asset_manager->loadJson(second_url, second_file) &&
              second_file["objects"][0]["name"].string_value() == "Crate" && second_file["generated_instances"].is_null(),
          "Saving after a switch wrote the wrong level");
    const auto second_scene = second->getPhysicsScene();
    second.reset();
    check(world->reloadCurrentLevel() && second_scene.expired() && hitsDoor(-6.f),
          "Reload after switching did not reload the selected level");
    const auto reloaded     = world->getCurrentActiveLevel();
    const auto active_scene = world->getCurrentActivePhysicsScene();
    check(world->switchLevel(first_url) && reloaded.expired() && active_scene.expired(),
          "Switch back retained the previous level or physics scene");
    world->tick(0.f);
    check(hitsDoor() && !hitsDoor(-6.f) && !world->getCurrentActiveLevel().lock()->getCurrentActiveCharacter().expired(),
          "Switch back did not restore the original character and collision geometry");

    RenderScene scene;
    auto&       meshes = scene.getMeshAssetIdAllocator();
    auto&       materials = scene.getMaterialAssetdAllocator();
    meshes.allocGuid({"triangle.obj"});
    scene.m_axis_mesh_ids[0] = meshes.allocGuid({"gizmo"});
    materials.allocGuid({"texture.png"});
    scene.clearForLevelReloading();
    size_t gizmo;
    check(meshes.getElementGuid({"gizmo"}, gizmo) && gizmo == scene.m_axis_mesh_ids[0] &&
              !meshes.hasElement({"triangle.obj"}) && !materials.hasElement({"texture.png"}),
          "Reload retained stale asset IDs or released an editor axis");

    ctx.m_particle_manager = std::make_shared<ParticleManager>();
    ObjectInstanceRes emitter;
    emitter.m_definition = "empty.object.json";
    emitter.m_instanced_components.emplace_back(
        Json::object {{"$typeName", "ParticleComponent"}, {"$context", Json::object {}}});
    const auto active = world->getCurrentActiveLevel().lock();
    checkObjectEdits(*active, root);
    checkPrefabEdits(*active, root);
    const auto entity = active->createObject(emitter);
    check(entity != k_invalid_gobject_id && pending.m_particle_submit_request &&
              pending.m_particle_submit_request->m_emitter_descs.size() == 1, "Emitter was not submitted");
    const auto emitter_id = pending.m_particle_submit_request->m_emitter_descs.front().id;
    pending.m_particle_submit_request.reset(); // Creation already consumed by the renderer.
    check(active->deleteGObjectByID(entity) && pending.m_particle_submit_request &&
              pending.m_particle_submit_request->m_removed == std::vector<ParticleEmitterID> {emitter_id},
          "Deleting an entity did not retire the corresponding emitter");
    // No RHI: staged geometry must survive both source changes and a failed replacement.
    const MeshSourceDesc source {ctx.m_asset_manager->getFullPath("triangle.obj").generic_string()};
    std::ofstream(root / "triangle.level.json") << R"({"objects":[{"definition":"empty.object.json","instanced_components":[
        {"$typeName":"MeshComponent","$context":{"mesh_res":{"sub_meshes":[{"obj_file_ref":"triangle.obj"}]}}}]}]})";
    std::ofstream(source.m_mesh_file) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    check(world->switchLevel("triangle.level.json"), "Valid OBJ failed preparation");
    const auto triangle = world->getCurrentActiveLevel().lock();
    std::ofstream(source.m_mesh_file) << "not a mesh\n";
    check(!world->reloadCurrentLevel() && world->getCurrentActiveLevel().lock() == triangle &&
              ctx.m_render_system->prepareMesh(source).getMaxCorner().x == 1.f,
          "Failed same-path reload lost the prepared geometry");
    std::ofstream(source.m_mesh_file) << "v 0 0 0\nv 7 0 0\nv 0 1 0\nf 1 2 3\n";
    check(world->reloadCurrentLevel(), "Valid same-path reload failed");
    fs::remove(source.m_mesh_file);
    check(ctx.m_render_system->prepareMesh(source).getMaxCorner().x == 7.f,
          "Reload reused stale bounds or deferred OBJ parsing until rendering");
    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    check(!ComponentMeta::find("TransformComponent"), "ECS metadata survived unregistration");
    fs::remove_all(root);
}
