#pragma once

#include "editor/include/animation_edit.h"
#include "editor/include/component_edit.h"
#include "editor/include/editor_history.h"
#include "editor/include/object_edit.h"
#include "editor/include/property_edit.h"
#include "runtime/core/math/transform.h"
#include "runtime/function/framework/object/object_id_allocator.h"

#include <memory>
#include <string>
#include <type_traits>
#include <variant>

namespace Piccolo
{
    class Level;
    // Restoring an object allocates a fresh EnTT ID. All edits of the same object
    // share this slot, but no component or entity is kept alive by history.
    using SceneTarget = std::shared_ptr<GObjectID>;

    struct TransformEdit
    {
        Transform before, after;
        bool empty() const
        {
            return before.m_position == after.m_position && before.m_rotation == after.m_rotation &&
                   before.m_scale == after.m_scale;
        }
        bool merge(const TransformEdit& next)
        {
            after = next.after;
            return true;
        }
        bool apply(Level& level, GObjectID& id, bool redo, std::string& error) const;
    };

    struct SceneEdit
    {
        SceneTarget target;
        std::string label;
        std::variant<TransformEdit, PropertyEdit, AnimationEdit, ObjectEdit, ComponentEdit> change;

        bool empty() const { return std::visit([](const auto& item) { return item.empty(); }, change); }
        bool merge(const SceneEdit& next)
        {
            if (target != next.target)
                return false;
            return std::visit([&](auto& item) {
                const auto* other = std::get_if<std::decay_t<decltype(item)>>(&next.change);
                return other && item.merge(*other);
            }, change);
        }
    };

    class SceneHistory : public EditHistory<SceneEdit>
    {
    public:
        SceneTarget target(GObjectID id) const
        {
            if (const auto* latest = next(false); latest && *latest->target == id)
                return latest->target;
            for (auto it = entries().rbegin(); it != entries().rend(); ++it)
                if (*it->target == id)
                    return it->target;
            return std::make_shared<GObjectID>(id);
        }

        template<class T>
        void record(SceneTarget target, std::string label, unsigned gesture, T change)
        {
            EditHistory::record({std::move(target), std::move(label), std::move(change)}, gesture);
        }

        bool replay(Level& level, bool redo, GObjectID& selection, std::string& error);
    };

    // Returns the desired cursor; apply only after ImGui has finished iterating the entries.
    std::optional<size_t> drawHistoryEntries(const SceneHistory& history);
} // namespace Piccolo
