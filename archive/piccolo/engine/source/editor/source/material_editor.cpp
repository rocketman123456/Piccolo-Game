#include "editor/include/material_editor.h"
#include "editor/include/asset_picker.h"
#include "editor/include/editor_history.h"
#include "material_preview.h"
#include "preview_image.h"
#include "story_editor_document.h"
#include "story_editor_widgets.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <imgui_internal.h>
#include <algorithm>

namespace Piccolo
{
    namespace
    {
        using namespace ImGui;
        using namespace StoryWidgets;
        struct Change
        {
            Json before, after;
            bool empty() const { return before == after; }
            bool merge(const Change& next) { after = next.after; return true; }
        };

        class MaterialEditor final : public EditorAssetTool
        {
        public:
            const char* title() const override { return "Material Studio"; }
            const char* assetType() const override { return "material"; }
            const char* publishMessage() const override { return "Material published."; }
            bool supports(const GObject&) const override { return false; }
            bool focused() const override { return m_focused; }
            bool dirty() const override { return m_history.modified(); }
            void focusDraft() override { m_visible = m_focus = true; }
            void openAsset(const std::string& path) override;
            bool draw(unsigned int dock) override;
        private:
            void load(const std::string& url);
            void apply(Json doc);
            void change(Json doc, unsigned gesture = 0);
            void set(const char* key, Json value);
            void resolve();
            void form();
            void preview();
            bool toolbar();

            StoryDocument m_document {StoryDocument::Kind::Material};
            EditHistory<Change> m_history;
            Json m_root;
            MaterialRes m_values;
            MaterialPreview m_preview;
            std::string m_path, m_url, m_message, m_error, m_pending;
            bool m_focus {}, m_focused {}, m_loaded {}, m_closing {}, m_switching {};
            bool m_previewChanged {}, m_resolve {}, m_resolved {};
            float m_yaw {};
            PreviewImage m_image;
        };

        void MaterialEditor::apply(Json doc)
        {
            m_root = std::move(doc);
            m_resolve = true;
            m_message.clear();
        }

        void MaterialEditor::load(const std::string& url)
        {
            m_history = {};
            m_url = m_path = url;
            m_root = {}; m_message.clear(); m_error.clear();
            m_loaded = m_document.load(url, m_root, m_message);
            m_resolve = true;
        }

        void MaterialEditor::openAsset(const std::string& path)
        {
            focusDraft();
            std::string target = path;
            if (target.empty())
            {
                if (!m_url.empty()) return;
                target = "asset/materials/new.material.json";
                if (const auto& assets = g_runtime_global_context.m_asset_manager)
                {
                    const auto& paths = assets->registry().assetsOfType("Material");
                    if (!paths.empty()) target = paths.front();
                }
            }
            if (dirty())
            {
                m_pending = target;
                m_switching = target != m_url;
                return;
            }
            m_closing = m_switching = false;
            load(target);
        }

        void MaterialEditor::change(Json doc, unsigned gesture)
        {
            if (doc == m_root) return;
            m_history.record({m_root, doc}, gesture);
            apply(std::move(doc));
        }

        void MaterialEditor::set(const char* key, Json value)
        {
            Json root = m_root;
            if (has(root, "template"))
            {
                Json overrides = root["overrides"];
                put(overrides, key, std::move(value));
                put(root, "overrides", std::move(overrides));
            }
            else put(root, key, std::move(value));
            change(std::move(root), GetActiveID());
        }

        void MaterialEditor::resolve()
        {
            const auto& assets = *g_runtime_global_context.m_asset_manager;
            m_resolve = false;
            m_values = {};
            m_resolved = resolveMaterial(assets, m_url, &m_root, m_values, m_error);
            m_previewChanged = m_resolved && m_preview.render(assets, m_values, m_yaw, m_error);
        }

        void MaterialEditor::form()
        {
            const auto& registry = g_runtime_global_context.m_asset_manager->registry();
            const bool instance = has(m_root, "template");
            TextUnformatted(instance ? "Instance template" : "Use a template");
            {
                Scope scope("template");
                if (const auto* pick = drawAssetPicker(registry, "Material", m_root["template"].string_value(), false))
                {
                    Json root = m_root;
                    if (!instance)
                    {
                        // Existing authored fields become deliberate instance overrides; metadata stays on the root.
                        auto fields = root.object_items();
                        Json::object overrides;
                        static const auto schema = Serializer::write(MaterialRes{});
                        for (const auto& [key, value] : root.object_items())
                            if (schema.object_items().count(key)) { overrides.emplace(key, value); fields.erase(key); }
                        fields["overrides"] = std::move(overrides);
                        root = std::move(fields);
                    }
                    put(root, "template", *pick);
                    change(std::move(root));
                }
            }
            if (instance && Button(m_resolved ? "Detach (keep current values)" : "Remove broken template (keep overrides)"))
            {
                Json root = m_root;
                const Json flat = m_resolved ? Serializer::write(m_values) : root["overrides"];
                put(root, "template", {}); put(root, "overrides", {});
                for (const auto& [key, value] : flat.object_items()) put(root, key, value);
                change(std::move(root));
                return;
            }
            if (instance) TextDisabled("Inherited fields follow the template until edited.");
            const auto row = [&](const char* key, const char* label) {
                TextUnformatted(label);
                if (instance)
                {
                    SameLine();
                    if (has(m_root["overrides"], key))
                    {
                        if (SmallButton("Revert override")) set(key, {});
                    }
                    else TextDisabled("inherited");
                }
            };
            const Json authored = instance ? m_root["overrides"] : m_root;
            auto flag = [&](const char* key, const char* label, bool value) {
                Scope scope(key); row(key, label); SameLine();
                if (!m_resolved && authored[key].is_bool()) value = authored[key].bool_value();
                if (Checkbox("##value", &value)) set(key, value);
            };
            auto scalar = [&](const char* key, const char* label, float value, float max) {
                Scope scope(key); row(key, label);
                if (!m_resolved && authored[key].is_number()) value = float(authored[key].number_value());
                if (SliderFloat("##value", &value, 0, max, "%.3f", ImGuiSliderFlags_AlwaysClamp)) set(key, value);
            };
            SeparatorText("Surface");
            {
                Scope scope("base_color_factor"); row("base_color_factor", "Base color (linear RGBA)");
                auto color = m_values.m_base_color_factor;
                if (ColorEdit4("##color", color.ptr(), ImGuiColorEditFlags_Float)) set("base_color_factor", Serializer::write(color));
            }
            scalar("metallic_factor", "Metallic", m_values.m_metallic_factor, 1);
            scalar("roughness_factor", "Roughness", m_values.m_roughness_factor, 1);
            scalar("normal_scale", "Normal strength", m_values.m_normal_scale, 4);
            scalar("occlusion_strength", "Occlusion strength", m_values.m_occlusion_strength, 1);
            flag("unlit_blend", "Unlit alpha blending", m_values.m_unlit_blend);
            flag("self_lit", "Self-lit emissive texels", m_values.m_self_lit);
            {
                Scope scope("emissive_factor"); row("emissive_factor", "Emission multiplier (RGB)");
                auto emission = m_values.m_emissive_factor;
                if (DragFloat3("##rgb", emission.ptr(), .02f, 0, 16, "%.2f", ImGuiSliderFlags_AlwaysClamp)) set("emissive_factor", Serializer::write(emission));
            }
            SeparatorText("Texture maps");
            const char* labels[] = {"Base color (sRGB)", "Roughness (G) / metallic (B)", "Tangent normal", "Occlusion (R)", "Emission (linear)"};
            for (size_t i = 0; i < materialMaps.size(); ++i)
            {
                const auto& slot = materialMaps[i];
                Scope scope(slot.key); row(slot.key, labels[i]);
                const auto& ref = !m_resolved && authored[slot.key].is_string() ? authored[slot.key].string_value() : m_values.*slot.file;
                if (const auto* pick = drawAssetPicker(registry, "Texture", ref)) set(slot.key, *pick);
            }
        }

        void MaterialEditor::preview()
        {
            if (SliderFloat("Sphere rotation", &m_yaw, -180.f, 180.f, "%.0f degrees")) m_resolve = true;
            if (m_resolve) resolve();
            if (!m_error.empty()) { TextWrapped("%s", m_error.c_str()); return; }
            const float side = std::min(280.f, GetContentRegionAvail().x);
            m_image.draw(m_preview.pixels().data(), MaterialPreview::size, side, m_previewChanged);
        }

        bool MaterialEditor::toolbar()
        {
            const auto& io = GetIO();
            const bool cmd = m_focused && (io.KeyCtrl || io.KeySuper) && !io.KeyAlt;
            const bool z = cmd && !io.WantTextInput && IsKeyPressed(ImGuiKey_Z, false);
            m_history.finishUnless(GetActiveID());
            const bool undo = enabledButton("Undo", m_history.canUndo()) || (z && !io.KeyShift);
            SameLine(); const bool redo = enabledButton("Redo", m_history.canRedo()) || (z && io.KeyShift);
            SameLine(); const bool check = enabledButton("Validate", m_root.is_object());
            SameLine(); const bool save = enabledButton("Publish", m_root.is_object()) || (cmd && m_root.is_object() && IsKeyPressed(ImGuiKey_S, false));
            if (undo || redo) m_history.step(redo, [&](const Change& e) { apply(redo ? e.after : e.before); return true; });
            else if (check || save)
            {
                resolve();
                if (!m_error.empty()) m_message = m_error;
                else if (!save) m_message = "Valid material and texture maps.";
                else if (m_document.publish(m_root, m_message))
                {
                    m_history.markSaved();
                    m_switching = m_closing = false;
                    return true;
                }
            }
            return false;
        }

        bool MaterialEditor::draw(unsigned int dock)
        {
            m_focused = false;
            if (!m_visible) return false;
            if (dock) SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
            if (m_focus) { SetNextWindowFocus(); SetNextWindowCollapsed(false); m_focus = false; }
            SetNextWindowSize({720, 600}, ImGuiCond_FirstUseEver);
            bool open = true, published = false;
            const bool body = Begin(title(), &open, dirty() ? ImGuiWindowFlags_UnsavedDocument : 0);
            m_focused = IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
            if (body)
            {
                input("Material path", m_path); SameLine();
                if (Button("Open / New")) openAsset(m_path);
                if (dirty())
                {
                    SameLine();
                    if (Button("Reload from disk")) { m_pending = m_url; m_switching = true; m_closing = false; }
                }
                TextDisabled("Editing: %s", m_url.c_str());
                if (m_closing || m_switching)
                {
                    TextWrapped("Unsaved edits. Discard to %s?", m_closing ? "close" : m_pending.c_str());
                    if (Button("Keep editing")) m_closing = m_switching = false;
                    SameLine();
                    if (Button("Discard draft"))
                    {
                        if (m_switching) load(m_pending);
                        else { m_visible = false; m_history = {}; m_url.clear(); }
                        m_closing = m_switching = false;
                    }
                }
                if (m_loaded)
                {
                    published = toolbar();
                    if (m_root.is_null())
                    {
                        if (Button("New material")) change(Json::object{});
                        TextDisabled("Set a new *.material.json path to create a separate asset.");
                    }
                    else
                    {
                        if (m_resolve) resolve();
                        if (BeginTable("##layout", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchProp))
                        {
                            TableSetupColumn("Parameters", ImGuiTableColumnFlags_WidthStretch, 1.4f);
                            TableSetupColumn("Preview", ImGuiTableColumnFlags_WidthStretch, 1.f);
                            TableNextRow(); TableSetColumnIndex(0); form();
                            TableSetColumnIndex(1); preview();
                            EndTable();
                        }
                    }
                }
                if (!m_message.empty()) TextWrapped("%s", m_message.c_str());
            }
            if (!keepOpen(open)) { m_closing = dirty(); m_visible = m_closing; m_switching = false; }
            End();
            return published;
        }
    }

    std::unique_ptr<EditorAssetTool> makeMaterialEditor() { return std::make_unique<MaterialEditor>(); }
}
