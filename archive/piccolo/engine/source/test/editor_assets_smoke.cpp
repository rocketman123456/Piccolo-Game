#include "editor/include/editor_file_service.h"
#include "editor/include/asset_browser.h"
#include "runtime/core/log/log_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/function/story/story_asset.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <stdexcept>

using namespace Piccolo;
namespace fs = std::filesystem;

static void check(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

struct Fixture
{
    fs::path root = fs::temp_directory_path() /
                    ("piccolo-assets-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    Fixture() { check(fs::create_directory(root), "Could not create a temporary asset directory"); }
    ~Fixture()
    {
        std::error_code error;
        fs::remove_all(root, error);
    }
};

int main()
{
    Fixture           fixture;
    const auto        ini      = fixture.root / "editor.ini";
    const auto        settings = "BinaryRootFolder=.\nAssetFolder=asset/\n";
    const std::string day      = "asset/global/day.global.json";
    const std::string night    = "asset/global/night.global.json";
    std::ofstream(ini) << settings << "DefaultWorld=asset/world/day.world.json\nGlobalRenderingRes=" << day;
    auto& context            = g_runtime_global_context;
    context.m_logger_system  = std::make_shared<LogSystem>();
    context.m_asset_manager  = std::make_shared<AssetManager>();
    context.m_config_manager = std::make_shared<ConfigManager>();
    context.m_config_manager->initialize(ini);
    context.m_file_system = std::make_shared<FileSystem>();

    EditorFileService service;
    service.buildEngineFileTree();
    check(service.getEditorRootNode()->m_child_nodes.empty() && service.getFiles().empty(),
          "Missing asset folder should yield an empty index");
    check(service.renderingProfileForLevel("asset/level/night.level.json") == day,
          "Missing assets did not revert to the editor profile");

    const auto assets = fixture.root / "asset";
    for (const char* name : {"south", "north"})
    {
        const auto folder = assets / name / "doors";
        fs::create_directories(folder);
        std::ofstream(folder / "entry.object.json") << "{}";
    }
    std::ofstream(assets / "alpha.json") << "{}";
    std::ofstream(assets / "north" / "part.motor.component.json") << "{}";

    service.buildEngineFileTree();
    const auto& children = service.getEditorRootNode()->m_child_nodes;
    const auto& files    = service.getFiles();
    check(children.size() == 3 && children[0]->m_file_name == "north" && children[1]->m_file_name == "south" &&
              children[2]->m_file_name == "alpha.json",
          "Expected sorted folders before files");
    check(files.size() == 4 && files[0]->m_file_path == "asset/north/doors/entry.object.json" &&
              files[2]->m_file_path == "asset/south/doors/entry.object.json",
          "Equal filenames should retain separate relative paths");
    check(children[0]->m_child_nodes.at(0)->m_child_nodes.at(0) == files[0] &&
              children[1]->m_child_nodes.at(0)->m_child_nodes.at(0) == files[2],
          "Search entries should point to the corresponding tree leaves");
    check(files[0]->m_file_type == "object" && files[1]->m_file_type == "motor.component" &&
              files[3]->m_file_type == "json",
          "Incorrect asset type");

    fs::remove(assets / "alpha.json");
    std::ofstream(assets / "new.png");
    service.buildEngineFileTree();
    check(files.size() == 4 && files.back()->m_file_path == "asset/new.png", "Refresh left stale entries");

    for (const char* folder : {"world", "level", "global"})
        fs::create_directories(assets / folder);
    for (const char* level : {"day", "night", "alley", "unknown"})
        std::ofstream(assets / "level" / (std::string(level) + ".level.json")) << "{}";
    std::ofstream(fixture.root / day) << "{}";
    std::ofstream(fixture.root / night) << "{}";
    std::ofstream(assets / "world/day.world.json") << R"({"default_level_url":"asset/level/day.level.json"})";
    std::ofstream(assets / "world/night.world.json") << R"({
        "default_level_url":"asset/level/night.level.json",
        "level_urls":["asset/level/day.level.json","asset/level/alley.level.json"]
    })";
    std::ofstream(assets / "world/bad.world.json") << R"({"level_urls":false})";
    std::ofstream(fixture.root / "bad.ini")
        << settings << "DefaultWorld=asset/world/bad.world.json\nGlobalRenderingRes=" << night;
    const auto night_world = "DefaultWorld=asset/world/night.world.json\nGlobalRenderingRes=";
    // Invalid and foreign configurations must never supply a profile.
    std::ofstream(fixture.root / "imgui.ini") << settings << night_world << night;
    std::ofstream(fixture.root / "foreign.ini") << "BinaryRootFolder=asset\nAssetFolder=.\n" << night_world << night;
    std::ofstream(fixture.root / "other.ini") << "BinaryRootFolder=.\nAssetFolder=asset/north\n"
                                              << night_world << night;
    std::ofstream(fixture.root / "outside.json") << "{}";
    std::ofstream(fixture.root / "outside.ini") << settings << night_world << "asset/../outside.json";
    const auto night_level = "asset/level/night.level.json";
    check(service.renderingProfileForLevel(night_level) == day,
          "A layout, broken world or foreign configuration supplied a rendering profile");

    std::ofstream(fixture.root / "a-night.ini") << settings << night_world << night;
    std::ofstream(fixture.root / "z-night.ini") << settings << night_world << day;
    check(service.renderingProfileForLevel(night_level) == night &&
              service.renderingProfileForLevel("asset/level/./alley.level.json") == night,
          "Night world default or listed level did not use the first matching profile");
    check(service.renderingProfileForLevel("asset/level/day.level.json") == day &&
              service.renderingProfileForLevel("asset/level/unknown.level.json") == day &&
              context.m_config_manager->getGlobalRenderingResUrl() == day,
          "Editor world priority or unknown level fallback changed");
    std::ofstream(assets / "test.project.json") << R"({"component_presets":{"PointLightComponent":{"lamp":{"cast_shadows":false}}},"rendering_profiles":{
        "asset/level/day.level.json":"asset/global/night.global.json",
        "asset/level/night.level.json":"asset/../outside.json"}})";
    std::ofstream(ini) << "AssetFolder=asset/\r\nProjectSettings=asset/test.project.json\r\nBinaryRootFolder=.\r\n"
                       << "DefaultWorld=asset/world/day.world.json\r\nGlobalRenderingRes=" << day << "\r\n";
    context.m_config_manager->initialize(ini);
    service.buildEngineFileTree();
    check(service.componentPresets()["PointLightComponent"]["lamp"]["cast_shadows"] == false,
          "Missing project component preset");
    check(service.renderingProfileForLevel("asset/level/day.level.json") == night &&
              service.renderingProfileForLevel(night_level) == night,
          "Project profile did not override the INI or followed an out-of-project resource");
    fs::remove(fixture.root / night);
    check(service.renderingProfileForLevel(night_level) == day, "Selected a missing rendering resource");
    // Changes accumulate across scans; the consumer does not trigger a scan itself.
    service.buildEngineFileTree();
    service.takeChangedAssets();
    const std::string mesh = "asset/north/model.mesh_bind.json", material = "asset/north/model.material.json";
    const std::string texture = "asset/north/base.png", missing = "asset/north/missing.png";
    std::ofstream(fixture.root / mesh) << "{\"vertices\":[]}";
    std::ofstream(fixture.root / texture) << "test-image-content";
    std::ofstream(fixture.root / material) << Json(Json::object{{"maps", Json::array{texture, missing, texture}}}).dump();
    service.buildEngineFileTree();
    const auto& index = service.registry();
    const auto has = [](const auto& paths, const std::string& path) {
        return std::find(paths.begin(), paths.end(), path) != paths.end();
    };
    check(index.find(material) && index.find(material)->dependencies == AssetRegistry::Paths{texture, missing} &&
              index.find(material)->missing == AssetRegistry::Paths{missing} && index.users(texture) == AssetRegistry::Paths{material},
          "Nested asset links were duplicated, dropped, or not diagnosed");
    check(has(index.assetsOfType("Mesh"), mesh) && has(index.assetsOfType("Material"), material),
          "Picker categories did not include registered assets");
    std::string templateError;
    const auto templates = Json::parse(R"({"schema":{"skins":{"fields":[{"key":"appearance","required":true,
        "assets":["asset/north/{value}.material.json"]}]}}, "skins":{"hero":{"appearance":"model"}}})", templateError);
    std::vector<std::string> issues;
    checkStoryFiles(templates, issues);
    check(templateError.empty() && issues.empty(), "Project-defined resource template was not resolved");
    auto bad = templates.object_items();
    bad["skins"] = Json::object{{"hero", Json::object{{"appearance", "missing"}}}};
    checkStoryFiles(bad, issues);
    check(issues.size() == 1 && issues.front().find("skins/hero.appearance") != std::string::npos,
          "Missing resource did not identify its source row and field");
    check(has(index.assetsOfType("Texture"), texture), "Texture type filter missed a PNG");
    const auto table = Json::parse(R"({"schema":{"goods":{"fields":[{"type":"asset","asset_type":"Texture",
        "key":"icon"}]}},"goods":{"a":{"icon":"asset/north/base.png"},"b":{"icon":"asset/north/model.material.json"}}})", templateError);
    issues.clear();
    checkStoryFiles(table, issues);
    check(templateError.empty() && issues.size() == 1 && issues.front().find("goods/b.icon") != std::string::npos,
          "Table accepted the wrong asset type or rejected the valid texture");
    const auto id = index.find(texture)->id;
    const auto owner = "asset/by-id.json";
    std::ofstream(fixture.root / owner) << Json(Json::object{{"map", "asset://" + id}}).dump();
    service.buildEngineFileTree();
    service.takeChangedAssets();
    const std::string moved = "asset/south/renamed.png";
    fs::rename(fixture.root / texture, fixture.root / moved);
    service.buildEngineFileTree();
    check(!index.find(texture) && index.findById(id) && index.findById(id)->path == moved &&
              index.find(owner)->dependencies == AssetRegistry::Paths{moved} && index.find(owner)->missing.empty() &&
              has(index.find(material)->missing, texture) && has(index.users(texture), material),
          "Rename lost identity, unresolved path users, or stable-ID references");
    std::ofstream(fixture.root / moved, std::ios::app) << "-modified";
    service.buildEngineFileTree();
    const auto changed = service.takeChangedAssets();
    check(has(changed, texture) && has(changed, moved) && service.takeChangedAssets().empty(),
          "Multiple rescans lost changes or replayed consumed events");
    fs::remove(fixture.root / moved);
    service.buildEngineFileTree();
    check(!index.findById(id) && has(index.find(owner)->missing, "asset://" + id) && has(service.takeChangedAssets(), moved),
          "Deletion left a resolved reference or did not notify consumers");
    std::ofstream(fixture.root / moved) << "restored";
    service.buildEngineFileTree();
    check(index.findById(id) && index.findById(id)->path == moved && index.find(owner)->missing.empty() &&
              has(service.takeChangedAssets(), moved), "Restoration lost the asset ID or failed to heal missing references");
    const std::string duplicate = "asset/south/copy.png", relocated = "asset/north/relocated.png";
    fs::copy_file(fixture.root / moved, fixture.root / duplicate);
    service.buildEngineFileTree();
    const auto copy_id = index.find(duplicate)->id;
    std::string move_error;
    check(copy_id != id && !context.m_asset_manager->moveAsset(duplicate, moved, move_error) &&
              !context.m_asset_manager->moveAsset(duplicate, "asset/../escape.png", move_error) &&
              context.m_asset_manager->moveAsset(duplicate, relocated, move_error) &&
              index.findById(copy_id) && index.findById(copy_id)->path == relocated && index.findById(id)->path == moved,
          "Explicit move overwrote another asset, escaped the project, or confused equal-content copies");
    // Both kinds of edges are visible, but only an authored path should veto a move.
    const std::string moveOwner = "asset/move-owner.json";
    const std::string stable = "asset://" + copy_id;
    const std::string destination = "asset/south/final.png";
    Fixture project;
    auto& manager = *context.m_asset_manager;
    for (const auto& path : {fs::path("asset/north"), fs::path("asset/south")}) fs::create_directories(project.root / path);
    fs::copy_file(fixture.root / relocated, project.root / relocated);
    // Seed the project's identities just as a fresh deployment would be seeded from the project.
    for (const auto& file : fs::directory_iterator(fixture.root))
        if (file.path().filename().string().find(".asset-registry-") == 0) fs::copy_file(file.path(), project.root / file.path().filename());
    auto move = [&] { return manager.moveAsset(relocated, destination, move_error, project.root); };
    for (const auto& base : {fixture.root, project.root})
        std::ofstream(base / moveOwner) << Json(Json::object{{"legacy", relocated}, {"stable", stable}}).dump();
    service.buildEngineFileTree();
    check(index.pathUser(relocated) && *index.pathUser(relocated) == moveOwner && !move() &&
          fs::exists(project.root / relocated) && !fs::exists(fixture.root / destination), "Mixed ID/path links allowed a destructive move");
    std::ofstream(fixture.root / moveOwner) << Json(Json::object{{"stable", stable}}).dump();
    check(!move() && !fs::exists(project.root / destination), "Unpublished path reference in the project was ignored");
    std::ofstream(project.root / moveOwner) << Json(Json::object{{"stable", stable}}).dump();
    std::ofstream(project.root / destination) << "never overwrite";
    check(!move(), "Moved onto an occupied project destination");
    std::string untouched;
    std::getline(std::ifstream(project.root / destination), untouched);
    check(untouched == "never overwrite" && fs::exists(fixture.root / relocated), "Project destination was overwritten");
    fs::remove(project.root / destination);
    std::ofstream(project.root / relocated, std::ios::app) << "external";
    check(!move() && !fs::exists(fixture.root / destination), "Divergent project/deployed files were moved");
    fs::copy_file(fixture.root / relocated, project.root / relocated, fs::copy_options::overwrite_existing);
    check(!manager.moveAsset(relocated, destination, move_error, project.root, copy_id, "stale-fingerprint"),
          "An externally modified selection was moved");
    std::ofstream(project.root / "boot.ini") << "DefaultWorld=" << relocated << '\n';
    check(!move() && fs::exists(project.root / relocated), "Move broke a configuration reference");
    fs::remove(project.root / "boot.ini");
    check(move() && !fs::exists(project.root / relocated) && !fs::exists(fixture.root / relocated) &&
          fs::exists(project.root / destination) && fs::exists(fixture.root / destination) &&
          index.resolve(stable) && index.resolve(stable)->path == destination && index.find(moveOwner)->missing.empty(),
          "Mirrored move did not preserve both files and stable references");
    check(index.resolveTyped(stable, "Texture") == index.find(destination) && index.resolveTyped(stable, "png") &&
          !index.resolveTyped(stable, "Material") && !index.resolveTyped(relocated, "Texture"),
          "Typed drop did not follow a moved identity or accepted a stale or incompatible selection");
    AssetRegistry projectIndex;
    projectIndex.refresh(project.root, project.root / "asset", FileSystem{}.getFiles(project.root / "asset"));
    check(projectIndex.resolve(stable) && projectIndex.resolve(stable)->path == destination && projectIndex.find(moveOwner)->missing.empty(),
          "Project catalog did not persist the move independently of the deployment");

    // Use a real, uncompressed 2x1 TGA; red and blue must survive decoding, not just produce an icon.
    const unsigned char tga[] = {0,0,2,0,0,0,0,0,0,0,0,0,2,0,1,0,24,32, 0,0,255, 255,0,0};
    const std::string photo = "asset/photo.tga";
    std::ofstream(fixture.root / photo, std::ios::binary).write(reinterpret_cast<const char*>(tga), sizeof(tga));
    service.buildEngineFileTree();
    AssetBrowserState browser;
    const auto* preview = browser.thumbnail(*index.find(photo), fixture.root / photo, 1);
    check(preview && preview->width == 2 && preview->height == 1 && preview->rgba[0] == 255 &&
          preview->rgba[2] == 0 && preview->rgba[4] == 0 && preview->rgba[6] == 255, "Preview did not decode distinct source pixels");
    std::ofstream(fixture.root / photo) << "not an image";
    service.buildEngineFileTree();
    check(!browser.thumbnail(*index.find(photo), fixture.root / photo, 2), "Preview retained stale pixels after a broken replacement");
    AssetManager restarted;
    check(fs::equivalent(restarted.getFullPath("asset://" + id), fixture.root / moved) &&
              restarted.registry().takeChangedAssets().empty(), "Fresh runtime could not resolve persisted ID without editor scan");
    std::ofstream(fixture.root / material) << "{invalid json";
    service.buildEngineFileTree();
    check(!index.find(material)->error.empty() && index.find(material)->dependencies.empty() && index.users(texture).empty(),
          "Malformed replacement retained stale dependencies");
    context.shutdownSystems();
}
