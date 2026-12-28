#pragma once
#include "story_session.h"
#include "room_runtime.h"
#include "play_feature.h"
#include "gameplay.h"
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
        void onAction(GameplayActions::Observer listener) { m_actions.subscribe(std::move(listener)); }
        HeldItem heldItem() const;
        bool farmMenu() const { return m_feature && m_feature->modal(); }
        bool ownsEscape() const { return layer()!=Layer::World || (m_feature && m_feature->busy()); }
        void previewHour(std::optional<float> hour) { m_previewHour=hour; }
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
        std::unique_ptr<PlayFeature> m_registered;
        PlayFeature* m_feature=nullptr;
        std::string m_feature_url;
        std::optional<StreetMap> m_map;
        std::unique_ptr<StreetDemo> m_exploration;
        std::shared_ptr<Piccolo::StoryRuntime> m_state;
        std::map<std::string, std::shared_ptr<Piccolo::StoryRuntime>> m_progress;
        AppearanceWatch m_appearance;
        StreetDemo::Action m_action {StreetDemo::Action::None};
        std::deque<Listener> m_listeners;
        bool m_playing {};
        bool m_pad_sprint {};
        std::optional<Piccolo::InteractionEvent> m_last_event;
        std::weak_ptr<Piccolo::Level> m_level;
        float m_delta_time {};
        bool m_debug {};
        std::optional<float> m_previewHour;
        bool m_restore_capture {};
        Piccolo::UIDocument m_light, m_prompt, m_quick_ui;
        using Action=Controls::Action;
        UIStack m_ui;
        Layer layer() const { return m_ui.top().layer; }
        Controls::Mode mode() const { return m_ui.top().mode; }
        bool canMove() const { return m_ui.top().movement; }
        void syncFocus();
        void sampleInput();
        void dispatch(Controls::Request request);
        void execute(Controls::Request request);
        void storyCommand(Controls::Request request);
        GameplayActions m_actions;
        std::map<std::string,Action,std::less<>> m_commands;
        ActionContext context() const;
        void registerActions();
        void run(Controls::Request request,std::optional<TargetRef> expected={});
        bool m_help=false;
        Controls::Mode m_helpMode=Controls::Mode::World;
        using Group=std::string;
        struct Shortcut { std::string label; Action action; Group group; };
        struct Page { Group group; int selected=0; };
        struct QuickMenu
        {
            std::vector<Page> stack;
            std::optional<TargetRef> target;
            Action pending=Action::None;
            int drawn=-1;
            std::string locale;
            std::vector<Shortcut> rows;
        };
        std::optional<QuickMenu> m_quick;
        Json m_menuConfig;
        void openMenu(Group group);
        void quickPage(Group group);
        std::vector<Shortcut> rowsFor(const Group& group,const ActionContext& ctx,std::vector<Group>& path) const;
        void quickKey(Action action);
        void drawQuick(float x,float y,float w,float h);
        mutable Piccolo::UIDocument m_debug_ui;
        struct Candidate { TargetRef ref; float score; };
        std::vector<Candidate> m_targets;
        TargetRef m_selected;
        bool m_manual=false;
        bool selectTarget(Piccolo::Level& level,const TargetRef& ref);
        bool overview() const;
        void collectTargets(Piccolo::Level& level);
        Target interaction() const { return m_level.expired()?Target::None:m_selected.kind; }
        void cycleTarget();
        bool interact();
        std::string interactionHint() const;
        bool drawStory(float x, float y, float w, float h);
    };
}
