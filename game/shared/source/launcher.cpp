#include "launcher.h"
#include "start_screen.h"
#include "runtime/function/input/input_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <iostream>
#include <cstdlib>

using namespace Piccolo;

static std::filesystem::path saveDirectory(const char* folder)
{
    auto root = std::filesystem::current_path();
#ifdef _WIN32
    if (auto base = std::getenv("LOCALAPPDATA")) root = base;
#elif defined(__APPLE__)
    if (auto home = std::getenv("HOME")) root = std::filesystem::path(home) / "Library/Application Support";
#else
    if (auto base = std::getenv("XDG_DATA_HOME")) root = base;
    else if (auto home = std::getenv("HOME")) root = std::filesystem::path(home) / ".local/share";
#endif
    return root / folder / "Saves";
}

int Narusaka::runGame(const Launch& launch)
{
    const auto& config = launch.config;
    if (!std::filesystem::exists(config))
    {
        std::cerr << "Missing " << config << '\n';
        return 1;
    }
    if (launch.registerFeatures) launch.registerFeatures();
    PiccoloEngine engine;
    Narusaka::PlayerUI ui;
    ui.title = launch.title;
    g_is_editor_mode = false;
    engine.startEngine(config.string());
    auto& ctx = g_runtime_global_context;
    auto* window = ctx.m_window_system->getWindow();
    ctx.m_window_system->setTitle(launch.window.c_str());
    ctx.m_window_system->registerOnKeyFunc([window,&ui](int key, int, int action, int) {
        if (!ui.title && key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ui.game.ownsEscape())
            glfwSetWindowShouldClose(window, GLFW_TRUE);
    });
    auto resize = [](GLFWwindow*, int width, int height) {
        if (width > 0 && height > 0)
            g_runtime_global_context.m_render_system->updateEngineContentViewport(0, 0, width, height);
    };
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    resize(window, width, height);
    glfwSetFramebufferSizeCallback(window, resize);
    ui.initialize({ctx.m_window_system, ctx.m_render_system});
    if (!Controls::loadBindings(ctx.m_asset_manager->getFullPath("asset")))
    {
        std::cerr << "Missing or invalid asset/ui/input-bindings.json\n";
        engine.clear();
        engine.shutdownEngine();
        return 1;
    }
    // Render only the title until confirmation: no world ticks, audio triggers or saves.
    while (ui.title && !ctx.m_window_system->shouldClose())
    {
        glfwWaitEventsTimeout(1.0 / 60.0);
        if (ctx.m_window_system->shouldClose()) break;
        if (ctx.m_window_system->getFocusMode()) ctx.m_window_system->setFocusMode(false);
        ctx.m_render_system->tick(1.f / 60.f);
    }
    bool loaded = true;
    if (!ctx.m_window_system->shouldClose())
    {
        ctx.m_input_system->resetGameCommand();
        ui.game.attach(engine, saveDirectory(launch.saveFolder));
        ctx.m_window_system->setFocusMode(true);
        engine.initialize();
        engine.run();
        ui.game.checkpoint();
        loaded = !ctx.m_world_manager->getCurrentActiveLevel().expired();
    }
    engine.clear();
    engine.shutdownEngine();
    return loaded ? 0 : 2;
}
