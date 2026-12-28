#include "editor/include/scene_history.h"

#include <imgui_internal.h>
#include <stdexcept>

using namespace Piccolo;

namespace
{
    void check(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    Transform at(float x) { return {{x, 0.f, 0.f}, Quaternion::IDENTITY, Vector3::UNIT_SCALE}; }

    void record(SceneHistory& history, GObjectID id, const Transform& before, const Transform& after, unsigned gesture = 1)
    {
        history.record(history.target(id), "Transform", gesture, TransformEdit {before, after});
    }

    TransformEdit step(SceneHistory& history, bool redo, GObjectID id)
    {
        TransformEdit result;
        check(history.step(redo, [&](const SceneEdit& edit) {
            check(*edit.target == id, "History replay addressed a different object");
            result = std::get<TransformEdit>(edit.change);
            return true;
        }), "Expected a transform history entry");
        return result;
    }

    void dragAndSave()
    {
        SceneHistory history;
        for (bool redo : {false, true})
            check(!history.step(redo, [](const SceneEdit&) { throw std::runtime_error("Empty replay"); return true; }) &&
                      !history.modified(), "Empty history moved the cursor");
        for (int i = 0; i < 256; ++i)
            record(history, 0, at(i), at(i + 1));
        check(history.canUndo() && !history.canRedo() && history.modified(), "Pending drag must be undoable");
        const auto drag = step(history, false, 0);
        check(drag.before.m_position.x == 0.f && drag.after.m_position.x == 256.f && !history.canUndo() &&
                  !history.modified(), "A drag must retain its first and final values in one edit");
        check(step(history, true, 0).after.m_position.x == 256.f && history.modified(), "Redo lost the drag");

        Transform rotated = at(256);
        rotated.m_rotation = Quaternion(Radian(0.5f), Vector3::UNIT_Y);
        record(history, 0, at(256), rotated);
        history.markSaved();
        check(!history.modified(), "Saving must finish an active edit");
        Transform scaled = rotated;
        scaled.m_scale.z = 2.f;
        record(history, 0, rotated, scaled);
        record(history, 12, at(0), at(1));
        step(history, false, 12);
        check(history.modified(), "Changing objects must start a separate edit");
        const auto scale = step(history, false, 0);
        check(scale.before.m_rotation == rotated.m_rotation && scale.after.m_scale.z == 2.f && !history.modified(),
              "Undo must reach the saved rotation and preserve the scale edit");
        step(history, false, 0);
        check(history.modified(), "Undo past the saved state must mark the scene modified");
        check(step(history, true, 0).after.m_rotation == rotated.m_rotation && !history.modified(),
              "Redo to the saved state must mark the scene clean");
    }

    void branchAndCancel()
    {
        SceneHistory history;
        record(history, 2, at(0), at(0));
        history.finish();
        check(!history.modified() && !history.canUndo(), "A no-op is not an edit");
        record(history, 2, at(0), at(1));
        record(history, 2, at(1), at(2), 2);
        history.markSaved();
        check(step(history, false, 2).before.m_position.x == 1, "Distinct gestures were merged");
        record(history, 2, at(1), at(8));
        check(!history.canRedo(), "A new drag must suspend redo");
        record(history, 2, at(8), at(1));
        history.finish();
        check(history.canRedo() && step(history, true, 2).after.m_position.x == 2.f && !history.modified(),
              "Returning to the drag origin must preserve the redo branch and saved state");
        step(history, false, 2);
        record(history, 2, at(1), at(3), 0);
        check(!history.canRedo() && history.modified(), "A replacement branch cannot inherit the old save point");
        step(history, false, 2);
        step(history, true, 2);
        check(history.modified(), "Revisiting the same cursor on a different branch must remain modified");
    }

    void historyPanel()
    {
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {600, 480};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.Fonts->AddFontDefault();
        SceneHistory history;
        record(history, 1, at(0), at(1), 0);
        history.markSaved();
        record(history, 1, at(1), at(2), 0);
        auto frame = [&] {
            ImGui::NewFrame();
            ImGui::SetNextWindowSize({360, 320});
            ImGui::Begin("Scene History");
            const auto destination = drawHistoryEntries(history);
            ImGui::End();
            ImGui::Render();
            return destination;
        };
        frame();
        auto* window = ImGui::FindWindowByName("Scene History");
        ImGui::ActivateItemByID(ImHashStr("Transform", 0, window->GetID(1)));
        check(frame() == 1, "Identical history labels did not address separate operations");
        ImGui::DestroyContext();
    }

    void capacity()
    {
        SceneHistory history;
        for (int i = 0; i < 129; ++i)
        {
            record(history, 7, at(i), at(i + 1), 0);
            if (i == 0)
                history.markSaved();
        }
        for (int i = 129; i > 1; --i)
            check(step(history, false, 7).before.m_position.x == i - 1, "Incorrect undo order");
        check(!history.canUndo() && !history.modified(), "Saved state must follow the oldest retained edit");
        while (history.canRedo())
            step(history, true, 7);
        record(history, 7, at(129), at(130), 0);
        while (history.canUndo())
            step(history, false, 7);
        check(history.modified(), "An evicted save point must not alias the new oldest state");
        history.markSaved();
        check(!history.modified() && history.canRedo(), "Saving an undone state must retain redo");
    }
}

int main()
{
    dragAndSave();
    branchAndCancel();
    capacity();
    historyPanel();
}
