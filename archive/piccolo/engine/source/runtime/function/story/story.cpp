#include "runtime/function/story/story.h"
#include "runtime/function/story/story_detail.h"

#include <algorithm>
#include <utility>

namespace Piccolo
{
    using namespace StoryDetail;

    namespace
    {
        const Json& lookup(const Json::object& values, const std::string& key)
        {
            static const Json missing;
            const auto it = values.find(key);
            return it == values.end() ? missing : it->second;
        }

        const std::string& destination(const Json& line, const Json& choice)
        {
            return (choice["next"].is_string() ? choice : line)["next"].string_value();
        }
    } // namespace

    bool StoryRuntime::load(Json definition, std::string& error)
    {
        const auto errors = validate(definition);
        if (!errors.empty())
        {
            error = errors.front();
            return false;
        }
        StoryRuntime fresh;
        fresh.m_definition = std::move(definition);
        fresh.restoreWorld({});
        fresh.m_secondsPerMinute = fresh.m_definition["clock"]["seconds_per_minute"].number_value();
        fresh.m_state = fresh.m_definition["initial"].string_value();
        Json::object fallback;
        for (const auto& [id, resident] : fresh.m_definition["residents"].object_items())
        {
            const auto& text = fresh.current()[id]["text"];
            if (text.is_string())
                fallback.emplace(id, Json::object {{"text", text}});

            const auto& entries = resident["routine"].array_items();
            if (entries.empty())
                continue;
            auto& slots = fresh.m_routines[id];
            slots.reserve(entries.size());
            for (const auto& entry : entries)
                slots.push_back({entry, RoutineTime(entry)});
        }
        fresh.m_fallback = std::move(fallback);

        const auto& schedules = fresh.m_definition["schedules"].array_items();
        for (std::size_t i = 0; i < schedules.size(); ++i)
        {
            const auto& at = schedules[i]["at"].string_value();
            const bool daily = at.size() == 5;
            (daily ? fresh.m_daily : fresh.m_once).push_back({parseTime(at, daily), i});
        }
        for (const auto& [id,event] : fresh.m_definition["rules"].object_items())
        {
            if (event["trigger"]!="time") continue;
            const auto& at=event["target"].string_value();
            const bool daily=at.size()==5;
            (daily ? fresh.m_daily : fresh.m_once).push_back({parseTime(at,daily),schedules.size(),id});
        }
        const auto earlier = [](const Appointment& a, const Appointment& b) { return a.minute < b.minute; };
        std::stable_sort(fresh.m_daily.begin(), fresh.m_daily.end(), earlier);
        std::stable_sort(fresh.m_once.begin(), fresh.m_once.end(), earlier);

        const auto& entry = fresh.effect(fresh.current()["effects"]);
        fresh.apply(entry);
        fresh.enterTimeline();
        const auto start = startTime(fresh.m_definition);
        fresh.m_minute = start - 1;
        fresh.runUntil(start + entry["minutes"].int_value());
        fresh.m_revision = m_revision + 1;
        *this = std::move(fresh);
        error.clear();
        return true;
    }

    const Json& StoryRuntime::line(const std::string& state, const std::string& speaker) const
    {
        const auto& local = m_definition["states"][state][speaker];
        return local.is_object() ? local : m_fallback[speaker];
    }

    StoryRuntime::Interaction StoryRuntime::interaction(const Json& slot, const std::string& actor, std::int64_t minute) const
    {
        const auto& special = slot["special"];
        if (special.is_object() && (!has(special, "from") || special["from"] == m_state) &&
            canAct({}, special, special["next"].string_value(), minute))
            return {special, Interaction::Special};
        if (slot["dialogue"].is_object() || slot["silent"].bool_value())
            return {slot["dialogue"], Interaction::Scheduled};
        return {line(m_state, actor), Interaction::Script};
    }

    StoryRuntime::Interaction StoryRuntime::interactionAt(const std::string& actor, const std::string& dateTime) const
    {
        const auto minute = parseTime(dateTime);
        return interaction(routineAtMinute(actor, minute), actor, minute);
    }

    const Json& StoryRuntime::dialogue() const
    {
        // Scripted continuations bypass the calendar, even for the same actor.
        return m_spokenSlot.source == Interaction::Script ? line(m_state, m_speaker) : m_spokenSlot.speech;
    }

    bool StoryRuntime::canTalk(const std::string& speaker) const
    {
        return has(m_definition["residents"], speaker) && interaction(routine(speaker), speaker, m_minute).speech.is_object();
    }

    bool StoryRuntime::talk(const std::string& speaker)
    {
        if (m_timeline.active() || !m_speaker.empty() || !has(m_definition["residents"], speaker))
            return false;
        if (!canTalk(speaker)) return false;
        const bool triggered = signal("talk",speaker);
        if (m_timeline.active()) return true;
        const auto& slot = routine(speaker);
        const auto [speech, source] = interaction(slot, speaker, m_minute);
        if (!speech.is_object()) return triggered;
        if (source != Interaction::Script)
            m_spokenSlot = {slot["id"], speech, source};
        m_speaker = speaker;
        ++m_revision;
        return true;
    }

    void StoryRuntime::closeDialogue()
    {
        if (!m_speaker.empty())
        {
            m_speaker.clear();
            m_spokenSlot = {};
            ++m_revision;
        }
    }

    bool StoryRuntime::matchesAt(const Json& when,std::int64_t minute) const
    {
        if (when.is_null()) return true;
        for (const auto& term : when["all"].array_items()) if (!matchesAt(term,minute)) return false;
        if (has(when,"any") && std::none_of(when["any"].array_items().begin(),when["any"].array_items().end(),
            [&](const auto& term){return matchesAt(term,minute);})) return false;
        if (has(when,"not") && matchesAt(when["not"],minute)) return false;
        if (has(when,"use") && !matchesAt(m_definition["conditions"][when["use"].string_value()],minute)) return false;
        if (has(when,"weather") && when["weather"]!=weather()) return false;
        if (has(when,"state") && when["state"]!=m_state) return false;
        if (has(when,"time") && !RoutineTime(when["time"]).contains(int(minute/day),int(minute%day))) return false;
        if (money()<when["money"].int_value()) return false;
        for (const auto& [actor,minimum] : when["affection"].object_items())
            if (affection(actor)<minimum.int_value()) return false;
        for (const auto& [id, value] : when["flags"].object_items())
            if (lookup(m_flags, id).bool_value() != value.bool_value())
                return false;
        for (const auto& [id, value] : when["quests"].object_items())
            if (lookup(m_quests, id) != value)
                return false;
        for (const auto& id : when["clues"].array_items())
            if (!hasClue(id.string_value()))
                return false;
        for (const auto& [id, count] : when["items"].object_items())
            if (lookup(m_items, id).int_value() < count.int_value())
                return false;
        return true;
    }

    bool StoryRuntime::canAct(const Json& line, const Json& action, const std::string& next, std::int64_t minute) const
    {
        if (!matchesAt(action["when"],minute))
            return false;
        // Verify every intermediate balance, including entry costs, before mutating anything.
        const Json* stages[] = {&effect(line["effects"]), &effect(action["effects"]), &effect(m_definition["states"][next]["effects"])};
        auto end = minute;
        std::int64_t balance=money();
        for (int i = 0; i < 3; ++i)
        {
            end += (*stages[i])["minutes"].int_value();
            balance += (*stages[i])["money"].int_value();
            if (balance<0 || balance>std::numeric_limits<int>::max()) return false;
            for (const auto& [id, delta] : (*stages[i])["items"].object_items())
            {
                std::int64_t count = lookup(m_items, id).int_value();
                for (int j = 0; j < i; ++j)
                    count += (*stages[j])["items"][id].int_value();
                count += delta.int_value();
                if (count < 0 || count > std::numeric_limits<int>::max())
                    return false;
            }
        }
        return end < endTime;
    }

    void StoryRuntime::apply(const Json& effects)
    {
        if (effects["weather"].is_string()) m_world.weather=effects["weather"].string_value();
        m_world.money+=effects["money"].int_value();
        for (const auto& [id,delta] : effects["affection"].object_items())
            m_world.affection[id]=std::clamp(affection(id)+delta.int_value(),0,100);
        for (const auto& [id, value] : effects["flags"].object_items())
            m_flags[id] = value;
        for (const auto& [id, value] : effects["quests"].object_items())
            m_quests[id] = value;
        for (const auto& clue : effects["clues"].array_items())
            m_clues.insert(clue.string_value());
        for (const auto& [id, delta] : effects["items"].object_items())
        {
            const int count = lookup(m_items, id).int_value() + delta.int_value();
            if (count == 0)
                m_items.erase(id);
            else
                m_items[id] = count;
        }
    }

    void StoryRuntime::act(const Json& line, const Json& action, const std::string& next)
    {
        const auto& initial=effect(line["effects"]);
        const auto& changes=effect(action["effects"]);
        apply(initial);
        apply(changes);
        const auto& entry = effect(m_definition["states"][next]["effects"]);
        if (!next.empty())
        {
            m_state = next;
            apply(entry);
            m_speaker.clear();
            enterTimeline();
        }
        ++m_revision;
        const auto end = m_minute + initial["minutes"].int_value() + changes["minutes"].int_value() +
                         entry["minutes"].int_value();
        // Schedules cannot consume time, even indirectly via their destination's entry effects.
        if (end > m_minute)
            runUntil(end);
    }

    bool StoryRuntime::available(int index) const
    {
        if (m_timeline.active() || m_speaker.empty() || index < -1)
            return false;
        const auto& speech = dialogue();
        const auto& choices = speech["choices"].array_items();
        if (index == -1)
        {
            for (const auto& choice : choices)
                if (canAct(speech, choice, destination(speech, choice), m_minute))
                    return false;
            return true;
        }
        if (static_cast<std::size_t>(index) >= choices.size())
            return false;
        const auto& choice = choices[index];
        return canAct(speech, choice, destination(speech, choice), m_minute);
    }

    bool StoryRuntime::choose(int index)
    {
        if (!available(index))
            return false;
        const Json speech = dialogue();
        const Json noChoice;
        const auto& choice = index < 0 ? noChoice : speech["choices"][index];
        const auto& next = destination(speech, choice);
        m_speaker.clear();
        m_spokenSlot = {};
        if (index < 0 && (!speech["choices"].array_items().empty() || !canAct(speech, choice, next, m_minute)))
        {
            ++m_revision;
            return true;
        }
        act(speech, choice, next);
        const auto& follow = (choice["continue_with"].is_string() ? choice : speech)["continue_with"].string_value();
        if (!follow.empty() && line(m_state, follow).is_object())
            m_speaker = follow;
        return true;
    }

    bool StoryRuntime::inspect(const std::string& event)
    {
        if (m_timeline.active() || !m_speaker.empty()) return false;
        const auto before=m_state;
        const bool triggered=signal("inspect",event);
        if (before!=m_state || m_timeline.active()) return true;
        const auto& next = current()["events"][event].string_value();
        if (next.empty() || !canAct({}, {}, next, m_minute)) return triggered;
        act({}, {}, next);
        return true;
    }

    void StoryRuntime::runUntil(std::int64_t end)
    {
        // Merge absolute and daily appointments in (now, end], retaining author order on ties.
        // The clock itself is the save cursor: restore never replays an appointment at 'now'.
        const auto before = [](std::int64_t time, const Appointment& a) { return time < a.minute; };
        auto once = std::upper_bound(m_once.begin(), m_once.end(), m_minute, before);
        auto midnight = (m_minute + 1) / day * day;
        auto daily = std::upper_bound(m_daily.begin(), m_daily.end(), m_minute - midnight, before);
        const auto& schedules = m_definition["schedules"];
        for (;;)
        {
            if (daily == m_daily.end() && !m_daily.empty())
            {
                daily = m_daily.begin();
                midnight += day;
            }
            const auto a = once == m_once.end() ? endTime : once->minute;
            const auto b = daily == m_daily.end() ? endTime : midnight + daily->minute;
            if (std::min(a, b) > end)
                break;
            m_minute = std::min(a, b);
            const bool takeOnce = a < b || (a == b && once->index < daily->index);
            const auto& appointment = takeOnce ? *once++ : *daily++;
            if (!appointment.rule.empty()) {fire(appointment.rule); continue;}
            const auto& event = schedules[appointment.index];
            const auto& next = event["next"].string_value();
            if (canAct({}, event, next, m_minute))
                act({}, event, next);
        }
        m_minute = end;
    }

    bool StoryRuntime::canAdvance(int minutes) const
    {
        return m_definition.is_object() && !m_timeline.active() && m_speaker.empty() && minutes >= 0 && m_minute + minutes < endTime;
    }

    bool StoryRuntime::advance(int minutes)
    {
        if (!canAdvance(minutes))
            return false;
        if (minutes > 0)
            runUntil(m_minute + minutes);
        return true;
    }

    void StoryRuntime::tick(float seconds)
    {
        if (m_timeline.active())
        {
            const bool waiting = m_timeline.dialogue().is_object();
            m_timeline.tick(seconds);
            if (!m_timeline.active() || waiting != m_timeline.dialogue().is_object())
                ++m_revision;
            return;
        }
        if (!m_speaker.empty() || !std::isfinite(seconds) || seconds <= 0)
            return;
        const double step = m_secondsPerMinute;
        if (step == 0)
            return;
        const double elapsed = m_elapsed + seconds;
        if (elapsed < step)
        {
            m_elapsed = elapsed;
            return;
        }
        // Use the same quotient for the clock and remainder: fmod(1.0, 0.1) is almost 0.1.
        const double minutes = std::floor(elapsed / step);
        if (minutes >= endTime - m_minute)
            return;
        m_elapsed = std::max(0.0, elapsed - minutes * step);
        runUntil(m_minute + std::int64_t(minutes));
    }

    std::string StoryRuntime::dateTime() const { return formatTime(m_minute); }

    double StoryRuntime::hourOfDay() const
    {
        const double step = m_secondsPerMinute;
        return (m_minute % day + (step > 0 ? m_elapsed / step : 0.0)) / 60.0;
    }

    Json StoryRuntime::snapshot() const
    {
        Json::object data {{"version", 1}, {"state", m_state}, {"speaker", m_speaker}, {"time", dateTime()},
                           {"elapsed", m_elapsed}, {"quests", m_quests}, {"items", m_items},
                           {"flags", m_flags}, {"clues", m_clues}};
        data["world"] = Json::object {{"weather",weather()},{"money",money()},{"affection",m_world.affection},
                                      {"stock",m_world.inventory},{"fired",m_world.fired}};
        if (m_spokenSlot.source != Interaction::Script)
            data["routine_dialogue"] = Json::object {{"id", m_spokenSlot.id}, {"special", m_spokenSlot.source == Interaction::Special}};
        Json::object routines;
        for (const auto& [actor, progress] : m_progress)
            if (!progress.id.empty())
                routines[actor] = Json::object {{"id", progress.id}, {"next_point", progress.nextPoint},
                                                {"wait_seconds", progress.wait},{"step",progress.step}};
        data["routines"] = std::move(routines);
        if (m_timeline.active())
            data["timeline"] = Json::object {{"id", current()["timeline"]}, {"playback", m_timeline.snapshot()},
                                             {"origins", m_origins}};
        return data;
    }

    bool StoryRuntime::restore(const Json& saved, std::string& error)
    {
        const auto reject = [&](const std::string& key) {
            error = "剧情存档无效：" + key;
            return false;
        };
        if (!m_definition.is_object() || saved["version"].number_value() != 1)
            return reject("未加载剧情或存档版本不兼容");
        const auto& state = saved["state"].string_value();
        const auto& speaker = saved["speaker"].string_value();
        if (!has(m_definition["states"], state))
            return reject("state 未知状态 " + state);
        if (!saved["speaker"].is_string() || (!speaker.empty() && !has(m_definition["residents"], speaker)))
            return reject("speaker 无对应对话 " + speaker);
        const auto time = parseTime(saved["time"].string_value());
        if (time < startTime(m_definition))
            return reject("time 日期无效或早于开局");
        const auto elapsed = saved["elapsed"].number_value();
        const auto step = m_secondsPerMinute;
        if (!saved["elapsed"].is_number() || !std::isfinite(elapsed) || elapsed < 0 ||
            (step == 0 ? elapsed != 0 : elapsed >= step))
            return reject("elapsed 分钟内经过秒数越界");
        for (const auto* key : {"flags", "items", "quests"})
            if (!saved[key].is_object())
                return reject(std::string(key) + " 应为对象");
        for (const auto& [id, value] : saved["flags"].object_items())
            if (!identifier(id) || !value.is_bool())
                return reject("flags." + id);
        for (const auto& [id, value] : saved["items"].object_items())
            if (!has(m_definition["items"], id) || !integer(value, 1))
                return reject("items." + id);
        for (const auto& [id, value] : saved["quests"].object_items())
            if (!has(m_definition["quests"], id) || !status(value))
                return reject("quests." + id);
        if (!saved["clues"].is_array())
            return reject("clues 应为数组");
        std::set<std::string> clues;
        for (const auto& id : saved["clues"].array_items())
            if (!has(m_definition["clues"], id.string_value()) || !clues.insert(id.string_value()).second)
                return reject("clues 未知或重复线索 " + id.string_value());

        StoryRuntime restored;
        restored.m_definition = m_definition;
        if (!restored.restoreWorld(saved["world"])) return reject("world");
        restored.m_state = state;
        restored.m_minute = time;
        restored.m_flags = saved["flags"].object_items();
        restored.m_items = saved["items"].object_items();
        restored.m_quests = saved["quests"].object_items();
        restored.m_clues = std::move(clues);
        if (has(saved, "routine_dialogue"))
        {
            const auto it = m_routines.find(speaker);
            if (it == m_routines.end()) return reject("routine_dialogue");
            const auto& slot = restored.findRoutine(it->second, time);
            const auto [speech, source] = restored.interaction(slot, speaker, time);
            const auto& open = saved["routine_dialogue"];
            if (slot["id"] != open["id"] || !speech.is_object() || source == Interaction::Script ||
                open["special"] != Json(source == Interaction::Special))
                return reject("routine_dialogue");
            restored.m_spokenSlot = {slot["id"], speech, source};
        }
        else if (!speaker.empty() && !line(state, speaker).is_object())
            return reject("speaker 无对应对话 " + speaker);
        if (!restorePerformance(saved, error)) return false;
        m_world=std::move(restored.m_world);
        m_state = state;
        m_speaker = speaker;
        m_minute = time;
        m_elapsed = elapsed;
        m_spokenSlot = std::move(restored.m_spokenSlot);
        m_flags = std::move(restored.m_flags);
        m_items = std::move(restored.m_items);
        m_quests = std::move(restored.m_quests);
        m_clues = std::move(restored.m_clues);
        ++m_revision;
        error.clear();
        return true;
    }
} // namespace Piccolo
