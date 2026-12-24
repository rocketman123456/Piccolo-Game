#pragma once

#include "editor/include/editor_history.h"
#include "editor/include/story_editor.h"
#include "runtime/function/story/story.h"
#include "story_editor_document.h"
#include "story_editor_timeline.h"

#include <optional>
#include <utility>
#include <vector>

namespace Piccolo
{
    class Level;

    struct StoryEditor::Studio
    {
        using String = std::string;
        using Object = Json::object;
        using Array = Json::array;

        StoryDocument document;
        String url, message, pendingUrl;
        bool visible {}, focus {}, focused {}, closing {}, switching {}, loaded {};
        Json root;
        Object states;
        String selected, jump, newState, newEvent, newEntry, newSchedule, filter, picker, flag;
        std::vector<String> matchesList, back, errors;
        bool rebuild {true}, reveal {true}, incoming {}, showErrors {}, playing {}, ticking {};
        StoryRuntime play;
        TimelineEditor timelineEditor;
        String actor, previewTime, previewError;
        int slot {-1}, routineTab {};
        bool allRoutines {};
        bool previewDirty {true}, rehearsalConditions {};
        int minutes {10};
        const char* catalog {"residents"};
        int page {};
        bool selectedBack {};

        // One slot per state; root holds the small non-state tables. Large scripts never enter
        // the undo queue wholesale and typing a line does not copy the state index.
        struct Edit
        {
            String state;
            std::optional<Json> before, after;
            bool empty() const { return before == after; }
            bool merge(const Edit& next)
            {
                if (state != next.state)
                    return false;
                after = next.after;
                return true;
            }
        };
        EditHistory<Edit> history;
        const Object& residents() const { return root["residents"].object_items(); }

        void navigate(const String& id, bool remember = true);
        void apply(const String& state, const std::optional<Json>& value);
        void change(const String& state, std::optional<Json> value);
        void step(bool redo);
        void load(String path);
        void check(bool publish, bool preview);
        void rehearsal();
        void content();
        void draw();

        bool select(const char* label, String& value, const Object& options, bool clear = true,
                    const Json* exclude = nullptr);
        void link(Json& node, const String& key, const char* label, bool speaker = false);
        void rules(Json& owner, const char* title, bool guard = false, bool schedule = false);
        void dialogue(Json& line);
        void statePanel();
        void script();
        void catalogs();
        void calendar();

        static constexpr std::pair<const char*, const char*> behaviors[] = {
            {"stay", "原地停留"}, {"wander", "自由漫步"}, {"home", "返回出生点"},
            {"goto", "前往定点"}, {"patrol", "循环巡逻"}};
        static const char* behaviorName(const Json& entry);
        void routinePreview();
        void routineInteractions(Json& entry);
        void recurrence(Json& entry);
        static std::shared_ptr<Level> activeLevel();
        Json firstPoint() const;
        void scenePoint(Json& point);
        static void routeDiagram(const Array& points, bool loop);
        void route(Json& entry, bool loop);
        void behaviorPanel(Json& entry);
        void routines();
    };
} // namespace Piccolo
