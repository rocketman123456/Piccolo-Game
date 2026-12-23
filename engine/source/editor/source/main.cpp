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
    engine.startEngine(config.generic_string());
    editor.initialize(&engine);
#ifdef PICCOLO_GAME_RUNTIME
    Shiomachi::GameRuntime game;
    game.attach(engine);
#endif
    engine.initialize();
    editor.run();
    editor.clear();
    engine.clear();
    engine.shutdownEngine();
    return 0;
}
