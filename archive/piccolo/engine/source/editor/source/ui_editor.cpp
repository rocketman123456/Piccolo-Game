#include "editor/include/ui_editor.h"

#include "editor/include/asset_picker.h"
#include "editor/include/editor_asset_tool.h"
#include "editor/include/editor_history.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/ui/ui_document.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "story_editor_document.h"
#include "story_editor_widgets.h"

#include <imgui_internal.h>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <filesystem>
#include <map>
#include <utility>
#include <vector>

namespace Piccolo
{
    namespace
    {
        namespace fs = std::filesystem;
        using namespace StoryWidgets;
        using Path = std::vector<size_t>;
        constexpr const char* types[] = {"Panel", "Text", "Image", "Button", "Progress", "Input", "List", "Scroll", "Custom", "Popup",
            "Checkbox","Toggle","Slider","Stepper","Dropdown","Radio","Tabs","PageView","Tooltip","Toast","Dialog","ContextMenu","RichText","Spacer","Tree","Table"};
        constexpr const char* types_cn[] = {"面板", "文本", "图片", "按钮", "进度", "输入", "列表", "滚动", "自定义", "弹窗",
            "勾选","开关","滑块","步进","下拉","单选","标签页","分页","提示","通知","对话框","菜单","富文本","弹性间隔","树","表格"};
        constexpr unsigned canvasGesture = ~0u;

        bool uiPath(const fs::path& path)
        {
            return !path.has_root_path() && path == path.lexically_normal() &&
                   path.extension() == ".json" && !path.lexically_relative("asset/ui").empty() &&
                   *path.lexically_relative("asset/ui").begin() != "..";
        }

        fs::path sourcePath(const std::string& url)
        {
#ifdef PICCOLO_AUTHORING_ROOT
            return fs::path(PICCOLO_AUTHORING_ROOT) / url;
#elif defined(PICCOLO_GAME_SOURCE)
            return fs::path(PICCOLO_GAME_SOURCE) / url;
#else
            return g_runtime_global_context.m_asset_manager->getFullPath(url);
#endif
        }

        fs::path fullPath(const std::string& url)
        {
            const auto source = sourcePath(url);
            std::error_code ec;
            if (fs::is_regular_file(source, ec)) return fs::absolute(source);
            return g_runtime_global_context.m_asset_manager->getFullPath(url);
        }

        bool isTheme(const std::string& url) { return fs::path(url).stem().extension() == ".theme"; }

        const Json& at(const Json& root, const Path& path)
        {
            const Json* node = &root;
            for (auto i : path) node = &(*node)["children"][i];
            return *node;
        }

        Json replace(const Json& root, const Path& path, const Json& node, size_t depth = 0)
        {
            if (depth == path.size()) return node;
            auto children = root["children"].array_items();
            children[path[depth]] = replace(children[path[depth]], path, node, depth + 1);
            auto result = root;
            put(result, "children", std::move(children));
            return result;
        }

        std::string pathID(const Path& path)
        {
            std::string key = "##ui-editor-node";
            for (auto i : path) key += "." + std::to_string(i);
            return key;
        }

        void seed(Object& data, const std::string& key, const std::string& property, const std::string& kind)
        {
            if (key.empty()) return;
            Json value = "示例文本";
            if (property == "items" || (property == "bind" && kind == "List"))
                value = Array {"示例一", "示例二", "示例三"};
            else if (property == "value" || (property == "bind" && kind == "Progress")) value = 0.5;
            else if (property == "anchor") value = "bottom-left";
            else if (property == "label" || key == "label") value = "[ ]  切换光照时刻";
            else if (property == "y" && key == "offset") value = -12;
            else if (property == "visible" || property == "enabled" || property == "wrap") value = true;
            else if (property == "selected" || property == "clip" || property == "pointerOnly") value = false;
            else if (property == "x" || property == "y" || property == "spacing") value = 0;
            else if (property == "width" || property == "height") value = "auto";
            else if (property == "color" || property == "background" || property == "tint") value = Array {255,255,255,255};
            data.try_emplace(key, std::move(value));
        }

        void collect(const Json& node, Object& data)
        {
            const auto& kind = node["type"].string_value();
            for (const auto& [key, value] : node.object_items())
            {
                const auto& text = value.string_value();
                if (key == "bind") seed(data, text, key, kind);
                else if (!text.empty() && text.front() == '$') seed(data, text.substr(1), key, kind);
            }
            for (const auto& child : node["children"].array_items()) collect(child, data);
        }

        Json previewTree(const Json& node, Path& path, std::map<std::string, Path>& ids)
        {
            if (!node.is_object()) return node;
            const auto& name = node["id"].string_value();
            auto id = name.empty() ? pathID(path) : name;
            ids.emplace(id, path);
            auto result = node;
            if (node["id"].is_null() || (node["id"].is_string() && name.empty())) put(result, "id", id);
            if (node["children"].is_array())
            {
                Array children;
                children.reserve(node["children"].array_items().size());
                path.push_back(0);
                for (const auto& child : node["children"].array_items())
                {
                    children.push_back(previewTree(child, path, ids));
                    ++path.back();
                }
                path.pop_back();
                put(result, "children", std::move(children));
            }
            return result;
        }

        Json rebase(const Json& node, const fs::path& from, const fs::path& to)
        {
            auto result = node;
            for (const char* key : {"template", "theme", "image", "font"})
            {
                const auto& value = node[key].string_value();
                if (!value.empty() && value.front() != '$' && !fs::path(value).has_root_path())
                    put(result, key, (from / value).lexically_normal().lexically_relative(to).generic_string());
            }
            if (node["children"].is_array())
            {
                Array children;
                for (const auto& child : node["children"].array_items()) children.push_back(rebase(child, from, to));
                put(result, "children", std::move(children));
            }
            return result;
        }

        struct Snapshot
        {
            Json before, after;
            bool empty() const { return before == after; }
            bool merge(const Snapshot& edit) { after = edit.after; return true; }
        };

        // Route GameCanvas output to this child so normal ImGui window stacking still applies.
        struct PreviewDrawList
        {
            ImGuiViewportP* viewport = static_cast<ImGuiViewportP*>(ImGui::GetWindowViewport());
            ImDrawList* original = ImGui::GetForegroundDrawList();
            PreviewDrawList() { viewport->BgFgDrawLists[1] = ImGui::GetWindowDrawList(); }
            ~PreviewDrawList() { viewport->BgFgDrawLists[1] = original; }
        };

        class UIEditor final : public EditorAssetTool
        {
        public:
            const char* title() const override { return "UI Studio"; }
            const char* assetType() const override { return "ui"; }
            bool supports(const GObject&) const override { return false; }
            bool focused() const override { return m_visible && m_focused; }
            bool dirty() const override { return m_history.modified(); }
            bool previewReady() const override { return m_visible && m_drew && m_validation.empty(); }
            const char* publishMessage() const override { return m_message.c_str(); }

            void openAsset(const std::string& path) override
            {
                focusDraft();
                if (!path.empty())
                {
                    if (path != m_url) request(path, false, isTheme(path));
                }
                else if (m_url.empty())
                {
                    refreshFiles();
                    const auto first = std::find_if(m_files.begin(), m_files.end(), [](const auto& file) {
                        return fs::path(file).stem().extension() == ".ui";
                    });
                    if (first != m_files.end()) load(*first, false, false);
                    else if (!m_files.empty()) load(m_files.front(), false, isTheme(m_files.front()));
                }
            }

            void focusDraft() override { m_visible = true; m_focus = true; }

            bool draw(unsigned dock) override
            {
                m_focused = false;
                if (!m_visible) return false;
                m_published = false;
                if (dock && !ImGui::FindWindowByName(title()))
                {
                    // Older layouts saved the forced full-screen window at the viewport origin.
                    const auto* saved = ImGui::FindWindowSettingsByID(ImHashStr(title()));
                    if (!saved || (!saved->DockId && !saved->Pos.x && !saved->Pos.y))
                        ImGui::SetNextWindowDockID(dock, ImGuiCond_Once);
                }
                if (m_focus) { ImGui::SetNextWindowFocus(); ImGui::SetNextWindowCollapsed(false); }
                m_focus = false;
                ImGui::SetNextWindowSize({900, 640}, ImGuiCond_FirstUseEver);
                bool open = true;
                if (ImGui::Begin(title(), &open))
                {
                    m_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
                    toolbar();
                    if (!m_message.empty()) ImGui::TextWrapped("%s", m_message.c_str());
                    if (!m_url.empty())
                    {
                        if (!m_theme) rebuild();
                        if (!m_validation.empty()) ImGui::TextWrapped("预览：%s", m_validation.c_str());
                        if (m_theme) raw();
                        else workspace();
                    }
                    confirmation();
                }
                ImGui::End();
                if (!keepOpen(open))
                {
                    if (dirty()) { m_confirm_close = true; m_ask = true; }
                    else m_visible = m_focused = false;
                }
                if (!m_dragging || !ImGui::IsMouseDown(ImGuiMouseButton_Left))
                {
                    m_dragging = false;
                    m_history.finishUnless(ImGui::GetActiveID());
                }
                return m_published;
            }

        private:
            void request(std::string path, bool create, bool theme)
            {
                if (dirty())
                {
                    m_pending = std::move(path);
                    m_pending_create = create;
                    m_pending_theme = theme;
                    m_confirm_close = false;
                    m_ask = true;
                }
                else load(path, create, theme);
            }

            void load(const std::string& url, bool create, bool theme)
            {
                if (!uiPath(url)) { m_message = "请选择 asset/ui 下的 JSON 路径。"; return; }
                StoryDocument document(StoryDocument::Kind::UI);
                Json draft;
                if (!document.load(url, draft, m_message)) return;
                if (draft.is_null() != create)
                {
                    m_message = create ? "文件已存在；请选择打开。" : "找不到文件；请选择新建。";
                    return;
                }
                m_file = std::move(document);
                m_group.clear(); m_pan={}; m_zoom=1; m_interactive=false;
                m_url = m_path = url;
                m_theme = theme;
                m_history = {};
                m_draft = draft;
                if (create) change(theme ? Json(Object {}) : Json(Object {{"type","Panel"},{"width","100%"},{"height","100%"}}));
                m_selection.clear();
                m_sample = {};
                m_sample_text.clear();
                m_raw.clear();
                m_raw_node = {};
                m_fields.clear();
                m_preview = UIDocument {};
                m_validation.clear();
                m_drew = false;
                m_rebuild = true;
                m_track = "enter";
                m_message.clear();
            }

            void change(Json value, unsigned gesture = 0)
            {
                if (value == m_draft) return;
                m_history.record({m_draft, value}, gesture);
                m_draft = std::move(value);
                m_rebuild = true;
            }

            void nodeChange(const Json& node, unsigned gesture = 0)
            {
                change(replace(m_draft, m_selection, node), gesture);
            }

            void confirmation()
            {
                if (m_ask) { ImGui::OpenPopup("未保存的界面"); m_ask = false; }
                if (!ImGui::BeginPopupModal("未保存的界面", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
                ImGui::TextUnformatted("是否放弃当前草稿？");
                if (ImGui::Button("放弃"))
                {
                    if (m_confirm_close) { m_history = {}; m_visible = false; m_url.clear(); }
                    else load(m_pending, m_pending_create, m_pending_theme);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("取消")) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }

            bool validate(const Json& root, const std::string& url, bool theme)
            {
                if (theme)
                {
                    for (const auto& [name, style] : root.object_items())
                        if (!style.is_object()) { m_message = "主题样式必须是 JSON 对象：" + name; return false; }
                    return true;
                }
                UIDocument doc;
                if (doc.build(root, fullPath(url))) return true;
                m_message = doc.error();
                return false;
            }

            void refreshFiles()
            {
                m_files.clear();
                const auto scan = [this](const fs::path& directory) {
                    for (const auto& file : g_runtime_global_context.m_file_system->getFiles(directory))
                    {
                        if (file.extension() != ".json") continue;
                        const auto url = fs::path("asset/ui") / file.lexically_relative(directory);
                        m_files.push_back(url.generic_string());
                    }
                };
                const auto source = sourcePath("asset/ui");
                const auto deployed = g_runtime_global_context.m_asset_manager->getFullPath("asset/ui");
                scan(source);
                if (source != deployed) scan(deployed);
                std::sort(m_files.begin(), m_files.end());
                m_files.erase(std::unique(m_files.begin(), m_files.end()), m_files.end());
            }

            void toolbar()
            {
                ImGui::SetNextItemWidth(std::max(100.f, ImGui::GetContentRegionAvail().x - 320));
                if (ImGui::BeginCombo("##界面资源", m_url.empty() ? "选择界面或主题" : m_url.c_str(), ImGuiComboFlags_HeightLarge))
                {
                    if (ImGui::IsWindowAppearing()) refreshFiles();
                    if (m_files.empty()) ImGui::TextDisabled("asset/ui 下暂无界面，可新建文件");
                    for (const auto& file : m_files)
                    {
                        const bool selected = file == m_url;
                        if (ImGui::Selectable(file.c_str(), selected) && !selected) request(file, false, isTheme(file));
                        if (selected) ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
                ImGui::SameLine();
                if (ImGui::Button("新建 / 路径")) ImGui::OpenPopup("界面文件");
                if (ImGui::BeginPopup("界面文件"))
                {
                    ImGui::SetNextItemWidth(340);
                    input("##文件路径", m_path);
                    const bool create = ImGui::Button("新建");
                    ImGui::SameLine();
                    if (ImGui::Button("打开") || create)
                    {
                        request(m_path, create, isTheme(m_path));
                        ImGui::CloseCurrentPopup();
                    }
                    ImGui::EndPopup();
                }
                ImGui::SameLine();
                if (enabledButton("保存并发布", !m_url.empty()) && validate(m_draft, m_url, m_theme) && m_file.publish(m_draft, m_message))
                {
                    m_history.markSaved();
                    m_published = true;
                }
                ImGui::SameLine();
                if (enabledButton("撤销", m_history.canUndo())) replay(false);
                ImGui::SameLine();
                if (enabledButton("重做", m_history.canRedo())) replay(true);
                if (dirty()) { ImGui::SameLine(); ImGui::TextUnformatted("*"); }
            }

            void replay(bool redo)
            {
                m_history.step(redo, [&](const Snapshot& edit) {
                    m_draft = redo ? edit.after : edit.before;
                    m_selection.clear(); m_group.clear();
                    m_rebuild = true;
                    return true;
                });
            }

            void rebuild()
            {
                if (!m_rebuild) return;
                m_rebuild = false;
                std::map<std::string, Path> ids;
                Path root;
                if (!m_preview.build(previewTree(m_draft, root, ids), fullPath(m_url)))
                {
                    m_validation = m_preview.error();
                    return;
                }
                m_validation.clear();
                m_ids = std::move(ids);
                Object defaults;
                collect(m_draft, defaults);
                const bool updateText = m_sample_text.empty() || m_sample_text == m_sample.dump();
                for (const auto& [key, value] : m_sample.object_items()) defaults.insert_or_assign(key, value);
                m_sample = std::move(defaults);
                if (updateText) m_sample_text = m_sample.dump();
                for (const auto& [key, value] : m_sample.object_items()) m_preview.set(key, value);
            }

            void workspace()
            {
                if (!ImGui::BeginTable("布局编辑区", 3, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) return;
                ImGui::TableSetupColumn("控件", ImGuiTableColumnFlags_WidthFixed, 165);
                ImGui::TableSetupColumn("画布", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("属性", ImGuiTableColumnFlags_WidthFixed, 295);
                ImGui::TableNextColumn();
                if (ImGui::BeginChild("工具与层级")) left();
                ImGui::EndChild();
                ImGui::TableNextColumn();
                if (ImGui::BeginChild("实时预览",{},0,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) canvas();
                ImGui::EndChild();
                ImGui::TableNextColumn();
                if (ImGui::BeginChild("属性与动画"))
                {
                    if (ImGui::BeginTabBar("Editing", ImGuiTabBarFlags_FittingPolicyScroll))
                    {
                        if (ImGui::BeginTabItem("Properties")) { inspector(); ImGui::EndTabItem(); }
                        if (ImGui::BeginTabItem("Animation")) { timeline(); ImGui::EndTabItem(); }
                        if (ImGui::BeginTabItem("JSON")) { raw(); ImGui::EndTabItem(); }
                        if (ImGui::BeginTabItem("Samples")) { samples(); ImGui::EndTabItem(); }
                        if (ImGui::BeginTabItem("Debug"))
                        {
                            const auto& s=m_preview.stats();
                            ImGui::Text("节点 %d · 可见 %d · 批次 %d",s.nodes,s.visible,s.drawCalls);
                            ImGui::Text("绑定 %d · 测量 %d · 排列 %d",s.bound,s.measured,s.placed);
                            ImGui::Text("文字 %d · CPU %.3f ms",s.textMeasures,s.cpuMs);
                            ImGui::TextWrapped("%s",m_preview.inspect(previewID(m_selection)).dump().c_str());
                            ImGui::EndTabItem();
                        }
                        ImGui::EndTabBar();
                    }
                }
                ImGui::EndChild();
                ImGui::EndTable();
            }

            void left()
            {
                ImGui::SeparatorText("控件（点击添加或拖到画布）");
                for (int i = 0; i < int(std::size(types)); ++i)
                {
                    Scope scope(i);
                    if (i % 2) ImGui::SameLine();
                    if (ImGui::Button(types_cn[i])) add(i, m_selection);
                    if (ImGui::BeginDragDropSource())
                    {
                        ImGui::SetDragDropPayload("UI_CONTROL", &i, sizeof(i));
                        ImGui::TextUnformatted(types_cn[i]);
                        ImGui::EndDragDropSource();
                    }
                }
                ImGui::SeparatorText("层级（拖动更换父级）");
                Path root;
                hierarchy(m_draft, root);
                if (!m_selection.empty())
                {
                    if (ImGui::Button("上移")) reorder(-1);
                    ImGui::SameLine();
                    if (ImGui::Button("下移")) reorder(1);
                    ImGui::SameLine();
                    if (ImGui::Button("删除")) eraseSelected();
                }
            }

            void hierarchy(const Json& node, Path& path)
            {
                const auto key = pathID(path);
                Scope scope(key.c_str());
                const auto& children = node["children"].array_items();
                auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen |
                             (children.empty() ? ImGuiTreeNodeFlags_Leaf : ImGuiTreeNodeFlags_None) |
                             (path == m_selection ? ImGuiTreeNodeFlags_Selected : ImGuiTreeNodeFlags_None);
                const auto& id = node["id"].string_value();
                const auto& type = node["type"].string_value();
                const bool open = ImGui::TreeNodeEx("节点", flags, "%s%s%s", type.c_str(), id.empty() ? "" : " · ", id.c_str());
                if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) select(path,ImGui::GetIO().KeyShift);
                if (!path.empty() && ImGui::BeginDragDropSource())
                {
                    ImGui::SetDragDropPayload("UI_NODE", path.data(), path.size() * sizeof(size_t));
                    ImGui::TextUnformatted(id.empty() ? type.c_str() : id.c_str());
                    ImGui::EndDragDropSource();
                }
                if (ImGui::BeginDragDropTarget())
                {
                    if (auto* payload = ImGui::AcceptDragDropPayload("UI_NODE"))
                    {
                        const auto* indices = static_cast<const size_t*>(payload->Data);
                        m_reparent = {Path(indices, indices + payload->DataSize / sizeof(size_t)), path};
                    }
                    ImGui::EndDragDropTarget();
                }
                if (open)
                {
                    path.push_back(0);
                    for (const auto& child : children) { hierarchy(child, path); ++path.back(); }
                    path.pop_back();
                    ImGui::TreePop();
                }
                if (path.empty() && !m_reparent.first.empty())
                {
                    auto paths = std::exchange(m_reparent, {});
                    reparent(std::move(paths.first), std::move(paths.second));
                }
            }

            void append(Json root, Path parent, Json child)
            {
                auto node = at(root, parent);
                auto children = node["children"].array_items();
                const auto index = children.size();
                children.push_back(std::move(child));
                put(node, "children", std::move(children));
                change(replace(root, parent, node));
                parent.push_back(index);
                select(parent,false);
            }

            void add(int type, const Path& parent, const Vector2* drop = nullptr)
            {
                Object data {{"type", types[type]}, {"width", 140}, {"height", 40}};
                if (type == 1 || type == 3 || type == 5) data["text"] = types_cn[type];
                if (type == 0 || type == 2 || type >= 6) { data["height"] = 85; data["background"] = Array {53,63,80,255}; }
                if (type == 4) data["value"] = .5;
                if (type == 6) data["items"] = Array {"项目一", "项目二"};
                if (type>=10) { data["height"]=36; data["text"]=types_cn[type]; }
                if (type==14 || type==16) data["options"]=Array{"春","夏","秋","冬"};
                if (type==15) data["option"]=1;
                if (type==22) data["spans"]=Array{"物品 ",Object{{"text","+1"},{"color",Array{128,233,185}}}};
                if (type==24) data["items"]=Array{Object{{"text","分类"},{"children",Array{"物品"}}}};
                if (type==25) data["items"]=Array{Array{"名称","数量"},Array{"种子",3}};
                if (drop) { data["x"] = drop->x; data["y"] = drop->y; }
                append(m_draft, parent, std::move(data));
            }

            Json erase(const Json& root, Path path)
            {
                const auto index = path.back();
                path.pop_back();
                auto parent = at(root, path);
                auto children = parent["children"].array_items();
                children.erase(children.begin() + index);
                put(parent, "children", std::move(children));
                return replace(root, path, parent);
            }

            void eraseSelected()
            {
                change(erase(m_draft, m_selection));
                m_selection.pop_back();
                m_group.clear();
            }

            void reparent(Path from, Path to)
            {
                if (at(m_draft, from).is_null() || at(m_draft, to).is_null() ||
                    (from.size() <= to.size() && std::equal(from.begin(), from.end(), to.begin()))) return;
                auto child = at(m_draft, from);
                if (to.size() >= from.size() && std::equal(from.begin(), from.end() - 1, to.begin()) &&
                    to[from.size() - 1] > from.back()) --to[from.size() - 1];
                append(erase(m_draft, from), std::move(to), std::move(child));
            }

            void reorder(int direction)
            {
                auto parentPath = m_selection;
                const auto from = parentPath.back();
                const auto to = static_cast<int>(from) + direction;
                parentPath.pop_back();
                auto parent = at(m_draft, parentPath);
                auto children = parent["children"].array_items();
                if (to < 0 || static_cast<size_t>(to) >= children.size()) return;
                std::swap(children[from], children[to]);
                put(parent, "children", std::move(children));
                change(replace(m_draft, parentPath, parent));
                m_selection.back() = to;
                m_group.clear();
            }

            std::string previewID(const Path& path) const
            {
                const auto& id = at(m_draft, path)["id"].string_value();
                return id.empty() ? pathID(path) : id;
            }

            Path hit(Vector2 position) const
            {
                auto id = m_preview.hit(position);
                while (!id.empty())
                {
                    if (const auto it = m_ids.find(id); it != m_ids.end()) return it->second;
                    const auto dot = id.rfind('.');
                    if (dot == std::string::npos) break;
                    id.resize(dot);
                }
                return {};
            }

            void select(const Path& path,bool extend)
            {
                if (!extend) m_group.clear();
                if (!path.empty())
                {
                    // Never transform a descendant a second time through its selected parent.
                    for (const auto& selected:m_group)
                        if (selected.size()<=path.size() && std::equal(selected.begin(),selected.end(),path.begin())) return;
                    m_group.erase(std::remove_if(m_group.begin(),m_group.end(),[&](const Path& p){
                        return p.size()>path.size() && std::equal(path.begin(),path.end(),p.begin());
                    }),m_group.end());
                    m_group.push_back(path);
                }
                m_selection=path;
            }

            void arrange(bool horizontal,bool distribute,float scale)
            {
                auto paths=m_group;
                auto coord=[&](const Path& path){ auto p=m_preview.rect(previewID(path)).pos; return horizontal ? p.x : p.y; };
                std::sort(paths.begin(),paths.end(),[&](const Path& a,const Path& b){ return coord(a)<coord(b); });
                const auto start=coord(paths.front()), step=distribute ? (coord(paths.back())-start)/(paths.size()-1) : 0.f;
                auto draft=m_draft;
                const char* key=horizontal ? "x" : "y";
                for (size_t i=0;i<paths.size();++i)
                {
                    auto node=at(draft,paths[i]);
                    if (node["locked"].bool_value()) continue;
                    put(node,key,node[key].number_value()+(start+i*step-coord(paths[i]))/scale);
                    draft=replace(draft,paths[i],node);
                }
                change(draft);
            }

            void canvas()
            {
                const char* resolutions[] = {"1280 × 720", "1920 × 1080", "800 × 600", "720 × 1280"};
                constexpr float widths[] = {1280, 1920, 800, 720};
                constexpr float heights[] = {720, 1080, 600, 1280};
                ImGui::SetNextItemWidth(145);
                ImGui::Combo("分辨率", &m_resolution, resolutions, IM_ARRAYSIZE(resolutions));
                ImGui::SameLine();
                if (ImGui::Button("重置预览")) { m_preview = UIDocument {}; m_rebuild = true; rebuild(); }
                ImGui::SameLine(); ImGui::Checkbox("交互",&m_interactive);
                ImGui::SameLine(); ImGui::Checkbox("吸附",&m_snap);
                ImGui::SameLine(); if (ImGui::Button("适配")) { m_zoom=1; m_pan={}; }
                if (ImGui::Button("复制")) m_clipboard=at(m_draft,m_selection);
                ImGui::SameLine();
                if (enabledButton("粘贴",m_clipboard.is_object()))
                {
                    auto copy=m_clipboard;
                    put(copy,"id",{}); put(copy,"scoped",true);
                    auto parent=m_selection; if (!parent.empty()) parent.pop_back();
                    append(m_draft,parent,copy);
                }
                ImGui::SameLine(); ImGui::Text("%.0f%% · 滚轮缩放 / 中键平移",100*m_zoom);
                const auto avail = ImGui::GetContentRegionAvail();
                if (avail.x < 2 || avail.y < 2) return;
                auto& io=ImGui::GetIO();
                const auto cursor = ImGui::GetCursorScreenPos();
                if (!m_interactive && ImGui::IsWindowHovered() && io.MousePos.y>=cursor.y)
                {
                    m_zoom=std::clamp(m_zoom*std::pow(1.15f,io.MouseWheel),.2f,6.f);
                    if (ImGui::IsMouseDragging(2)) m_pan+=Vector2(io.MouseDelta.x,io.MouseDelta.y);
                }
                const float scale = m_zoom*std::min(avail.x / widths[m_resolution], avail.y / heights[m_resolution]);
                const ImVec2 size {widths[m_resolution] * scale, heights[m_resolution] * scale};
                const ImVec2 origin {cursor.x + (avail.x - size.x) * .5f+m_pan.x, cursor.y + (avail.y - size.y) * .5f+m_pan.y};
                ImGui::InvisibleButton("预览画布", avail);
                auto* draw = ImGui::GetWindowDrawList();
                draw->PushClipRect(cursor,{cursor.x+avail.x,cursor.y+avail.y},true);
                const ImVec2 end {origin.x + size.x, origin.y + size.y};
                draw->AddRectFilled(origin, end, IM_COL32(32, 43, 59, 255));
                draw->PushClipRect(origin, end, true);
                {
                    PreviewDrawList target;
                    m_preview.draw({origin.x, origin.y}, {size.x, size.y}, m_interactive && (ImGui::IsItemHovered() || ImGui::IsItemActive()), scale);
                }
                const auto root = m_preview.rect(previewID({}));
                m_drew = root.size.x > 0 && root.size.y > 0;
                const auto mouse = ImGui::GetIO().MousePos;
                const Vector2 position {mouse.x, mouse.y};
                auto box = m_preview.rect(previewID(m_selection));
                auto bottom = box.pos + box.size;
                const bool valid = m_validation.empty() && m_preview.visible();
                if (m_interactive) { draw->PopClipRect(); draw->PopClipRect(); return; }
                constexpr ImU32 accent=IM_COL32(93,201,255,255);
                int handle=-1;
                if (valid && box.size.x>0 && box.size.y>0) for (int i=0;i<9;++i) if (i!=4)
                {
                    const auto p=box.pos+box.size*Vector2((i%3)*.5f,(i/3)*.5f);
                    draw->AddRectFilled({p.x-3,p.y-3},{p.x+3,p.y+3},accent);
                    if (std::abs(p.x-mouse.x)<6 && std::abs(p.y-mouse.y)<6) handle=i;
                }
                if (valid && ImGui::IsItemActivated())
                {
                    auto path=hit(position);
                    m_boxing=handle<0 && (path.empty() || io.KeyAlt);
                    if (handle<0 && (io.KeyShift || std::find(m_group.begin(),m_group.end(),path)==m_group.end())) select(path,io.KeyShift);
                    m_handle=handle; m_dragging=true; m_drag_start=position; m_drag_base=m_draft;
                    m_drag_rect=m_preview.rect(previewID(m_selection));
                }
                if (m_dragging && valid && ImGui::IsMouseDragging(0))
                {
                    if (m_boxing)
                    {
                        Vector2 lo=m_drag_start,hi=m_drag_start; lo.makeFloor(position); hi.makeCeil(position);
                        draw->AddRect({lo.x,lo.y},{hi.x,hi.y},accent);
                        m_group.clear(); m_selection.clear();
                        for (const auto& [id,path]:m_ids)
                        {
                            auto r=m_preview.rect(id); auto b=r.pos+r.size;
                            if (!path.empty() && r.size.x>0 && r.pos.x>=lo.x && r.pos.y>=lo.y && b.x<=hi.x && b.y<=hi.y) select(path,true);
                        }
                    }
                    else
                    {
                        auto delta=(position-m_drag_start)/scale;
                        if (m_snap && !io.KeyAlt)
                        {
                            auto snap=[](float v){return std::round(v/8)*8;};
                            delta={snap(delta.x),snap(delta.y)};
                            if (m_handle<0) for (const auto& [id,path] : m_ids)
                            {
                                if (std::find(m_group.begin(),m_group.end(),path)!=m_group.end()) continue;
                                const auto r=m_preview.rect(id);
                                if (!r.size.x) continue;
                                if (std::abs(r.pos.x-m_drag_rect.pos.x-delta.x*scale)<4)
                                { delta.x=(r.pos.x-m_drag_rect.pos.x)/scale; draw->AddLine({r.pos.x,origin.y},{r.pos.x,end.y},accent); }
                                if (std::abs(r.pos.y-m_drag_rect.pos.y-delta.y*scale)<4)
                                { delta.y=(r.pos.y-m_drag_rect.pos.y)/scale; draw->AddLine({origin.x,r.pos.y},{end.x,r.pos.y},accent); }
                            }
                        }
                        auto draft=m_drag_base;
                        auto move=[&](const Path& path) {
                            auto node=at(draft,path);
                            if (node["locked"].bool_value()) return;
                            auto axis=[&](const char* key,const char* dimension,int side,float d,float size) {
                                if (m_handle<0) put(node,key,node[key].number_value()+d);
                                else if (side!=1)
                                {
                                    const float length=std::max(1.f,size/scale+(side==0 ? -d : d));
                                    put(node,dimension,length);
                                    if (side==0) put(node,key,node[key].number_value()+size/scale-length);
                                }
                            };
                            axis("x","width",m_handle%3,delta.x,m_drag_rect.size.x);
                            axis("y","height",m_handle/3,delta.y,m_drag_rect.size.y);
                            draft=replace(draft,path,node);
                        };
                        if (m_handle>=0 || m_group.empty()) move(m_selection); else for (const auto& path:m_group) move(path);
                        change(draft,canvasGesture);
                    }
                }
                if (valid && ImGui::BeginDragDropTarget())
                {
                    if (const auto* payload = ImGui::AcceptDragDropPayload("UI_CONTROL"))
                    {
                        auto parent=hit(position);
                        while (!parent.empty())
                        {
                            auto type=at(m_draft,parent)["type"].string_value();
                            if (type=="Panel" || type=="Scroll" || type=="Popup") break;
                            parent.pop_back();
                        }
                        const auto offset = (position - m_preview.rect(previewID(parent)).pos) / scale;
                        add(*static_cast<const int*>(payload->Data), parent, &offset);
                    }
                    ImGui::EndDragDropTarget();
                }
                bottom = box.pos + box.size;
                if (valid && box.size.x > 0 && box.size.y > 0)
                {
                    const auto color = IM_COL32(93, 201, 255, 255);
                    draw->AddRect({box.pos.x, box.pos.y}, {bottom.x, bottom.y}, color);
                }
                for (const auto& path:m_group)
                {
                    const auto r=m_preview.rect(previewID(path)); const auto b=r.pos+r.size;
                    draw->AddRect({r.pos.x,r.pos.y},{b.x,b.y},accent);
                }
                draw->PopClipRect(); draw->PopClipRect();
                m_scale=scale;
            }

            void property(Json& node, const char* key, const char* label, bool string)
            {
                Scope scope(key);
                const auto& value = node[key];
                const auto widget = ImGui::GetID(label);
                const auto path = pathID(m_selection);
                auto& field = m_fields[widget];
                if (field.path != path || field.value != value)
                {
                    field.path = path;
                    field.value = value;
                    field.text = value.is_null() ? std::string {} : value.is_string() ? value.string_value() : value.dump();
                }
                ImGui::SetNextItemWidth(-105);
                auto& text = field.text;
                input(label, text);
                if (!ImGui::IsItemDeactivatedAfterEdit()) return;
                if (text.empty()) { put(node, key, {}); return; }
                if (string || text.front() == '$' || text.front() == '@' || text == "auto" || text.back() == '%') { put(node, key, text); return; }
                std::string error;
                auto parsed = Json::parse(text, error);
                if (error.empty()) put(node, key, std::move(parsed));
                else m_message = std::string(label) + "：" + error;
            }

            void asset(Json& node, const char* key, const char* label, bool font)
            {
                property(node, key, label, true);
                if (!ImGui::BeginDragDropTarget()) return;
                if (auto* payload = ImGui::AcceptDragDropPayload(assetDragPayload))
                {
                    const auto& registry = g_runtime_global_context.m_asset_manager->registry();
                    const auto* record = registry.resolve(static_cast<const char*>(payload->Data));
                    if (record)
                    {
                        const auto ext = fs::path(record->path).extension();
                        const bool allowed = font ? (ext == ".ttf" || ext == ".otf") :
                            (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".gif");
                        if (allowed) put(node, key, fs::path(record->path).lexically_relative(fs::path(m_url).parent_path()).generic_string());
                        else m_message = "拖入的资源类型不匹配。";
                    }
                }
                ImGui::EndDragDropTarget();
            }

            void inspector()
            {
                auto node = at(m_draft, m_selection);
                if (!node.is_object()) return;
                if (m_group.size()>1)
                {
                    if (ImGui::Button("左对齐")) return arrange(true,false,m_scale);
                    ImGui::SameLine(); if (ImGui::Button("顶对齐")) return arrange(false,false,m_scale);
                    if (ImGui::Button("横向分布")) return arrange(true,true,m_scale);
                    ImGui::SameLine(); if (ImGui::Button("纵向分布")) return arrange(false,true,m_scale);
                }
                if (ImGui::Button(node["locked"].bool_value()?"解锁":"锁定")) put(node,"locked",!node["locked"].bool_value());
                ImGui::SameLine(); if (ImGui::Button(node["visible"]==Json(false)?"显示":"隐藏")) put(node,"visible",node["visible"]==Json(false));
                if (ImGui::CollapsingHeader("基本和布局", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    property(node, "id", "标识", true);
                    property(node, "type", "类型", true);
                    property(node, "anchor", "锚点", true);
                    property(node, "layout", "布局", true);
                    property(node, "x", "横向偏移", false);
                    property(node, "y", "纵向偏移", false);
                    property(node, "width", "宽度", false);
                    property(node, "height", "高度", false);
                    property(node, "maxWidth", "最大宽度", false);
                    property(node, "maxHeight", "最大高度", false);
                    property(node, "columns", "网格列数", false);
                    property(node,"flex","弹性权重",false);
                    property(node,"virtual","虚拟列表",false);
                    property(node,"rowHeight","固定行高",false);
                    property(node, "padding", "内边距", false);
                    property(node, "margin", "外边距", false);
                    property(node, "spacing", "间距", false);
                }
                if (ImGui::CollapsingHeader("外观和资源"))
                {
                    property(node, "background", "背景色", false);
                    property(node, "color", "文字颜色", false);
                    property(node, "border", "边框颜色", false);
                    property(node, "shadow", "阴影颜色", false);
                    property(node, "hover", "悬浮颜色", false);
                    property(node, "selectedColor", "选中颜色", false);
                    property(node, "disabledColor", "禁用颜色", false);
                    property(node, "radius", "圆角", false);
                    property(node, "fontSize", "文字大小", false);
                    asset(node, "font", "字体路径", true);
                    asset(node, "image", "图片路径", false);
                    property(node, "slice", "九宫格边距", false);
                }
                if (ImGui::CollapsingHeader("内容、绑定和事件"))
                {
                    ImGui::TextWrapped("用 $键 将属性绑定到示例数据。布尔、数组和数值使用 JSON 写法。");
                    property(node, "text", "文字", true);
                    property(node, "items", "列表条目", false);
                    property(node,"options","选项",false);
                    property(node,"spans","富文本片段",false);
                    property(node,"min","最小值",false);
                    property(node,"max","最大值",false);
                    property(node,"step","步长",false);
                    property(node,"placeholder","输入提示",true);
                    property(node,"maxLength","字符上限",false);
                    property(node,"multiline","多行输入",false);
                    property(node,"numeric","仅数字",false);
                    property(node, "value", "数值", false);
                    property(node, "bind", "数据键", true);
                    property(node, "align", "文字对齐", true);
                    property(node, "wrap", "换行", false);
                    property(node, "visible", "可见", false);
                    property(node, "enabled", "启用", false);
                    property(node, "selected", "选中", false);
                    property(node, "scrollY", "垂直滚动", false);
                    for (const auto* event : {"onClick", "onSelect", "onPress", "onFocus", "onDrag", "onDrop", "onChange", "onScroll"})
                        property(node, event, event, true);
                }
                if (ImGui::CollapsingHeader("主题与模板"))
                {
                    property(node, "style", "样式名", true);
                    property(node, "theme", "主题文件", true);
                    property(node, "template", "模板文件", true);
                    input("##依赖路径", m_dependency);
                    const auto directory = fs::path(m_url).parent_path();
                    const auto dependency = (directory / m_dependency).lexically_normal().generic_string();
                    if (enabledButton("导出模板", !m_dependency.empty())) exportTemplate(node, dependency);
                    ImGui::SameLine();
                    if (enabledButton("新建主题", !m_dependency.empty())) { request(dependency, true, true); return; }
                    for (const auto* key : {"template", "theme"})
                    {
                        const auto& ref = node[key].string_value();
                        if (enabledButton(std::string(key) == "theme" ? "打开引用主题" : "打开引用模板", !ref.empty()))
                        {
                            request((directory / ref).lexically_normal().generic_string(), false, std::string(key) == "theme");
                            return;
                        }
                    }
                }
                nodeChange(node, ImGui::GetActiveID());
            }

            void exportTemplate(const Json& node, const std::string& target)
            {
                if (!uiPath(target)) { m_message = "请选择 asset/ui 下的模板路径。"; return; }
                StoryDocument file(StoryDocument::Kind::UI);
                Json previous;
                if (!file.load(target, previous, m_message)) return;
                if (!previous.is_null()) { m_message = "模板已存在，未覆盖。"; return; }
                auto draft = rebase(node, fs::path(m_url).parent_path(), fs::path(target).parent_path());
                if (validate(draft, target, false) && file.publish(draft, m_message)) m_published = true;
            }

            void raw()
            {
                const auto& current = at(m_draft, m_selection);
                if (m_raw_node != current || m_raw_path != m_selection || m_raw.empty())
                {
                    m_raw_node = current;
                    m_raw_path = m_selection;
                    m_raw = current.dump();
                }
                multiline("##完整节点", m_raw, {-1, std::max(90.f, ImGui::GetContentRegionAvail().y - 40)});
                if (m_theme) m_drew = ImGui::IsItemVisible();
                if (ImGui::Button("应用 JSON"))
                {
                    std::string error;
                    auto parsed = Json::parse(m_raw, error);
                    if (error.empty() && parsed.is_object()) { nodeChange(parsed); m_group.clear(); m_message.clear(); }
                    else m_message = error.empty() ? "节点必须是 JSON 对象。" : error;
                }
            }

            void samples()
            {
                ImGui::TextWrapped("预览数据不会写入界面文件。");
                if (ImGui::Button("默认样例")) { Object defaults; collect(m_draft,defaults); m_sample_text=Json(defaults).dump(); }
                ImGui::SameLine();
                if (ImGui::Button("空列表"))
                {
                    auto sample=m_sample.object_items();
                    for (auto& [_,v]:sample) if (v.is_array()) v=Array{};
                    m_sample_text=Json(sample).dump();
                }
                multiline("##预览样本", m_sample_text, {-1, 175});
                if (ImGui::Button("应用示例数据"))
                {
                    std::string error;
                    auto value = Json::parse(m_sample_text, error);
                    if (!error.empty() || !value.is_object())
                        m_message = error.empty() ? "示例数据必须是 JSON 对象。" : error;
                    else
                    {
                        for (const auto& [key, _] : m_sample.object_items())
                            if (!value.object_items().count(key)) m_preview.set(key, {});
                        m_sample = std::move(value);
                        for (const auto& [key, sample] : m_sample.object_items()) m_preview.set(key, sample);
                        m_message.clear();
                    }
                }
            }

            void timeline()
            {
                auto tracks = m_draft["animations"].object_items();
                ImGui::SetNextItemWidth(-1);
                if (ImGui::BeginCombo("##轨道选择", m_track.c_str()))
                {
                    for (const auto& [name, _] : tracks)
                        if (ImGui::Selectable(name.c_str(), name == m_track)) m_track = name;
                    ImGui::EndCombo();
                }
                input("轨道名", m_new_track);
                if (enabledButton("新建轨道", !m_new_track.empty() && !tracks.count(m_new_track)))
                {
                    m_track = m_new_track;
                    tracks.emplace(m_track, Array {Object {{"time", 0}}});
                }
                ImGui::SameLine();
                if (enabledButton("删除轨道", tracks.count(m_track))) tracks.erase(m_track);
                if (auto track = tracks.find(m_track); track != tracks.end())
                {
                    auto frames = track->second.array_items();
                    if (enabledButton("播放", m_validation.empty() && !m_rebuild)) { m_preview.show(); m_preview.play(m_track); }
                    ImGui::SameLine();
                    if (ImGui::Button("添加关键帧"))
                        frames.emplace_back(Object {{"time", frames.empty() ? 0 : frames.back()["time"].number_value() + .25}});
                    if (!frames.empty())
                    {
                        const float duration = std::max(.25f, static_cast<float>(frames.back()["time"].number_value()));
                        if (ImGui::SliderFloat("定位",&m_time,0,duration,"%.2f s")) { m_preview.play(m_track); m_preview.seek(m_time); }
                        const auto region = ImGui::GetContentRegionAvail();
                        const auto start = ImGui::GetCursorScreenPos();
                        const float line = start.y + 10;
                        ImGui::Dummy({region.x, 20});
                        auto* draw = ImGui::GetWindowDrawList();
                        draw->AddLine({start.x + 5, line}, {start.x + region.x - 5, line}, IM_COL32(123,139,160,255));
                        for (const auto& frame : frames)
                        {
                            const float t = std::clamp(static_cast<float>(frame["time"].number_value()) / duration, 0.f, 1.f);
                            draw->AddCircleFilled({start.x + 5 + t * (region.x - 10), line}, 4, IM_COL32(93,201,255,255));
                        }
                    }
                    for (size_t i = 0; i < frames.size(); ++i)
                    {
                        Scope scope(static_cast<int>(i));
                        const bool open = ImGui::TreeNode("帧", "关键帧 %zu · %.2f 秒", i + 1, frames[i]["time"].number_value());
                        if (!open) continue;
                        auto& frame = frames[i];
                        property(frame, "time", "时间（秒）", false);
                        property(frame,"ease","缓动",true);
                        property(frame, "opacity", "不透明度", false);
                        property(frame, "scale", "缩放", false);
                        property(frame, "x", "横向偏移", false);
                        property(frame, "y", "纵向偏移", false);
                        property(frame, "color", "颜色", false);
                        const bool remove = ImGui::Button("删除关键帧");
                        ImGui::TreePop();
                        if (remove) { frames.erase(frames.begin() + i); break; }
                    }
                    track->second = std::move(frames);
                }
                if (Json(tracks) != m_draft["animations"] && (!tracks.empty() || m_draft["animations"].is_object()))
                {
                    auto draft = m_draft;
                    put(draft, "animations", std::move(tracks));
                    change(std::move(draft), ImGui::GetActiveID());
                }
            }

            StoryDocument m_file {StoryDocument::Kind::UI};
            std::string m_url, m_message, m_validation, m_dependency, m_pending;
            std::vector<std::string> m_files;
            std::string m_path {"asset/ui/untitled.ui.json"};
            std::string m_sample_text, m_raw, m_track {"enter"}, m_new_track {"selected"};
            Json m_draft, m_raw_node, m_sample;
            Path m_selection, m_raw_path;
            std::pair<Path, Path> m_reparent;
            EditHistory<Snapshot> m_history;
            UIDocument m_preview;
            std::map<std::string, Path> m_ids;
            struct Field { std::string path; Json value; std::string text; };
            std::map<ImGuiID, Field> m_fields;
            int m_resolution {};
            UIRect m_drag_rect {};
            Vector2 m_drag_start {};
            Json m_drag_base,m_clipboard;
            std::vector<Path> m_group;
            float m_scale{1},m_zoom{1},m_time{};
            Vector2 m_pan;
            int m_handle{-1};
            bool m_boxing{},m_interactive{},m_snap{true};
            bool m_focus {}, m_focused {}, m_rebuild {}, m_published {}, m_theme {}, m_drew {};
            bool m_ask {}, m_confirm_close {}, m_pending_create {}, m_pending_theme {}, m_dragging {};
        };
    }

    std::unique_ptr<EditorAssetTool> makeUIEditor() { return std::make_unique<UIEditor>(); }
}
