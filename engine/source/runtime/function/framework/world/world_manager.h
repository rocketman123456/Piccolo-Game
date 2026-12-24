#pragma once

#include "runtime/resource/res_type/common/world.h"

#include <memory>
#include <string>

namespace Piccolo
{
    class Level;
    class LevelDebugger;
    class PhysicsScene;

    // Owns one active level. Clients borrow it until a successful switch or reload.
    class WorldManager
    {
    public:
        virtual ~WorldManager();

        void initialize();
        void clear();

        bool switchLevel(const std::string& level_url, const std::string& rendering_profile = {});
        bool reloadCurrentLevel();
        bool saveCurrentLevel(const std::string& project_root = {});

        void                 tick(float delta_time);
        void                 drawDebug() const;
        std::weak_ptr<Level> getCurrentActiveLevel() const { return m_current_active_level; }

        std::weak_ptr<PhysicsScene> getCurrentActivePhysicsScene() const;

    private:
        bool loadWorld(const std::string& world_url);

        std::string               m_current_world_url;
        std::shared_ptr<WorldRes> m_current_world_resource;
        std::shared_ptr<Level>         m_current_active_level;
        std::shared_ptr<LevelDebugger> m_level_debugger;
    };
} // namespace Piccolo
