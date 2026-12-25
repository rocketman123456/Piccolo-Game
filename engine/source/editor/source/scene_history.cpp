#include "editor/include/scene_history.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include <imgui.h>

namespace Piccolo
{
    bool TransformEdit::apply(Level& level, GObjectID& id, bool redo, std::string& error) const
    {
        auto object = level.getGObjectByID(id).lock();
        auto* pose = object ? object->tryGetComponent(TransformComponent) : nullptr;
        if (!pose)
        {
            error = "The transform no longer exists.";
            return false;
        }
        // Replay the authored value, not a newly clamped gizmo input.
        const auto& value = redo ? after : before;
        const auto& current = pose->getAuthoredTransform();
        if (value.m_position != current.m_position)
            pose->setPosition(value.m_position);
        if (value.m_rotation != current.m_rotation)
            pose->setRotation(value.m_rotation);
        if (value.m_scale != current.m_scale)
            pose->setScale(value.m_scale);
        return true;
    }

    bool SceneHistory::replay(Level& level, bool redo, GObjectID& selection, std::string& error)
    {
        return step(redo, [&](const SceneEdit& edit) {
            // Recreating a deleted object can assign a new ID. Publish it to all edits sharing
            // this target and to the selection only after the operation succeeds.
            auto id = *edit.target;
            if (!std::visit([&](const auto& item) { return item.apply(level, id, redo, error); }, edit.change))
                return false;
            *edit.target = id;
            selection = id;
            return true;
        });
    }

    std::optional<size_t> drawHistoryEntries(const SceneHistory& history)
    {
        std::optional<size_t> destination;
        const auto& entries = history.entries();
        ImGui::TextDisabled("%zu / %zu", history.cursor(), entries.size());
        for (size_t i = 0; i <= entries.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            const char* label = i ? entries[i - 1].label.c_str() : "Oldest retained state";
            if (ImGui::Selectable(label, i == history.cursor()))
                destination = i;
            if (history.saved() == i)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("(saved)");
            }
            ImGui::PopID();
        }
        return destination;
    }
} // namespace Piccolo
