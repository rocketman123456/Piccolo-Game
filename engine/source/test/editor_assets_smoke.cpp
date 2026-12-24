#include "editor/include/editor_file_service.h"
#include "runtime/core/log/log_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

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
    fs::remove(fixture.root / night);
    check(service.renderingProfileForLevel(night_level) == day, "Selected a missing rendering resource");
    context.shutdownSystems();
}
