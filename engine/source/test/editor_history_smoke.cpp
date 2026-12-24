#include "editor/include/editor_history.h"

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

    void emptyHistory()
    {
        TransformHistory history;
        for (bool redo : {false, true})
        {
            try
            {
                redo ? history.redo() : history.undo();
                throw std::runtime_error("Empty history accepted a replay");
            }
            catch (const std::out_of_range&)
            {}
            check(!history.canUndo() && !history.canRedo() && !history.modified(),
                  "Rejected replay must preserve the cursor");
        }
    }

    void dragAndSave()
    {
        TransformHistory history;
        check(!history.canUndo() && !history.canRedo() && !history.modified(), "New history must be clean");

        for (int i = 0; i < 256; ++i)
            history.record(0, at(i), at(i + 1));
        check(history.canUndo() && !history.canRedo() && history.modified(), "Pending drag must be undoable");
        const auto drag = history.undo();
        check(drag.id == 0 && drag.before.m_position.x == 0.f && drag.after.m_position.x == 256.f &&
                  !history.canUndo() && !history.modified(),
              "A drag must retain its first and final values in one edit");
        check(history.redo().after.m_position.x == 256.f && history.modified(), "Redo must restore the full drag");

        Transform rotated = at(256);
        rotated.m_rotation = Quaternion(Radian(0.5f), Vector3::UNIT_Y);
        history.record(0, at(256), rotated);
        history.markSaved();
        check(!history.modified(), "Saving must finish an active edit");
        Transform scaled = rotated;
        scaled.m_scale.z = 2.f;
        history.record(0, rotated, scaled);
        history.record(12, at(0), at(1));
        check(history.undo().id == 12 && history.modified(), "Changing objects must start a separate edit");
        const auto scale = history.undo();
        check(scale.id == 0 && scale.before.m_rotation == rotated.m_rotation && scale.after.m_scale.z == 2.f &&
                  !history.modified(),
              "Undo must reach the saved rotation and preserve the scale edit");
        history.undo();
        check(history.modified(), "Undo past the saved state must mark the scene modified");
        check(history.redo().after.m_rotation == rotated.m_rotation && !history.modified(),
              "Redo to the saved state must mark the scene clean");
    }

    void branchAndCancel()
    {
        TransformHistory history;
        history.record(2, at(0), at(0));
        history.finish();
        check(!history.modified() && !history.canUndo(), "A no-op is not an edit");
        history.record(2, at(0), at(1));
        history.finish();
        history.record(2, at(1), at(2));
        history.markSaved();
        history.undo();
        history.record(2, at(1), at(8));
        check(!history.canRedo(), "A new drag must suspend redo");
        history.record(2, at(8), at(1));
        history.finish();
        check(history.canRedo() && history.redo().after.m_position.x == 2.f && !history.modified(),
              "Returning to the drag origin must preserve the redo branch and saved state");
        history.undo();
        history.record(2, at(1), at(3));
        history.finish();
        check(!history.canRedo() && history.modified(), "A replacement branch cannot inherit the old save point");
        history.undo();
        history.redo();
        check(history.modified(), "Revisiting the same cursor on a different branch must remain modified");
    }

    void capacity()
    {
        TransformHistory history;
        for (int i = 0; i < 129; ++i)
        {
            history.record(7, at(i), at(i + 1));
            history.finish();
            if (i == 0)
                history.markSaved();
        }
        for (int i = 129; i > 1; --i)
            check(history.canUndo() && history.undo().before.m_position.x == i - 1, "Incorrect undo order");
        check(!history.canUndo() && !history.modified(), "Saved state must follow the oldest retained edit");
        while (history.canRedo())
            history.redo();
        history.record(7, at(129), at(130));
        history.finish();
        while (history.canUndo())
            history.undo();
        check(history.modified(), "An evicted save point must not alias the new oldest state");
        history.markSaved();
        check(!history.modified() && history.canRedo(), "Saving an undone state must retain redo");
    }
} // namespace

int main()
{
    emptyHistory();
    dragAndSave();
    branchAndCancel();
    capacity();
}
