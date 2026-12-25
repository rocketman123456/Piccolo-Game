#include "editor/include/data_table_editor.h"
#include "editor/include/editor_history.h"
#include "editor/include/editor_widgets.h"
#include "runtime/resource/data_table/table_assets.h"
#include "data_table_form.h"
#include "story_editor_document.h"
#include "story_editor_widgets.h"
#include "runtime/resource/data_table/data_table.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>

namespace Piccolo
{
    namespace
    {
        using namespace StoryWidgets;
        using namespace ImGui;

        class DataTableEditor final : public EditorAssetTool
        {
        public:
            const char* title() const override { return "Table Studio"; }
            const char* assetType() const override { return "table"; }
            const char* publishMessage() const override
            {
                return "数据表已发布。";
            }
            // Data tables have no scene object; they open only through the Assets panel.
            bool supports(const GObject&) const override { return false; }
            void openAsset(const std::string& path) override;
            bool draw(unsigned int dock) override;
            bool focused() const override { return m_focused; }
            bool dirty() const override { return m_history.modified(); }
            void focusDraft() override;

        private:
            struct Edit
            {
                Json before, after;
                bool empty() const { return before == after; }
                bool merge(const Edit& next)
                {
                    after = next.after;
                    return true;
                }
            };
            void apply(const Json& value);
            void change(const Json& value);
            void check(bool publish);
            void load(const std::string& url);
            void drawToolbar();
            void drawIssues();

            StoryDocument m_document {StoryDocument::Kind::Table};
            EditHistory<Edit> m_history;
            std::string m_search, m_newId;
            Json m_root;
            std::string m_url, m_path, m_message, m_pending, m_table, m_id;
            std::vector<std::string> m_errors;
            bool m_focus {}, m_focused {}, m_loaded {}, m_closing {}, m_switching {};
            bool m_showIssues {true}, m_publishedNow {};
        };

        void DataTableEditor::apply(const Json& value)
        {
            m_root = value;
            m_errors.clear();
            m_message.clear();
        }

        void DataTableEditor::change(const Json& value)
        {
            if (m_root == value)
                return;
            m_history.record({m_root, value}, GetActiveID());
            apply(value);
        }

        void DataTableEditor::load(const std::string& url)
        {
            m_history = {};
            m_root = {};
            m_errors.clear();
            m_message.clear();
            m_table.clear();
            m_id.clear();
            m_search.clear();
            m_newId.clear();
            m_url = m_path = url;
            m_loaded = m_document.load(url, m_root, m_message);
            if (m_loaded && !m_root.is_null() && m_root["schema"].object_items().empty())
            {
                m_loaded = false;
                m_message = "数据表未定义任何分类，请先在文件中补全 schema。";
            }
        }

        void DataTableEditor::openAsset(const std::string& path)
        {
            m_visible = m_focus = true;
            const std::string url = path.empty() ? (m_url.empty() ? "asset/tables/inventory.table.json" : m_url) : path;
            if (dirty())
            {
                m_switching = url != m_url;
                m_pending = url;
            }
            else
                load(url);
        }

        void DataTableEditor::focusDraft()
        {
            m_visible = m_focus = true;
            if (dirty())
                m_message = "数据表有未保存的修改，请先保存或重置。";
        }

        void DataTableEditor::check(bool publish)
        {
            m_errors.clear();
            validateDataTable(m_root, m_errors);
            validateTableAssets(m_root, m_errors);
            m_showIssues = true;
            if (!m_errors.empty())
            {
                m_message = "有 " + std::to_string(m_errors.size()) + " 个问题，修正后再试。草稿已保留。";
                return;
            }
            if (!publish)
            {
                m_message = "校验通过。";
                return;
            }
            if (m_document.publish(m_root, m_message))
            {
                m_history.markSaved();
                m_publishedNow = true;
            }
        }

        void DataTableEditor::drawToolbar()
        {
            const auto& io = GetIO();
            const bool command = m_focused && (io.KeyCtrl || io.KeySuper) && !io.KeyAlt;
            const bool undoKey = command && !io.WantTextInput && IsKeyPressed(ImGuiKey_Z, false);
            m_history.finishUnless(GetActiveID());
            const bool undo = enabledButton("撤销", m_history.canUndo()) || (undoKey && !io.KeyShift);
            SetItemTooltip("Ctrl / Cmd + Z");
            SameLine();
            const bool redo = enabledButton("重做", m_history.canRedo()) || (undoKey && io.KeyShift);
            SetItemTooltip("Ctrl / Cmd + Shift + Z");
            SameLine();
            const bool validate = Button("校验");
            SetItemTooltip("检查数据表结构，不写入文件。");
            const float width = GetContentRegionAvail().x;
            if (width > 30 * GetFontSize())
            {
                SameLine();
                TextColored(ColorConvertU32ToFloat4(m_history.modified() ? EditorWidgets::warm : EditorWidgets::muted),
                            "%s", m_history.modified() ? "草稿未保存" : "已保存");
                SetItemTooltip("%s", m_url.c_str());
            }
            const float actions = CalcTextSize("保存并发布").x + 2 * GetStyle().FramePadding.x + GetStyle().ItemSpacing.x;
            if (width > actions + 12 * GetFontSize())
                SameLine(GetCursorPosX() + width - actions);
            const bool save = Button("保存并发布") || (command && IsKeyPressed(ImGuiKey_S, false));
            SetItemTooltip("Ctrl / Cmd + S  校验后写入数据表文件。");
            if (undo || redo)
            {
                m_history.step(redo, [&](const Edit& entry) {
                    apply(redo ? entry.after : entry.before);
                    return true;
                });
            }
            else if (save || validate)
                check(save);
        }

        void DataTableEditor::drawIssues()
        {
            PushTextWrapPos(0);
            if (!m_message.empty())
                TextWrapped("%s", m_message.c_str());
            PopTextWrapPos();
            if (m_errors.empty())
                return;
            if (SmallButton(m_showIssues ? "收起问题" : "查看问题"))
                m_showIssues = !m_showIssues;
            if (!m_showIssues)
                return;
            BeginChild("问题列表", {0, GetFrameHeightWithSpacing() * 4}, ImGuiChildFlags_Borders);
            for (const auto& error : m_errors)
                BulletText("%s", error.c_str());
            EndChild();
        }

        bool DataTableEditor::draw(unsigned int dock)
        {
            m_focused = false;
            if (!m_visible) return false;
            if (dock) SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
            if (m_focus)
            {
                SetNextWindowFocus();
                SetNextWindowCollapsed(false);
                m_focus = false;
            }
            const auto area = GetMainViewport()->WorkSize;
            SetNextWindowSize({std::min(area.x * .72f, 760.f), std::min(area.y * .85f, 560.f)}, ImGuiCond_FirstUseEver);
            bool open = true;
            const bool body = Begin(title(), &open, m_history.modified() ? ImGuiWindowFlags_UnsavedDocument : 0);
            m_focused = IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            if (body)
            {
                input("文档路径", m_path);
                SameLine();
                if (Button("打开")) openAsset(m_path);
                if (!m_loaded)
                {
                    TextWrapped("%s", m_url.c_str());
                    TextWrapped("%s", m_message.c_str());
                }
                else if (m_root.is_null())
                {
                    TextDisabled("该文件不存在。新建草稿后，点击保存才会创建文件。");
                    if (Button("新建数据表"))
                    {
                        const Json name = Json::object {{"key", "name"}, {"label", "名称"}, {"type", "text"}, {"required", true}};
                        const Json spec = Json::object {{"label", "条目"}, {"fields", Json::array {name}}};
                        change(Json::object {{"schema", Json::object {{"entries", spec}}}, {"entries", Json::object {}}});
                    }
                    if (m_history.canRedo() && Button("重做"))
                        m_history.step(true, [&](const Edit& e) { apply(e.after); return true; });
                }
                else
                {
                    if (m_url != m_path)
                        TextDisabled("当前文档：%s", m_url.c_str());
                    Json draft = m_root;
                    if (drawDataTableForm(draft, m_table, m_id, m_search, &m_newId)) change(draft);
                    Separator();
                    drawToolbar();
                    drawIssues();
                }
            }
            if (!keepOpen(open)) m_closing = m_visible = dirty();
            if (m_closing || m_switching)
            {
                if (!IsPopupOpen("草稿尚未保存"))
                    OpenPopup("草稿尚未保存");
                if (BeginPopupModal("草稿尚未保存", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
                {
                    Text("放弃对 %s 的修改？", m_url.c_str());
                    if (Button("保留草稿"))
                    {
                        m_closing = m_switching = false;
                        m_visible = m_focus = true;
                        CloseCurrentPopup();
                    }
                    SameLine();
                    if (Button("放弃修改"))
                    {
                        CloseCurrentPopup();
                        if (m_switching)
                            load(m_pending);
                        else
                        {
                            m_history = {};
                            m_visible = false;
                        }
                        m_pending.clear();
                        m_closing = m_switching = false;
                    }
                    EndPopup();
                }
            }
            End();
            const bool published = m_publishedNow;
            m_publishedNow = false;
            return published;
        }

    } // namespace

    std::unique_ptr<EditorAssetTool> makeDataTableEditor() { return std::make_unique<DataTableEditor>(); }
} // namespace Piccolo
