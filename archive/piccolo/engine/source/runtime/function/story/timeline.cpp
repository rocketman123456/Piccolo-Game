#include "runtime/function/story/timeline.h"
#include "runtime/function/story/story_detail.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

namespace Piccolo
{
    namespace
    {
        using namespace StoryDetail;
        const Json none;

        bool number(const Json& value)
        {
            return value.is_number() && std::abs(value.number_value()) <= std::numeric_limits<float>::max();
        }

        bool unit(const Json& value)
        {
            return number(value) && value.number_value() >= 0 && value.number_value() <= 1;
        }

        bool point(const Json& value)
        {
            const auto& xyz = value.array_items();
            return xyz.size() == 3 && std::all_of(xyz.begin(), xyz.end(), [](const Json& n) {
                return number(n) && std::abs(n.number_value()) <= 1e7;
            });
        }

        double at(const Json& cue) { return cue["at"].number_value(); }
        double end(const Json& cue) { return at(cue) + cue["duration"].number_value(); }

        // Compare boundaries at the precision exposed to the player and world adapter.
        bool before(double a, double b) { return static_cast<float>(a) < static_cast<float>(b); }

        void checkTimeline(const Json& timeline, const Json* residents, const std::string& path,
                           std::vector<std::string>& errors)
        {
            const auto& duration = timeline["duration"];
            if (!number(duration) || !before(0, duration.number_value()))
                errors.push_back(path + ".duration：演出时长应大于 0 秒");
            if (!timeline["cues"].is_array())
                errors.push_back(path + ".cues：请填写事件数组");

            using Track = std::pair<std::string, std::string>;
            std::map<Track, std::map<double, double>> intervals;
            std::size_t index = 0;
            for (const auto& cue : timeline["cues"].array_items())
            {
                const auto p = path + ".cues[" + std::to_string(index++) + "]";
                const auto& type = cue["type"].string_value();
                const auto actor = [&](const std::string& field) {
                    const auto& id = cue[field].string_value();
                    if (!identifier(id) || (residents && id != "$player" && !has(*residents, id)))
                        errors.push_back(p + "." + field + "：请指定有效角色或 $player");
                };
                if (!number(cue["at"]) || at(cue) < 0 || at(cue) > duration.number_value())
                    errors.push_back(p + ".at：事件时间应在演出时长范围内");

                const bool track = type == "move" || type == "action";
                if (track || type == "fade" || (type == "camera" && has(cue, "duration")))
                {
                    if (!number(cue["duration"]) || cue["duration"].number_value() < 0 ||
                        (track && !before(at(cue), end(cue))) || before(duration.number_value(), end(cue)))
                        errors.push_back(p + ".duration：时长无效或超出演出范围");
                    else if (track && number(cue["at"]))
                    {
                        auto& spans = intervals[{type, cue["actor"].string_value()}];
                        auto next = spans.lower_bound(at(cue));
                        if ((next != spans.end() && before(next->first, end(cue))) ||
                            (next != spans.begin() && before(at(cue), std::prev(next)->second)))
                            errors.push_back(p + "：同一角色的 " + type + " 时间重叠");
                        else
                            spans.emplace_hint(next, at(cue), end(cue));
                    }
                }
                if (track)
                {
                    actor("actor");
                    if (type == "move" && !point(cue["to"]))
                        errors.push_back(p + ".to：请填写三维坐标 [x,y,z]");
                    if (type == "action" && !integer(cue["layer"]))
                        errors.push_back(p + ".layer：动作层应为非负整数");
                }
                else if (type == "camera")
                {
                    if (!point(cue["eye"]) || !point(cue["target"]) || cue["eye"] == cue["target"])
                        errors.push_back(p + "：镜头位置 eye 和目标 target 应为不同的三维坐标");
                    if (has(cue, "fov") && (!number(cue["fov"]) || cue["fov"].number_value() <= 0 ||
                                             cue["fov"].number_value() >= 180))
                        errors.push_back(p + ".fov：视场角应在 0 到 180 度之间（不含端点）");
                }
                else if (type == "fade")
                {
                    if (!unit(cue["opacity"]))
                        errors.push_back(p + ".opacity：黑屏不透明度应在 0 到 1 之间");
                }
                else if (type == "sound")
                {
                    if (has(cue, "actor"))
                        actor("actor");
                    if (!identifier(cue["clip"].string_value()))
                        errors.push_back(p + ".clip：请填写音效资源路径");
                    if (has(cue, "volume") && !unit(cue["volume"]))
                        errors.push_back(p + ".volume：音量应在 0 到 1 之间");
                }
                else if (type == "dialogue")
                {
                    if (has(cue, "speaker"))
                        actor("speaker");
                    if (!identifier(cue["text"].string_value()))
                        errors.push_back(p + ".text：请输入台词");
                }
                else
                    errors.push_back(p + ".type：未知的演出事件类型");
            }
        }

        double fraction(const Json& cue, double time)
        {
            return before(time, end(cue)) ? (time - at(cue)) / cue["duration"].number_value() : 1;
        }

        double fov(const Json& camera) { return camera["fov"].is_number() ? camera["fov"].number_value() : 60; }
        double mix(double a, double b, double t) { return a * (1 - t) + b * t; }

        Json coordinates(const Json& a, const Json& b, double t)
        {
            Json::array xyz;
            xyz.reserve(3);
            for (int i = 0; i < 3; ++i)
                xyz.emplace_back(mix(a[i].number_value(), b[i].number_value(), t));
            return xyz;
        }
    } // namespace

    std::vector<std::string> StoryTimeline::validate(const Json& definition)
    {
        std::vector<std::string> errors;
        const auto& timelines = definition["timelines"];
        if (StoryDetail::has(definition, "timelines") && !timelines.is_object())
            errors.push_back("timelines：演出列表应为对象");
        for (const auto& [id, timeline] : timelines.object_items())
        {
            if (!StoryDetail::identifier(id))
                errors.push_back("timelines：演出 ID 不能为空");
            checkTimeline(timeline, &definition["residents"], "timelines." + id, errors);
        }
        return errors;
    }

    bool StoryTimeline::start(const Json& timeline, std::string& error)
    {
        std::vector<std::string> errors;
        checkTimeline(timeline, nullptr, "timeline", errors);
        if (!errors.empty())
        {
            error = errors.front();
            return false;
        }
        error.clear();
        *this = StoryTimeline {};
        m_duration = timeline["duration"].number_value();
        m_cues = timeline["cues"].array_items();
        std::stable_sort(m_cues.begin(), m_cues.end(), [](const Json& a, const Json& b) { return at(a) < at(b); });
        m_active = m_armed = true;
        return true;
    }

    void StoryTimeline::sample(double time)
    {
        m_time = time;
        if (!m_fade.is_null())
        {
            const double t = fraction(m_fade, time);
            m_opacity = static_cast<float>(mix(m_opacityFrom, m_fade["opacity"].number_value(), t));
            if (t == 1)
                m_fade = none;
        }
        if (!m_cameraCue.is_null())
        {
            const double t = m_cameraFrom.is_null() ? 1 : fraction(m_cameraCue, time);
            if (t == 1)
            {
                m_camera = Json::object {{"eye", m_cameraCue["eye"]}, {"target", m_cameraCue["target"]},
                                        {"fov", fov(m_cameraCue)}};
                m_cameraFrom = m_cameraCue = none;
            }
            else if (t > 0)
            {
                m_camera = Json::object {{"eye", coordinates(m_cameraFrom["eye"], m_cameraCue["eye"], t)},
                                        {"target", coordinates(m_cameraFrom["target"], m_cameraCue["target"], t)},
                                        {"fov", mix(fov(m_cameraFrom), fov(m_cameraCue), t)}};
            }
        }
    }

    void StoryTimeline::apply(const Json& cue)
    {
        const auto& type = cue["type"].string_value();
        if (type == "move")
        {
            auto& tracks = m_tracks[cue["actor"].string_value()];
            tracks.previous = tracks.move;
            tracks.move = cue;
        }
        else if (type == "action")
            m_tracks[cue["actor"].string_value()].action = cue;
        else if (type == "camera")
        {
            sample(at(cue));
            m_cameraFrom = m_camera;
            m_cameraCue = cue;
        }
        else if (type == "fade")
        {
            sample(at(cue));
            m_opacityFrom = m_opacity;
            m_fade = cue;
        }
    }

    void StoryTimeline::tick(float dt)
    {
        m_sounds.clear();
        if (!m_active || !m_dialogue.is_null() || !std::isfinite(dt) || dt < 0)
            return;
        if (dt == 0 && !m_armed && (m_next == m_cues.size() || before(m_time, at(m_cues[m_next]))))
            return;
        m_armed = false;
        double target = m_time + dt;
        while (m_next < m_cues.size() && !before(target, at(m_cues[m_next])))
        {
            const auto& cue = m_cues[m_next++];
            target = std::max(target, at(cue));
            const auto& type = cue["type"].string_value();
            if (type == "dialogue")
            {
                sample(at(cue));
                m_dialogue = cue;
                return;
            }
            if (type == "sound")
                m_sounds.push_back(cue);
            else
                apply(cue);
        }
        m_active = before(target, m_duration);
        sample(m_active ? target : m_duration);
    }

    void StoryTimeline::confirm()
    {
        if (m_dialogue.is_null())
            return;
        m_sounds.clear();
        m_dialogue = none;
        m_active = m_next < m_cues.size() || before(m_time, m_duration);
    }

    void StoryTimeline::skip()
    {
        m_sounds.clear();
        m_dialogue = none;
        m_active = m_armed = false;
        while (m_next < m_cues.size())
            apply(m_cues[m_next++]);
        sample(m_duration);
    }

    const Json& StoryTimeline::action(const std::string& actor) const
    {
        const auto it = m_tracks.find(actor);
        if (it == m_tracks.end() || it->second.action.is_null() || !before(m_time, end(it->second.action)))
            return none;
        return it->second.action;
    }

    const Json& StoryTimeline::move(const std::string& actor) const
    {
        const auto it = m_tracks.find(actor);
        return it == m_tracks.end() ? none : it->second.move;
    }

    const Json& StoryTimeline::previousMove(const std::string& actor) const
    {
        const auto it = m_tracks.find(actor);
        return it == m_tracks.end() ? none : it->second.previous;
    }

    Json StoryTimeline::snapshot() const
    {
        if (!m_duration)
            return none;
        Json::object saved {{"time", m_time}, {"armed", m_armed}};
        // Only a dialogue barrier can split a group of simultaneous cues.
        if (!m_dialogue.is_null())
            saved["dialogue"] = static_cast<int>(m_next - 1);
        else if (!m_armed && m_next < m_cues.size() && !before(m_time, at(m_cues[m_next])))
            saved["confirmed"] = static_cast<int>(m_next - 1);
        return saved;
    }

    bool StoryTimeline::restore(const Json& timeline, const Json& saved, std::string& error)
    {
        StoryTimeline restored;
        if (!restored.start(timeline, error))
            return false;
        const double time = saved["time"].number_value();
        const bool armed = saved["armed"].bool_value();
        const bool paused = StoryDetail::has(saved, "dialogue");
        const bool confirmed = StoryDetail::has(saved, "confirmed");
        error = "演出存档的时间或对话位置无效";
        if (!number(saved["time"]) || time < 0 || time > restored.m_duration || !saved["armed"].is_bool() ||
            (armed && (time != 0 || paused || confirmed)) || (paused && confirmed))
            return false;
        if (!armed)
        {
            auto& cues = restored.m_cues;
            std::size_t limit = cues.size();
            if (paused || confirmed)
            {
                const auto& index = saved[paused ? "dialogue" : "confirmed"];
                if (!StoryDetail::integer(index) || index.number_value() >= cues.size())
                    return false;
                limit = static_cast<std::size_t>(index.int_value()) + 1;
                const auto& line = cues[limit - 1];
                if (at(line) != time || line["type"].string_value() != "dialogue")
                    return false;
                if (paused)
                    restored.m_dialogue = line;
            }
            while (restored.m_next < limit && !before(time, at(cues[restored.m_next])))
                restored.apply(cues[restored.m_next++]);
            restored.sample(time);
            restored.m_armed = false;
            restored.m_active = paused || restored.m_next < cues.size() || before(time, restored.m_duration);
        }
        *this = std::move(restored);
        error.clear();
        return true;
    }
} // namespace Piccolo
