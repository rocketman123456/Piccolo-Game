#include "runtime/function/global/global_context.h"

#include "core/log/log_system.h"

#include "runtime/function/audio/audio_system.h"

#include "runtime/platform/file_service/file_service.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/engine.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/particle/particle_manager.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/render/debugdraw/debug_draw_manager.h"
#include "runtime/function/render/render_debug_config.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"

namespace Piccolo
{
    RuntimeGlobalContext g_runtime_global_context;

    void RuntimeGlobalContext::startSystems(const std::string& config_file_path, bool hidden)
    {
        m_config_manager = std::make_shared<ConfigManager>();
        m_config_manager->initialize(config_file_path);

        m_file_system = std::make_shared<FileSystem>();

        m_logger_system = std::make_shared<LogSystem>();

        m_asset_manager = std::make_shared<AssetManager>();
        m_audio_system = std::make_shared<AudioSystem>(hidden ? AudioSystem::Output::Offline : AudioSystem::Output::Device);

        m_physics_manager = std::make_shared<PhysicsManager>();
        m_physics_manager->initialize();

        m_window_system = std::make_shared<WindowSystem>();
        WindowCreateInfo window_create_info;
        window_create_info.hidden = hidden;
        m_window_system->initialize(window_create_info);

        m_input_system = std::make_shared<InputSystem>();
        m_input_system->initialize();

        m_particle_manager = std::make_shared<ParticleManager>();
        m_particle_manager->initialize();

        // The frame graph needs the manager, but its GPU resources require a live render device.
        m_debugdraw_manager = std::make_shared<DebugDrawManager>();
        m_render_system = std::make_shared<RenderSystem>(m_asset_manager);
        m_render_system->initialize({m_window_system, m_particle_manager, m_debugdraw_manager,
                                     m_config_manager->getGlobalRenderingResUrl(), g_is_editor_mode});
        m_debugdraw_manager->initialize(m_render_system->getRHI(), m_config_manager->getEditorFontPath());

        m_render_debug_config = std::make_shared<RenderDebugConfig>();

        // World components can now use the runtime services.
        m_world_manager = std::make_shared<WorldManager>();
        m_world_manager->initialize();
    }

    void RuntimeGlobalContext::shutdownSystems()
    {
        // Components release physics bodies and render references while services are alive.
        if (m_world_manager)
            m_world_manager->clear();
        m_world_manager.reset();
        if (m_audio_system)
            m_audio_system->clear();
        m_audio_system.reset();
        m_render_debug_config.reset();
        m_debugdraw_manager.reset();
        if (m_render_system)
            m_render_system->clear();
        m_render_system.reset();
        m_particle_manager.reset();
        // GLFW callbacks reference InputSystem until the window is destroyed.
        m_window_system.reset();
        m_input_system.reset();
        if (m_physics_manager)
            m_physics_manager->clear();
        m_physics_manager.reset();
        m_asset_manager.reset();
        m_file_system.reset();
        m_config_manager.reset();
        m_logger_system.reset();
    }
} // namespace Piccolo
