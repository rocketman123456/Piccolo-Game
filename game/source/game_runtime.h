#pragma once
#include "story_session.h"
#include "appearance_watch.h"
#include "runtime/function/interaction/interaction_system.h"
#include <deque>
#include <functional>
#include <map>
#include <optional>

namespace Piccolo { class PiccoloEngine; class Level; }

namespace Narusaka
{
    class GameRuntime
    {
    public:
        using Listener = std::function<void(const Piccolo::InteractionEvent&)>;
        void attach(Piccolo::PiccoloEngine& engine, std::filesystem::path saveDirectory = {});
        void checkpoint();
        void subscribe(Listener listener) { m_listeners.push_back(std::move(listener)); }
        void afterWorldTick(const Piccolo::Level& level);
        void showDebugPanel() { m_debug = true; }
        void drawDebugPanel() const;

        void queueAction(StreetDemo::Action action) { m_action = action; }
        bool talking() const { return m_session ? m_session->talking() : m_exploration && m_exploration->talking(); }
        bool drawStory(float x, float y, float w, float h) const;

    private:
        std::unique_ptr<StorySession> m_session;
        std::optional<StreetMap> m_map;
        std::unique_ptr<StreetDemo> m_exploration;
        std::shared_ptr<Piccolo::StoryRuntime> m_state;
        std::map<std::string, std::shared_ptr<Piccolo::StoryRuntime>> m_progress;
        AppearanceWatch m_appearance;
        StreetDemo::Action m_action {StreetDemo::Action::None};
        std::deque<Listener> m_listeners;
        bool m_can_switch_layer {};
        bool m_playing {};
        std::optional<Piccolo::InteractionEvent> m_last_event;
        std::weak_ptr<Piccolo::Level> m_level;
        float m_delta_time {};
        bool m_debug {};
        std::optional<float> m_preview_hour;
        std::optional<size_t> m_preset;
    };
}
