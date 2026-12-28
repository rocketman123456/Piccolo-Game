#include <filesystem>
#include <cstdio>
#include "editor/include/editor_projects.h"

#include "runtime/engine.h"

#include "editor/include/editor.h"

#ifdef PICCOLO_GAME_RUNTIME
#include "editor_project.h"
#include "management_feature.h"
#endif

int main(int argc, char** argv)
{
    auto config = std::filesystem::absolute(argv[0]).parent_path() / "PiccoloEditor.ini";
    std::string requested;
    if (argc >= 2 && std::string(argv[1]) == "--project")
    {
        if (argc < 3 || !*argv[2]) return 1;
        requested = argv[2];
        argv += 2;
        argc -= 2;
    }
    Piccolo::PiccoloEngine engine;
    Piccolo::PiccoloEditor editor;
    Piccolo::g_is_editor_mode = true;
    const bool smoke = argc >= 2 && std::string(argv[1]) == "--smoke-test";
    const bool test_switch = smoke && argc == 4 && std::string(argv[2]) == "--switch-level";
    if (!Piccolo::editorProjects.initialize(config, requested, smoke))
    {
        std::fprintf(stderr, "无法打开项目：%s，请检查项目列表和启动配置。\n", requested.empty() ? "默认项目" : requested.c_str());
        return 1;
    }
    const bool test_project = smoke && argc == 4 && std::string(argv[2]) == "--switch-project";
    engine.startEngine(config.generic_string(), smoke);
    const int ui_arg = smoke ? 2 : 1;
    const bool open_ui = (argc == ui_arg + 1 || argc == ui_arg + 2) && std::string(argv[ui_arg]) == "--ui";
    std::string tool = open_ui ? "ui" : "";
#ifdef PICCOLO_GAME_RUNTIME
    if (argc == ui_arg + 1 && std::string(argv[ui_arg]) == "--items") tool = "items";
    if (argc == ui_arg + 1 && std::string(argv[ui_arg]) == "--rooms") tool = "building";
#endif
    editor.initialize(&engine, smoke, test_project ? std::string("project:") + argv[3] : test_switch ? argv[3] : "", tool,
                      tool == "building" ? "rooms" : open_ui && argc == ui_arg + 2 ? argv[ui_arg + 1] : "");
#ifdef PICCOLO_GAME_RUNTIME
    Narusaka::registerManagementFeature();
    Piccolo::EditorProject project(engine, editor);
#endif
    engine.initialize();
    editor.run();
    const bool passed = !smoke || editor.smokePassed();
    editor.clear();
    engine.clear();
    engine.shutdownEngine();
    return passed ? 0 : 2;
}
