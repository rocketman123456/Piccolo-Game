#include "runtime/engine.h"
#include <algorithm>

#include "runtime/core/base/macro.h"
#include "runtime/core/meta/reflection/reflection_register.h"

#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/particle/particle_manager.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/render/debugdraw/debug_draw_manager.h"

namespace Piccolo
{
    bool                            g_is_editor_mode {false};
    std::unordered_set<std::string> g_editor_tick_component_types {};

    void PiccoloEngine::startEngine(const std::string& config_file_path, bool hidden)
    {
        Reflection::TypeMetaRegister::metaRegister();

        g_runtime_global_context.startSystems(config_file_path, hidden);

        LOG_INFO("engine start");
    }

    void PiccoloEngine::shutdownEngine()
    {
        LOG_INFO("engine shutdown");

        g_runtime_global_context.shutdownSystems();

        Reflection::TypeMetaRegister::metaUnregister();
    }

    void PiccoloEngine::initialize() { m_last_tick_time_point = std::chrono::steady_clock::now(); }
    void PiccoloEngine::clear() { m_after_world_tick = {}; }

    void PiccoloEngine::run()
    {
        std::shared_ptr<WindowSystem> window_system = g_runtime_global_context.m_window_system;
        ASSERT(window_system);

        while (!window_system->shouldClose())
        {
            const float delta_time = calculateDeltaTime();
            tickOneFrame(delta_time);
        }
    }

    float PiccoloEngine::calculateDeltaTime()
    {
        float delta_time;
        {
            using namespace std::chrono;

            steady_clock::time_point tick_time_point = steady_clock::now();
            duration<float> time_span = duration_cast<duration<float>>(tick_time_point - m_last_tick_time_point);
            delta_time                = time_span.count();

            m_last_tick_time_point = tick_time_point;
        }
        return delta_time;
    }

    bool PiccoloEngine::tickOneFrame(float delta_time)
    {
        auto& window = *g_runtime_global_context.m_window_system;
        window.pollEvents();
        // An iconified surface may retain its size but stop supplying images.
        if (window.shouldClose() && glfwGetWindowAttrib(window.getWindow(), GLFW_ICONIFIED))
            return false;
        delta_time = std::clamp(delta_time, 0.000001f, 0.1f);
        logicalTick(delta_time);
        calculateFPS(delta_time);

        // Use the incoming view before GPU submission. The third-person boom pivots at ear height.
        if (auto& audio = g_runtime_global_context.m_audio_system; audio && audio->isInitialized())
        {
            auto& render = *g_runtime_global_context.m_render_system;
            const auto& next = render.getSwapContext().getLogicSwapData().m_camera_swap_data;
            const auto camera = render.getRenderCamera();
            const auto view = next && next->m_view_matrix ? *next->m_view_matrix : camera->getViewMatrix();
            const Vector3 forward(-view[2][0], -view[2][1], -view[2][2]);
            const Vector3 up(view[1][0], view[1][1], view[1][2]);
            Vector3 ear = camera->position();
            if (next && next->m_view_matrix)
                ear = forward * (view[2][3] + next->m_occlusion.distance) - up * view[1][3] -
                      forward.crossProduct(up) * view[0][3];
            audio->tick();
            audio->setListener(ear, forward, up);
        }

        // single thread
        // exchange data between logic and render contexts
        g_runtime_global_context.m_render_system->swapLogicRenderData();

        rendererTick(delta_time);

#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
        g_runtime_global_context.m_physics_manager->renderPhysicsWorld(delta_time);
#endif

        if (g_is_editor_mode)
            g_runtime_global_context.m_window_system->setTitle(
                std::string("Piccolo - " + std::to_string(getFPS()) + " FPS").c_str());

        return !window.shouldClose();
    }

    void PiccoloEngine::logicalTick(float delta_time)
    {
        g_runtime_global_context.m_input_system->tick();
        g_runtime_global_context.m_world_manager->tick(delta_time);
        if (m_after_world_tick)
            m_after_world_tick(delta_time);
        // Game callbacks can move actors, restore a save or replace the entire level.
        g_runtime_global_context.m_world_manager->drawDebug();
    }

    bool PiccoloEngine::rendererTick(float delta_time)
    {
        g_runtime_global_context.m_render_system->tick(delta_time);
        return true;
    }

    const float PiccoloEngine::s_fps_alpha = 1.f / 100;
    void        PiccoloEngine::calculateFPS(float delta_time)
    {
        m_frame_count++;

        if (m_frame_count == 1)
        {
            m_average_duration = delta_time;
        }
        else
        {
            m_average_duration = m_average_duration * (1 - s_fps_alpha) + delta_time * s_fps_alpha;
        }

        m_fps = static_cast<int>(1.f / m_average_duration);
    }
} // namespace Piccolo
