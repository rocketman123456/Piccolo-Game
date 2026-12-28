#include "story_editor_studio.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"
#include "runtime/function/story/story_asset.h"

#include <algorithm>
#include <imgui_internal.h>

namespace Piccolo
{
    using namespace ImGui;
    using namespace StoryWidgets;

    void StoryEditor::Studio::navigate(const String& id, bool remember)
    {
        if (remember && selected != id && states.count(selected))
            back.push_back(selected);
        selected = id;
        reveal = true;
        rebuild |= incoming;
    }

    void StoryEditor::Studio::apply(const String& state, const std::optional<Json>& value)
    {
        rebuild |= incoming || !filter.empty() || !value || !states.count(state);
        if (state.empty())
            root = *value;
        else if (value)
        {
            states[state] = *value;
            if (selected != state)
                navigate(state, false);
        }
        else
        {
            states.erase(state);
            if (selected == state)
                navigate(states.empty() ? String() : states.begin()->first, false);
        }
        message.clear();
        errors.clear();
        previewDirty = true;
        ++draftRevision;
    }

    void StoryEditor::Studio::change(const String& state, std::optional<Json> value)
    {
        auto it = states.find(state);
        std::optional<Json> before;
        if (state.empty()) before = root;
        else if (it != states.end()) before = it->second;
        if (before == value)
            return;
        history.record({state, std::move(before), value}, GetActiveID());
        apply(state, value);
    }

    void StoryEditor::Studio::step(bool redo)
    {
        history.step(redo, [&](const Edit& edit) {
            apply(edit.state, redo ? edit.after : edit.before);
            return true;
        });
    }

    void StoryEditor::Studio::load(String path)
    {
        *this = Studio {};
        url = std::move(path);
        loaded = document.load(url, root, message);
        if (!loaded)
            return;
        states = root["states"].object_items();
        put(root, "states", {});
        selected = root["initial"].string_value();
        if (!states.count(selected) && !states.empty())
            selected = states.begin()->first;
    }

    void StoryEditor::Studio::check(bool publish, bool preview)
    {
        Json draft = root;
        put(draft, "states", states);
        errors = StoryRuntime::validate(draft);
        checkStoryFiles(draft,errors);
        showErrors = !errors.empty();
        if (showErrors)
            message = "有 " + std::to_string(errors.size()) + " 个问题，修正后再试。草稿已保留。";
        else if (publish)
        {
            if (document.publish(draft, message))
            {
                history.markSaved();
            }
        }
        else if (preview)
        {
            message.clear();
            playing = play.load(std::move(draft), message);
            rehearsalConditions = playing;
            previewDirty = !playing;
            previewError.clear();
        }
        else
            message = "校验通过。";
    }

    void StoryEditor::Studio::rehearsal()
    {
        if (Button("结束试演"))
        {
            playing = false;
            if (story.page == Page::Routines) previewTime = play.dateTime();
            message.clear();
            return;
        }
        SameLine();
        if (Button("重新开始"))
            check(false, true);
        SameLine();
        if (Button("编辑此状态"))
        {
            jump = play.state();
            playing = false;
        }
        if (GetContentRegionAvail().x > 560) SameLine();
        TextColored(ColorConvertU32ToFloat4(EditorWidgets::accent), "%s   %s", play.dateTime().c_str(), play.state().c_str());
        TextDisabled("试演只在这里生效，不会改动玩家存档。");
        if (ticking || play.timeline().active())
            play.tick(GetIO().DeltaTime);
        BeginDisabled(play.timeline().active() || !play.speaker().empty());
        SetNextItemWidth(160);
        InputInt("分钟", &minutes);
        SameLine();
        if (enabledButton("推进时间", minutes > 0))
            message = play.advance(minutes) ? "" : "当前无法推进时间。";
        if (GetContentRegionAvail().x > 415) SameLine();
        Checkbox("按剧情时钟运行", &ticking);
        EndDisabled();
        TextWrapped("%s", play.current()["objective"].string_value().c_str());
        Separator();
        if (play.timeline().active())
        {
            Text("演出 · %.2f 秒", play.timeline().time());
            const auto& cue = play.timeline().dialogue();
            if (!cue.is_null())
            {
                TextWrapped("%s：%s", cue["speaker"].is_string() ? cue["speaker"].string_value().c_str() : "旁白",
                            cue["text"].string_value().c_str());
                if (Button("继续演出")) play.confirmTimeline();
                SameLine();
            }
            if (Button("跳过演出")) play.skipTimeline();
        }
        else if (play.speaker().empty())
        {
            SeparatorText("选一个人物交谈");
            for (const auto& [id, value] : residents())
            {
                Scope row(id.c_str());
                const auto& name = description(value);
                const bool available = play.canTalk(id);
                if (enabledButton(name.empty() ? id.c_str() : name.c_str(), available))
                    play.talk(id);
                SameLine();
                if (!available) TextDisabled("此时无法交谈");
                else if (play.current()["target"] == id)
                    TextColored(ColorConvertU32ToFloat4(EditorWidgets::accent), "当前目标");
                else TextDisabled("%s", id.c_str());
            }
            for (const auto& [id, next] : play.current()["events"].object_items())
            {
                Scope row(id.c_str());
                if (Button("触发事件"))
                    message = play.inspect(id) ? "" : "条件不满足，事件无法触发。";
                SameLine();
                TextUnformatted(id.c_str());
            }
        }
        else
        {
            const auto& name = description(root["residents"][play.speaker()]);
            SeparatorText(name.empty() ? play.speaker().c_str() : name.c_str());
            const auto source = play.dialogueSource();
            const bool special = source == StoryRuntime::Interaction::Special;
            const bool local = play.current()[play.speaker()].is_object();
            TextDisabled("%s", special ? "特殊剧情" : source == StoryRuntime::Interaction::Scheduled ? "时段专属台词" :
                               local ? "当前剧情" : "沿用开场台词");
            SameLine();
            if (SmallButton("编辑这句台词"))
            {
                playing = false;
                if (source == StoryRuntime::Interaction::Script)
                {
                    jump = local ? play.state() : root["initial"].string_value();
                    revealSpeaker = play.speaker();
                }
                else
                {
                    previewTime = play.dateTime();
                    openSlot(play.speaker(), play.dialogueSlot(), special ? 3 : 2);
                    allRoutines = false;
                }
                return;
            }
            TextWrapped("%s", play.dialogue()["text"].string_value().c_str());
            const auto& choices = play.dialogue()["choices"].array_items();
            int pick = -2;
            for (int i = 0; i < int(choices.size()); ++i)
            {
                Scope row(i);
                if (enabledButton("选择", play.available(i)))
                    pick = i;
                SameLine();
                TextWrapped("%s", choices[i]["text"].string_value().c_str());
            }
            if (play.available(-1) && Button("继续"))
                pick = -1;
            if (Button("离开对话"))
                play.closeDialogue();
            if (pick >= -1)
                play.choose(pick);
        }
        SeparatorText("剧情记录");
        for (const auto& [id, value] : play.quests())
            Text("任务 · %s  %s", root["quests"][id].string_value().c_str(), statusName(value.string_value()));
        for (const auto& [id, value] : play.items())
            Text("物品 · %s  × %d", root["items"][id].string_value().c_str(), value.int_value());
        for (const auto& [id, label] : root["clues"].object_items())
            if (play.hasClue(id)) Text("线索 · %s", label.string_value().c_str());
        for (const auto& [id, value] : play.flags())
            Text("标记 · %s  %s", id.c_str(), value.bool_value() ? "是" : "否");
    }

    void StoryEditor::Studio::content()
    {
        if (!loaded)
        {
            TextWrapped("%s\n%s", url.c_str(), message.c_str());
            return;
        }
        const auto& io = GetIO();
        const bool command = IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && (io.KeyCtrl || io.KeySuper) && !io.KeyAlt;
        const bool undoKey = command && !io.WantTextInput && IsKeyPressed(ImGuiKey_Z, false);
        history.finishUnless(GetActiveID());
        const float width = GetContentRegionAvail().x;
        const bool editingResources = resources();
        const bool previewing = playing && !editingResources;
        if (!previewing) navigation();
        const auto& page = view(current).page;
        const bool undo = enabledButton("撤销", !previewing && history.canUndo()) || (!previewing && undoKey && !io.KeyShift);
        SetItemTooltip("Ctrl / Cmd + Z");
        SameLine();
        const bool redo = enabledButton("重做", !previewing && history.canRedo()) || (!previewing && undoKey && io.KeyShift);
        SetItemTooltip("Ctrl / Cmd + Shift + Z");
        SameLine();
        const bool validate = Button("校验");
        SetItemTooltip("检查内容和引用，不写入文件。");
        if (width > 35 * GetFontSize())
        {
            SameLine();
            TextColored(ColorConvertU32ToFloat4(history.modified() ? EditorWidgets::warm : EditorWidgets::muted),
                        "%s", history.modified() ? "草稿未保存" : "已保存");
            SetItemTooltip("%s", url.c_str());
        }
        const float actions = CalcTextSize("保存并发布").x + 2 * GetStyle().FramePadding.x +
            (editingResources ? 0.f : CalcTextSize("试演草稿").x + 2 * GetStyle().FramePadding.x + GetStyle().ItemSpacing.x);
        if (width > actions + 15 * GetFontSize()) SameLine(GetCursorPosX() + width - actions);
        bool preview = false;
        if (!editingResources)
        {
            PushStyleColor(ImGuiCol_Button, GetStyleColorVec4(ImGuiCol_ButtonActive));
            preview = enabledButton("试演草稿", !playing);
            PopStyleColor();
            SetItemTooltip("从开局体验对话和选项，不会发布，也不改存档。");
            SameLine();
        }
        const bool save = Button("保存并发布") || (command && IsKeyPressed(ImGuiKey_S, false));
        SetItemTooltip("Ctrl / Cmd + S  校验后写入剧情文件，更新游戏内容。");
        feedback();
        Separator();
        if (previewing)
        {
            BeginChild("试演");
            if (previewDirty) TextWrapped("草稿已修改。重新开始试演以使用最新内容。");
            rehearsal();
            EndChild();
        }
        else if (page == Page::Script)
            script();
        else
        {
            const char* panels[] = {"创作首页", "剧情详情", "人物日程详情", "生活详情", "演出详情",
                                    "图鉴详情", "日程详情", "引用详情", "数据详情"};
            BeginChild(panels[static_cast<int>(page)]);
            PushItemWidth(GetContentRegionAvail().x * .48f);
            switch (page)
            {
                case Page::Home: home(); break;
                case Page::Routines: routines(); break;
                case Page::Life: life(); break;
                case Page::Catalog: catalogs(); break;
                case Page::Clock: calendar(); break;
                case Page::References: dependencies(); break;
                case Page::Properties: properties(); break;
                case Page::Timeline:
                {
                    Json result = root;
                    if (timelineEditor.draw(result, states)) change({}, result);
                    break;
                }
                case Page::Script: break;
            }
            PopItemWidth();
            EndChild();
        }
        // InputText may commit the last IME characters this frame, after the toolbar.
        if (undo || redo)
            step(redo);
        else if (save || validate || preview)
            check(save, preview);
        if (!jump.empty())
        {
            navigate(jump, !selectedBack);
            selectedBack = false;
            jump.clear();
            incoming = false;
            filter.clear();
            rebuild = true;
            switchPage(Page::Script);
        }
    }

    void StoryEditor::Studio::draw(Workspace workspace)
    {
        auto& visible = view(workspace).visible;
        if (!visible) return;
        current = workspace;
        if (focus == workspace)
        {
            SetNextWindowFocus();
            SetNextWindowCollapsed(false);
            focus.reset();
        }
        const auto area = GetMainViewport()->WorkSize;
        SetNextWindowSize({std::min(area.x * .92f, 1080.f), std::min(area.y * .9f, 760.f)}, ImGuiCond_FirstUseEver);
        bool open = true;
        const bool body = Begin(StoryEditor::title(workspace), &open,
                                history.modified() ? ImGuiWindowFlags_UnsavedDocument : 0);
        if (IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows))
        {
            focused = true;
            if (!focus && !switching && !closing) last = workspace;
        }
        if (body)
            content();
        if (std::exchange(view(workspace).closeRequested, false) || !open)
        {
            last = workspace;
            const auto other = resources() ? Workspace::Story : Workspace::Resources;
            closing = visible = !view(other).visible && history.modified();
            if (!visible)
            {
                if (resources()) anchorPick.clear();
                else playing = simulate = false;
                if (view(other).visible) last = other;
            }
        }
        if ((closing || switching) && last == workspace)
        {
            if (!IsPopupOpen("草稿尚未保存"))
                OpenPopup("草稿尚未保存");
            if (BeginPopupModal("草稿尚未保存", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            {
                Text("放弃对 %s 的修改？", url.c_str());
                if (Button("保留草稿"))
                {
                    closing = switching = false;
                    CloseCurrentPopup();
                }
                SameLine();
                if (Button("放弃修改"))
                {
                    CloseCurrentPopup();
                    if (switching)
                    {
                        const auto next = pendingWorkspace;
                        load(pendingUrl);
                        show(next);
                    }
                    else *this = Studio {};
                }
                EndPopup();
            }
        }
        End();
    }

    StoryEditor::StoryEditor() : m_studio(std::make_unique<Studio>()) {}
    StoryEditor::~StoryEditor() = default;

    void StoryEditor::open(const std::string& story_url, Workspace workspace)
    {
        auto& doc = *m_studio;
        if (modified() && story_url != doc.url)
        {
            focusDraft();
            doc.pendingUrl = story_url;
            doc.pendingWorkspace = workspace;
            doc.switching = true;
            return;
        }
        // Both workspaces share one document, including unsaved edits and undo history.
        if ((!doc.story.visible && !doc.assets.visible) || !doc.loaded || story_url != doc.url) doc.load(story_url);
        doc.switching = false;
        doc.show(workspace);
    }

    bool StoryEditor::visible(Workspace workspace) const { return m_studio->view(workspace).visible; }
    void StoryEditor::requestClose(Workspace workspace)
    {
        if (visible(workspace)) m_studio->view(workspace).closeRequested = true;
    }
    void StoryEditor::resetProject(const std::string& storyUrl)
    {
        const bool story = visible(Workspace::Story), resources = visible(Workspace::Resources);
        if (storyUrl.empty() || (!story && !resources))
        {
            *m_studio = Studio {};
            return;
        }
        const auto last = m_studio->last;
        m_studio->load(storyUrl);
        m_studio->story.visible = story;
        m_studio->assets.visible = resources;
        m_studio->show(story && resources ? last : story ? Workspace::Story : Workspace::Resources);
    }

    void StoryEditor::focusDraft() { m_studio->show(m_studio->last); }
    bool StoryEditor::focused() const { return m_studio->focused; }
    bool StoryEditor::modified() const { return m_studio->history.modified(); }
    const Json* StoryEditor::residentDraft(const std::string& url) const
    {
        return m_studio->loaded && m_studio->url == url ? &m_studio->root["residents"] : nullptr;
    }
    void StoryEditor::draw(const GObject* selected, const RenderCamera* camera)
    {
        auto& editor = m_studio->timelineEditor;
        editor.selected = selected;
        editor.camera = camera;
        m_studio->focused = false;
        m_studio->draw(Workspace::Story);
        m_studio->draw(Workspace::Resources);
        editor.selected = nullptr;
        editor.camera = nullptr;
    }
} // namespace Piccolo
