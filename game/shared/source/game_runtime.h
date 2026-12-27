#pragma once
#include "story_session.h"
#include "room_runtime.h"
#include "farm.h"
#include "shrine_music.h"
#include "appearance_watch.h"
#include "runtime/function/ui/ui_document.h"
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
        bool farmMenu() const { return m_farm && m_farm->modal(); }
        bool ownsEscape() const { return farmMenu() || m_rooms.modal() || talking() || (m_session && m_session->modal()) || overview(); }
        std::function<const RoomState*()> roomPreview;
        void subscribe(Listener listener) { m_listeners.push_back(std::move(listener)); }
        void afterWorldTick(const Piccolo::Level& level);
        void showDebugPanel() { m_debug = true; }
        void drawDebugPanel() const;

        void queueAction(StreetDemo::Action action) { m_action = action; }
        bool talking() const { return m_session ? m_session->talking() : m_exploration && m_exploration->talking(); }
        bool drawOverlay(float x, float y, float w, float h);

    private:
        std::unique_ptr<StorySession> m_session;
        RoomRuntime m_rooms;
        std::unique_ptr<Farm> m_farm;
        bool m_farming {};
        ShrineMusic m_shrineMusic;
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
        bool m_restore_capture {};
        Piccolo::UIDocument m_light, m_prompt;
        mutable Piccolo::UIDocument m_debug_ui;
        enum class Target { World, Resident, Furniture, Shop, Plot, None };
        Target m_selected = Target::None;
        bool overview() const;
        bool available(Target target) const;
        Target interaction() const;
        Target nextTarget(Target from) const;
        std::string interactionHint() const;
        void handleKey(int key, int action);
        bool drawStory(float x, float y, float w, float h);
    };
}
