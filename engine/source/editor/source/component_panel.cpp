#include "editor/include/component_edit.h"
#include "editor/include/property_panel.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/core/meta/serializer/serializer.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace Piccolo
{
    void drawComponentEdits(GObject& object, Level& level, SceneHistory& history, std::string& message, const Json& presets)
    {
        using Action = ComponentEdit::Action;
        if (!ImGui::CollapsingHeader("Component composition")) return;
        static std::string name;
        if (ImGui::Button("Save as new prefab..."))
        {
            name = object.getName();
            ImGui::OpenPopup("Save prefab");
        }
        if (ImGui::BeginPopup("Save prefab"))
        {
            ImGui::TextUnformatted("New .object.json in runtime Assets. Original stays linked.");
            ImGui::InputText("Name", &name);
            if (ImGui::Button("Create") && saveObjectDefinition(object, name, message))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        for (const auto* meta : ComponentMeta::registered())
        {
            const std::string type = meta->name;
            const bool has = object.hasComponent(type), inherited = object.definitionHas(type);
            ImGui::PushID(meta->name);
            const bool requiresPose = !has && meta->requires_transform && !object.hasComponent("TransformComponent");
            ImGui::BeginDisabled(requiresPose);
            const auto& choices = presets[type].object_items();
            if (!has && !inherited && !choices.empty())
            {
                if (ImGui::SmallButton("Add...")) ImGui::OpenPopup("Presets");
                if (ImGui::BeginPopup("Presets"))
                {
                    for (const auto& [label, fields] : choices)
                        if (ImGui::Selectable(label.c_str()))
                            ComponentEdit::execute(level, object, history, type, Action::Add, message, {}, fields);
                    ImGui::EndPopup();
                }
            }
            else if (ImGui::SmallButton(has ? "Remove" : inherited ? "Restore" : "Add"))
                ComponentEdit::execute(level, object, history, type, has ? Action::Remove : Action::Add, message);
            if (requiresPose && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Add Transform first");
            ImGui::SameLine();
            ImGui::TextUnformatted(propertyDisplayName(type).c_str());
            if (!has && !inherited)
            {
                ImGui::SameLine();
                static std::string draft;
                if (ImGui::SmallButton("...")) { draft = "{}"; ImGui::OpenPopup("New component"); }
                ImGui::SetItemTooltip("Add with initial resource values");
                if (ImGui::BeginPopup("New component"))
                {
                    ImGui::TextUnformatted("Initial component fields (JSON)");
                    ImGui::InputTextMultiline("##fields", &draft);
                    if (ImGui::Button("Add"))
                    {
                        std::string parseError;
                        const auto context = Json::parse(draft, parseError);
                        if (!parseError.empty() || !context.is_object()) message = "Expected a JSON object: " + parseError;
                        else if (ComponentEdit::execute(level, object, history, type, Action::Add, message, {}, context))
                            ImGui::CloseCurrentPopup();
                    }
                    ImGui::EndPopup();
                }
            }
            ImGui::EndDisabled();
            if (has && inherited && ImGui::TreeNode("Definition overrides"))
            {
                try
                {
                    const auto entry = object.componentOverride(type);
                    if (entry.is_null()) ImGui::TextDisabled("Using definition values");
                    else if (ImGui::SmallButton("Revert component"))
                        ComponentEdit::execute(level, object, history, type, Action::Revert, message);
                    else for (const auto& field : entry["$edit"].array_items())
                    {
                        std::string label;
                        for (const auto& key : field["path"].array_items())
                            label += (label.empty() ? "" : ".") + key.string_value();
                        ImGui::PushID(label.c_str());
                        if (ImGui::SmallButton("Revert"))
                            ComponentEdit::execute(level, object, history, type, Action::Revert, message, field["path"]);
                        ImGui::SameLine(); ImGui::TextUnformatted(label.c_str());
                        ImGui::PopID();
                    }
                }
                catch (const SerializationError& e) { ImGui::TextWrapped("%s", e.what()); }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }
}
