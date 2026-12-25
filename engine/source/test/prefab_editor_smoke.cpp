#include "editor/include/asset_reload.h"
#include "editor/source/prefab_draft.h"
#include "editor/source/story_editor_document.h"
#include "runtime/core/log/log_system.h"
#include "runtime/core/meta/reflection/reflection_register.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;
namespace
{
    void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
    Json parse(const char* text)
    {
        std::string error;
        auto value = Json::parse(text, error);
        require(error.empty(), "Bad fixture");
        return value;
    }
    struct Workspace
    {
        fs::path cwd = fs::current_path();
        fs::path root = fs::temp_directory_path() / ("prefab-studio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Workspace()
        {
            fs::create_directories(root / "asset");
            fs::create_directories(root / "project/asset");
            fs::current_path(root);
        }
        ~Workspace() { fs::current_path(cwd); std::error_code ec; fs::remove_all(root, ec); }
    };
}

int main()
{
    Workspace workspace;
    std::ofstream("test.ini") << "BinaryRootFolder=.\nAssetFolder=asset\n";
    auto& ctx = g_runtime_global_context;
    ctx.m_logger_system = std::make_shared<LogSystem>();
    ctx.m_config_manager = std::make_shared<ConfigManager>();
    ctx.m_config_manager->initialize(workspace.root / "test.ini");
    ctx.m_asset_manager = std::make_shared<AssetManager>();
    auto& assets = *ctx.m_asset_manager;
    Reflection::TypeMetaRegister::metaRegister();
    g_is_editor_mode = true;
    const std::string base = "asset/base.object.json", middle = "asset/variant.object.json", leaf = "asset/leaf.object.json";
    const auto original = parse(R"({"components":[{"$typeName":"TransformComponent","$context":{}},
        {"$typeName":"PointLightComponent","$context":{"flux":{"x":10,"y":20,"z":30},"author_note":"preserve"}},
        {"$typeName":"WorldLayerComponent","$context":{}}]})");
    auto deploy = [](const std::string& path, const Json& doc) {
        require(AssetManager::writeJson(path, doc.dump()) && AssetManager::writeJson(fs::path("project")/path, doc.dump()), "Cannot write fixture");
    };
    deploy(base, original);
    assets.refreshRegistry();
    const auto* identity = assets.registry().find(base);
    require(identity, "Base missing from registry");
    const std::string stableBase = "asset://" + identity->id;
    const auto overrides = parse(R"([{"$typeName":"PointLightComponent","$edit":[{"path":["cast_shadows"],"value":false}]},
        {"$typeName":"WorldLayerComponent","$remove":true}])");
    const Json variant = Json::object {{"parent", stableBase}, {"components", overrides}};
    const Json child = Json::object {{"parent", middle}, {"components", Json::array {}}, {"custom", "keep"}};
    deploy(middle, variant); deploy(leaf, child); assets.refreshRegistry();
    {
        Level level;
        ObjectInstanceRes instance;
        instance.m_name = "street lamp"; instance.m_definition = leaf;
        instance.m_instanced_components = parse(R"([{"$typeName":"TransformComponent","$context":{"transform":{"position":{"x":77}}}}])").array_items();
        const auto id = level.createObject(instance);
        const auto object = level.getGObjectByID(id).lock();
        require(object && !object->hasComponent("WorldLayerComponent"), "Inherited suppression was lost through the grandchild");
        auto* light = object->tryGetComponent(PointLightComponent);
        require(light && !light->m_cast_shadows && light->m_flux == Vector3(10,20,30), "Sparse variant edit did not inherit other fields");
        light->m_flux.x = 44; light->m_flux.z = 99;
        const auto patch = object->componentOverride("PointLightComponent");
        const auto& fields = patch["$edit"].array_items();
        const auto field = std::find_if(fields.begin(), fields.end(), [](const Json& item) { return item["path"] == Json::array {"flux", "x"}; });
        require(field != fields.end(), "Live light edit is not represented by field path");
        Json parent;
        std::string error;
        require(loadPrefab(assets, middle, parent, error), "Cannot resolve parent");
        const auto selected = Json::object {{"$typeName", "PointLightComponent"}, {"$edit", Json::array {*field}}};
        bool rejectedPlacement = false;
        try { PrefabDraft::promote(child, parent, object->componentOverride("TransformComponent")); }
        catch (const SerializationError&) { rejectedPlacement = true; }
        require(rejectedPlacement, "Promoting placement from an instance was allowed");
        auto bad = PrefabDraft::set(parent, "TransformComponent", {});
        bool rejectedLayout = false;
        try { validatePrefab(bad); } catch (const SerializationError&) { rejectedLayout = true; }
        require(rejectedLayout, "Prefab validation allowed a light without a transform");
        StoryDocument doc {StoryDocument::Kind::Prefab};
        Json draft;
        require(doc.load(leaf, draft, error), "Cannot open prefab");
        draft = PrefabDraft::promote(draft, parent, selected);
        require(draft["parent"] == middle && draft["custom"] == "keep" &&
                PrefabDraft::component(draft,"PointLightComponent")["$edit"].array_items().size() == 1 &&
                PrefabDraft::component(draft, "TransformComponent").is_null(), "Promotion flattened the definition or exported scene placement");
        auto projection = composePrefab(draft, parent);
        const auto& fieldsAfter = PrefabDraft::component(projection, "PointLightComponent")["$context"];
        require(fieldsAfter["flux"]["x"] == 44 && fieldsAfter["flux"]["z"] == 30 && fieldsAfter["author_note"] == "preserve",
                "Promotion changed an unselected or opaque field");
        require(doc.publish(draft, error), "Cannot publish child");
        Json live, source;
        require(assets.loadJson(leaf, live) && assets.loadJson((workspace.root / "project" / leaf).string(), source) && live == draft && live == source,
                "Published source and deployment differ");
        require(reloadSceneAssets(level, {leaf}).empty(), "Cannot reload promoted override");
        require(object->tryGetComponent(TransformComponent)->getPosition().x == 77 &&
                object->tryGetComponent(PointLightComponent)->m_flux.z == 99, "Refresh lost scene-local placement or an unselected edit");
        const auto remaining = object->componentOverride("PointLightComponent");
        require(remaining["$edit"].array_items().size() == 1 && remaining["$edit"].array_items().front()["path"] == Json::array {"flux","z"},
                "Promoted field still blocks subsequent inheritance");
        const auto full = parse(R"({"$typeName":"PointLightComponent","$context":{"flux":{"x":4,"y":71,"z":8}}})");
        deploy(base, PrefabDraft::set(original, "PointLightComponent", full));
        require(reloadSceneAssets(level, {base}).empty() && object->tryGetComponent(PointLightComponent)->m_flux == Vector3(44,71,99) &&
                !object->tryGetComponent(PointLightComponent)->m_cast_shadows, "Grandparent reload did not cross stable references or retain layered overrides");
        require(AssetManager::writeJson(leaf, "{\"external\":true}") && !doc.publish(child, error) && assets.loadJson(leaf, live) && live["external"] == true &&
                assets.loadJson((workspace.root / "project" / leaf).string(), source) && source == draft, "Conflict partially overwrote a document copy");
        deploy(leaf, child);
        const auto cycle = Json::object {{"parent", leaf}, {"components", Json::array {}}};
        deploy(base, cycle);
        require(!loadPrefab(assets, leaf, live, error) && error.find("cycle") != std::string::npos && !reloadSceneAssets(level, {base}).empty() &&
                object->tryGetComponent(PointLightComponent)->m_flux == Vector3(44,71,99), "Cycle changed a live object or was accepted");
    }
    ctx.shutdownSystems();
    Reflection::TypeMetaRegister::metaUnregister();
    return 0;
}
