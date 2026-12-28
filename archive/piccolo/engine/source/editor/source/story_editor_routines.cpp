#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/story/story_detail.h"

#include <algorithm>
#include <string_view>

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;
    using namespace EditorWidgets;

    const char* StoryEditor::Studio::behaviorName(const Json& entry)
    {
        for (const auto& [key, label] : behaviors)
            if (entry["behavior"].string_value() == key) return label;
        return "请选择";
    }

    void StoryEditor::Studio::recurrence(Json& entry)
    {
        SetNextItemWidth(72);
        field(entry, "start", "开始时间");
        if (GetContentRegionAvail().x > 315) SameLine();
        SetNextItemWidth(72);
        field(entry, "end", "结束时间");
        TextWrapped("HH:MM · 不含结束。同刻为全天，跨夜按开始日判断。");
        int mode = has(entry, "date") ? 2 : has(entry, "weekdays") ? 1 : 0;
        if (Combo("重复", &mode, "每天\0按星期\0指定日期\0"))
        {
            put(entry, "date", mode == 2 ? Json(previewTime.substr(0, 10)) : Json());
            put(entry, "weekdays", mode == 1 ? Json(Array {1, 2, 3, 4, 5}) : Json());
        }
        if (mode == 2)
        {
            String date = entry["date"].string_value();
            if (input("日期 YYYY-MM-DD", date)) put(entry, "date", date);
        }
        if (mode == 1)
        {
            const char* names[] = {"一", "二", "三", "四", "五", "六", "日"};
            for (int day = 1; day <= 7; ++day)
            {
                if (day > 1 && (day != 5 || GetContentRegionAvail().x > 390)) SameLine();
                const auto& days = entry["weekdays"].array_items();
                const auto it = std::find_if(days.begin(), days.end(), [day](const Json& d) { return d.int_value() == day; });
                bool on = it != days.end();
                if (Checkbox(names[day - 1], &on))
                {
                    Array result = days;
                    if (on) result.emplace_back(day);
                    else result.erase(result.begin() + (it - days.begin()));
                    std::sort(result.begin(), result.end());
                    put(entry, "weekdays", std::move(result));
                }
            }
        }
        rules(entry, "生效条件", true);
    }

    std::shared_ptr<Level> StoryEditor::Studio::activeLevel()
    {
        const auto& world = g_runtime_global_context.m_world_manager;
        return world ? world->getCurrentActiveLevel().lock() : nullptr;
    }

    Json StoryEditor::Studio::firstPoint() const
    {
        if (const auto level = activeLevel())
            for (const auto& record : level->getAllGObjects())
                if (record.second->getName() == actor)
                    if (const auto* transform = record.second->tryGetComponentConst(TransformComponent))
                    {
                        const auto pos = transform->getPosition();
                        return Object {{"x", pos.x}, {"y", pos.y}};
                    }
        return Object {{"x", 0}, {"y", 0}};
    }

    void StoryEditor::Studio::scenePoint(Json& point)
    {
        if (Button("从场景取点")) OpenPopup("场景坐标");
        if (!BeginPopup("场景坐标")) return;
        if (IsWindowAppearing()) picker.clear();
        input("物体名称", picker);
        const auto level = activeLevel();
        if (!level) TextDisabled("没有打开的场景");
        else
        {
            BeginChild("物体位置", {340, 240});
            for (const auto& [id, object] : level->getAllGObjects())
            {
                if (!matches(object->getName(), picker.c_str())) continue;
                const auto* transform = object->tryGetComponentConst(TransformComponent);
                if (!transform) continue;
                Scope row {int(id)};
                const auto pos = transform->getPosition();
                if (Selectable(object->getName().c_str()))
                {
                    point = Object {{"x", pos.x}, {"y", pos.y}};
                    CloseCurrentPopup();
                }
                SameLine();
                TextDisabled("%.2f, %.2f", pos.x, pos.y);
            }
            EndChild();
        }
        EndPopup();
    }

    void StoryEditor::Studio::routeDiagram(const Array& points, bool loop)
    {
        if (points.empty()) return;
        double x0 = points.front()["x"].number_value(), x1 = x0;
        double y0 = points.front()["y"].number_value(), y1 = y0;
        for (const auto& point : points)
        {
            const double x = point["x"].number_value(), y = point["y"].number_value();
            x0 = std::min(x0, x); x1 = std::max(x1, x);
            y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
        const ImVec2 origin = GetCursorScreenPos(), size {std::max(80.f, GetContentRegionAvail().x), 130};
        Dummy(size);
        if (!IsItemVisible()) return;
        const double scale = std::min((size.x - 48) / std::max(.01, x1 - x0), (size.y - 48) / std::max(.01, y1 - y0));
        const auto position = [&](const Json& p) {
            return ImVec2(origin.x + size.x / 2 + float((p["x"].number_value() - (x0 + x1) / 2) * scale),
                          origin.y + size.y / 2 - float((p["y"].number_value() - (y0 + y1) / 2) * scale));
        };
        auto* draw = GetWindowDrawList();
        draw->AddRectFilled(origin, GetItemRectMax(), GetColorU32(ImGuiCol_FrameBg), 5);
        if (loop && points.size() > 2) draw->AddLine(position(points.back()), position(points.front()), muted, 2);
        for (size_t i = 1; i < points.size(); ++i)
            draw->AddLine(position(points[i - 1]), position(points[i]), accent, 2);
        for (size_t i = 0; i < points.size(); ++i)
        {
            auto pos = position(points[i]);
            draw->AddCircleFilled(pos, 5, i ? accent : warm);
            draw->AddText({pos.x + 4, pos.y - GetFontSize()}, GetColorU32(ImGuiCol_Text), std::to_string(i + 1).c_str());
        }
    }

    void StoryEditor::Studio::route(Json& entry, bool loop)
    {
        SeparatorText(loop ? "巡逻路线 · 末点返回起点" : "目的地");
        TextWrapped("场景绝对坐标（米），须在人物活动范围内且能够到达。拖动调整，按 Ctrl 点击可输入。");
        const Json original = entry["points"];
        const auto& points = original.array_items();
        for (int i = 0; i < int(points.size()); ++i)
        {
            Scope row(i);
            Json point = points[i];
            Text("%d", i + 1);
            SameLine();
            for (auto axis : {"x", "y"})
            {
                float value = float(point[axis].number_value());
                SetNextItemWidth(88);
                if (DragFloat(axis, &value, .01f, 0, 0, "%.3f")) put(point, axis, value);
                SameLine();
            }
            scenePoint(point);
            bool up = false, down = false, remove = false;
            if (loop || points.size() > 1)
            {
                if (GetContentRegionAvail().x > 510) SameLine();
                up = enabledButton("上移", i > 0);
                SameLine();
                down = enabledButton("下移", i + 1 < int(points.size()));
                SameLine();
                remove = Button("删除路点");
            }
            if (up || down || remove || point != points[i])
            {
                Array result = points;
                if (up || down) std::swap(result[i], result[up ? i - 1 : i + 1]);
                else if (remove) result.erase(result.begin() + i);
                else result[i] = point;
                put(entry, "points", std::move(result));
            }
        }
        if ((loop || points.empty()) && Button("添加路点"))
        {
            Array result = points;
            result.push_back(points.empty() ? firstPoint() : points.back());
            put(entry, "points", std::move(result));
        }
        routeDiagram(entry["points"].array_items(), loop);
    }

    void StoryEditor::Studio::behaviorPanel(Json& entry)
    {
        if (BeginCombo("行为", behaviorName(entry)))
        {
            for (const auto& [key, label] : behaviors)
            {
                const bool current = entry["behavior"].string_value() == key;
                if (!Selectable(label, current) || current) continue;
                put(entry, "behavior", key);
                const std::string_view kind(key);
                if (kind!="sequence") {put(entry,"location",{});put(entry,"sequence",{});}
                else put(entry,"place",{});
                if (kind != "patrol") put(entry, "pause", {});
                if (kind == "stay" || entry["speed"].number_value() == 0) put(entry, "speed", {});
                if (kind == "goto" || kind == "patrol")
                {
                    Array points = entry["points"].array_items();
                    if (points.empty()) points.push_back(firstPoint());
                    points.resize(kind == "goto" ? 1 : 2, points.front());
                    put(entry, "points", std::move(points));
                }
                else put(entry, "points", {});
            }
            EndCombo();
        }
        const auto number = [&](const char* key, const char* label, double fallback) {
            Scope scope(key);
            double value = has(entry, key) ? entry[key].number_value() : fallback;
            if (InputDouble(label, &value, 0, 0, "%.3f")) put(entry, key, value);
            SameLine();
            if (enabledButton("恢复默认", has(entry, key))) put(entry, key, {});
        };
        const std::string_view kind = entry["behavior"].string_value();
        if (kind != "sequence")
        {
            field(entry, "place", "地点名称");
            TextWrapped("地点名称只作说明。要让人物走到已放置的地点，请选「行为序列」。");
        }
        if (kind != "stay") number("speed", "速度（米/秒）", root["residents"][actor]["speed"].number_value());
        if (kind == "patrol") number("pause", "停留秒数", 0);
        if (kind=="sequence")
        {
            String location=entry["location"].string_value(), sequence=entry["sequence"].string_value();
            if (select("目标地点",location,root["locations"].object_items(),false)) put(entry,"location",location);
            if (select("行为序列",sequence,root["behaviors"].object_items(),false)) put(entry,"sequence",sequence);
            if (!sequence.empty()) SeparatorText("行动预览");
            int index = 0;
            for (const auto& step:root["behaviors"][sequence]["steps"].array_items())
            {
                auto target=step["target"].string_value();
                if (target=="$location") target=location;
                const auto& op = step["op"].string_value();
                ++index;
                if (op == "move" || op == "face")
                    TextWrapped("%d. %s  %s", index, op == "move" ? "前往" : "朝向", target.empty() ? "请选择目标地点" : description(root["locations"][target]).c_str());
                else if (op == "wait") Text("%d. 等待  %g 秒", index, step["seconds"].number_value());
                else TextWrapped("%d. %s  %s  %g 秒", index, op == "action" ? "动作" : "说话",
                                 step[op == "action" ? "clip" : "text"].string_value().c_str(), step["seconds"].number_value());
            }
        }
        if (kind == "goto" || kind == "patrol") route(entry, kind == "patrol");
    }

    void StoryEditor::Studio::routineInteractions(Json& entry)
    {
        if (routineTab == 2)
        {
            int mode = has(entry, "dialogue") ? 1 : entry["silent"].bool_value() ? 2 : 0;
            if (Combo("普通对话", &mode, "沿用当前剧情\0时段专属台词\0不交谈\0"))
            {
                put(entry, "silent", mode == 2 ? Json(true) : Json());
                put(entry, "dialogue", mode == 1 ? Json(Object {}) : Json());
            }
            if (mode == 1)
            {
                Json speech = entry["dialogue"];
                dialogue(speech);
                if (speech != entry["dialogue"]) put(entry, "dialogue", speech);
            }
            else if (mode == 0)
                TextWrapped("使用当前剧情状态的台词；没有时沿用开局台词，不重复执行开局选项。");
            else
                TextWrapped("此时段不提供普通对话，仍可触发符合条件的特殊剧情。");
            return;
        }

        bool enabled = has(entry, "special");
        if (Checkbox("交谈时触发特殊剧情", &enabled))
            put(entry, "special", enabled ? Json(Object {}) : Json());
        if (!enabled)
        {
            TextWrapped("开启后可指定剧情状态、任务、物品或线索。条件不满足时使用普通对话。");
            return;
        }
        Json special = entry["special"];
        link(special, "from", "限定当前状态");
        rules(special, "触发条件", true);
        field(special, "text", "特殊台词", 3);
        link(special, "next", "确认后进入");
        const auto target = states.find(special["next"].string_value());
        if (target != states.end())
        {
            TextWrapped("目标：%s", description(target->second).c_str());
            if (has(target->second, "timeline"))
                TextColored(ColorConvertU32ToFloat4(warm), "演出：%s", target->second["timeline"].string_value().c_str());
        }
        rules(special, "触发效果");
        TextWrapped("满足条件时优先显示特殊台词，确认才推进剧情。一次性事件可限定来源状态或设置标记。");
        if (special != entry["special"]) put(entry, "special", special);
    }
} // namespace Piccolo
