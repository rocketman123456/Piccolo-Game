#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"

#include <memory>

namespace Piccolo
{
    class Level;

    class LevelDebugger
    {
    public:
        void tick(std::shared_ptr<Level> level) const;

        void showAllBones(std::shared_ptr<Level> level) const;
        void showBones(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showAllBonesName(std::shared_ptr<Level> level) const;
        void showBonesName(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showAllBoundingBox(std::shared_ptr<Level> level) const;
        void showBoundingBox(std::shared_ptr<Level> level, GObjectID go_id) const;
        void showCameraInfo(std::shared_ptr<Level> level) const;
    };
} // namespace Piccolo
