#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"

#include <algorithm>
#include <string_view>

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;
    using namespace EditorWidgets;

    namespace
    {
        bool contains(const Json& node, const char* term)
        {
            if (node.is_string())
                return matches(node.string_value(), term);
            for (const auto& [id, value] : node.object_items())
                if (matches(id, term) || contains(value, term))
                    return true;
            for (const auto& value : node.array_items())
                if (contains(value, term))
                    return true;
            return false;
        }

        template<typename Visit>
        bool visitLinks(const Json& state, const Object& residents, Visit visit)
        {
            for (const auto& [id, next] : state["events"].object_items())
                if (visit(id, next.string_value(), String()))
                    return true;
            for (const auto& [name, speech] : state.object_items())
            {
                if (!residents.count(name))
                    continue;
                const auto& fallback = speech["next"].string_value();
                if (speech["choices"].array_items().empty() && !fallback.empty() && visit(name, fallback, speech["text"].string_value()))
                    return true;
                for (const auto& choice : speech["choices"].array_items())
                {
                    const auto& target = has(choice, "next") ? choice["next"].string_value() : fallback;
                    if (!target.empty() && visit(name, target, choice["text"].string_value()))
                        return true;
                }
            }
            return false;
        }
    } // namespace

    // A common searchable selector for links, speakers, inventories and quests.
    bool StoryEditor::Studio::select(const char* label, String& value, const Object& options, bool clear,
                                 const Json* exclude)
    {
        Scope scope(label);
        bool changed = false;
        const auto current = options.find(value);
        const char* preview = value.empty() ? (clear ? "（无）" : "请选择") : value.c_str();
        if (current != options.end() && !description(current->second).empty())
            preview = description(current->second).c_str();
        const bool opened = BeginCombo(label, preview, ImGuiComboFlags_HeightLarge);
        if (!value.empty()) SetItemTooltip("%s  ·  %s", preview, value.c_str());
        if (!opened) return false;
        TextDisabled("按名称或 ID 搜索");
        if (IsWindowAppearing())
        {
            picker.clear();
            SetKeyboardFocusHere();
        }
        SetNextItemWidth(-1);
        input("##筛选", picker);
        if (clear && Selectable("（无）", value.empty()))
        {
            value.clear();
            changed = true;
        }
        bool found = false;
        for (const auto& [id, option] : options)
        {
            if ((exclude && has(*exclude, id)) || (!matches(id, picker.c_str()) && !matches(description(option), picker.c_str())))
                continue;
            found = true;
            Scope item(id.c_str());
            if (listed(id, option, value == id))
            {
                value = id;
                changed = true;
            }
        }
        if (!found) TextDisabled("%s", picker.empty() ? "暂无可选内容" : "没有匹配项，请换个关键词");
        EndCombo();
        return changed;
    }

    void StoryEditor::Studio::link(Json& node, const String& key, const char* label, bool speaker)
    {
        Scope scope(key.c_str());
        String id = node[key].string_value();
        if (select(label, id, speaker ? residents() : states))
            put(node, key, id.empty() ? Json() : Json(id));
        if (!speaker && states.count(id))
        {
            SameLine();
            if (SmallButton("跳转"))
                jump = id;
            SetItemTooltip("%s", states.at(id)["objective"].string_value().c_str());
        }
    }

    void StoryEditor::Studio::rules(Json& owner, const char* title, bool guard, bool schedule)
    {
        const char* key = guard ? "when" : "effects";
        Scope scope(key);
        Json group = owner[key];
        if (!group.object_items().empty())
            TextDisabled("已设置 %zu 类", group.object_items().size());
        if (!TreeNode(title))
            return;
        TextDisabled("%s", guard ? "全部满足才可用 · 物品为最低数量" : "物品填正数增加，负数扣除");
        String use=group["use"].string_value();
        if (select(guard ? "条件模板" : "效果模板",use,root[guard?"conditions":"effects"].object_items()))
            put(group,"use",use.empty()?Json():Json(use));
        String weather=group["weather"].string_value();
        if (select("天气",weather,root["climate"].object_items())) put(group,"weather",weather.empty()?Json():Json(weather));
        int money=group["money"].int_value();
        if (InputInt(guard?"最低余额":"余额变化",&money)) put(group,"money",money ? Json(money) : Json());
        if (TreeNode("好感"))
        {
            Json values=group["affection"];
            for (const auto& [id,profile]:root["profiles"].object_items())
            {
                Scope item(id.c_str());
                int amount=values[id].int_value();
                if (SliderInt(description(profile).c_str(),&amount,guard?0:-100,100)) put(values,id,amount?Json(amount):Json());
            }
            if (values!=group["affection"]) put(group,"affection",values.object_items().empty()?Json():values);
            TreePop();
        }
        for (const auto* kind : {"flags", "quests", "items", "clues"})
        {
            Scope section(kind);
            const std::string_view type(kind);
            Json values = group[kind];
            const auto& options = root[kind].object_items();
            if (type == "flags")
            {
                SetNextItemWidth(GetContentRegionAvail().x * .5f);
                input("标记 ID", flag);
                SameLine();
                if (enabledButton("添加标记", unused(flag, values.object_items())))
                {
                    put(values, flag, true);
                    flag.clear();
                }
            }
            else
            {
                String id;
                const char* name = type == "quests" ? "添加任务" : type == "items" ? "添加物品" : "添加线索";
                if (select(name, id, options, false, &values))
                {
                    if (type == "clues")
                    {
                        auto clues = values.array_items();
                        if (std::find(clues.begin(), clues.end(), Json(id)) == clues.end())
                        {
                            clues.emplace_back(id);
                            values = std::move(clues);
                        }
                    }
                    else
                        put(values, id, type == "quests" ? Json("active") : Json(1));
                }
            }
            const Json previous = values;
            for (const auto& [id, value] : previous.object_items())
            {
                Scope row(id.c_str());
                if (SmallButton("移除"))
                    put(values, id, {});
                SameLine();
                SetNextItemWidth(155);
                if (type == "flags")
                {
                    bool set = value.bool_value();
                    if (Checkbox(id.c_str(), &set))
                        put(values, id, set);
                }
                else if (type == "quests")
                {
                    if (BeginCombo(id.c_str(), statusName(value.string_value())))
                    {
                        for (const auto* status : {"active", "completed", "failed"})
                            if (Selectable(statusName(status), value.string_value() == status))
                                put(values, id, status);
                        EndCombo();
                    }
                }
                else
                {
                    int amount = value.int_value();
                    if (InputInt(id.c_str(), &amount))
                        put(values, id, amount);
                }
                if (type != "flags")
                    summary(id, root[kind][id]);
            }
            for (int i = 0; i < int(previous.array_items().size()); ++i)
            {
                Scope row(i);
                const auto& id = previous[i].string_value();
                if (SmallButton("移除"))
                {
                    auto clues = previous.array_items();
                    clues.erase(clues.begin() + i);
                    values = std::move(clues);
                }
                SameLine();
                TextUnformatted(id.c_str());
                summary(id, root[kind][id]);
            }
            if (values != group[kind])
                put(group, kind, values.object_items().empty() && values.array_items().empty() ? Json() : values);
        }
        if (!guard && !schedule)
        {
            int elapsed = group["minutes"].int_value();
            if (InputInt("推进分钟", &elapsed))
                put(group, "minutes", elapsed ? Json(elapsed) : Json());
        }
        if (SmallButton("清空本组"))
            group = {};
        if (group != owner[key])
            put(owner, key, group.object_items().empty() ? Json() : group);
        TreePop();
    }

    void StoryEditor::Studio::dialogue(Json& line)
    {
        field(line, "text", "台词", 4);
        link(line, "next", "默认去向");
        link(line, "continue_with", "继续对话");
        rules(line, "接受台词时");
        const Json original = line["choices"];
        const auto& choices = original.array_items();
        for (int i = 0; i < int(choices.size()); ++i)
        {
            Scope row(i);
            Separator();
            Text("选项 %d", i + 1);
            SameLine();
            const bool up = enabledButton("上移", i > 0);
            SameLine();
            const bool down = enabledButton("下移", i + 1 < int(choices.size()));
            SameLine();
            const bool copy = Button("复制");
            SameLine();
            const bool remove = Button("删除");
            Json choice = choices[i];
            field(choice, "text", "选项文本", 2);
            link(choice, "next", "去向");
            link(choice, "continue_with", "接话人");
            rules(choice, "出现条件", true);
            rules(choice, "选择效果");
            if (up || down || copy || remove || choice != choices[i])
            {
                Array result = choices;
                if (up || down) std::swap(result[i], result[up ? i - 1 : i + 1]);
                else if (copy) result.insert(result.begin() + i + 1, choice);
                else if (remove) result.erase(result.begin() + i);
                else result[i] = std::move(choice);
                put(line, "choices", result.empty() ? Json() : Json(std::move(result)));
            }
        }
        if (Button("添加选项"))
        {
            Array result = choices;
            result.emplace_back(Object {{"text", ""}});
            put(line, "choices", std::move(result));
        }
    }

    void StoryEditor::Studio::statePanel()
    {
        if (!states.count(selected))
        {
            TextWrapped("先填写状态 ID（例如 intro），点「新建状态」，再设置起点和人物台词。");
            return;
        }
        Scope scope(selected.c_str());
        Json state = states.at(selected);
        if (reveal)
            SetScrollY(0);
        while (!back.empty() && !states.count(back.back())) back.pop_back();
        if (!back.empty())
        {
            if (SmallButton("返回上一个状态"))
            {
                jump = back.back();
                back.pop_back();
                selectedBack = true;
            }
            SameLine();
        }
        TextUnformatted(selected.c_str());
        SameLine();
        if (root["initial"].string_value() == selected)
            TextColored(ImGui::ColorConvertU32ToFloat4(accent), "起点");
        else if (SmallButton("设为起点"))
        {
            Json result = root;
            put(result, "initial", selected);
            change({}, result);
        }
        field(state, "objective", "当前目标");
        SetItemTooltip("显示给玩家的行动提示，例如：去唱片店找奈绪。");
        link(state, "target", "目标人物", true);
        if (TreeNode("进入设置"))
        {
            String timeline = state["timeline"].string_value();
            if (select("进入时演出", timeline, root["timelines"].object_items()))
                put(state, "timeline", timeline.empty() ? Json() : Json(timeline));
            bool wait = state["wait_nearby"].bool_value();
            if (Checkbox("附近等候", &wait)) put(state, "wait_nearby", wait);
            rules(state, "进入状态时");
            TreePop();
        }
        if (TreeNode("分支速览"))
        {
            int index = 0;
            visitLinks(state, residents(), [&](const String& source, const String& target, const String& text) {
                Scope row(index++);
                if (enabledButton(target.c_str(), states.count(target)))
                    jump = target;
                SameLine();
                TextWrapped("%s · %s", source.c_str(), text.empty() ? "地图事件" : text.c_str());
                return false;
            });
            if (!index)
                TextDisabled("暂无后续状态。");
            TreePop();
        }
        if (TreeNode("地图与事件"))
        {
            field(state, "map_trigger", "地图触发点");
            Json events = state["events"];
            for (const auto& [id, next] : state["events"].object_items())
            {
                Scope row(id.c_str());
                if (SmallButton("移除"))
                    put(events, id, {});
                SameLine();
                link(events, id, id.c_str());
            }
            input("事件 ID", newEvent);
            SameLine();
            if (enabledButton("添加事件", unused(newEvent, events.object_items())))
            {
                put(events, newEvent, selected);
                newEvent.clear();
            }
            if (events != state["events"])
                put(state, "events", events.object_items().empty() ? Json() : events);
            TreePop();
        }
        SeparatorText("人物对话");
        String speaker;
        if (residents().empty())
        {
            TextWrapped("请先在 Window > Story Resources > 人物与图鉴 登记人物。");
        }
        else if (select("添加说话人", speaker, residents(), false, &state))
            put(state, speaker, Object {{"text", ""}});
        if (selected != root["initial"].string_value())
            TextWrapped("未写台词的人物沿用起点正文，不继承选项和效果。");
        const Json beforeLines = state;
        for (const auto& [id, speech] : beforeLines.object_items())
        {
            if (id == "events" || id == "effects" ||
                (!residents().count(id) && !has(speech, "text") && !has(speech, "choices") && !has(speech, "next")))
                continue;
            Scope row(id.c_str());
            const bool locateLine = id == revealSpeaker || id == speaker;
            if (locateLine) SetNextItemOpen(true);
            else SetNextItemOpen(id == state["target"].string_value(), ImGuiCond_Once);
            const bool expanded = TreeNodeEx("##speaker", ImGuiTreeNodeFlags_SpanAvailWidth, "%s  %s",
                                             description(root["residents"][id]).c_str(), id.c_str());
            if (expanded)
            {
                if (locateLine) SetScrollHereY(.12f);
                Json line = speech;
                dialogue(line);
                SameLine();
                if (Button("删除对话"))
                    put(state, id, {});
                else if (line != speech)
                    put(state, id, line);
                TreePop();
            }
        }
        revealSpeaker.clear();
        if (state != states.at(selected))
            change(selected, state);
    }

    void StoryEditor::Studio::script()
    {
        const bool stacked = GetContentRegionAvail().x < 42 * GetFontSize();
        const float width = std::clamp(GetContentRegionAvail().x * .29f, 224.f, 360.f);
        BeginChild("状态导航", stacked ? ImVec2(0, GetFrameHeightWithSpacing() * 10) : ImVec2(width, 0),
                   ImGuiChildFlags_Borders | (stacked ? 0 : ImGuiChildFlags_ResizeX));
        PushItemWidth(-1);
        TextDisabled("搜索 ID、目标、台词或选项");
        if (input("##全文搜索", filter))
            rebuild = true;
        if (Checkbox("只看指向当前状态的分支", &incoming))
            rebuild = true;
        if (rebuild)
        {
            matchesList.clear();
            const auto linksHere = [&](const String&, const String& to, const String&) { return to == selected; };
            for (const auto& [id, state] : states)
                if ((!incoming || visitLinks(state, residents(), linksHere)) &&
                    (matches(id, filter.c_str()) || contains(state, filter.c_str())))
                    matchesList.push_back(id);
            rebuild = false;
        }
        TextDisabled("状态  %zu / %zu", matchesList.size(), states.size());
        if (!filter.empty() || incoming)
        {
            SameLine();
            if (SmallButton("清除筛选")) { filter.clear(); incoming = false; rebuild = true; }
        }
        BeginChild("状态列表", {0, -3 * GetFrameHeightWithSpacing() - GetTextLineHeightWithSpacing()});
        if (matchesList.empty()) TextWrapped("%s", states.empty() ? "创建第一个状态" : "没有匹配的状态，请清除筛选。");
        ImGuiListClipper clipper;
        clipper.Begin(int(matchesList.size()));
        if (reveal)
        {
            const auto it = std::lower_bound(matchesList.begin(), matchesList.end(), selected);
            if (it != matchesList.end() && *it == selected)
                clipper.IncludeItemByIndex(int(it - matchesList.begin()));
        }
        while (clipper.Step())
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
            {
                const auto& id = matchesList[i];
                Scope row(i);
                if (listed(id, states.at(id), selected == id))
                    navigate(id);
                if (reveal && id == selected)
                    SetScrollHereY();
            }
        EndChild();
        SetNextItemWidth(-85);
        input("状态 ID", newState);
        SetItemTooltip("填写新 ID 后，可以新建空白状态或复制当前状态。已有 ID 不能重复使用。");
        const bool valid = unused(newState, states);
        const bool add = enabledButton("新建状态", valid);
        SameLine();
        const bool duplicate = enabledButton("复制状态", valid && states.count(selected));
        if (add || duplicate)
        {
            change(newState, duplicate ? states.at(selected) : Json(Object {}));
            filter.clear();
            incoming = false;
            newState.clear();
        }
        if (enabledButton("删除状态", states.count(selected))) OpenPopup("删除状态确认");
        if (BeginPopup("删除状态确认"))
        {
            TextWrapped("删除状态 %s 和其中的对话？", selected.c_str());
            if (Button("取消")) CloseCurrentPopup();
            SameLine();
            if (Button("确认删除"))
            {
                change(selected, std::nullopt);
                CloseCurrentPopup();
            }
            EndPopup();
        }
        PopItemWidth();
        EndChild();
        if (!stacked) SameLine();
        BeginChild("剧情详情", stacked ? ImVec2(0, std::max(390.f, GetContentRegionAvail().y)) : ImVec2(), ImGuiChildFlags_Borders);
        PushItemWidth(GetContentRegionAvail().x * .55f);
        statePanel();
        PopItemWidth();
        EndChild();
        reveal = false;
    }

    void StoryEditor::Studio::catalogs()
    {
        for (auto [key, title] : {std::pair {"residents", "人物"}, {"quests", "任务"}, {"clues", "线索"}, {"items", "物品"}})
        {
            if (Selectable(title, std::string_view(catalog) == key, 0, {70, 0}))
                catalog = key;
            SameLine();
        }
        NewLine();
        Scope group(catalog);
        const bool people = std::string_view(catalog) == "residents";
        const Json original = root[catalog];
        Json entries = original;
        input("新条目 ID", newEntry);
        SameLine();
        if (enabledButton("添加条目", unused(newEntry, original.object_items())))
        {
            put(entries, newEntry, people ? Json(Object {{"label", newEntry}}) : Json(newEntry));
            newEntry.clear();
        }
        for (const auto& [id, value] : original.object_items())
        {
            Scope row(id.c_str());
            if (SmallButton("删除"))
                put(entries, id, {});
            SameLine();
            if (!people)
            {
                String name = value.string_value();
                if (input(id.c_str(), name))
                    put(entries, id, std::move(name));
            }
            else
            {
                const bool expanded = TreeNode(id.c_str());
                summary(id, value);
                if (expanded)
                {
                    Json resident = value;
                    field(resident, "label", "显示名称");
                    for (auto [key, label] : {std::pair {"speed", "移动速度"}, {"wait", "停留秒数"}, {"range", "活动范围"},
                                              {"width", "宽度"}, {"center_y", "中心 Y 坐标"}})
                    {
                        double number = resident[key].number_value();
                        if (InputDouble(label, &number, 0, 0, "%.3f"))
                            put(resident, key, number);
                    }
                    if (resident != value)
                        put(entries, id, resident);
                    TreePop();
                }
            }
        }
        if (entries != original)
        {
            Json result = root;
            put(result, catalog, entries);
            change({}, result);
        }
    }

    void StoryEditor::Studio::calendar()
    {
        Json result = root;
        Json clock = root["clock"];
        field(clock, "start", "开局日期时间", 1, "1996-04-06 15:30");
        double seconds = clock["seconds_per_minute"].number_value();
        if (InputDouble("每分钟实际秒数", &seconds, 0, 0, "%.3f"))
            put(clock, "seconds_per_minute", seconds);
        TextDisabled("设为 0 手动推进。一次性日程：YYYY-MM-DD HH:MM；每日：HH:MM。");
        if (clock != root["clock"])
            put(result, "clock", clock);
        SeparatorText("日程");
        input("新日程 ID", newSchedule);
        SameLine();
        const auto& list = root["schedules"].array_items();
        if (enabledButton("添加日程", !newSchedule.empty() && std::none_of(list.begin(), list.end(), [&](const Json& item) {
                return newSchedule == item["id"].string_value();
            })))
        {
            Array events = list;
            events.emplace_back(Object {{"id", newSchedule}, {"at", "17:00"}});
            put(result, "schedules", std::move(events));
            newSchedule.clear();
        }
        for (int i = 0; i < int(list.size()); ++i)
        {
            Scope row(i);
            Json event = list[i];
            if (!TreeNode("##日程", "%s  %s", event["at"].string_value().c_str(), event["id"].string_value().c_str()))
                continue;
            field(event, "id", "日程 ID");
            field(event, "at", "触发时间");
            link(event, "next", "目标状态");
            rules(event, "触发条件", true);
            rules(event, "触发效果", false, true);
            const bool remove = Button("删除日程");
            if (remove || event != list[i])
            {
                Array events = list;
                if (remove) events.erase(events.begin() + i);
                else events[i] = event;
                put(result, "schedules", std::move(events));
            }
            TreePop();
        }
        if (result != root)
            change({}, result);
    }
} // namespace Piccolo
