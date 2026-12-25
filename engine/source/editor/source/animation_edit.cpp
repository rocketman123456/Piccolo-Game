#include "editor/include/animation_edit.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"

namespace Piccolo
{
    bool AnimationEdit::merge(const AnimationEdit& next)
    {
        if (change.index() != next.change.index())
            return false;
        if (auto* machine = std::get_if<Machine>(&change))
        {
            machine->after = std::get<Machine>(next.change).after;
            return true;
        }
        if (auto* start = std::get_if<Start>(&change))
        {
            start->after = std::get<Start>(next.change).after;
            return true;
        }
        if (auto* timing = std::get_if<Timing>(&change))
        {
            const auto& other = std::get<Timing>(next.change);
            if (timing->layer != other.layer)
                return false;
            timing->after = other.after;
            return true;
        }
        return false;
    }

    bool AnimationEdit::empty() const
    {
        if (const auto* machine = std::get_if<Machine>(&change)) return machine->before == machine->after;
        if (const auto* start = std::get_if<Start>(&change))
            return start->before == start->after;
        if (const auto* timing = std::get_if<Timing>(&change))
            return timing->before.duration == timing->after.duration && timing->before.weight == timing->after.weight &&
                   timing->before.offset == timing->after.offset;
        const auto& blend = std::get<Blend>(change);
        const auto& a = blend.before.state;
        const auto& b = blend.after.state;
        return blend.before.locomotion == blend.after.locomotion && a.clip_count == b.clip_count &&
               a.blend_clip_file_path == b.blend_clip_file_path && a.blend_clip_file_length == b.blend_clip_file_length &&
               a.blend_anim_skel_map_path == b.blend_anim_skel_map_path && a.blend_weight == b.blend_weight &&
               a.blend_mask_file_path == b.blend_mask_file_path && a.blend_ratio == b.blend_ratio;
    }

    bool AnimationEdit::apply(AnimationComponent& animation, bool redo, std::string& error) const
    {
        error.clear();
        if (const auto* machine = std::get_if<Machine>(&change))
            return animation.setMachine(redo ? machine->after : machine->before, error);
        if (const auto* start = std::get_if<Start>(&change))
        {
            const float position = redo ? start->after : start->before;
            if (!(position >= 0.f && position <= 1.f))
            {
                error = "Invalid animation start position";
                return false;
            }
            animation.setStartPosition(position);
            return true;
        }
        if (const auto* timing = std::get_if<Timing>(&change))
        {
            const auto& value = redo ? timing->after : timing->before;
            if (animation.setLayerTiming(timing->layer, value.duration, value.weight, value.offset))
                return true;
            error = "Invalid animation layer or timing";
            return false;
        }
        const auto& blend = std::get<Blend>(change);
        const auto& value = redo ? blend.after : blend.before;
        return animation.setBlend(value.state, value.locomotion, error);
    }

    bool AnimationEdit::apply(Level& level, GObjectID& id, bool redo, std::string& error) const
    {
        auto object = level.getGObjectByID(id).lock();
        auto* animation = object ? object->tryGetComponent(AnimationComponent) : nullptr;
        if (!animation || animation->layers().empty())
        {
            error = "Animation unavailable on the target object";
            return false;
        }
        return apply(*animation, redo, error);
    }
} // namespace Piccolo
