#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <utility>

namespace Piccolo
{
    // Each document owns a timeline. Changes are recorded after application; a failed
    // replay must leave the document untouched and never consumes an entry.
    template<class Edit>
    class EditHistory
    {
    public:
        void record(Edit edit, unsigned gesture = 0)
        {
            if (edit.empty())
                return;
            if (m_pending && gesture == m_gesture && m_pending->merge(edit))
            {
                if (m_pending->empty())
                    m_pending.reset();
                return;
            }
            finish();
            m_pending.emplace(std::move(edit));
            m_gesture = gesture;
            if (!gesture)
                finish();
        }

        // Delay discarding redo until the gesture really changed the document.
        void finish()
        {
            if (!m_pending)
                return;
            if (m_saved && *m_saved > m_cursor)
                m_saved.reset();
            while (m_edits.size() > m_cursor)
                m_edits.pop_back();
            m_edits.push_back(std::move(*m_pending));
            m_pending.reset();
            ++m_cursor;
            if (m_cursor > 128)
            {
                m_edits.pop_front();
                --m_cursor;
                if (m_saved && *m_saved)
                    --*m_saved;
                else
                    m_saved.reset();
            }
        }

        void finishUnless(unsigned gesture)
        {
            if (gesture != m_gesture)
                finish();
        }

        const Edit* next(bool redo) const
        {
            if (m_pending)
                return redo ? nullptr : &*m_pending;
            if (redo)
                return m_cursor < m_edits.size() ? &m_edits[m_cursor] : nullptr;
            return m_cursor ? &m_edits[m_cursor - 1] : nullptr;
        }

        bool canUndo() const { return next(false) != nullptr; }
        bool canRedo() const { return next(true) != nullptr; }

        template<class Apply>
        bool step(bool redo, Apply&& apply)
        {
            const auto* edit = next(redo);
            if (!edit || !apply(*edit))
                return false;
            finish();
            if (redo)
                ++m_cursor;
            else
                --m_cursor;
            return true;
        }

        void markSaved()
        {
            finish();
            m_saved = m_cursor;
        }

        bool modified() const { return m_pending || m_saved != m_cursor; }
        size_t cursor() const { return m_cursor; }
        std::optional<size_t> saved() const { return m_saved; }
        const std::deque<Edit>& entries() const { return m_edits; }

    private:
        std::deque<Edit> m_edits;
        size_t m_cursor {};
        std::optional<size_t> m_saved {0};
        std::optional<Edit> m_pending;
        unsigned m_gesture {};
    };
} // namespace Piccolo
