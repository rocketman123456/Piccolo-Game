#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/story/timeline.h"
#include "runtime/function/story/story_detail.h"
#include <map>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace Piccolo
{
    class StoryRuntime
    {
    public:
        static std::vector<std::string> validate(const Json& definition);
        bool load(Json definition, std::string& error);
        const Json& definition() const { return m_definition; }
        const Json& current() const { return m_definition["states"][m_state]; }
        const std::string& state() const { return m_state; }
        const std::string& speaker() const { return m_speaker; }
        const Json& dialogue() const;
        bool canTalk(const std::string& speaker) const;
        bool talk(const std::string& speaker);
        // Indices refer to the original choices array. -1 continues or dismisses a fully gated line.
        bool available(int index) const;
        bool choose(int index);
        void closeDialogue();
        bool inspect(const std::string& event);

        void tick(float seconds);
        bool advance(int minutes);
        std::string dateTime() const;
        double hourOfDay() const;
        const Json& routine(const std::string& actor) const;
        const Json& routineAt(const std::string& actor, const std::string& dateTime) const;
        struct Interaction
        {
            const Json& speech;
            enum Source { Script, Scheduled, Special } source;
        };
        Interaction interactionAt(const std::string& actor, const std::string& dateTime) const;
        struct RoutineProgress
        {
            std::string id;
            int nextPoint {};
            float wait {};
        };
        RoutineProgress& progress(const std::string& actor) { return m_progress[actor]; }
        const StoryTimeline& timeline() const { return m_timeline; }
        void confirmTimeline();
        void skipTimeline();
        const Json& movementOrigin(const std::string& actor, float x, float y, float z);
        const Json::object& quests() const { return m_quests; }
        const Json::object& items() const { return m_items; }
        const Json::object& flags() const { return m_flags; }
        bool hasClue(const std::string& id) const { return m_clues.count(id) != 0; }
        Json snapshot() const;
        bool restore(const Json& snapshot, std::string& error);
        std::uint64_t revision() const { return m_revision; }

    private:
        struct Appointment
        {
            std::int64_t minute;
            std::size_t index;
        };
        struct RoutineSlot
        {
            Json entry;
            StoryDetail::RoutineTime time;
        };
        const Json& line(const std::string& state, const std::string& speaker) const;
        bool matches(const Json& when) const;
        bool canAct(const Json& line, const Json& action, const std::string& next, std::int64_t minute) const;
        void act(const Json& line, const Json& action, const std::string& next);
        void apply(const Json& effects);
        void runUntil(std::int64_t end);

        const Json& routineAtMinute(const std::string& actor, std::int64_t minute) const;
        const Json& findRoutine(const std::vector<RoutineSlot>& slots, std::int64_t minute) const;
        Interaction interaction(const Json& slot, const std::string& actor, std::int64_t minute) const;
        void enterTimeline();
        bool restorePerformance(const Json& saved, std::string& error);
        std::map<std::string, std::vector<RoutineSlot>> m_routines;
        std::map<std::string, RoutineProgress> m_progress;
        StoryTimeline m_timeline;
        Json::object m_origins;
        Json m_definition, m_fallback;
        struct SpokenSlot
        {
            Json id, speech;
            Interaction::Source source {Interaction::Script};
        } m_spokenSlot;
        std::string m_state, m_speaker;
        Json::object m_quests, m_items, m_flags;
        std::set<std::string> m_clues;
        std::vector<Appointment> m_once, m_daily;
        std::int64_t m_minute {0};
        double m_secondsPerMinute {0}, m_elapsed {0};
        std::uint64_t m_revision {0};
    };
} // namespace Piccolo
