#include "story.h"
#include "story_detail.h"
#include <algorithm>

namespace Piccolo
{
    using namespace StoryDetail;

    const Json& StoryRuntime::routineAtMinute(const std::string& actor, std::int64_t minute) const
    {
        static const Json none;
        if (minute < 0) return none;
        const auto actorSlots = m_routines.find(actor);
        if (actorSlots == m_routines.end()) return none;
        return findRoutine(actorSlots->second, minute);
    }

    const Json& StoryRuntime::findRoutine(const std::vector<RoutineSlot>& slots, std::int64_t minute) const
    {
        static const Json none;
        const int date = static_cast<int>(minute / day), now = static_cast<int>(minute % day);
        for (const auto& slot : slots)
            if (slot.time.contains(date, now) && matchesAt(slot.entry["when"],minute)) return slot.entry;
        return none;
    }

    const Json& StoryRuntime::routine(const std::string& actor) const
    {
        return routineAtMinute(actor, m_minute);
    }

    const Json& StoryRuntime::routineAt(const std::string& actor, const std::string& dateTime) const
    {
        return routineAtMinute(actor, parseTime(dateTime));
    }

    void StoryRuntime::enterTimeline()
    {
        m_origins.clear();
        const auto& id = current()["timeline"];
        if (id.is_null())
        {
            m_timeline = {};
            return;
        }
        std::string error;
        m_timeline.start(m_definition["timelines"][id.string_value()], error); // validated at load
    }

    void StoryRuntime::confirmTimeline()
    {
        if (!m_timeline.dialogue().is_object()) return;
        m_timeline.confirm();
        ++m_revision;
    }

    void StoryRuntime::skipTimeline()
    {
        if (!m_timeline.active()) return;
        m_timeline.skip();
        ++m_revision;
    }

    const Json& StoryRuntime::movementOrigin(const std::string& actor, float x, float y, float z)
    {
        auto& p = m_origins[actor];
        if (p.is_null()) p = Json::array {x,y,z};
        return p;
    }

    bool StoryRuntime::restorePerformance(const Json& saved, std::string& error)
    {
        auto reject = [&](const std::string& field) {
            error = "存档字段无效：story." + field;
            return false;
        };
        std::map<std::string, RoutineProgress> progress;
        if (has(saved,"routines") && !saved["routines"].is_object()) return reject("routines");
        for (const auto& [name, value] : saved["routines"].object_items())
        {
            const auto& slots = m_definition["residents"][name]["routine"].array_items();
            const auto& id = value["id"];
            const auto slot = std::find_if(slots.begin(), slots.end(), [&](const Json& s) { return s["id"] == id; });
            const auto key = "routines." + name;
            if (slot == slots.end()) return reject(key + ".id");
            const auto& point = value["next_point"];
            const auto& wait = value["wait_seconds"];
            if (!integer(point) || size_t(point.int_value()) >= std::max<size_t>(1,(*slot)["points"].array_items().size()))
                return reject(key + ".next_point");
            if (!wait.is_number() || !(wait.number_value() >= 0 && wait.number_value() <= std::numeric_limits<float>::max()))
                return reject(key + ".wait_seconds");
            const auto& step=value["step"];
            const auto& steps=m_definition["behaviors"][(*slot)["sequence"].string_value()]["steps"].array_items();
            if (has(value,"step") && (!integer(step) || size_t(step.int_value())>steps.size())) return reject(key+".step");
            progress.emplace(name, RoutineProgress {value["id"].string_value(), point.int_value(), float(wait.number_value()),step.int_value()});
        }
        StoryTimeline timeline;
        Json::object origins;
        const auto& performance = saved["timeline"];
        if (!performance.is_null())
        {
            const auto& id = performance["id"];
            if (!id.is_string() || id != m_definition["states"][saved["state"].string_value()]["timeline"])
                return reject("timeline.id");
            if (!timeline.restore(m_definition["timelines"][id.string_value()], performance["playback"],error)) return false;
            if (!performance["origins"].is_object()) return reject("timeline.origins");
            for (const auto& [actor,p] : performance["origins"].object_items())
            {
                if ((actor != "$player" && !has(m_definition["residents"], actor)) || p.array_items().size()!=3)
                    return reject("timeline.origins."+actor);
                for (const auto& coord : p.array_items())
                    if (!coord.is_number() || !(std::abs(coord.number_value()) <= 1e7)) return reject("timeline.origins."+actor);
                origins.emplace(actor,p);
            }
        }
        m_progress = std::move(progress);
        m_origins = std::move(origins);
        m_timeline = std::move(timeline);
        return true;
    }
}
