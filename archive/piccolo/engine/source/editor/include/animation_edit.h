#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"
#include "runtime/resource/res_type/components/animation.h"

#include <variant>

namespace Piccolo
{
    class AnimationComponent;
    class Level;

    // Drags only need scalar values. Keep the serialized arrays for structural and asset edits.
    struct AnimationEdit
    {
        struct Start
        {
            float before, after;
        };
        struct Timing
        {
            struct Values
            {
                float duration, weight, offset;
            };
            int layer;
            Values before, after;
        };
        struct Blend
        {
            struct Values
            {
                BlendState state;
                bool locomotion;
            };
            Values before, after;
        };
        struct Machine { AnimationMachine before, after; };
        std::variant<Start, Timing, Blend, Machine> change;

        bool merge(const AnimationEdit& next);
        bool empty() const;
        bool apply(AnimationComponent& animation, bool redo, std::string& error) const;
        bool apply(Level& level, GObjectID& id, bool redo, std::string& error) const;
    };
} // namespace Piccolo
