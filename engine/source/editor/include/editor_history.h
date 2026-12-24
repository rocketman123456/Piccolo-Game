#pragma once

#include "runtime/core/math/transform.h"
#include "runtime/function/framework/object/object_id_allocator.h"

#include <deque>
#include <optional>
#include <stdexcept>

namespace Piccolo
{
    // A drag can span many frames. Its first and last values form one reversible edit.
    class TransformHistory
    {
    public:
        struct Edit
        {
            GObjectID id;
            Transform before, after;
        };

        void record(GObjectID id, const Transform& before, const Transform& after)
        {
            if (m_pending && m_pending->id != id)
                finish();
            if (!m_pending)
                m_pending = Edit {id, before, after};
            else
                m_pending->after = after;

            // Don't truncate redo or evict old edits if the drag returns to its origin.
            const auto& start = m_pending->before;
            if (start.m_position == after.m_position && start.m_rotation == after.m_rotation &&
                start.m_scale == after.m_scale)
                m_pending.reset();
        }

        void finish()
        {
            if (!m_pending)
                return;
            if (m_saved && *m_saved > m_cursor)
                m_saved.reset();
            m_edits.resize(m_cursor);
            m_edits.push_back(*m_pending);
            m_pending.reset();
            ++m_cursor;
            if (m_edits.size() > 128)
            {
                m_edits.pop_front();
                --m_cursor;
                if (m_saved && *m_saved > 0)
                    --*m_saved;
                else
                    m_saved.reset();
            }
        }

        bool canUndo() const { return m_pending || m_cursor > 0; }
        bool canRedo() const { return !m_pending && m_cursor < m_edits.size(); }

        const Edit& undo()
        {
            if (!canUndo())
                throw std::out_of_range("No transform edit to undo");
            finish();
            return m_edits[--m_cursor];
        }

        const Edit& redo()
        {
            if (!canRedo())
                throw std::out_of_range("No transform edit to redo");
            return m_edits[m_cursor++];
        }

        void markSaved()
        {
            finish();
            m_saved = m_cursor;
        }

        bool modified() const { return m_pending || m_saved != m_cursor; }

    private:
        std::deque<Edit>      m_edits;
        size_t                m_cursor {};
        std::optional<size_t> m_saved {0};
        std::optional<Edit>   m_pending;
    };
} // namespace Piccolo
