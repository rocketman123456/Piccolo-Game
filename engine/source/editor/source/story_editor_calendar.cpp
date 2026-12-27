#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"

#include <algorithm>
#include <cstdio>

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;
    using namespace EditorWidgets;

    namespace
    {
        using StoryDetail::day;
        using StoryDetail::formatTime;
        using StoryDetail::parseTime;
        using StoryDetail::RoutineTime;
        constexpr int lastDay = StoryDetail::daysBefore(10000) - 1;
        constexpr const char* weekdays[] = {"周一", "周二", "周三", "周四", "周五", "周六", "周日"};

        struct Booking
        {
            int index, start, end;
            bool overnight;
        };

        // Split overnight occurrences at midnight for display only. Never reorder the
        // underlying rules: their array order is the game's conflict resolution order.
        void bookings(const Array& list, int date, std::vector<Booking>& rows)
        {
            rows.clear();
            for (int i = 0; i < static_cast<int>(list.size()); ++i)
            {
                const RoutineTime time(list[i]);
                if (time.end <= time.start && time.end > 0 && time.startsOn(date - 1))
                    rows.push_back({i, 0, time.end, true});
                if (time.startsOn(date))
                    rows.push_back({i, time.start, time.end > time.start ? time.end : day, false});
            }
        }

        ImU32 tint(const Json& entry)
        {
            if (has(entry, "special")) return warm;
            if (has(entry, "dialogue")) return accent;
            return blue;
        }

        String clockText(int minute)
        {
            char text[16];
            std::snprintf(text, sizeof(text), "%02d:%02d", minute / 60, minute % 60);
            return text;
        }

        String dateAt(int date, int minute)
        {
            return formatTime(static_cast<std::int64_t>(date) * day + minute);
        }

        int weekStrip(const Array& list, int date, int minute, std::vector<Booking>& rows)
        {
            const int monday = date - date % 7;
            const float gap = 4.f;
            const float width = (GetContentRegionAvail().x - gap * 6) / 7;
            const float height = GetTextLineHeight() * 2 + 26;
            int chosen = date;
            const bool small = width < 91;
            for (int i = 0; i < 7; ++i)
            {
                if (i) SameLine(0, gap);
                const int d = monday + i;
                if (d > lastDay) { Dummy({width, height}); continue; }
                const String stamp = dateAt(d, 0).substr(0, 10);
                bookings(list, d, rows);
                const auto p = GetCursorScreenPos();
                if (InvisibleButton(stamp.c_str(), {width, height})) chosen = d;
                const bool selected = d == date;
                auto* draw = GetWindowDrawList();
                const auto ink = selected ? accent : i >= 5 ? warm : muted;
                draw->AddRectFilled(p, GetItemRectMax(), selected ? IM_COL32(33, 75, 77, 255) :
                                    GetColorU32(IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg), 5);
                if (selected) draw->AddRect(p, GetItemRectMax(), accent, 5);
                const float pad = small ? 5 : 9;
                draw->AddText({p.x + pad, p.y + 5}, ink, weekdays[i]);
                const float y = p.y + GetTextLineHeight() + 7;
                draw->AddText({p.x + pad, y}, GetColorU32(ImGuiCol_Text), stamp.c_str() + (width < 60 ? 8 : 5));
                if (!small)
                {
                    const String count = std::to_string(rows.size()) + " 段";
                    draw->AddText({p.x + width - pad - CalcTextSize(count.c_str()).x, p.y + 5}, ink, count.c_str());
                }
                const auto x = [&](int time) { return p.x + pad + (width - pad * 2) * time / day; };
                const float bottom = p.y + height - 9;
                draw->AddLine({x(0), bottom}, {x(day), bottom}, IM_COL32(62, 72, 86, 255), 4);
                for (auto it = rows.rbegin(); it != rows.rend(); ++it)
                    draw->AddLine({x(it->start), bottom}, {std::max(x(it->start) + 2, x(it->end)), bottom},
                                  tint(list[it->index]), 4);
                if (selected)
                    draw->AddLine({x(minute), bottom-5}, {x(minute), bottom+5}, IM_COL32_WHITE, 2);
                if (IsItemHovered())
                {
                    BeginTooltip();
                    Text("%s  %s", stamp.c_str(), weekdays[i]);
                    for (const auto& b : rows)
                        TextColored(ColorConvertU32ToFloat4(tint(list[b.index])), "%s–%s  %s", clockText(b.start).c_str(),
                                    clockText(b.end).c_str(), description(list[b.index]).c_str());
                    if (rows.empty()) TextDisabled("未安排 · 自由漫步");
                    EndTooltip();
                }
            }
            return chosen;
        }

        bool agendaCard(const Json& entry, const Booking& row, const char* behavior, const String& place, bool selected, bool effective)
        {
            const float line = GetTextLineHeightWithSpacing();
            const auto origin = GetCursorScreenPos();
            const float width = GetContentRegionAvail().x;
            const float height = line * 3 + 11;
            const bool clicked = InvisibleButton("##agenda", {width, height});
            auto* draw = GetWindowDrawList();
            draw->AddRectFilled(origin, GetItemRectMax(), GetColorU32(selected ? ImGuiCol_HeaderActive :
                                IsItemHovered() ? ImGuiCol_HeaderHovered : ImGuiCol_FrameBg), 5);
            const ImU32 color = tint(entry);
            draw->AddRectFilled(origin, {origin.x + 4, origin.y + height}, color, 3);
            draw->PushClipRect({origin.x+6,origin.y}, {origin.x+width-5,origin.y+height}, true);
            const auto text = [&](int idx, ImU32 ink, const String& s) {
                draw->AddText({origin.x+11, origin.y+6+line*idx}, ink, s.c_str());
            };
            const String times = row.start < 0 ? entry["start"].string_value()+" – "+entry["end"].string_value() :
                                  clockText(row.start)+" – "+clockText(row.end);
            text(0, color, times + (row.overnight ? "  昨夜" : "") + (effective ? "  生效" : ""));
            const auto& label = description(entry);
            text(1, GetColorU32(ImGuiCol_Text), (label.empty() ? entry["id"].string_value() : label) + "  ·  " + behavior);
            String details = place;
            if (!details.empty()) details += "  ·  ";
            details += has(entry,"special") ? "特殊剧情" : has(entry,"dialogue") ? "专属对话" :
                       entry["silent"].bool_value() ? "不交谈" : "剧情对话";
            if (has(entry,"when")) details += "  ·  有条件";
            text(2, muted, details);
            const auto order = "#" + std::to_string(row.index + 1);
            draw->AddText({origin.x+width-10-CalcTextSize(order.c_str()).x, origin.y+6}, muted, order.c_str());
            draw->PopClipRect();
            if (IsItemHovered())
            {
                BeginTooltip();
                Text("%s  %s", entry["id"].string_value().c_str(), label.c_str());
                Text("%s  %s", behavior, details.c_str());
                if (has(entry,"date")) TextUnformatted(entry["date"].string_value().c_str());
                if (has(entry,"dialogue")) Text("对话：%s", entry["dialogue"]["text"].string_value().c_str());
                if (has(entry,"special")) Text("特殊剧情：%s", entry["special"]["next"].string_value().c_str());
                EndTooltip();
            }
            return clicked;
        }
    } // namespace

    void StoryEditor::Studio::routinePreview()
    {
        if (previewDirty) { TextDisabled("结束编辑后更新预览"); return; }
        if (!previewError.empty()) { TextWrapped("无法预览：%s", previewError.c_str()); return; }
        const auto& current = play.routineAt(actor, previewTime);
        const auto [speech, source] = play.interactionAt(actor, previewTime);
        const bool special = source == StoryRuntime::Interaction::Special;
        TextColored(ColorConvertU32ToFloat4(special ? warm : accent), "%s  ·  %s  ·  %s", previewTime.c_str()+11,
                    current.is_null() ? "自由漫步" : behaviorName(current),
                    special ? "可触发特殊剧情" : speech.is_object() ? "可交谈" : "不可交谈");
        if (current.is_object()) TextWrapped("%s  %s", description(current).c_str(), current["location"].is_string() ?
            description(root["locations"][current["location"].string_value()]).c_str() : current["place"].string_value().c_str());
        if (speech.is_object()) TextWrapped("%s", speech["text"].string_value().c_str());
        if (special) Text("确认后进入：%s", speech["next"].string_value().c_str());
        TextDisabled("%s条件 · 不推进剧情", rehearsalConditions ? "试演结束时" : "开局");
        if (rehearsalConditions && SmallButton("恢复开局条件")) previewDirty = true;
    }

    void StoryEditor::Studio::routines()
    {
        if (residents().empty())
        {
            TextWrapped("请先在 Window > Story Resources > 人物与图鉴 登记人物。");
            return;
        }
        if (previewDirty && (previewTime.empty() || !IsAnyItemActive()))
        {
            Json draft = root;
            put(draft, "states", states);
            play.load(std::move(draft), previewError);
            previewDirty = rehearsalConditions = false;
        }
        if (!residents().count(actor)) { actor = residents().begin()->first; slot = -1; }
        if (previewTime.empty())
        {
            const auto opening = StoryDetail::startTime(root);
            previewTime = previewError.empty() ? play.dateTime() : formatTime(std::max<std::int64_t>(0, opening));
        }
        const float width = GetContentRegionAvail().x;
        SetNextItemWidth(std::min(145.f, width * .28f));
        if (select("日程人物", actor, residents(), false)) slot = -1;
        if (width > 845) SameLine(width - 430);
        const bool prev = Button("上周");
        SameLine();
        const bool next = Button("下周");
        SameLine();
        if (Button("回到开局"))
        {
            const auto start = StoryDetail::startTime(root);
            if (start >= 0) previewTime = formatTime(start);
            slot = -1;
        }
        if (!overview && width > 432) SameLine();
        if (!overview)
        {
            SetNextItemWidth(168);
            if (input("预览时间", previewTime)) slot = -1;
        }
        auto instant = parseTime(previewTime);
        if (instant < 0) { TextDisabled("请填写 YYYY-MM-DD HH:MM"); return; }
        int date = static_cast<int>(instant / day), minute = static_cast<int>(instant % day);
        if (prev || next)
        {
            date = std::clamp(date + (next ? 7 : -7), 0, lastDay);
            previewTime = dateAt(date, minute);
            slot = -1;
        }
        const Json resident = root["residents"][actor];
        const auto& list = resident["routine"].array_items();
        std::vector<Booking> rows;
        const int chosen = weekStrip(list, date, minute, rows);
        if (chosen != date)
        {
            date = chosen;
            previewTime = dateAt(date, minute);
            allRoutines = false;
            slot = -1;
        }
        if (Checkbox("全员日程与冲突",&overview)) simulate=false;
        if (overview) {dayOverview(date,minute);return;}
        Scope person(actor.c_str());
        const bool stacked = width < 675;
        const float left = std::clamp(width * .37f, 279.f, 410.f);
        BeginChild("时段导航", stacked ? ImVec2(0, 255) : ImVec2(left, 0), ImGuiChildFlags_Borders);
        const bool add = Button("添加时段");
        SameLine();
        if (Checkbox("全部规则", &allRoutines)) slot = -1;
        if (GetContentRegionAvail().x > 354) SameLine();
        const auto delta = parseTime(previewTime) - StoryDetail::startTime(root);
        const bool rehearse = enabledButton("从开局试演到此刻", !previewDirty && previewError.empty() &&
                                            delta >= 0 && delta <= std::numeric_limits<int>::max());
        SetItemTooltip("从开局推进时钟，执行定时事件，尝试与当前人物交谈。不会发布草稿。");
        if (allRoutines)
        {
            rows.clear();
            for (int i = 0; i < static_cast<int>(list.size()); ++i) rows.push_back({i,-1,-1,false});
        }
        else
        {
            bookings(list, date, rows);
            std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
                return a.start != b.start ? a.start < b.start : a.index < b.index;
            });
        }
        const auto commit = [&](Array result) {
            Json value = resident, people = root["residents"], draft = root;
            put(value, "routine", result.empty() ? Json() : Json(std::move(result)));
            put(people, actor, value);
            put(draft, "residents", people);
            change({}, draft);
        };
        const String time = clockText(minute);
        SetNextItemWidth(-1);
        if (SliderInt("##预览分钟", &minute, 0, day-1, time.c_str(), ImGuiSliderFlags_NoInput))
        {
            previewTime = dateAt(date, minute);
            slot = -1;
        }
        const Json active = previewDirty || !previewError.empty() ? Json() : play.routineAt(actor, previewTime);
        if (slot >= static_cast<int>(list.size())) slot = -1;
        if (slot < 0 && !rows.empty())
        {
            slot = rows.front().index;
            for (const auto& row : rows)
                if (active.is_object() && list[row.index]["id"] == active["id"]) slot = row.index;
        }
        if (TreeNode("复制全天或整周"))
        {
            if (copyDate.empty()) copyDate=dateAt(std::min(lastDay,date+1),0).substr(0,10);
            input("目标日期",copyDate);
            const auto target=parseTime(copyDate+" 00:00");
            const bool one=enabledButton("复制当天",target>=0 && target/day!=date);
            SameLine();
            const bool week=enabledButton("复制七天",target>=0 && target/day!=date && target/day+6<=lastDay && date+6<=lastDay);
            if (one || week)
            {
                Array result;
                for (int offset=0;offset<(week?7:1);++offset)
                    for (auto item:list)
                    {
                        if (!RoutineTime(item).startsOn(date+offset)) continue;
                        const auto stamp=formatTime(target+offset*day).substr(0,10);
                        put(item,"date",stamp);put(item,"weekdays",{});
                        String id=item["id"].string_value()+"_"+stamp;
                        while (std::any_of(list.begin(),list.end(),[&](const Json& row){return row["id"]==id;})) id+="_";
                        put(item,"id",id);result.push_back(item);
                    }
                if (!result.empty())
                {
                    result.insert(result.end(),list.begin(),list.end());
                    commit(std::move(result));
                    previewTime=formatTime(target+minute);slot=-1;
                }
            }
            TreePop();
        }
        TextDisabled("%s · # 数字越小越优先", allRoutines ? "全部规则" : "当日安排");
        if (rows.empty()) TextWrapped("暂无安排，默认自由漫步。选择时间后添加时段。");
        int index = 0;
        for (const auto& row : rows)
        {
            Scope id(index++);
            const auto& item = list[row.index];
            const bool in_range = row.start < 0 || (minute >= row.start && minute < row.end);
            const auto& place = item["location"].is_string() ? description(root["locations"][item["location"].string_value()]) : item["place"].string_value();
            if (agendaCard(item, row, behaviorName(item), place, slot == row.index,
                           in_range && active.is_object() && active["id"] == item["id"]))
            {
                slot = row.index;
                if (row.start >= 0) previewTime = dateAt(date, row.start);
                else
                {
                    const RoutineTime time(item);
                    if (time.start >= 0 && time.end >= 0)
                    {
                        int target = time.date >= 0 ? time.date : date;
                        if (time.weekdays && time.date < 0)
                            for (int offset = 0; offset < 7; ++offset)
                                if (time.startsOn(date - date % 7 + offset)) { target = date - date % 7 + offset; break; }
                        previewTime = dateAt(target, time.start);
                    }
                }
            }
        }
        SeparatorText("交谈预览");
        routinePreview();
        EndChild();
        if (rehearse)
        {
            check(false, true);
            if (playing)
            {
                const auto remaining = parseTime(previewTime) - parseTime(play.dateTime());
                if (remaining < 0 || (remaining > 0 && !play.advance(static_cast<int>(remaining))))
                    message = "开局时间已超过所选时间或有演出正在进行。";
                else if (!play.timeline().active()) play.talk(actor);
            }
            return;
        }
        if (!stacked) SameLine();
        bool copy = false, up = false, down = false, remove = false;
        Json entry;
        BeginChild("时段详情", stacked ? ImVec2(0,std::max(320.f,GetContentRegionAvail().y)) : ImVec2(), ImGuiChildFlags_Borders);
        if (slot < 0) TextWrapped("选择日期和一个时段，编排人物的位置、行动和剧情。");
        else
        {
            entry = list[slot];
            const float tools_width = GetContentRegionAvail().x;
            copy = Button("复制到当天");
            SameLine();
            up = enabledButton("提高优先级", slot > 0);
            SameLine();
            down = enabledButton("降低优先级", slot + 1 < static_cast<int>(list.size()));
            if (tools_width > 365) SameLine();
            remove = Button("删除时段");
            if (!allRoutines && std::none_of(rows.begin(), rows.end(), [&](const auto& row) {return row.index == slot;}))
                TextColored(ColorConvertU32ToFloat4(warm), "此规则不在当天，仍可继续编辑。");
            Scope id(slot);
            PushItemWidth(GetContentRegionAvail().x * .58f);
            field(entry, "label", "正在做什么");
            const char* tabs[] = {"Time", "Activities", "Dialogue", "Events"};
            const int columns = GetContentRegionAvail().x < 365 ? 2 : 4;
            const float tab_width = (GetContentRegionAvail().x - (columns - 1)*GetStyle().ItemSpacing.x) / columns;
            for (int i = 0; i < 4; ++i)
            {
                if (i % columns) SameLine();
                if (Selectable(tabs[i], routineTab == i, 0, {tab_width, GetFrameHeight()})) routineTab = i;
            }
            Separator();
            Scope tab(routineTab);
            if (routineTab == 0)
            {
                recurrence(entry);
                field(entry, "id", "时段 ID");
            }
            else if (routineTab == 1) behaviorPanel(entry);
            else routineInteractions(entry);
            PopItemWidth();
        }
        EndChild();
        if (add || copy)
        {
            if (add)
                entry = Object {{"start", clockText(minute)}, {"end", clockText((minute + 60) % day)}, {"behavior", "stay"}};
            put(entry, "date", dateAt(date,0).substr(0,10));
            put(entry, "weekdays", {});
            String id;
            int suffix = static_cast<int>(list.size());
            do id = "routine_" + std::to_string(++suffix);
            while (std::any_of(list.begin(), list.end(), [&](const Json& item) { return item["id"].string_value() == id; }));
            put(entry, "id", id);
            Array result = list;
            if (add) slot = 0;
            result.insert(result.begin() + slot, entry);
            routineTab = 0;
            allRoutines = false;
            commit(std::move(result));
        }
        else if (slot >= 0 && (up || down || remove || entry != list[slot]))
        {
            Array result = list;
            result[slot] = entry;
            if (remove) { result.erase(result.begin() + slot); slot = -1; }
            else if (up || down)
            {
                const int target = up ? slot - 1 : slot + 1;
                std::swap(result[slot], result[target]);
                slot = target;
            }
            commit(std::move(result));
        }
    }
} // namespace Piccolo
