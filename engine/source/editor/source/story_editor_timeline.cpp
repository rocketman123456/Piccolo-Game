#include "story_editor_timeline.h"
#include "story_editor_widgets.h"

#include "editor/include/editor_widgets.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/render/render_camera.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace Piccolo
{
    namespace
    {
        using namespace ImGui;
        using namespace EditorWidgets;
        using namespace StoryWidgets;

        struct Lane
        {
            const char* type;
            const char* label;
            ImU32 color;
        };
        constexpr Lane tracks[] {{"move", "走位", accent}, {"camera", "镜头", blue}, {"action", "动作", warm},
                                 {"sound", "音效", IM_COL32(183, 155, 244, 255)}, {"fade", "黑屏", muted},
                                 {"dialogue", "对话", IM_COL32(251, 151, 169, 255)}};

        const Lane* track(const Json& cue)
        {
            for (const auto& lane : tracks)
                if (cue["type"].string_value() == lane.type)
                    return &lane;
            return nullptr;
        }

        double seconds(double value) { return std::round(value * 1000.) / 1000.; }

        Json makeCue(std::string_view type, double at)
        {
            Object cue {{"type", String(type)}, {"at", at}};
            if (type == "move" || type == "action")
            {
                cue["actor"] = "$player";
                cue["duration"] = 1;
                if (type == "move") cue["to"] = Array {0, 0, 0};
                else cue["layer"] = 0;
            }
            else if (type == "camera")
            {
                cue["eye"] = Array {0, -5, 2};
                cue["target"] = Array {0, 0, 1};
            }
            else if (type == "fade")
            {
                cue["opacity"] = 1;
                cue["duration"] = 1;
            }
            else if (type == "sound") cue["clip"] = "";
            else cue["text"] = "";
            return cue;
        }

        void actor(Json& cue, const Object& residents, const char* key, const char* label, const char* none = nullptr)
        {
            const String& id = cue[key].string_value();
            if (!BeginCombo(label, id.empty() ? none : id.c_str())) return;
            const char* pick = nullptr;
            if (none && Selectable(none, id.empty())) pick = "";
            if (Selectable("主角 ($player)", id == "$player")) pick = "$player";
            for (const auto& [name, resident] : residents)
            {
                if (Selectable(name.c_str(), id == name)) pick = name.c_str();
                SameLine();
                TextDisabled("%s", resident["label"].string_value().c_str());
            }
            EndCombo();
            if (pick) put(cue, key, *pick ? Json(pick) : Json());
        }

        Json xyz(const Vector3& v) { return Array {v.x, v.y, v.z}; }

        void point(Json& cue, const char* key, const char* label, const GObject* object = nullptr)
        {
            const auto& p = cue[key];
            float values[] {float(p[0].number_value()), float(p[1].number_value()), float(p[2].number_value())};
            if (DragFloat3(label, values, .01f)) put(cue, key, Array {values[0], values[1], values[2]});
            if (object)
                if (const auto* pose = object->tryGetComponentConst(TransformComponent))
                    if (Button("使用场景选中物体的位置")) put(cue, key, xyz(pose->getAuthoredTransform().m_position));
        }

        void inspector(Json& cue, const Object& residents, const GObject* selected, const RenderCamera* camera)
        {
            const auto* lane = track(cue);
            if (BeginCombo("片段类型", lane ? lane->label : "未知"))
            {
                for (const auto& choice : tracks)
                    if (Selectable(choice.label, &choice == lane) && &choice != lane)
                        cue = makeCue(choice.type, cue["at"].number_value());
                EndCombo();
            }
            SetItemTooltip("更换类型会重置片段内容，保留开始时间。");
            const String type = cue["type"].string_value();
            double at = cue["at"].number_value();
            if (InputDouble("开始秒数", &at, .1, 1, "%.3f")) put(cue, "at", std::max(0., seconds(at)));
            if (type == "move" || type == "action" || type == "fade" || type == "camera")
            {
                double span = cue["duration"].number_value();
                if (InputDouble("持续秒数", &span, .1, 1, "%.3f"))
                    put(cue, "duration", std::max(type == "move" || type == "action" ? .001 : 0., seconds(span)));
            }
            if (type == "move" || type == "action") actor(cue, residents, "actor", "角色");
            if (type == "move") point(cue, "to", "终点 XYZ", selected);
            if (type == "action")
            {
                int layer = cue["layer"].int_value();
                if (InputInt("动画层（从 0 开始）", &layer)) put(cue, "layer", std::max(0, layer));
            }
            if (type == "camera")
            {
                TextDisabled("持续 0 秒直接切换，否则从上一镜头过渡。");
                point(cue, "eye", "机位 XYZ");
                point(cue, "target", "目标 XYZ", selected);
                float fov = cue["fov"].is_number() ? float(cue["fov"].number_value()) : 60.f;
                if (SliderFloat("水平视角（度）", &fov, .1f, 179.9f, "%.1f", ImGuiSliderFlags_AlwaysClamp))
                    put(cue, "fov", seconds(fov));
                if (camera && Button("复制场景镜头"))
                {
                    put(cue, "eye", xyz(camera->position()));
                    put(cue, "target", xyz(camera->position() + camera->forward()));
                    put(cue, "fov", camera->getFOV().x);
                }
            }
            if (type == "fade" || type == "sound")
            {
                const bool sound = type == "sound";
                const char* key = sound ? "volume" : "opacity";
                float value = cue[key].is_number() ? float(cue[key].number_value()) : 1.f;
                if (SliderFloat(sound ? "音量" : "黑屏不透明度", &value, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp))
                    put(cue, key, seconds(value));
            }
            if (type == "sound" || type == "dialogue")
            {
                const bool line = type == "dialogue";
                if (line) actor(cue, residents, "speaker", "说话人", "旁白");
                else actor(cue, residents, "actor", "声源", "无角色");
                const char* key = line ? "text" : "clip";
                static thread_local String text;
                text = cue[key].string_value();
                const bool changed = line ? multiline("台词", text, {0, GetTextLineHeightWithSpacing() * 4}) :
                                            input("音效资源路径", text);
                if (changed) put(cue, key, text);
            }
        }

        void describe(char* buffer, size_t size, const Json& cue, int index)
        {
            const auto* lane = track(cue);
            const auto& detail = cue[cue["actor"].is_string() ? "actor" : cue["text"].is_string() ? "text" : "clip"].string_value();
            std::snprintf(buffer, size, "#%d  %.3f 秒  %s  %.*s", index + 1, cue["at"].number_value(),
                          lane ? lane->label : "未知", int(std::min(detail.size(), detail.find_first_of("\r\n"))), detail.c_str());
        }
    } // namespace

    void TimelineEditor::select(const String& id)
    {
        m_id = id;
        m_selected = m_drag = -1;
        m_cursor = 0;
        m_playing = false;
        m_source = {};
    }

    bool TimelineEditor::lanes(const Array& cues, float duration, Json& edited)
    {
        const auto p = GetCursorScreenPos();
        const float row = GetFrameHeight(), width = std::max(100.f, GetContentRegionAvail().x);
        const float left = p.x + GetFontSize() * 2.8f, right = p.x + width - 8;
        const float height = row * (1 + std::size(tracks)), scale = std::max(1.f, right - left) / duration;
        InvisibleButton("##轨道", {width, height});
        auto* draw = GetWindowDrawList();
        for (int i = 0; i < int(std::size(tracks)); ++i)
        {
            const float y = p.y + (i + 1) * row;
            draw->AddRectFilled({left, y}, {right, y + row - 1}, GetColorU32(ImGuiCol_FrameBg));
            draw->AddText({p.x, y + GetStyle().FramePadding.y}, tracks[i].color, tracks[i].label);
        }
        const int ticks = std::clamp(int((right - left) / 80), 1, 12);
        for (int i = 0; i <= ticks; ++i)
        {
            const float x = left + (right - left) * i / ticks;
            char label[32];
            std::snprintf(label, sizeof(label), "%.2f", duration * i / ticks);
            draw->AddText({std::min(x, right - CalcTextSize(label).x), p.y}, muted, label);
            draw->AddLine({x, p.y + row}, {x, p.y + height}, IM_COL32(255, 255, 255, 35));
        }
        int hit = -1;
        for (int i = 0; i < int(cues.size()); ++i)
        {
            const auto& cue = cues[i];
            const auto* lane = track(cue);
            if (!lane) continue;
            const float y = p.y + (1 + (lane - tracks)) * row;
            const float x = left + std::clamp(float(cue["at"].number_value()), 0.f, duration) * scale;
            const float end = std::min(right, x + float(cue["duration"].number_value()) * scale);
            const ImVec2 a {x - 3, y + 3}, b {std::max(x + 4, end), y + row - 3};
            draw->AddRectFilled(a, b, lane->color, 3);
            if (i == m_selected) draw->AddRect(a, b, IM_COL32_WHITE, 3.f, 2.f);
            if (IsItemHovered() && IsMouseHoveringRect(a, b)) hit = i;
        }
        if (hit >= 0)
        {
            char label[256];
            describe(label, sizeof(label), cues[hit], hit);
            SetTooltip("%s", label);
        }
        if (IsItemClicked())
        {
            m_drag = hit;
            if (hit >= 0)
            {
                m_selected = hit;
                m_dragStart = float(cues[hit]["at"].number_value());
            }
        }
        bool changed = false;
        if (IsItemActive())
        {
            m_playing = false;
            if (m_drag >= 0 && m_drag < int(cues.size()))
            {
                const auto& cue = cues[m_drag];
                m_cursor = float(cue["at"].number_value());
                if (IsMouseDragging(0))
                {
                    const float limit = std::max(0.f, duration - float(cue["duration"].number_value()));
                    const double at = seconds(std::clamp(m_dragStart + GetMouseDragDelta().x / scale, 0.f, limit));
                    m_cursor = float(at);
                    if (at != cue["at"].number_value())
                    {
                        edited = cue;
                        put(edited, "at", at);
                        changed = true;
                    }
                }
            }
            else m_cursor = std::clamp((GetIO().MousePos.x - left) / scale, 0.f, duration);
        }
        const float x = left + m_cursor * scale;
        draw->AddLine({x, p.y + row - 4}, {x, p.y + height}, IM_COL32_WHITE, 2);
        return changed;
    }

    void TimelineEditor::seek(const Json& timeline, float time)
    {
        m_source = timeline;
        m_error.clear();
        if (!m_preview.start(timeline, m_error)) return;
        m_preview.tick(time);
        // Scrubbing past a blocking line consumes it, landing on a line keeps it open.
        while (!m_preview.dialogue().is_null() && m_preview.time() < time)
        {
            m_preview.confirm();
            m_preview.tick(time - m_preview.time());
        }
        m_cursor = m_preview.time();
    }

    void TimelineEditor::transport(const Json& timeline, const Object& residents, float duration)
    {
        SeparatorText("静音预览 · 不改变场景");
        if (Button("回到开头"))
        {
            m_playing = false;
            seek(timeline, 0);
        }
        SameLine();
        if (SliderFloat("预览秒数", &m_cursor, 0, duration, "%.3f", ImGuiSliderFlags_AlwaysClamp)) m_playing = false;
        if (&m_source.object_items() != &timeline.object_items() || (m_error.empty() && m_cursor != m_preview.time()))
        {
            m_playing = false;
            seek(timeline, m_cursor);
        }
        if (!m_error.empty())
        {
            TextWrapped("无法预览：%s", m_error.c_str());
            return;
        }
        if (Button(m_playing ? "暂停预览" : "静音播放"))
        {
            if (!m_preview.active()) seek(timeline, 0);
            m_playing = !m_playing;
        }
        if (m_playing && m_preview.dialogue().is_null())
        {
            m_preview.tick(GetIO().DeltaTime);
            m_cursor = m_preview.time();
            m_playing = m_preview.active();
        }
        SameLine();
        Text("%.3f 秒   黑屏 %.0f%%", m_preview.time(), m_preview.opacity() * 100);
        const auto& line = m_preview.dialogue();
        if (!line.is_null())
        {
            TextWrapped("%s：%s", line["speaker"].is_string() ? line["speaker"].string_value().c_str() : "旁白",
                        line["text"].string_value().c_str());
            if (Button("继续对话"))
            {
                m_preview.confirm();
                m_preview.tick(0);
                m_playing &= m_preview.active();
            }
        }
        const auto& camera = m_preview.camera();
        if (!camera.is_null())
        {
            const auto& eye = camera["eye"];
            const auto& target = camera["target"];
            TextWrapped("镜头 (%.2f, %.2f, %.2f) → (%.2f, %.2f, %.2f)  视角 %.1f°", eye[0].number_value(),
                        eye[1].number_value(), eye[2].number_value(), target[0].number_value(), target[1].number_value(),
                        target[2].number_value(), camera["fov"].number_value());
        }
        auto show = [&](const String& id) {
            const auto& move = m_preview.move(id);
            const auto& action = m_preview.action(id);
            if (!move.is_null())
            {
                const auto& to = move["to"];
                double progress = std::clamp((m_cursor - move["at"].number_value()) / move["duration"].number_value(), 0., 1.);
                Text("%s  → (%.2f, %.2f, %.2f)  %.0f%%", id.c_str(), to[0].number_value(), to[1].number_value(),
                     to[2].number_value(), progress * 100);
            }
            if (!action.is_null()) Text("%s  动画层 %d", id.c_str(), action["layer"].int_value());
        };
        show("$player");
        for (const auto& [id, resident] : residents) show(id);
        for (const auto& sound : m_preview.sounds())
            TextWrapped("音效  %.3f 秒：%s", sound["at"].number_value(), sound["clip"].string_value().c_str());
    }

    bool TimelineEditor::edit(Json& timeline, const Object& residents)
    {
        const auto& cues = timeline["cues"].array_items();
        double duration = timeline["duration"].number_value();
        if (InputDouble("总时长（秒）", &duration, .5, 5, "%.3f"))
        {
            put(timeline, "duration", std::max(.001, seconds(duration)));
            return true;
        }
        const float span = std::max(.001f, float(duration));
        m_cursor = std::clamp(m_cursor, 0.f, span);
        m_selected = std::clamp(m_selected, cues.empty() ? -1 : 0, int(cues.size()) - 1);
        TextDisabled("拖动片段调整时间，点击空白定位。相同时刻按编号执行。");
        Json edited;
        bool update = lanes(cues, span, edited);
        for (const auto& lane : tracks)
        {
            if (&lane != tracks) SameLine();
            char add[32];
            std::snprintf(add, sizeof(add), "添加%s", lane.label);
            if (Button(add))
            {
                Array list = cues;
                m_selected = int(list.size());
                list.push_back(makeCue(lane.type, seconds(m_cursor)));
                put(timeline, "cues", std::move(list));
                const auto& last = timeline["cues"].array_items().back();
                const double end = last["at"].number_value() + last["duration"].number_value();
                if (end > duration) put(timeline, "duration", seconds(end));
                return true;
            }
            SetItemTooltip("在光标处添加%s", lane.label);
        }
        if (!cues.empty())
        {
            char label[256];
            describe(label, sizeof(label), cues[m_selected], m_selected);
            if (BeginCombo("片段", label))
            {
                for (int i = 0; i < int(cues.size()); ++i)
                {
                    describe(label, sizeof(label), cues[i], i);
                    if (Selectable(label, m_selected == i))
                    {
                        m_selected = i;
                        m_cursor = std::clamp(float(cues[i]["at"].number_value()), 0.f, span);
                        m_playing = false;
                    }
                }
                EndCombo();
            }
            BeginDisabled(m_selected == 0);
            const bool up = Button("上移");
            EndDisabled();
            SameLine();
            BeginDisabled(m_selected + 1 == int(cues.size()));
            const bool down = Button("下移");
            EndDisabled();
            SameLine();
            const bool duplicate = Button("复制片段");
            SameLine();
            const bool remove = Button("删除片段");
            if (up || down || duplicate || remove)
            {
                Array list = cues;
                if (remove) list.erase(list.begin() + m_selected);
                else if (duplicate)
                {
                    Json copy = cues[m_selected];
                    const double length = copy["duration"].number_value();
                    const double at = seconds(copy["at"].number_value() + length);
                    put(copy, "at", at);
                    list.insert(list.begin() + ++m_selected, std::move(copy));
                    if (at + length > duration) put(timeline, "duration", seconds(at + length));
                    m_cursor = float(at);
                }
                else
                {
                    const int next = m_selected + (up ? -1 : 1);
                    std::swap(list[m_selected], list[next]);
                    m_selected = next;
                }
                put(timeline, "cues", std::move(list));
                return true;
            }
            if (!update) edited = cues[m_selected];
            PushID(m_selected);
            inspector(edited, residents, selected, camera);
            PopID();
            if (edited != cues[m_selected])
            {
                Array list = cues;
                list[m_selected] = std::move(edited);
                put(timeline, "cues", std::move(list));
                m_playing = false;
                transport(timeline, residents, span);
                return true;
            }
        }
        transport(timeline, residents, span);
        return false;
    }

    bool TimelineEditor::draw(Json& root, const Object& states)
    {
        const auto& timelines = root["timelines"].object_items();
        if (!timelines.count(m_id)) select(timelines.empty() ? "" : timelines.begin()->first);
        input("新演出 ID", m_newId);
        SameLine();
        BeginDisabled(m_newId.find_first_not_of(" \t\r\n") == String::npos || timelines.count(m_newId));
        const bool create = Button("添加演出");
        EndDisabled();
        if (create)
        {
            select(m_newId);
            m_newId.clear();
            Object next = timelines;
            next[m_id] = Object {{"duration", 10}, {"cues", Array {}}};
            put(root, "timelines", std::move(next));
            return true;
        }
        if (timelines.empty())
        {
            TextWrapped("先添加演出，再到剧情状态中选择入场演出。");
            return false;
        }
        if (BeginCombo("演出", m_id.c_str()))
        {
            for (const auto& [id, timeline] : timelines)
                if (Selectable(id.c_str(), m_id == id)) select(id);
            EndCombo();
        }
        SameLine();
        if (Button("删除演出")) OpenPopup("删除演出确认");
        bool remove = false;
        if (BeginPopup("删除演出确认"))
        {
            const auto ref = std::find_if(states.begin(), states.end(), [&](const auto& s) {
                return s.second["timeline"].string_value() == m_id;
            });
            if (ref != states.end()) Text("请先解除状态 %s 的演出关联。", ref->first.c_str());
            else if (Button("确认删除"))
            {
                remove = true;
                CloseCurrentPopup();
            }
            EndPopup();
        }
        Json timeline = timelines.at(m_id);
        PushID(m_id.c_str());
        const bool changed = remove || edit(timeline, root["residents"].object_items());
        PopID();
        if (!changed) return false;
        Object next = timelines;
        if (remove) next.erase(m_id);
        else next[m_id] = std::move(timeline);
        put(root, "timelines", std::move(next));
        m_playing = false;
        return true;
    }
} // namespace Piccolo
