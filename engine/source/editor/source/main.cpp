#include <filesystem>

#include "runtime/engine.h"

#include "editor/include/editor.h"

#ifdef PICCOLO_GAME_RUNTIME
#include "editor_project.h"
#endif

int main(int argc, char** argv)
{
    const auto config = std::filesystem::path(argv[0]).parent_path() / "PiccoloEditor.ini";
    Piccolo::PiccoloEngine engine;
    Piccolo::PiccoloEditor editor;
    Piccolo::g_is_editor_mode = true;
    const bool smoke = argc >= 2 && std::string(argv[1]) == "--smoke-test";
    const bool test_switch = smoke && argc == 4 && std::string(argv[2]) == "--switch-level";
    engine.startEngine(config.generic_string(), test_switch);
    const int ui_arg = smoke ? 2 : 1;
    const bool open_ui = (argc == ui_arg + 1 || argc == ui_arg + 2) && std::string(argv[ui_arg]) == "--ui";
    std::string tool = open_ui ? "ui" : "";
#ifdef PICCOLO_GAME_RUNTIME
    if (argc == ui_arg + 1 && std::string(argv[ui_arg]) == "--items") tool = "items";
    if (argc == ui_arg + 1 && std::string(argv[ui_arg]) == "--rooms") tool = "building";
#endif
    editor.initialize(&engine, smoke, test_switch ? argv[3] : "", tool,
                      tool == "building" ? "rooms" : open_ui && argc == ui_arg + 2 ? argv[ui_arg + 1] : "");
#ifdef PICCOLO_GAME_RUNTIME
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
