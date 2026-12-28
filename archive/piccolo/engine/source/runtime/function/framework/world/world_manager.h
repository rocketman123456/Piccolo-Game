#pragma once

#include "runtime/resource/res_type/common/world.h"

#include <functional>
#include <memory>
#include <string>

namespace Piccolo
{
    class Level;
    class LevelDebugger;
    class PhysicsScene;
    class StoryRuntime;

    // Owns one active level. Clients borrow it until a successful switch or reload.
    class WorldManager
    {
    public:
        virtual ~WorldManager();

        void initialize();
        void clear();

        bool loadWorld(const std::string& world_url, const std::string& rendering_profile = {});
        bool switchLevel(const std::string& level_url, const std::string& rendering_profile = {});
        bool requestRoute(const std::string& key);
        void applyPendingRoute();
        bool reloadCurrentLevel();
        bool saveCurrentLevel(const std::string& project_root = {});

        void tick(float delta_time, const std::function<void()>& beforeLevel = {});
        void bindGameState(const std::shared_ptr<StoryRuntime>& state);
        std::shared_ptr<StoryRuntime> gameState() const;
        void                 drawDebug() const;
        std::weak_ptr<Level> getCurrentActiveLevel() const { return m_current_active_level; }

        std::weak_ptr<PhysicsScene> getCurrentActivePhysicsScene() const;

    private:
        std::weak_ptr<Level> m_state_level;
        std::weak_ptr<StoryRuntime> m_game_state;
        std::string m_pending_route;
        std::string               m_current_world_url;
        std::shared_ptr<WorldRes> m_current_world_resource;
        std::shared_ptr<Level>         m_current_active_level;
        std::shared_ptr<LevelDebugger> m_level_debugger;
    };
} // namespace Piccolo
