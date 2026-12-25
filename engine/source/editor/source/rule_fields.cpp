#include "rule_fields.h"
#include "rule_graph.h"

#include "editor/include/asset_picker.h"
#include "runtime/core/meta/json_format.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

namespace Piccolo
{
    namespace RuleGraph
    {
        bool editArguments(Json& node)
        {
            for (const auto& [key, current] : node.object_items())
            {
                if (key == "type" || key == "event") continue;
                Json next;
                ImGui::PushID(key.c_str());
                if (current.is_bool())
                {
                    bool value = current.bool_value();
                    if (ImGui::Checkbox(key.c_str(), &value)) next = value;
                }
                else if (current.is_number())
                {
                    double value = current.number_value();
                    if (ImGui::InputDouble(key.c_str(), &value, .1, 1.)) next = value;
                }
                else if (current.is_string())
                {
                    if (key == "clip" && g_runtime_global_context.m_asset_manager)
                    {
                        const auto& registry = g_runtime_global_context.m_asset_manager->registry();
                        if (const auto* value = drawAssetPicker(registry, "AudioClip", current.string_value(), false))
                            next = *value;
                    }
                    else
                    {
                        auto value = current.string_value();
                        if (ImGui::InputText(key.c_str(), &value)) next = value;
                    }
                }
                ImGui::PopID();
                if (!next.is_null())
                {
                    auto fields = node.object_items();
                    fields[key] = std::move(next);
                    node = std::move(fields);
                    return true;
                }
            }
            return false;
        }

        bool editSelector(Json& selector)
        {
            for (const char* key : {"event", "id", "target"})
            {
                auto text = selector[key].string_value();
                if (ImGui::InputText(key, &text))
                {
                    auto fields = selector.object_items();
                    if (text.empty()) fields.erase(key); else fields[key] = std::move(text);
                    selector = std::move(fields);
                    return true;
                }
            }
            return false;
        }

        bool pickStep(const char* label, const Json& presets, Json& add)
        {
            if (ImGui::BeginCombo(label, "Add step..."))
            {
                for (const auto& [name, item] : presets.object_items())
                {
                    if (name == "play_clip")
                    {
                        if (!g_runtime_global_context.m_asset_manager)
                        {
                            ImGui::TextDisabled("play_clip (no asset library)");
                            continue;
                        }
                        const auto& registry = g_runtime_global_context.m_asset_manager->registry();
                        ImGui::TextUnformatted(name.c_str());
                        if (const auto* path = drawAssetPicker(registry, "AudioClip", "", false))
                        {
                            auto fields = item.object_items();
                            fields["clip"] = *path;
                            add = std::move(fields);
                            ImGui::CloseCurrentPopup();
                        }
                    }
                    else if (ImGui::Selectable(name.c_str())) add = item;
                }
                ImGui::EndCombo();
            }
            return add.is_object();
        }
    }

    namespace
    {
        bool editSteps(Json& rule, const char* key, const Json& presets)
        {
            const auto& steps = rule[key].array_items();
            auto replace = [&](Json::array values) {
                auto fields = rule.object_items();
                fields[key] = std::move(values);
                rule = std::move(fields);
                return true;
            };
            ImGui::SeparatorText(key);
            Json add;
            if (RuleGraph::pickStep("##add", presets[key], add))
            {
                auto values = steps;
                values.push_back(std::move(add));
                return replace(std::move(values));
            }
            for (int i = 0; i < int(steps.size()); ++i)
            {
                ImGui::PushID(i);
                Json step = steps[i];
                const bool remove = ImGui::SmallButton("Remove");
                bool up = false;
                if (i > 0)
                {
                    ImGui::SameLine();
                    up = ImGui::SmallButton("Up");
                }
                ImGui::SameLine();
                ImGui::TextUnformatted(step["type"].string_value().c_str());
                const bool changed = !remove && !up && RuleGraph::editArguments(step);
                ImGui::PopID();
                if (remove || up || changed)
                {
                    auto values = steps;
                    if (remove) values.erase(values.begin() + i);
                    else if (up) std::swap(values[i], values[i - 1]);
                    else values[i] = std::move(step);
                    return replace(std::move(values));
                }
            }
            return false;
        }
    }

    bool editRules(const char* label, Json& value, const Json& presets)
    {
        ImGui::SeparatorText(label);
        const auto& rules = value.array_items();
        if (ImGui::Button("Add rule"))
        {
            auto edited = rules;
            edited.emplace_back(Json::object {{"on", Json::object {{"event", "inspect"}}},
                {"actions", Json::array {presets["actions"]["set_flag"]}}});
            value = std::move(edited);
            return true;
        }
        ImGui::SameLine();
        static std::string source, error;
        if (ImGui::Button("Edit JSON..."))
        {
            source.clear();
            error.clear();
            formatJson(value, source);
            ImGui::OpenPopup("Rule source");
        }
        bool applied = false;
        if (ImGui::BeginPopup("Rule source"))
        {
            ImGui::InputTextMultiline("##rules", &source, {430, 260});
            if (ImGui::Button("Apply"))
            {
                auto edited = Json::parse(source, error);
                if (error.empty())
                {
                    value = std::move(edited);
                    applied = true;
                    ImGui::CloseCurrentPopup();
                }
            }
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
            ImGui::EndPopup();
        }
        if (applied) return true;
        ImGui::SameLine();
        if (RuleGraph::editor(value, presets)) return true;
        for (int i = 0; i < int(rules.size()); ++i)
        {
            ImGui::PushID(i);
            auto rule = rules[i];
            const bool remove = ImGui::SmallButton("Remove");
            ImGui::SameLine();
            const auto& event = rule["on"]["event"].string_value();
            bool changed = false;
            if (ImGui::TreeNodeEx("##rule", ImGuiTreeNodeFlags_DefaultOpen, "%s  %s", event.c_str(),
                                  rule["on"]["id"].string_value().c_str()))
            {
                Json on = rule["on"];
                if (RuleGraph::editSelector(on))
                {
                    auto fields = rule.object_items();
                    fields["on"] = std::move(on);
                    rule = std::move(fields);
                    changed = true;
                }
                for (const char* key : {"when", "actions"})
                {
                    ImGui::PushID(key);
                    changed |= editSteps(rule, key, presets);
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
            if (remove || changed)
            {
                auto edited = rules;
                if (remove) edited.erase(edited.begin() + i);
                else edited[i] = std::move(rule);
                value = std::move(edited);
                return true;
            }
        }
        return false;
    }
} // namespace Piccolo
