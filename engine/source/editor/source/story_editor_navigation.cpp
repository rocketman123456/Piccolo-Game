#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace Piccolo
{
    using namespace ImGui;
    using namespace EditorWidgets;
    using namespace StoryWidgets;

    namespace
    {
        struct Guide
        {
            const char* title;
            const char* task;
            const char* hint;
            Icon icon;
            ImU32 color;
        };

        constexpr Guide guides[] = {
            {"Home", "创作首页", "选择要完成的事，或直接试演当前剧本。", Icon::Folder, accent},
            {"Dialogue", "写台词和选项", "选一个剧情状态，展开说话人。用选项的去向连接下一段剧情。", Icon::Document, accent},
            {"Calendar", "安排角色的一天", "选人物和日期，添加时段，再设置地点、行为和交谈内容。", Icon::Person, blue},
            {"Routines", "设计地点和行动", "先放置地点，再组合行为序列。回到角色日历，把它们分给人物。", Icon::Move, warm},
            {"Timeline", "制作一段演出", "安排镜头、走位和对白。回到 Story Studio，在「进入设置」中选择演出。", Icon::Play, accent},
            {"Catalog", "登记人物和任务", "人物 ID 要和场景中的名字一致。任务、物品和线索在这里命名。", Icon::Person, blue},
            {"Schedule", "设置时钟和定时事件", "到点自动发生的事在这里设置。人物在做什么，请用角色日历。", Icon::Refresh, blue},
            {"References", "查找使用位置", "修改或删除前，搜索资源 ID，检查哪些内容还在使用它。", Icon::Search, muted},
            {"Data & UI", "调整游戏界面", "编辑资源属性、游戏面板配色、界面文字和手册顺序。", Icon::Scale, muted},
        };

        // A whole card is a single keyboard- and mouse-accessible target.
        bool taskCard(const Guide& guide, float width)
        {
            const float pad = GetFontSize();
            const float height = GetTextLineHeightWithSpacing() + 2 * pad + 6 +
                                 std::max(2 * GetTextLineHeight(), CalcTextSize(guide.hint, nullptr, false, width - 2 * pad).y);
            const auto pos = GetCursorScreenPos();
            const bool clicked = InvisibleButton(guide.task, {width, height}, ImGuiButtonFlags_EnableNav);
            auto* draw = GetWindowDrawList();
            const ImVec2 end {pos.x + width, pos.y + height};
            draw->AddRectFilled(pos, end, GetColorU32(IsItemHovered() || IsItemFocused() ? ImGuiCol_HeaderHovered : ImGuiCol_FrameBg), 6);
            draw->AddRectFilled(pos, {pos.x + 3, end.y}, guide.color, 3);
            icon(guide.icon, {pos.x + pad + 7, pos.y + pad + GetTextLineHeight() * .5f}, 7, guide.color);
            draw->AddText({pos.x + pad + 24, pos.y + pad}, guide.color, guide.task);
            draw->AddText(nullptr, 0, {pos.x + pad, pos.y + pad + GetTextLineHeightWithSpacing() + 3}, GetColorU32(ImGuiCol_Text),
                          guide.hint, nullptr, width - 2 * pad);
            return clicked;
        }
    }

    void StoryEditor::Studio::switchPage(Page next)
    {
        const auto target = next >= Page::Life ? Workspace::Resources : Workspace::Story;
        if (target == Workspace::Resources) anchorPick.clear();
        else simulate = playing = false;
        if (target != current) show(target);
        view(target).page = next;
    }

    void StoryEditor::Studio::navigation()
    {
        auto& page = view(current).page;
        auto& showGuide = view(current).showGuide;
        const float width = GetContentRegionAvail().x;
        const int first = static_cast<int>(resources() ? Page::Life : Page::Home);
        const int end = resources() ? int(std::size(guides)) : static_cast<int>(Page::Life);
        const int columns = resources() && width < 44 * GetFontSize() ? 3 : end - first;
        const float cell = (width - (columns - 1) * GetStyle().ItemSpacing.x) / columns;
        for (int i = first; i < end; ++i)
        {
            if ((i - first) % columns) SameLine();
            const auto tab = static_cast<Page>(i);
            if (Selectable(guides[i].title, page == tab, 0, {cell, GetFrameHeight()})) switchPage(tab);
            if (page == tab)
            {
                const auto p = GetItemRectMax();
                GetWindowDrawList()->AddLine({GetItemRectMin().x, p.y}, p, accent, 2);
            }
            SetItemTooltip("%s", guides[i].hint);
        }
        if (page != Page::Home)
        {
            if (SmallButton(showGuide ? "收起提示" : "操作提示")) showGuide = !showGuide;
            SameLine();
            const auto& guide = guides[static_cast<int>(page)];
            TextColored(ColorConvertU32ToFloat4(guide.color), "%s", guide.task);
            if (showGuide) TextWrapped("%s", guide.hint);
        }
    }

    void StoryEditor::Studio::home()
    {
        const auto& initial = root["initial"].string_value();
        const auto it = states.find(initial);
        TextColored(ColorConvertU32ToFloat4(accent), "当前剧本");
        SameLine();
        TextDisabled("%s", url.c_str());
        TextWrapped("%zu 个剧情状态    %zu 位居民", states.size(), residents().size());
        Spacing();
        if (it != states.end())
        {
            if (Button("编辑开场")) jump = initial;
            SameLine();
            TextWrapped("%s   %s", root["clock"]["start"].string_value().c_str(), description(it->second).c_str());
            TextWrapped("第一次使用？先点「试演草稿」，与人物交谈，再点「编辑这句台词」找到原文。");
        }
        else
        {
            TextWrapped("还没有开场。进入「写台词和选项」，填写状态 ID，新建状态并设为起点。");
        }
        Spacing();
        SeparatorText("你想做什么？");
        const float available = GetContentRegionAvail().x;
        const bool split = available >= 40 * GetFontSize();
        const float cardWidth = split ? (available - GetStyle().ItemSpacing.x) * .5f : available;
        for (int i = 1; i < static_cast<int>(Page::Life); ++i)
        {
            if (split && i % 2 == 0) SameLine();
            if (taskCard(guides[i], cardWidth))
            {
                if (static_cast<Page>(i) == Page::Routines) overview = false;
                switchPage(static_cast<Page>(i));
            }
        }
        Spacing();
        SeparatorText("完成后");
        TextWrapped("先校验，再试演。确认无误后点「保存并发布」更新游戏内容。");
    }

    void StoryEditor::Studio::openSlot(const String& person, const String& id, int tab)
    {
        switchPage(Page::Routines);
        actor = person;
        overview = false;
        allRoutines = true;
        const auto& list = root["residents"][actor]["routine"].array_items();
        const auto entry = std::find_if(list.begin(), list.end(), [&](const auto& item) { return item["id"] == id; });
        slot = entry == list.end() ? -1 : int(entry - list.begin());
        routineTab = tab;
    }

    void StoryEditor::Studio::locate(const String& path)
    {
        const auto split = path.find_first_of("./[");
        const auto group = path.substr(0, split);
        const auto rest = split == String::npos ? String() : path.substr(split + 1);
        // Resource IDs can contain dots; match the longest existing ID before a field.
        const auto& table = group == "states" ? states : root[group].object_items();
        auto id = rest;
        while (!id.empty() && !table.count(id))
        {
            const auto end = id.find_last_of("./[");
            if (end == String::npos) id.clear();
            else id.resize(end);
        }
        if (group == "states" || group == "initial")
        {
            switchPage(Page::Script);
            jump = id;
        }
        else if (group == "residents" && !id.empty() && path[split] == '/' && rest.size() > id.size())
            openSlot(id, rest.substr(id.size() + 1), 1);
        else if (group == "residents" && !id.empty() && rest.compare(id.size(), 9, ".routine[") == 0)
        {
            switchPage(Page::Routines);
            actor = id;
            overview = false;
            allRoutines = true;
            slot = -1;
            const auto field = std::from_chars(rest.data() + id.size() + 9, rest.data() + rest.size(), slot);
            const std::string_view key(field.ptr, rest.data() + rest.size() - field.ptr);
            routineTab = key.find("].special") == 0 ? 3 : key.find("].dialogue") == 0 ? 2 :
                         key.find("].location") == 0 || key.find("].sequence") == 0 || key.find("].points") == 0 ? 1 : 0;
        }
        else if (group == "timelines")
        {
            switchPage(Page::Timeline);
            if (!id.empty()) timelineEditor.select(id);
        }
        else if (group == "schedules" || group == "clock") switchPage(Page::Clock);
        else if (group == "ui" || group == "schema") switchPage(Page::Properties);
        else if (lifeCategories().count(group))
        {
            switchPage(Page::Life);
            lifeTable = group;
            lifeId = id;
            lifeNew.clear();
        }
        else
        {
            for (const auto* kind : {"residents", "quests", "items", "clues"})
                if (group == kind)
                {
                    switchPage(Page::Catalog);
                    catalog = kind;
                    return;
                }
            switchPage(Page::References);
            referenceFilter = group;
        }
    }

    void StoryEditor::Studio::feedback()
    {
        if (errors.empty())
        {
            if (!message.empty()) TextWrapped("%s", message.c_str());
            return;
        }
        if (SmallButton(showErrors ? "收起问题" : "查看问题")) showErrors = !showErrors;
        SameLine();
        PushStyleColor(ImGuiCol_Text, warm);
        TextWrapped("%s", message.c_str());
        PopStyleColor();
        if (!showErrors) return;
        BeginChild("错误列表", {0, GetFrameHeightWithSpacing() * 3}, ImGuiChildFlags_Borders);
        int index = 0;
        for (const auto& error : errors)
        {
            Scope row(index++);
            const auto split = error.find("：");
            if (split == String::npos) { TextWrapped("%s", error.c_str()); continue; }
            if (SmallButton("定位"))
            {
                locate(error.substr(0, split));
                showErrors = false;
            }
            SameLine();
            TextWrapped("%s", error.c_str() + split + sizeof("：") - 1);
            TextDisabled("%.*s", int(split), error.c_str());
        }
        EndChild();
    }
} // namespace Piccolo
