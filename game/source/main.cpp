#include "game_ui.h"
#include "start_screen.h"
#include "runtime/function/input/input_system.h"
#include <iostream>
#include <cstdlib>

using namespace Piccolo;

static std::filesystem::path saveDirectory()
{
#ifdef _WIN32
    if (auto base = std::getenv("LOCALAPPDATA")) return std::filesystem::path(base) / "Narusaka" / "Saves";
#elif defined(__APPLE__)
    if (auto home = std::getenv("HOME")) return std::filesystem::path(home) / "Library/Application Support/Narusaka/Saves";
#else
    if (auto base = std::getenv("XDG_DATA_HOME")) return std::filesystem::path(base) / "Narusaka/Saves";
    if (auto home = std::getenv("HOME")) return std::filesystem::path(home) / ".local/share/Narusaka/Saves";
#endif
    return std::filesystem::current_path() / "Narusaka/Saves";
}

int main(int argc, char** argv)
{
    bool night = false, market = false, street = false;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--night") night = true;
        if (arg == "--market") market = true;
        if (arg == "--street") street = true;
    }
    auto config = std::filesystem::absolute(argv[0]).replace_extension(".ini");
    if (market)
        config.replace_filename(night ? "NarusakaMarketNight.ini" : "NarusakaMarket.ini");
    else if (night)
        config.replace_filename("NarusakaNight.ini");
    else if (street)
        config.replace_filename("NarusakaStreet.ini");
    if (!std::filesystem::exists(config))
    {
        std::cerr << "Missing " << config << '\n';
        return 1;
    }
    PiccoloEngine engine;
    Narusaka::PlayerUI ui;
    ui.onTitle = !street && !night && !market;
    g_is_editor_mode = false;
    engine.startEngine(config.string());
    auto& ctx = g_runtime_global_context;
    auto* window = ctx.m_window_system->getWindow();
    std::string title = market ? "Narusaka  /  Market" : (street || night) ? "Narusaka" : "Narusaka  /  Kitayama  0.0.1";
    if (night) title += "  /  Night    [L] Lights";
    ctx.m_window_system->setTitle(title.c_str());
    ctx.m_window_system->registerOnKeyFunc([window,&ui](int key, int, int action, int) {
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && !ui.game.ownsEscape())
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
    // Render only the title until confirmation: no world ticks, audio triggers or saves.
    while (ui.onTitle && !ctx.m_window_system->shouldClose())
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
        ui.game.attach(engine, saveDirectory());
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
