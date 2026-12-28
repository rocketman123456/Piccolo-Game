#include "runtime/function/framework/world/world_manager.h"

#include "runtime/core/base/macro.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/function/animation/animation_system.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/framework/level/level_debugger.h"

#include "_generated/serializer/all_serializer.h"

#include <exception>
#include <utility>

namespace Piccolo
{
    WorldManager::~WorldManager() { clear(); }

    void WorldManager::initialize()
    {
        clear();
        m_current_world_url = g_runtime_global_context.m_config_manager->getDefaultWorldUrl();
        m_level_debugger = std::make_shared<LevelDebugger>();
    }

    void WorldManager::clear()
    {
        if (m_current_active_level)
            m_current_active_level->unload();
        m_current_active_level.reset();
        AnimationManager::clearCache();
        m_current_world_resource.reset();
        m_current_world_url.clear();
        m_pending_route.clear();
        m_level_debugger.reset();
    }

    void WorldManager::bindGameState(const std::shared_ptr<StoryRuntime>& state)
    {
        m_state_level = m_current_active_level;
        m_game_state = state;
    }

    std::shared_ptr<StoryRuntime> WorldManager::gameState() const
    {
        // A candidate level runs its file initializers before a switch can commit.
        if (!m_current_active_level || m_state_level.lock() != m_current_active_level) return {};
        return m_game_state.lock();
    }

    void WorldManager::tick(float delta_time, const std::function<void()>& beforeLevel)
    {
        // Defer the default world until the first tick so a host can select a level before then.
        if (!m_current_active_level && !m_current_world_url.empty()) loadWorld(m_current_world_url);
        if (beforeLevel) beforeLevel();
        if (m_current_active_level) m_current_active_level->tick(delta_time);
    }

    void WorldManager::drawDebug() const
    {
        if (m_current_active_level && m_level_debugger)
            m_level_debugger->tick(m_current_active_level);
    }

    std::weak_ptr<PhysicsScene> WorldManager::getCurrentActivePhysicsScene() const
    {
        return m_current_active_level ? m_current_active_level->getPhysicsScene() : std::weak_ptr<PhysicsScene> {};
    }

    bool WorldManager::loadWorld(const std::string& world_url, const std::string& rendering_profile)
    {
        LOG_INFO("loading world: {}", world_url);
        auto world = std::make_shared<WorldRes>();
        if (!g_runtime_global_context.m_asset_manager->loadAsset(world_url, *world) ||
            !switchLevel(world->m_default_level_url, rendering_profile))
            return false;

        m_current_world_url = world_url;
        m_current_world_resource = std::move(world);
        LOG_INFO("world load succeed!");
        return true;
    }

    bool WorldManager::requestRoute(const std::string& key)
    {
        if (!m_current_active_level || key.empty() || !m_pending_route.empty() ||
            m_current_active_level->stringField("routes_url").empty()) return false;
        m_pending_route = key;
        return true;
    }

    void WorldManager::applyPendingRoute()
    {
        if (m_pending_route.empty()) return;
        const auto key = std::exchange(m_pending_route, {});
        const auto url = m_current_active_level->stringField("routes_url");
        Json routes;
        if (!g_runtime_global_context.m_asset_manager->loadJson(url,routes)) return;
        const auto& route = routes[key];
        const auto& level = route["level"].string_value();
        const auto& profile = route["environment"];
        if (level.empty() || (!profile.is_null() && profile.string_value().empty()) ||
            !switchLevel(level,profile.string_value()))
            LOG_ERROR("Cannot follow route '{}' in {}",key,url);
    }

    bool WorldManager::switchLevel(const std::string& level_url, const std::string& rendering_profile)
    {
        if (level_url.empty())
            return false;

        // Components resolve their scene through the active level during activation.
        // Keep the old level alive until the entire replacement has loaded.
        const auto previous = m_current_active_level;
        m_current_active_level = std::make_shared<Level>();
        // Activation can submit emitters. Keep the old queue and emitter IDs
        // intact until both the candidate level and its environment are valid.
        auto& render = g_runtime_global_context.m_render_system;
        RenderSwapData pending;
        if (render)
        {
            std::swap(pending, render->getSwapContext().getLogicSwapData());
            render->beginMeshPreparation();
        }
        // Active animation layers retain their own references during a failed switch.
        AnimationManager::clearCache();
        const auto emitter_id = ParticleEmitterIDAllocator::nextID();
        bool loaded = false;
        try
        {
            loaded = m_current_active_level->load(level_url) &&
                     (rendering_profile.empty() || (render && render->applyRenderingProfile(rendering_profile)));
        }
        catch (const std::exception& error)
        {
            LOG_ERROR("Cannot load level {} ({})", level_url, error.what());
        }
        if (render)
            render->finishMeshPreparation(loaded);
        if (!loaded)
        {
            // Unload can write to the logic buffer. Discard those writes before restoring the old queue.
            if (!m_current_active_level->getPhysicsScene().expired())
                m_current_active_level->unload();
            m_current_active_level = previous;
            if (render)
                render->getSwapContext().getLogicSwapData() = std::move(pending);
            ParticleEmitterIDAllocator::reset(emitter_id);
            return false;
        }
        // A host may already have replaced the source level in its event callback.
        m_pending_route.clear();
        if (previous)
        {
            previous->unload();
            if (render)
                render->clearForLevelReloading();
        }
        return true;
    }

    bool WorldManager::reloadCurrentLevel()
    {
        return m_current_active_level && switchLevel(m_current_active_level->getLevelResUrl());
    }

    bool WorldManager::saveCurrentLevel(const std::string& project_root)
    {
        if (!m_current_active_level)
        {
            LOG_ERROR("save level failed, no active level");
            return false;
        }

        return m_current_active_level->save(project_root);
    }
} // namespace Piccolo
