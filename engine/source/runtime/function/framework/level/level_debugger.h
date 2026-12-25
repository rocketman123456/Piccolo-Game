#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"
#include "runtime/function/physics/collision_debug_shape.h"
#include "runtime/function/render/render_debug_config.h"

#include <memory>
#include <vector>

namespace Piccolo
{
    class Level;
    class DebugDrawGroup;

    class LevelDebugger
    {
    public:
        void tick(const std::shared_ptr<Level>& level);
        void drawCollisions(const Level& level, DebugDrawGroup& group, RenderDebugConfig::Collisions mode);

        void showAllBones(std::shared_ptr<Level> level) const;
        void showBones(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showAllBonesName(std::shared_ptr<Level> level) const;
        void showBonesName(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showAllBoundingBox(std::shared_ptr<Level> level) const;
        void showBoundingBox(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showCameraInfo(std::shared_ptr<Level> level) const;

    private:
        std::vector<CollisionDebugShape> m_shapes;
    };
} // namespace Piccolo
