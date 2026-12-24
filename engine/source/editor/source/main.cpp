#include <filesystem>

#include "runtime/engine.h"

#include "editor/include/editor.h"

#ifdef PICCOLO_GAME_RUNTIME
#include "game_runtime.h"
#endif

int main(int argc, char** argv)
{
    const auto config = std::filesystem::path(argv[0]).parent_path() / "PiccoloEditor.ini";
    Piccolo::PiccoloEngine engine;
    Piccolo::PiccoloEditor editor;
    Piccolo::g_is_editor_mode = true;
    engine.startEngine(config.generic_string());
    const bool smoke = argc >= 2 && std::string(argv[1]) == "--smoke-test";
    const bool test_switch = smoke && argc == 4 && std::string(argv[2]) == "--switch-level";
    editor.initialize(&engine, smoke, test_switch ? argv[3] : "");
#ifdef PICCOLO_GAME_RUNTIME
    Shiomachi::GameRuntime game;
    game.attach(engine);
    editor.setGameOverlay([&](float x, float y, float w, float h) { return game.drawStory(x,y,w,h); });
#endif
    engine.initialize();
    editor.run();
    const bool passed = !smoke || editor.smokePassed();
    editor.clear();
    engine.clear();
    engine.shutdownEngine();
    return passed ? 0 : 2;
}
