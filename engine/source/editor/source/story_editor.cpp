#include "story_editor_studio.h"
#include "story_editor_widgets.h"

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
        visible = focus = true;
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
        showErrors = !errors.empty();
        if (showErrors)
            message = "校验未通过，请修正下列问题。";
        else if (publish)
        {
            if (document.publish(draft, message))
            {
                history.markSaved();
            }
        }
        else if (preview)
        {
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
            if (page == 3) previewTime = play.dateTime();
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
        SameLine();
        Text("%s   %s", play.dateTime().c_str(), play.state().c_str());
        if (ticking || play.timeline().active())
            play.tick(GetIO().DeltaTime);
        BeginDisabled(play.timeline().active() || !play.speaker().empty());
        SetNextItemWidth(160);
        InputInt("分钟", &minutes);
        SameLine();
        if (enabledButton("推进时间", minutes > 0))
            message = play.advance(minutes) ? "" : "当前无法推进时间。";
        SameLine();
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
            for (const auto& [id, value] : residents())
            {
                Scope row(id.c_str());
                if (enabledButton(id.c_str(), play.canTalk(id)))
                    play.talk(id);
                summary(id, value);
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
            TextUnformatted(play.speaker().c_str());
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
        TextDisabled("%s  %s", url.c_str(), history.modified() ? "未保存" : "");
        if (!loaded)
        {
            TextWrapped("%s", message.c_str());
            return;
        }
        const auto& io = GetIO();
        const bool command = focused && (io.KeyCtrl || io.KeySuper) && !io.KeyAlt;
        const bool undoKey = command && !io.WantTextInput && IsKeyPressed(ImGuiKey_Z, false);
        history.finishUnless(GetActiveID());
        const bool save = Button("保存并发布") || (command && IsKeyPressed(ImGuiKey_S, false));
        SameLine();
        const bool undo = enabledButton("撤销", !playing && history.canUndo()) || (!playing && undoKey && !io.KeyShift);
        SameLine();
        const bool redo = enabledButton("重做", !playing && history.canRedo()) || (!playing && undoKey && io.KeyShift);
        SameLine();
        const bool validate = Button("校验");
        SameLine();
        const bool preview = enabledButton("试演草稿", !playing);
        if (!message.empty())
            TextWrapped("%s", message.c_str());
        if (!errors.empty())
        {
            Checkbox("显示校验结果", &showErrors);
            if (showErrors)
            {
                BeginChild("错误列表", {0, 100}, ImGuiChildFlags_Borders);
                int index = 0;
                for (const auto& error : errors)
                {
                    Scope row(index++);
                    if (error.compare(0, 7, "states.") == 0)
                    {
                        if (SmallButton("定位"))
                        {
                            // IDs may themselves contain dots; follow the longest known prefix.
                            auto end = error.find("：");
                            while (end != String::npos && end > 7)
                            {
                                const auto id = error.substr(7, end - 7);
                                if (states.count(id))
                                {
                                    jump = id;
                                    break;
                                }
                                end = error.rfind('.', end - 1);
                            }
                        }
                        SameLine();
                    }
                    TextWrapped("%s", error.c_str());
                }
                EndChild();
            }
        }
        if (playing)
        {
            BeginChild("试演");
            rehearsal();
            EndChild();
        }
        else
        {
            int index = 0;
            const float right = GetCursorScreenPos().x + GetContentRegionAvail().x;
            for (const char* label : {"剧情", "人物与图鉴", "时间与日程", "角色日历", "演出时间轴"})
            {
                if (index && GetItemRectMax().x + GetStyle().ItemSpacing.x + 130 <= right) SameLine();
                if (Selectable(label, page == index, 0, {130, 0}))
                    page = index;
                ++index;
            }
            Separator();
            if (page == 0)
                script();
            else
            {
                const char* panels[] = {"图鉴详情", "日程详情", "人物日程详情", "演出详情"};
                BeginChild(panels[page - 1]);
                PushItemWidth(GetContentRegionAvail().x * .48f);
                if (page == 1) catalogs();
                else if (page == 2) calendar();
                else if (page == 3) routines();
                else
                {
                    Json result = root;
                    if (timelineEditor.draw(result, states)) change({}, result);
                }
                PopItemWidth();
                EndChild();
            }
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
            page = 0;
        }
    }

    void StoryEditor::Studio::draw()
    {
        focused = false;
        if (!visible)
            return;
        if (focus)
        {
            SetNextWindowFocus();
            SetNextWindowCollapsed(false);
            focus = false;
        }
        const auto area = GetMainViewport()->WorkSize;
        SetNextWindowSize({std::min(area.x * .92f, 1080.f), std::min(area.y * .9f, 760.f)}, ImGuiCond_FirstUseEver);
        bool open = true;
        const bool body = Begin("剧情工作台", &open, history.modified() ? ImGuiWindowFlags_UnsavedDocument : 0);
        focused = IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (body)
            content();
        if (!open)
        {
            closing = visible = history.modified();
        }
        if (closing || switching)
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
                    if (switching) load(pendingUrl);
                    else *this = Studio {};
                }
                EndPopup();
            }
        }
        End();
    }

    StoryEditor::StoryEditor() : m_studio(std::make_unique<Studio>()) {}
    StoryEditor::~StoryEditor() = default;

    void StoryEditor::open(const std::string& story_url)
    {
        if (modified())
        {
            focusDraft();
            m_studio->pendingUrl = story_url;
            m_studio->switching = story_url != m_studio->url;
        }
        else
            m_studio->load(story_url);
    }

    void StoryEditor::focusDraft() { m_studio->visible = m_studio->focus = true; }
    bool StoryEditor::focused() const { return m_studio->focused; }
    bool StoryEditor::modified() const { return m_studio->history.modified(); }
    void StoryEditor::draw(const GObject* selected, const RenderCamera* camera)
    {
        auto& editor = m_studio->timelineEditor;
        editor.selected = selected;
        editor.camera = camera;
        m_studio->draw();
        editor.selected = nullptr;
        editor.camera = nullptr;
    }
} // namespace Piccolo
