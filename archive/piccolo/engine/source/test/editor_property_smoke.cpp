#include "editor/include/property_edit.h"
#include "editor/include/property_panel.h"
#include "editor/source/rule_graph.h"
#include "editor/include/asset_picker.h"
#include "runtime/function/particle/particle_manager.h"
#include "editor/include/editor_file_service.h"
#include "editor/include/scene_history.h"
#include "editor/include/asset_reload.h"
#include "runtime/core/log/log_system.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/component/behavior/behavior_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/res_type/data/mesh_data.h"
#include <chrono>
#include <fstream>
#include <imgui_internal.h>
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"

#include <stdexcept>

using namespace Piccolo;

namespace
{
    void check(bool ok, const char* message)
    {
        if (!ok)
            throw std::runtime_error(message);
    }

    // Populate the real registry without loading camera or mesh rendering resources.
    struct PropertyLevel : Level
    {
        entt::registry& entities() { return *m_registry; }

        entt::entity addObject()
        {
            auto entity = m_registry->create();
            auto object = std::make_shared<GObject>(m_registry, entity);
            m_registry->emplace<ObjectRecord>(entity, object->getID(), object);
            return entity;
        }
    };

    void lights()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& light = level.entities().emplace<PointLightComponent>(entity);
        GObjectID id = entt::to_integral(entity);
        std::string error;
        const Vector3 start = light.m_flux, mid {5, 10, 20}, end {40, 10, 20};
        PropertyEdit drag {"PointLightComponent", {{"m_flux"}}, start, mid};
        PropertyEdit toggle {"PointLightComponent", {{"m_cast_shadows"}}, true, false};
        check(!drag.merge(toggle) && drag.merge({"PointLightComponent", {{"m_flux"}}, mid, end}),
              "A flux drag may merge only with edits to the same field");
        check(toggle.apply(level, id, true, error) && !light.m_cast_shadows && drag.apply(level, id, true, error) &&
                  light.m_flux == end && drag.apply(level, id, false, error) && light.m_flux == start &&
                  !light.m_cast_shadows,
              "Flux undo must restore the first RGB value without reverting shadows");
        PropertyEdit invalid {"PointLightComponent", {{"m_flux"}}, start, Vector3 {-1, 0, 3}};
        check(!invalid.apply(level, id, true, error) && light.m_flux == start && !error.empty(),
              "Rejected RGB edit leaked a partial value into the light");
        check(drag.merge({"PointLightComponent", {{"m_flux"}}, end, start}) && drag.empty(),
              "Returning to the initial flux should cancel the edit");
        PropertyEdit wrong {"PointLightComponent", {{"m_flux"}}, 0.f, 2.f};
        check(!wrong.apply(level, id, true, error) && !error.empty() && light.m_flux == start,
              "A scalar edit must not overwrite a vector");
        level.entities().destroy(entity);
        auto replacement = level.addObject();
        auto& other = level.entities().emplace<PointLightComponent>(replacement);
        check(!toggle.apply(level, id, true, error) && other.m_cast_shadows,
              "A stale ID must not change an object in a recycled entity slot");
        id = entt::to_integral(replacement);
        check(toggle.apply(level, id, true, error) && !other.m_cast_shadows,
              "Rebinding an object must also rebind its property edits");
    }

    void camera()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& camera = level.entities().emplace<CameraComponent>(entity);
        auto field = Reflection::TypeMeta::newMetaFromName("CameraComponent").getFieldByName("m_camera_res");
        auto& parameter = static_cast<CameraComponentRes*>(field.get(&camera))->m_parameter;
        GObjectID id = entt::to_integral(entity);
        std::string error;
        PropertyEdit fov {"CameraComponent",
                          {{"m_camera_res"}, {"m_parameter", -1, "ThirdPersonCameraParameter"},
                           {"", 0, "CameraParameter"}, {"m_fov"}},
                          55.f, 75.f};
        check(!fov.apply(level, id, true, error) && !error.empty(), "Replay followed a null camera pointer");
        parameter = PICCOLO_REFLECTION_NEW(ThirdPersonCameraParameter);
        check(fov.apply(level, id, true, error) && camera.getFOVx() == 75.f &&
                  fov.apply(level, id, false, error) && camera.getFOVx() == 55.f,
              "Replay did not reach the inherited FOV inside a camera parameter");
        PICCOLO_REFLECTION_DELETE(parameter);
        parameter = PICCOLO_REFLECTION_NEW(FirstPersonCameraParameter);
        const float original = camera.getFOVx();
        check(!fov.apply(level, id, true, error) && camera.getFOVx() == original,
              "A new camera mode must not receive a previous mode's inherited property edit");
    }

    void behaviorGraph()
    {
        using namespace RuleGraph;
        const auto presets = BehaviorRegistry::instance().presets();
        const Json flag = presets["when"]["flag"], layer = presets["when"]["layer"],
                   set = presets["actions"]["set_flag"], wait = presets["actions"]["wait"];
        const Json selector = Json::object{{"event","inspect"},{"target","door"}};
        const Json first = Json::object{{"on",selector},{"when",Json::array{flag,layer}},
                                        {"actions",Json::array{set,wait,set}},{"metadata",17}};
        const Json second = Json::object{{"on",Json::object{{"event","opening"}}},{"actions",Json::array{set}}};
        Json rules = Json::array{first,second};
        const Json initial = rules;
        check(!reconnect(rules,{1,Kind::Action,0},{0,Kind::Action,0}) && rules == initial,
              "Moving a rule's only action must not leave an invalid rule behind");
        check(!reconnect(rules,{0,Kind::Action,1},{0,Kind::Condition,0}) &&
              !reconnect(rules,{0,Kind::Condition,1},{1,Kind::Action,0}) && rules == initial,
              "Rewiring must not place an action before a condition");
        check(reconnect(rules,{0,Kind::Action,0},{0,Kind::Action,1}) && rules[0]["actions"][0] == wait &&
              rules[0]["metadata"] == 17, "Forward splice did not preserve the wait or rule metadata");
        check(reconnect(rules,{0,Kind::Action,0},{1,Kind::Event,0}) && rules[1]["actions"][0] == wait &&
              rules[0]["actions"].array_items() == Json::array{set,set} && rules[1]["actions"][1] == set &&
              BehaviorRegistry::instance().validate(rules).empty(), "Cross-rule link failed to move exactly one action");
        const BehaviorEvent event{"inspect","","door"};
        check(trace(first,{"inspect","","other"},{},false).status == Status::NoMatch &&
              trace(first,event,{},false).status == Status::Blocked && trace(first,event,{},false).visited == 2,
              "Preview ignored selector filtering or continued past a failed condition");
        const auto result = trace(first,event,{{"enabled",true}},false);
        check(result.status == Status::Waiting && result.visited == 5, "Preview continued beyond a positive wait");
        const Json ext = Json::object{{"on",selector},{"actions",Json::array{presets["actions"]["play_clip"],set}}};
        check(trace(ext,event,{},false).status == Status::External && trace(ext,event,{},false).visited == 2,
              "An external action must not be reported as successful without executing it");
    }

    void inspector()
    {
        PropertyLevel level;
        const auto entity = level.addObject();
        GObjectID id = entt::to_integral(entity);
        auto object = level.getGObjectByID(id).lock();
        auto& lua = level.entities().emplace<LuaComponent>(entity);
        auto& audio = level.entities().emplace<AudioSourceComponent>(entity);
        auto& behavior = level.entities().emplace<BehaviourComponent>(entity);
        SceneHistory history;
        std::string error;
        PropertyEdit badVolume {"AudioSourceComponent", {{"m_volume"}}, 1.f, 1.5f};
        check(!badVolume.apply(level, id, true, error) && Serializer::write(audio)["volume"] == 1,
              "A rejected audio edit changed the authored volume");
        LuaComponent::set<float>(object, "AudioSourceComponent.m_volume", 0.5f);
        LuaComponent::set<float>(object, "AudioSourceComponent.m_volume", -2.f);
        check(Serializer::write(audio)["volume"] == 0.5, "Script bypassed the reflected volume range");
        EditorFileService files;
        PropertyWidgets widgets;
        widgets.add("Slider", [](const char* label, PropertyEdit::Value& value, const Reflection::FieldDescriptor& spec) {
            if (!ImGui::Button("Reset to minimum"))
                return false;
            value = *spec.min;
            return true;
        });
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {960, 720};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefault();
        auto frame = [&] {
            ImGui::NewFrame();
            ImGui::SetNextWindowSize({640, 620});
            ImGui::Begin("Inspector");
            drawComponentFields(*object, "LuaComponent", level, history, files, error);
            drawComponentFields(*object, "AudioSourceComponent", level, history, files, error, &widgets);
            drawComponentFields(*object, "BehaviourComponent", level, history, files, error);
            ImGui::End();
            ImGui::Render();
        };
        frame();
        frame();
        auto* window = ImGui::FindWindowByName("Inspector");
        ImGui::ActivateItemByID(ImHashStr("##value", 0, window->GetID("m_lua_script")));
        frame();
        io.AddInputCharactersUTF8("value = 7");
        frame();
        ImGui::ClearActiveID();
        history.finish();
        check(Serializer::write(lua)["lua_script"] == "value = 7" && history.cursor() == 1 &&
                  history.replay(level, false, id, error) && Serializer::write(lua)["lua_script"] == "" &&
                  history.replay(level, true, id, error) && Serializer::write(lua)["lua_script"] == "value = 7",
              "Editing a string through Inspector lost its value or undo history");
        ImGui::ActivateItemByID(ImHashStr("Reset to minimum", 0, window->GetID("m_volume")));
        frame();
        check(Serializer::write(audio)["volume"] == 0 && history.replay(level, false, id, error) &&
                  Serializer::write(audio)["volume"] == 0.5, "Project widget did not share the native undo path");
        ImGui::ActivateItemByID(ImHashStr("Add rule", 0, window->GetID("m_rules")));
        frame();
        const auto rules = Serializer::write(behavior)["rules"];
        check(rules[0]["on"]["event"] == "inspect" && rules[0]["actions"][0]["type"] == "set_flag" &&
                  history.replay(level, false, id, error) && Serializer::write(behavior)["rules"].array_items().empty(),
              "Inspector rule creation did not undo as one edit");
        PropertyEdit badRule {"BehaviourComponent", {{"m_rules"}}, Json(Json::array {}), Json(Json::array {Json::object {}})};
        check(!badRule.apply(level, id, true, error) && Serializer::write(behavior)["rules"].array_items().empty(),
              "Invalid event selector replaced a valid rule list");
        // Open the real editor from a child of an existing popup, then author
        // a rule through its nested graph popup (no native window/backend).
        ImGuiID graphButton = 0;
        auto nested = [&](bool open) {
            ImGui::NewFrame();
            ImGui::Begin("Graph host");
            if (open) ImGui::OpenPopup("Component popup");
            ImGui::SetNextWindowSize({600,400});
            if (ImGui::BeginPopup("Component popup"))
            {
                ImGui::BeginChild("Property child");
                graphButton = ImHashStr("Behavior graph...",0,ImGui::GetID("m_rules"));
                drawComponentFields(*object,"BehaviourComponent",level,history,files,error);
                ImGui::EndChild();
                ImGui::EndPopup();
            }
            ImGui::End();
            ImGui::Render();
        };
        nested(true); nested(false);
        ImGui::ActivateItemByID(graphButton);
        nested(false); nested(false);
        auto& popups = ImGui::GetCurrentContext()->OpenPopupStack;
        check(popups.Size == 2 && popups.back().Window, "Graph could not open from a nested property popup");
        ImGui::ActivateItemByID(popups.back().Window->GetID("Add event rule"));
        nested(false);
        check(Serializer::write(behavior)["rules"][0]["on"]["event"] == "inspect" &&
              history.replay(level,false,id,error) && Serializer::write(behavior)["rules"].array_items().empty(),
              "Nested graph edit did not pass through property history");
        ImGui::DestroyContext();
    }

    void reload()
    {
        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() /
            ("property-reload-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(root / "asset");
        std::ofstream(root / "test.ini") << "BinaryRootFolder=.\nAssetFolder=asset\n";
        auto& ctx = g_runtime_global_context;
        ctx.m_logger_system = std::make_shared<LogSystem>();
        ctx.m_config_manager = std::make_shared<ConfigManager>();
        ctx.m_config_manager->initialize(root / "test.ini");
        ctx.m_asset_manager = std::make_shared<AssetManager>();
        ctx.m_file_system = std::make_shared<FileSystem>();
        ctx.m_render_system = std::make_shared<RenderSystem>(ctx.m_asset_manager);
        ctx.m_particle_manager = std::make_shared<ParticleManager>();
        Level level;
        SceneHistory history;
        MeshData data;
        data.vertex_buffer.resize(3);
        data.vertex_buffer[1].px = 1;
        data.vertex_buffer[2].py = 1;
        data.index_buffer = {0, 1, 2};
        const std::string model = "asset/test.mesh.json", material = "asset/new.material.json";
        check(ctx.m_asset_manager->saveAsset(data, model), "Cannot write mesh");
        std::ofstream(root / material) << R"({"unlit_blend":true})";
        ObjectInstanceRes instance;
        instance.m_definition = "asset/test.object.json";
        std::ofstream(root / instance.m_definition) << R"({"components":[
            {"$typeName":"TransformComponent","$context":{}},
            {"$typeName":"ParticleComponent","$context":{}},
            {"$typeName":"MotorComponent","$context":{"motor_res":{"controller_config":{
                "$typeName":"PhysicsControllerConfig","$context":{"capsule_shape":{"radius":0.25}}}}}},
            {"$typeName":"MeshComponent","$context":{"mesh_res":{"sub_meshes":[{"obj_file_ref":"asset/test.mesh.json"}]}}}
        ]})";
        auto id = level.createObject(instance);
        auto object = level.getGObjectByID(id).lock();
        check(bool(object), "Cannot instantiate test mesh");
        auto* mesh = object->tryGetComponent(MeshComponent);
        auto& queue = ctx.m_render_system->getSwapContext().getLogicSwapData().m_game_object_resource_desc;
        auto blended = [&] {
            queue.reset();
            mesh->tick(0);
            check(queue && !queue->isEmpty(), "No replacement was submitted to the renderer");
            return queue->getNextProcessObject().parts()->front().m_material_desc.m_unlit_blend;
        };
        check(!blended(), "Unexpected initial material");
        PropertyEdit edit {"MeshComponent", {{"m_mesh_res"}, {"m_sub_meshes", 0}, {"m_material"}}, std::string(), material};
        std::string error;
        auto& emitters = ctx.m_render_system->getSwapContext().getLogicSwapData().m_particle_submit_request;
        const Vector4 tint {1, .25f, .5f, 1};
        PropertyEdit color {"ParticleComponent", {{"m_particle_res"}, {"m_color"}}, Vector4 {}, tint};
        check(color.apply(level, id, true, error) && emitters && emitters->m_emitter_descs.size() == 1 &&
                  emitters->m_emitter_descs.front().desc.m_color == tint && color.apply(level, id, false, error) &&
                  emitters->m_emitter_descs.size() == 1 && emitters->m_emitter_descs.front().desc.m_color == Vector4 {},
              "Editing a pending emitter duplicated its GPU submission or lost the color");
        PropertyEdit radius {"MotorComponent", {{"m_motor_res"}, {"m_controller_config", -1, "PhysicsControllerConfig"},
                                             {"m_capsule_shape"}, {"m_radius"}}, .25f, .75f};
        const auto liveRadius = [&] {
            const auto* shape = object->tryGetComponent(MotorComponent)->collisionShape();
            return static_cast<const Capsule*>(shape->m_geometry.getPtr())->m_radius;
        };
        check(radius.apply(level, id, true, error) && liveRadius() == .75f &&
                  radius.apply(level, id, false, error) && liveRadius() == .25f, "Controller used a stale collider after undo");
        radius.after = -1.f;
        check(!radius.apply(level, id, true, error) && liveRadius() == .25f, "Invalid capsule destroyed live controller");
        EditorFileService files;
        files.buildEngineFileTree();
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {960, 720};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefault();
        auto picker = [&] {
            ImGui::NewFrame();
            ImGui::SetNextWindowSize({560, 440});
            ImGui::Begin("Select material");
            ImGui::LogToBuffer();
            drawAssetPicker(files.registry(), "Material", "");
            const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            ImGui::End();
            ImGui::Render();
            return text;
        };
        picker();
        picker();
        ImGui::ActivateItemByID(ImGui::FindWindowByName("Select material")->GetID("##asset"));
        picker();
        const auto visible = picker();
        check(visible.find(material) != std::string::npos && visible.find(model) == std::string::npos,
              "Material picker offered a mesh or omitted a material");
        ImGui::DestroyContext();
        PropertyEdit wrongType = edit;
        wrongType.after = model;
        check(!wrongType.apply(level, id, true, error) && mesh->resource().m_sub_meshes.front().m_material.empty(),
              "A mesh resource was accepted as a material");
        check(edit.apply(level, id, true, error) && blended(), "Material edit did not update render data");
        history.record(history.target(id), "Material", 0, edit);
        check(history.replay(level, false, id, error) && !blended(), "Undo did not refresh material bindings");
        std::ofstream(root / material) << "{";
        check(!history.replay(level, true, id, error) && history.cursor() == 0 &&
                  mesh->resource().m_sub_meshes.front().m_material.empty(), "Broken material advanced the redo cursor");
        std::ofstream(root / material) << R"({"unlit_blend":true})";
        check(history.replay(level, true, id, error) && blended(), "Restoring a material did not unblock redo");
        std::ofstream(root / material) << R"({"base_colour_texture_file":"asset/not_here.png"})";
        check(!reloadSceneAssets(level, {material}).empty(), "Missing texture was accepted on material refresh");
        queue.reset();
        mesh->tick(0);
        check(!queue, "Failed material refresh published partial render state");
        std::ofstream(root / material) << R"({"unlit_blend":false})";
        check(reloadSceneAssets(level, {material}).empty() && !blended(), "Same-path material retained stale state");
        const auto* indexedMaterial = files.registry().find(material);
        check(indexedMaterial, "Missing material in the registry");
        PropertyEdit stable = edit;
        stable.before = material;
        stable.after = "asset://" + indexedMaterial->id;
        check(stable.apply(level, id, true, error) && !blended(), "Cannot bind stable material reference");
        std::ofstream(root / material) << R"({"unlit_blend":true,"revision":2})";
        files.buildEngineFileTree();
        check(reloadSceneAssets(level, files.takeChangedAssets()).empty() && blended(),
              "Indexed change did not reach a stable resource reference");
        std::ofstream(root / material) << R"({"unlit_blend":false})";
        check(stable.apply(level, id, false, error) && !blended(), "Undo did not recover the old authored path");
        const std::string base = "asset/root.material.json", middle = "asset/mid.material.json";
        std::ofstream(root / base) << R"({"unlit_blend":false})";
        std::ofstream(root / middle) << Json(Json::object {{"template", base}, {"overrides", Json::object {}}}).dump();
        std::ofstream(root / material) << Json(Json::object {{"template", middle}, {"overrides", Json::object {}}}).dump();
        files.buildEngineFileTree();
        files.takeChangedAssets();
        check(stable.apply(level, id, true, error) && !blended(), "Cannot bind an inherited material by ID");
        std::ofstream(root / base) << R"({"unlit_blend":true})";
        files.buildEngineFileTree();
        check(reloadSceneAssets(level, files.takeChangedAssets()).empty() && blended(),
              "A change two material templates up did not refresh the live instance");
        check(stable.apply(level, id, false, error) && blended(), "Path and ID inherited different material values");
        std::ofstream(root / material) << R"({"unlit_blend":false})";
        check(reloadSceneAssets(level, {material}).empty() && !blended(), "Cannot detach a material from its template");
        const auto originalParts = Serializer::write(*mesh)["mesh_res"]["sub_meshes"];
        const auto append = [&](const std::string& path) {
            auto rows = originalParts.array_items();
            rows.emplace_back(Json::object {{"obj_file_ref", path}});
            return PropertyEdit {"MeshComponent", {{"m_mesh_res"}, {"m_sub_meshes"}}, originalParts, Json(std::move(rows))};
        };
        check(!append("asset/missing.obj").apply(level, id, true, error) && mesh->resource().m_sub_meshes.size() == 1,
              "Invalid part replaced the mesh array");
        const auto add = append(model);
        check(add.apply(level, id, true, error) && !blended() && queue->getNextProcessObject().parts()->size() == 2 &&
                  add.apply(level, id, false, error) && !blended() && queue->getNextProcessObject().parts()->size() == 1,
              "Part insertion or undo did not refresh the rendered mesh parts");
        check(!saveObjectDefinition(*object, "../outside", error) && saveObjectDefinition(*object, "copy", error) &&
                  !saveObjectDefinition(*object, "copy", error) && object->getDefinition() == instance.m_definition,
              "Save as prefab overwrote an asset, changed the original, or accepted an invalid name");
        ObjectInstanceRes copy;
        copy.m_definition = "asset/copy.object.json";
        auto cloned = level.getGObjectByID(level.createObject(copy)).lock();
        check(cloned && cloned->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front().m_material == material,
              "New prefab was not instantiable with its resolved material");
        const MeshSourceDesc source {ctx.m_asset_manager->getFullPath(model).generic_string()};
        data.vertex_buffer[1].px = 9;
        check(ctx.m_asset_manager->saveAsset(data, model) && reloadSceneAssets(level, {model}).empty() &&
                  ctx.m_render_system->prepareMesh(source).getMaxCorner().x == 9, "Same-path mesh retained stale bounds");
        data.index_buffer[2] = 8;
        check(ctx.m_asset_manager->saveAsset(data, model) && !reloadSceneAssets(level, {model}).empty() &&
                  ctx.m_render_system->prepareMesh(source).getMaxCorner().x == 9, "Invalid replacement destroyed active bounds");
        ctx.m_render_system.reset();
        ctx.shutdownSystems();
        fs::remove_all(root);
    }

    void subMeshes()
    {
        PropertyLevel level;
        auto entity = level.addObject();
        auto& mesh = level.entities().emplace<MeshComponent>(entity);
        auto field = Reflection::TypeMeta::newMetaFromName("MeshComponent").getFieldByName("m_mesh_res");
        auto& parts = static_cast<MeshComponentRes*>(field.get(&mesh))->m_sub_meshes;
        parts.resize(2);
        GObjectID id = entt::to_integral(entity);
        std::string error;
        Transform pose;
        pose.m_position.x = 7.f;
        PropertyEdit move {"MeshComponent", {{"m_mesh_res"}, {"m_sub_meshes", 1}, {"m_transform"}}, Transform {}, pose};
        auto other = move;
        other.path[1].index = 0;
        check(!move.merge(other), "Different array indices merged");
        check(move.apply(level, id, true, error) && parts[1].m_transform.m_position.x == 7.f &&
                  parts[0].m_transform.m_position.x == 0.f,
              "Edit selected the wrong sub-mesh");
        parts.reserve(parts.capacity() + 1);
        check(move.apply(level, id, false, error) && parts[1].m_transform.m_position.x == 0.f,
              "Undo used an address invalidated by array reallocation");
        parts.resize(1);
        check(!move.apply(level, id, true, error) && !error.empty() && parts[0].m_transform.m_position.x == 0.f,
              "Replay accepted a removed array element");
    }
} // namespace

int main()
{
    Reflection::TypeMetaRegister::metaRegister();
    lights();
    camera();
    subMeshes();
    behaviorGraph();
    inspector();
    reload();
    Reflection::TypeMetaRegister::metaUnregister();
}
