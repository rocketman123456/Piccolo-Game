#pragma once

#include "runtime/function/story/timeline.h"

namespace Piccolo
{
    class GObject;
    class RenderCamera;
    class TimelineEditor
    {
    public:
        bool draw(Json& root, const Json::object& states);
        const GObject* selected {};
        const RenderCamera* camera {};

        void select(const std::string& id);

    private:
        void seek(const Json& timeline, float time);
        void transport(const Json& timeline, const Json::object& residents, float duration);
        bool lanes(const Json::array& cues, float duration, Json& edited);
        bool edit(Json& timeline, const Json::object& residents);

        std::string m_id, m_newId, m_error;
        int m_selected {-1}, m_drag {-1};
        float m_cursor {}, m_dragStart {};
        bool m_playing {};
        StoryTimeline m_preview;
        Json m_source;
    };
} // namespace Piccolo
