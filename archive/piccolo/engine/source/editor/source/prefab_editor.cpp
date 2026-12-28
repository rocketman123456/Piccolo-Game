#include "editor/include/prefab_editor.h"
#include "editor/include/editor_global_context.h"
#include "editor/include/editor_history.h"
#include "editor/include/editor_scene_manager.h"
#include "prefab_draft.h"
#include "prefab_preview.h"
#include "rule_fields.h"
#include "editor/include/asset_picker.h"
#include "runtime/function/behavior/behavior_registry.h"
#include "story_editor_document.h"
#include "runtime/core/meta/json_format.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/framework/object/prefab_patch.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <algorithm>
#include <string_view>

namespace Piccolo
{
    namespace
    {
        using namespace ImGui;
        using PrefabDraft::component;

        std::string assetPath(const std::string& ref)
        {
            if (ref.compare(0, 8, "asset://") != 0) return ref;
            auto assets = g_runtime_global_context.m_asset_manager;
            if (assets)
            {
                if (!assets->registry().scanned()) assets->refreshRegistry();
                if (const auto* info = assets->registry().resolve(ref)) return info->path;
            }
            return ref;
        }

        // Construct new JSON only along the edited branch. The raw editor also allows
        // introducing optional fields, changing array structure and editing opaque metadata.
        bool drawField(const char* label, const Json& field, Json& result, const char* type,
                       const Reflection::FieldDescriptor& spec = {})
        {
            if (*spec.assetType && field.is_string())
            {
                PushID(label);
                TextUnformatted(*spec.label ? spec.label : label);
                SetNextItemWidth(-1);
                const auto* pick = drawAssetPicker(g_runtime_global_context.m_asset_manager->registry(), spec.assetType,
                                                   field.string_value());
                if (pick) result = *pick;
                PopID();
                return pick != nullptr;
            }
            if (std::string_view(spec.widget) == "Rules" && field.is_array())
            {
                static const auto presets = BehaviorRegistry::instance().presets();
                result = field;
                return editRules(label, result, presets);
            }
            if (field.is_object() || field.is_array())
            {
                if (!TreeNodeEx(label, ImGuiTreeNodeFlags_DefaultOpen, "%s", label)) return false;
                bool changed = false;
                const auto meta = Reflection::TypeMeta::newMetaFromName(type);
                for (const auto& [key, child] : field.object_items())
                {
                    auto desc = meta.getFieldByName(key.c_str());
                    if (!desc.isValid()) desc = meta.getFieldByName(("m_" + key).c_str());
                    const char* nested = key == "$context" ? field["$typeName"].string_value().c_str() : desc.getFieldTypeName();
                    Json value;
                    if (!drawField(key.c_str(), child, value, nested, desc.descriptor())) continue;
                    auto fields = field.object_items();
                    fields[key] = std::move(value);
                    result = std::move(fields);
                    changed = true;
                    break;
                }
                const auto& items = field.array_items();
                Reflection::ArrayAccessor array;
                if (field.is_array()) Reflection::TypeMeta::newArrayAccessorFromName(type, array);
                for (size_t i = 0; i < items.size(); ++i)
                {
                    Json value;
                    if (!drawField(std::to_string(i).c_str(), items[i], value, array.getElementTypeName())) continue;
                    auto copy = items;
                    copy[i] = std::move(value);
                    result = std::move(copy);
                    changed = true;
                    break;
                }
                TreePop();
                return changed;
            }
            if (field.is_number())
            {
                double value = field.number_value();
                if (InputDouble(label, &value, 0., 0., "%.12g")) { result = value; return true; }
            }
            else if (field.is_string())
            {
                std::string value = field.string_value();
                if (InputText(label, &value)) { result = std::move(value); return true; }
            }
            else if (field.is_bool())
            {
                bool value = field.bool_value();
                if (Checkbox(label, &value)) { result = value; return true; }
            }
            else TextDisabled("%s: null", label);
            return false;
        }

        struct Edit
        {
            Json before, after;
            bool empty() const { return before == after; }
            bool merge(const Edit& next) { after = next.after; return true; }
        };

        class PrefabEditor final : public EditorAssetTool
        {
        public:
            const char* title() const override { return "Prefab Studio"; }
            const char* assetType() const override { return "object"; }
            const char* publishMessage() const override { return "Prefab published."; }
            bool supports(const GObject& object) const override { return !object.getDefinition().empty(); }
            bool focused() const override { return m_focused; }
            bool dirty() const override { return m_history.modified() || m_rawDirty; }
            void focusDraft() override { m_visible = m_focus = true; }
            void openAsset(const std::string& path) override;
            bool draw(unsigned dock) override;
        private:
            void load(const std::string& path);
            Json readParent(const Json& value, bool deployed = false) const;
            void assign(const Json& value);
            void change(const Json& value, unsigned gesture = 0);
            void drawComponents();
            void drawInstance();
            void drawDocument();
            void inspect(bool publish);
            void applyRaw();
            void setRow(const std::string& type, const Json& row, unsigned gesture = 0)
            { change(PrefabDraft::set(m_root, type, row), gesture); }

            StoryDocument m_document {StoryDocument::Kind::Prefab};
            PrefabPreview m_preview;
            EditHistory<Edit> m_history;
            Json m_root, m_parent, m_resolved;
            std::string m_url, m_path, m_parentInput, m_error, m_message, m_pending;
            std::string m_rawType, m_rawText;
            std::weak_ptr<GObject> m_inspected;
            struct InstanceOverride { Json entry, fields; };
            std::vector<InstanceOverride> m_overrides;
            bool m_loaded {}, m_focus {}, m_focused {}, m_published {}, m_rawDirty {}, m_discard {};
        };

        Json PrefabEditor::readParent(const Json& value, bool deployed) const
        {
            if (!value.object_items().count("parent")) return {};
            Json probe = Json::object {{"components", Json::array {}}, {"parent", value["parent"]}};
            return resolvePrefab(m_url, probe, [&](const std::string& ref, Json& out, std::string& error) {
                const auto path = assetPath(ref);
                if (path == m_url) { error = "Prefab inheritance cycle: " + path; return false; }
                if (deployed) return g_runtime_global_context.m_asset_manager->loadJson(path, out);
                StoryDocument source {StoryDocument::Kind::Prefab};
                return source.load(path, out, error) && !out.is_null();
            });
        }

        void PrefabEditor::assign(const Json& value)
        {
            const bool parentChanged = m_root["parent"] != value["parent"] ||
                m_root.object_items().count("parent") != value.object_items().count("parent") || !m_error.empty();
            m_root = value;
            m_parentInput = value["parent"].string_value();
            m_error.clear(); m_message.clear();
            try
            {
                if (parentChanged) m_parent = readParent(value);
                m_resolved = composePrefab(value, m_parent);
            }
            catch (const SerializationError& e) { m_error = e.what(); m_resolved = {}; if (parentChanged) m_parent = {}; }
        }

        void PrefabEditor::change(const Json& value, unsigned gesture)
        {
            if (m_root == value) return;
            m_history.record({m_root, value}, gesture);
            assign(value);
        }

        void PrefabEditor::load(const std::string& path)
        {
            m_url = m_path = path;
            m_preview.invalidate();
            m_history = {}; m_root = {}; m_parent = {}; m_resolved = {};
            m_rawType.clear(); m_rawDirty = false; m_error.clear(); m_parentInput.clear();
            m_inspected.reset(); m_overrides.clear(); m_message.clear();
            if (path.empty()) { m_loaded = false; return; }
            Json value;
            m_loaded = m_document.load(path, value, m_message);
            if (m_loaded && !value.is_null()) assign(value);
        }

        void PrefabEditor::openAsset(const std::string& path)
        {
            focusDraft();
            const auto url = path.empty() ? m_url : assetPath(path);
            if (dirty())
            {
                if (url != m_url) { m_pending = url; m_discard = true; }
            }
            else load(url);
        }

        void PrefabEditor::inspect(bool publish)
        {
            if (m_rawDirty) { m_message = "Accept or cancel the raw JSON edit first."; return; }
            if (!m_root.is_object()) { m_message = "Create a prefab before publishing."; return; }
            try
            {
                const auto parent = readParent(m_root);
                if (parent != m_parent) throw SerializationError("Parent prefab changed. Reload before publishing.");
                const auto resolved = composePrefab(m_root, parent);
                validatePrefab(resolved);
                if (publish && !parent.is_null() && readParent(m_root, true) != parent)
                    throw SerializationError("Publish the parent prefab first: runtime and project inheritance differ.");
                if (!publish) m_message = "Prefab is valid.";
                else if (m_document.publish(m_root, m_message))
                { m_history.markSaved(); m_published = true; }
            }
            catch (const SerializationError& e) { m_message = e.what(); }
        }

        void PrefabEditor::applyRaw()
        {
            std::string error;
            auto row = Json::parse(m_rawText, error);
            if (!error.empty() || row["$typeName"] != m_rawType || !row.is_object())
            { m_message = error.empty() ? "Keep the component type name unchanged." : error; return; }
            setRow(m_rawType, row);
            m_rawType.clear(); m_rawDirty = false;
        }

        void PrefabEditor::drawComponents()
        {
            if (!m_rawType.empty())
            {
                Text("Raw component: %s", m_rawType.c_str());
                m_rawDirty |= InputTextMultiline("##raw", &m_rawText, {-1, GetTextLineHeightWithSpacing() * 10});
                if (Button("Accept JSON")) applyRaw();
                SameLine();
                if (Button("Cancel JSON")) { m_rawType.clear(); m_rawDirty = false; }
                return;
            }
            if (BeginCombo("Add component", "Select a registered type"))
            {
                for (const auto* meta : ComponentMeta::registered())
                    if (component(m_root, meta->name).is_null() && component(m_resolved, meta->name).is_null() && Selectable(meta->name))
                    {
                        Json context = Json::object {};
                        try { context = meta->normalize(context, false); } catch (const SerializationError&) { /* Required fields can be authored in raw JSON. */ }
                        setRow(meta->name, Json::object {{"$typeName", meta->name}, {"$context", context}});
                    }
                EndCombo();
            }
            // Local entries stay editable even when a broken parent or patch prevents composition.
            const Json rows = m_root["components"];
            for (size_t i = 0; i < rows.array_items().size(); ++i)
            {
                const auto& row = rows.array_items()[i];
                const auto& type = row["$typeName"].string_value();
                PushID(static_cast<int>(i));
                const bool expanded = TreeNode("##component", "%s%s", type.c_str(), row["$remove"].bool_value() ? " (suppressed)" : row["$edit"].is_array() ? " (field overrides)" : "");
                if (expanded)
                {
                    if (Button("Raw JSON"))
                    {
                        m_rawType = type;
                        m_rawText.clear();
                        formatJson(row, m_rawText);
                        TreePop(); PopID();
                        return;
                    }
                    SameLine();
                    if (Button("Delete local entry"))
                    {
                        auto items = rows.array_items(); items.erase(items.begin() + i);
                        auto doc = m_root.object_items(); doc["components"] = std::move(items); change(doc);
                    }
                    else if (!row["$remove"].bool_value())
                    {
                        const char* key = row["$edit"].is_array() ? "$edit" : "$context";
                        Json updated;
                        if (drawField(key, row[key], updated, type.c_str()))
                        { auto item = row.object_items(); item[key] = updated; setRow(type, item, GetActiveID()); }
                    }
                    TreePop();
                }
                PopID();
            }
            if (m_parent.is_null()) return;
            SeparatorText("Inherited components");
            const Json inheritedRows = m_parent["components"];
            for (const auto& inherited : inheritedRows.array_items())
            {
                const auto& type = inherited["$typeName"].string_value();
                if (!component(m_root, type).is_null()) continue;
                PushID(type.c_str());
                if (TreeNode("Inherited", "%s", type.c_str()))
                {
                    if (Button("Override whole component")) setRow(type, inherited);
                    SameLine();
                    if (Button("Suppress")) setRow(type, Json::object {{"$typeName", type}, {"$remove", true}});
                    Json next;
                    if (drawField("Inherited values", inherited["$context"], next, type.c_str()))
                    {
                        Json::array path, changes;
                        PrefabPatch::differences(inherited["$context"], next, path, changes);
                        if (!changes.empty()) setRow(type, Json::object {{"$typeName", type}, {"$edit", std::move(changes)}}, GetActiveID());
                    }
                    TreePop();
                }
                PopID();
            }
        }

        void PrefabEditor::drawInstance()
        {
            if (!CollapsingHeader("Apply selected instance overrides")) return;
            const auto* scene = g_editor_global_context.m_scene_manager;
            auto object = scene ? scene->getSelectedGObject().lock() : nullptr;
            if (!object || assetPath(object->getDefinition()) != m_url || !g_is_editor_mode)
            { TextDisabled("Select an instance of this prefab in the Hierarchy (edit mode)."); return; }
            Text("Instance: %s", object->getName().c_str());
            TextDisabled("Placement stays in the scene. Each Apply stages only that change in this draft.");
            if (Button("Read current overrides"))
            {
                ObjectInstanceRes state;
                object->save(state);
                std::vector<InstanceOverride> snapshot;
                for (const auto& entry : state.m_instanced_components)
                {
                    const auto& type = entry["$typeName"].string_value();
                    if (type == "TransformComponent") continue;
                    Json changes = entry["$edit"];
                    // Import fields from older, whole-context levels without converting their overrides.
                    if (entry["$context"].is_object())
                    {
                        const auto& base = component(m_resolved, type)["$context"];
                        if (const auto* meta = ComponentMeta::find(type); meta && base.is_object())
                        {
                            Json::array path, differences;
                            PrefabPatch::differences(meta->normalize(base, false), entry["$context"], path, differences);
                            changes = std::move(differences);
                        }
                    }
                    snapshot.push_back({entry, changes});
                }
                m_inspected = object; m_overrides = std::move(snapshot);
            }
            if (m_inspected.lock() != object) return;
            if (m_overrides.empty()) TextDisabled("No component overrides other than placement.");
            for (const auto& item : m_overrides)
            {
                const auto& entry = item.entry;
                const auto& changes = item.fields;
                const auto& type = entry["$typeName"].string_value();
                PushID(type.c_str());
                TextUnformatted(type.c_str());
                const auto stage = [&](const Json& selected) {
                    if (object->componentOverride(type) != entry) m_message = "Instance changed. Read current overrides again.";
                    else change(PrefabDraft::promote(m_root, m_parent, selected));
                };
                if (changes.is_array())
                {
                    int i = 0;
                    for (const auto& field : changes.array_items())
                    {
                        PushID(i++);
                        const bool apply = SmallButton("Apply field");
                        SameLine(); TextWrapped("%s = %s", field["path"].dump().c_str(), field["value"].dump().c_str());
                        PopID();
                        if (apply)
                        {
                            PopID();
                            stage(Json::object {{"$typeName", type}, {"$edit", Json::array {field}}});
                            return;
                        }
                    }
                }
                const bool apply = SmallButton(entry["$remove"].bool_value() ? "Apply removal" : "Apply component");
                PopID();
                if (apply) { stage(entry); return; }
            }
        }

        void PrefabEditor::drawDocument()
        {
            if (m_root.is_null())
            {
                if (Button("Create empty prefab")) change(Json::object {{"components", Json::array {}}});
                if (m_root.is_null() && !m_history.canRedo()) return;
            }
            const auto& io = GetIO();
            const bool cmd = focused() && !io.WantTextInput && (io.KeyCtrl || io.KeySuper);
            const bool z = cmd && IsKeyPressed(ImGuiKey_Z, false);
            m_history.finishUnless(GetActiveID());
            BeginDisabled(m_rawDirty);
            for (const bool redo : {false, true})
            {
                BeginDisabled(!m_history.next(redo));
                const bool button = Button(redo ? "Redo" : "Undo");
                EndDisabled(); SameLine();
                if (!m_rawDirty && (button || (z && io.KeyShift == redo)))
                { m_rawType.clear(); m_history.step(redo, [&](const Edit& edit) { assign(redo ? edit.after : edit.before); return true; }); }
            }
            if (Button("Validate")) inspect(false);
            SameLine(); if (Button("Publish") || (cmd && IsKeyPressed(ImGuiKey_S, false))) inspect(true);
            EndDisabled();
            if (m_root.is_null()) return;
            if (!m_error.empty()) TextWrapped("%s", m_error.c_str());
            if (m_rawType.empty())
            {
                TextUnformatted("Parent prefab");
                SetNextItemWidth(-1);
                if (const auto* picked = drawAssetPicker(g_runtime_global_context.m_asset_manager->registry(), "object", m_parentInput))
                {
                    auto doc = m_root.object_items();
                    if (picked->empty()) doc.erase("parent"); else doc["parent"] = *picked;
                    change(doc);
                }
                try { drawInstance(); } catch (const SerializationError& e) { m_message = e.what(); }
            }
            const bool preview = component(m_resolved, "MeshComponent").is_object();
            const bool columns = preview && GetContentRegionAvail().x > 580.f &&
                BeginTable("##layout", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp);
            if (columns)
            {
                TableSetupColumn("Components", ImGuiTableColumnFlags_WidthStretch, 1.4f);
                TableSetupColumn("Geometry", ImGuiTableColumnFlags_WidthStretch, 1.f);
                TableNextRow(); TableSetColumnIndex(0);
            }
            SeparatorText("Authored components");
            drawComponents();
            if (columns) TableSetColumnIndex(1);
            if (preview) m_preview.draw(m_resolved, *g_runtime_global_context.m_asset_manager);
            if (columns) EndTable();
        }

        bool PrefabEditor::draw(unsigned dock)
        {
            m_focused = false; m_published = false;
            if (!m_visible) return false;
            if (dock) SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
            if (m_focus) { SetNextWindowFocus(); SetNextWindowCollapsed(false); m_focus = false; }
            SetNextWindowSize({720, 550}, ImGuiCond_FirstUseEver);
            bool open = true;
            if (Begin(title(), &open, dirty() ? ImGuiWindowFlags_UnsavedDocument : 0))
            {
                m_focused = IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
                InputText("Object path", &m_path); SameLine(); if (Button("Open")) openAsset(m_path);
                if (BeginCombo("Browse prefabs", "Project assets"))
                {
                    if (const auto& assets = g_runtime_global_context.m_asset_manager)
                    {
                        if (!assets->registry().scanned()) assets->refreshRegistry();
                        for (const auto& path : assets->registry().assetsOfType("object"))
                            if (Selectable(path.c_str(), path == m_url)) openAsset(path);
                    }
                    EndCombo();
                }
                if (!m_url.empty()) TextDisabled("%s", m_url.c_str());
                if (!m_loaded && m_url.empty()) TextWrapped("Open a .object.json from Assets, select an instance, or enter a new asset path.");
                if (m_loaded) drawDocument();
                if (!m_message.empty()) TextWrapped("%s", m_message.c_str());
                if (dirty() && Button("Discard draft and reload")) { m_pending = m_url; m_discard = true; }
                if (m_discard)
                {
                    SeparatorText("Discard unsaved edits?");
                    if (Button("Keep editing")) m_discard = false;
                    SameLine();
                    if (Button("Discard changes"))
                    {
                        m_discard = false;
                        if (m_pending.empty()) { load(""); m_visible = false; } else load(m_pending);
                    }
                }
            }
            End();
            if (!keepOpen(open))
            {
                if (dirty()) { m_pending.clear(); m_discard = true; m_focus = true; }
                else m_visible = false;
            }
            return m_published;
        }
    }

    std::unique_ptr<EditorAssetTool> makePrefabEditor() { return std::make_unique<PrefabEditor>(); }
}
