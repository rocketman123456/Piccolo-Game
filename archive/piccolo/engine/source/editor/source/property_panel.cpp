#include "editor/include/property_panel.h"
#include "rule_fields.h"
#include "runtime/function/behavior/behavior_registry.h"
#include "editor/include/asset_picker.h"
#include "editor/include/editor_file_service.h"
#include "editor/include/editor_widgets.h"
#include "editor/include/scene_history.h"
#include "runtime/function/framework/object/object.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <climits>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <string_view>

namespace Piccolo
{
    using namespace EditorWidgets;

    std::string propertyDisplayName(std::string name)
    {
        if (name.compare(0, 2, "m_") == 0)
            name.erase(0, 2);
        if (name.size() > 9 && name.compare(name.size() - 9, 9, "Component") == 0)
            name.erase(name.size() - 9);
        std::replace(name.begin(), name.end(), '_', ' ');
        for (size_t i = 1; i < name.size(); ++i)
            if (std::isupper(static_cast<unsigned char>(name[i])) && std::islower(static_cast<unsigned char>(name[i - 1])))
                name.insert(i++, 1, ' ');
        if (!name.empty())
            name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
        return name;
    }
    namespace
    {

        bool vectorField(const char* label, Vector3& value, float reset, float step, bool flux = false)
        {
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            if (flux)
                ImGui::SetItemTooltip("Watts per channel. Set R, G and B to zero to turn the light off.");
            const float width    = ImGui::GetContentRegionAvail().x;
            const bool  narrow   = width < (flux ? 225.f : 185.f);
            const float field    = narrow ? width : (width - 10) / 3;
            bool        changed  = false;
            const ImU32 colors[] = {IM_COL32(245, 134, 145, 255), IM_COL32(129, 213, 158, 255), blue};
            const char* axes[]   = {"X", "Y", "Z"};
            const char* rgb[]    = {"R", "G", "B"};
            for (int i = 0; i < 3; ++i)
            {
                const char* channel = flux ? rgb[i] : axes[i];
                ImGui::PushID(i);
                if (i && !narrow)
                    ImGui::SameLine(0, 5);
                ImGui::PushStyleColor(ImGuiCol_Text, colors[i]);
                if (ImGui::Button(channel, {22, 0}))
                {
                    value[i] = reset;
                    changed  = true;
                }
                ImGui::PopStyleColor();
                ImGui::SetItemTooltip("Reset %s to %.0f", channel, reset);
                ImGui::SameLine(0, 2);
                ImGui::SetNextItemWidth(std::max(24.f, field - 24));
                if (flux)
                    changed |= ImGui::DragFloat(
                        "##value", &value[i], step, 0.f, FLT_MAX, "%.1f", ImGuiSliderFlags_AlwaysClamp);
                else
                    changed |= ImGui::DragFloat("##value", &value[i], step, 0, 0, "%.2f");
                ImGui::PopID();
            }
            ImGui::PopID();
            return changed;
        }

    } // namespace

    bool editTransform(Transform& pose)
    {
        Vector3 rotation(pose.m_rotation.getPitch(false).valueDegrees(),
                         pose.m_rotation.getRoll(false).valueDegrees(),
                         pose.m_rotation.getYaw(false).valueDegrees());
        bool    changed = vectorField("Position", pose.m_position, 0, .025f);
        if (vectorField("Rotation  (deg)", rotation, 0, .5f))
        {
            pose.m_rotation = Quaternion(Radian(Degree(rotation.z)), Vector3::UNIT_Z) *
                              Quaternion(Radian(Degree(rotation.y)), Vector3::UNIT_Y) *
                              Quaternion(Radian(Degree(rotation.x)), Vector3::UNIT_X);
            changed         = true;
        }
        changed |= vectorField("Scale", pose.m_scale, 1, .01f);
        return changed;
    }

    namespace
    {
        // Keep breadcrumbs on the draw stack. Only materialize an owning path when a widget edits a value.
        struct PropertyPath
        {
            const PropertyPath*         parent;
            const char*                 field;
            int                         index {-1};
            const Reflection::TypeMeta* concrete {};

            void append(std::vector<PropertyEdit::Step>& steps, size_t depth = 1) const
            {
                if (parent)
                    parent->append(steps, depth + 1);
                else
                    steps.reserve(depth);
                steps.push_back({field, index, concrete ? concrete->getTypeName() : std::string {}});
            }
        };

        using Spec = Reflection::FieldDescriptor;

        struct Inspector
        {
            SceneHistory& history;
            GObjectID id;
            const std::string& component;
            Level& level;
            const EditorFileService& files;
            std::string& error;
            const PropertyWidgets* widgets;

            bool drawFields(const Reflection::TypeMeta& meta, void* instance, const PropertyPath* parent = nullptr);
            bool reflectedValue(const PropertyPath& path, const std::string& label, const char* type,
                                void* value, const Spec& spec);
        };

        template<class T>
        bool drawProperty(const char* label, T& value, const Spec& spec)
        {
            const std::string_view widget(spec.widget);
            if constexpr (std::is_same_v<T, Transform>)
                return editTransform(value);
            else if constexpr (std::is_same_v<T, bool>)
                return ImGui::Checkbox(label, &value);
            else if constexpr (std::is_same_v<T, Vector3>)
            {
                if (widget == "Color")
                    return ImGui::ColorEdit3(label, &value.x, ImGuiColorEditFlags_Float);
                const bool flux = widget == "RadiantFlux";
                return vectorField(label, value, flux ? 100.f : 0.f, spec.step > 0 ? spec.step : .025f, flux);
            }
            else
            {
                ImGui::TextUnformatted(label);
                ImGui::SetNextItemWidth(-1);
                if constexpr (std::is_same_v<T, std::string>)
                {
                    return ImGui::InputText("##value", &value);
                }
                else if constexpr (std::is_same_v<T, Vector2>)
                    return ImGui::DragFloat2("##value", value.ptr(), spec.step > 0 ? spec.step : .01f);
                else if constexpr (std::is_same_v<T, Vector4>)
                {
                    if (widget == "Color")
                        return ImGui::ColorEdit4("##value", value.ptr(), ImGuiColorEditFlags_Float);
                    return ImGui::DragFloat4("##value", value.ptr(), spec.step > 0 ? spec.step : .01f);
                }
                else if constexpr (std::is_same_v<T, float>)
                {
                    if (widget == "Slider" && spec.min && spec.max)
                    {
                        const float margin = spec.exclusive ? std::min(spec.step, (*spec.max - *spec.min) * .25f) : 0.f;
                        return ImGui::SliderFloat("##value", &value, *spec.min + margin, *spec.max - margin, "%.3f", ImGuiSliderFlags_AlwaysClamp);
                    }
                    const bool bounded = spec.min || spec.max;
                    return ImGui::DragFloat("##value", &value, spec.step > 0 ? spec.step : .01f,
                                            spec.min.value_or(bounded ? -FLT_MAX : 0.f),
                                            spec.max.value_or(bounded ? FLT_MAX : 0.f), "%.3f", ImGuiSliderFlags_AlwaysClamp);
                }
                else if constexpr (std::is_same_v<T, int>)
                {
                    if (*spec.options)
                    {
                        // The generator emits an ImGui-compatible double-NUL option list.
                        return ImGui::Combo("##value", &value, spec.options);
                    }
                    const int low = spec.min ? static_cast<int>(*spec.min) : INT_MIN;
                    const int high = spec.max ? static_cast<int>(*spec.max) : INT_MAX;
                    if (widget == "Slider" && spec.min && spec.max)
                        return ImGui::SliderInt("##value", &value, low, high, "%d", ImGuiSliderFlags_AlwaysClamp);
                    return ImGui::DragInt("##value", &value, spec.step > 0 ? spec.step : 1.f, low, high, "%d", ImGuiSliderFlags_AlwaysClamp);
                }
                else
                {
                    float xyzw[] = {value.x, value.y, value.z, value.w};
                    if (ImGui::DragFloat4("##value", xyzw, .01f, -1, 1, "%.2f"))
                    {
                        Quaternion edited(xyzw[3], xyzw[0], xyzw[1], xyzw[2]);
                        if (edited.length() > .0001f)
                        {
                            edited.normalise();
                            value = edited;
                            return true;
                        }
                    }
                    return false;
                }
            }
        }

        bool Inspector::reflectedValue(const PropertyPath& path, const std::string& label, const char* type,
                                       void* value, const Spec& spec)
        {
            if (!value)
                return false;
            bool changed = false;
            auto commit = [&](PropertyEdit::Value before, PropertyEdit::Value after) {
                PropertyEdit edit {component, {}, std::move(before), std::move(after)};
                if (edit.empty())
                    return;
                path.append(edit.path);
                if (edit.apply(level, id, true, error))
                {
                    history.record(history.target(id), label, ImGui::GetActiveID(), std::move(edit));
                    changed = true;
                }
            };
            const auto custom = widgets && *spec.widget ? widgets->find(spec.widget) : nullptr;
            if (std::string_view(type) == "Json" || std::string_view(type) == "json11::Json")
            {
                const auto& field = *static_cast<const Json*>(value);
                if (std::string_view(spec.widget) == "Rules")
                {
                    static const auto presets = BehaviorRegistry::instance().presets();
                    auto candidate = field;
                    if (editRules(label.c_str(), candidate, presets))
                        commit(field, std::move(candidate));
                }
                else if (custom)
                {
                    PropertyEdit::Value candidate = field;
                    if (custom(label.c_str(), candidate, spec))
                        commit(field, std::move(candidate));
                }
                else
                    ImGui::TextDisabled("%s (JSON)", label.c_str());
                return changed;
            }
            if (PropertyEdit::visit(type, value, [&](const auto& field) {
                    if (custom)
                    {
                        PropertyEdit::Value candidate = field;
                        if (custom(label.c_str(), candidate, spec))
                            commit(field, std::move(candidate));
                        return true;
                    }
                    if constexpr (std::is_same_v<std::decay_t<decltype(field)>, std::string>)
                    {
                        if (*spec.assetType)
                        {
                            ImGui::TextUnformatted(label.c_str());
                            ImGui::SetNextItemWidth(-1);
                            if (const auto* selected = drawAssetPicker(files.registry(), spec.assetType, field))
                                commit(field, *selected);
                            return true;
                        }
                    }
                    auto candidate = field;
                    if (drawProperty(label.c_str(), candidate, spec))
                        commit(field, std::move(candidate));
                    return true;
                }))
                return changed;
            const auto nested = Reflection::TypeMeta::newMetaFromName(type);
            if (nested.isValid() && ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth))
            {
                changed = drawFields(nested, value, &path);
                ImGui::TreePop();
            }
            else if (!nested.isValid())
            {
                ImGui::TextDisabled("%s", label.c_str());
                ImGui::SetItemTooltip("%s", type);
            }
            return changed;
        }

        bool Inspector::drawFields(const Reflection::TypeMeta& meta, void* instance, const PropertyPath* parent)
        {
            bool                            changed = false;
            Reflection::ReflectionInstance* bases   = nullptr;
            const int                       n       = meta.getBaseClassReflectionInstanceList(bases, instance);
            std::unique_ptr<Reflection::ReflectionInstance[]> owner(bases);
            for (int i = 0; i < n; ++i)
            {
                const PropertyPath path {parent, "", i, &bases[i].m_meta};
                changed |= drawFields(bases[i].m_meta, bases[i].m_instance, &path);
            }
            std::string_view category;
            for (const auto& field : meta.fields())
            {
                const auto& spec = field.descriptor();
                if (*spec.category && category != spec.category)
                    ImGui::SeparatorText(spec.category);
                category = spec.category;
                auto name = *spec.label ? std::string(spec.label) : propertyDisplayName(field.getFieldName());
                if (*spec.unit)
                    name += std::string(" (") + spec.unit + ")";
                ImGui::BeginDisabled(spec.readOnly);
                const auto type  = field.getFieldTypeName();
                const auto value = field.get(instance);
                PropertyPath path {parent, field.getFieldName()};
                ImGui::PushID(field.getFieldName());
                Reflection::ArrayAccessor array;
                if (field.isReflectionPtr())
                {
                    auto target = field.getPointee(instance);
                    if (!target.m_instance || !target.m_meta.isValid())
                        ImGui::TextDisabled("%s  (none)", name.c_str());
                    else if (ImGui::TreeNodeEx("##pointer",
                                               ImGuiTreeNodeFlags_SpanAvailWidth,
                                               "%s",
                                               target.m_meta.getTypeName().c_str()))
                    {
                        path.concrete = &target.m_meta;
                        changed |= drawFields(target.m_meta, target.m_instance, &path);
                        ImGui::TreePop();
                    }
                }
                else if (field.isArrayType() && Reflection::TypeMeta::newArrayAccessorFromName(type, array))
                {
                    const int count = array.getSize(value);
                    if (ImGui::TreeNodeEx("##list", ImGuiTreeNodeFlags_SpanAvailWidth, "%s  (%d)", name.c_str(), count))
                    {
                        const bool editable = array.editable() && std::string_view(spec.widget) == "List";
                        bool structuralChange = false;
                        auto modify = [&](auto action) {
                            auto before = array.snapshot(value);
                            auto rows = before.array_items();
                            action(rows);
                            PropertyEdit edit {component, {}, std::move(before), Json(std::move(rows))};
                            path.index = -1;
                            path.append(edit.path);
                            if (!edit.empty() && edit.apply(level, id, true, error))
                            {
                                history.record(history.target(id), name, 0, std::move(edit));
                                structuralChange = changed = true;
                            }
                        };
                        for (int i = 0; i < count; ++i)
                        {
                            ImGui::PushID(i);
                            path.index = i;
                            changed |= reflectedValue(
                                path, "[" + std::to_string(i) + "]", array.getElementTypeName(), array.get(i, value), spec);
                            if (editable)
                            {
                                if (i > 0)
                                {
                                    if (ImGui::SmallButton("Up"))
                                        modify([&](auto& rows) { std::swap(rows[i], rows[i - 1]); });
                                    ImGui::SameLine();
                                }
                                if (ImGui::SmallButton("Duplicate"))
                                    modify([&](auto& rows) { rows.insert(rows.begin() + i, Json(rows[i])); });
                                ImGui::SameLine();
                                if (ImGui::SmallButton("Remove"))
                                    modify([&](auto& rows) { rows.erase(rows.begin() + i); });
                            }
                            ImGui::PopID();
                            if (structuralChange)
                                break; // Re-resolve indices on the next frame after a structural change.
                        }
                        if (editable && *spec.assetType)
                        {
                            ImGui::TextDisabled("Add %s", spec.assetType);
                            if (const auto* selected = drawAssetPicker(files.registry(), spec.assetType, "", false))
                            {
                                const auto item = Reflection::TypeMeta::newMetaFromName(array.getElementTypeName());
                                for (const auto& member : item.fields())
                                {
                                    if (std::string_view(member.descriptor().assetType) != spec.assetType)
                                        continue;
                                    std::string key = member.getFieldName();
                                    if (key.compare(0, 2, "m_") == 0)
                                        key.erase(0, 2);
                                    modify([&](auto& rows) { rows.emplace_back(Json::object {{key, *selected}}); });
                                    break;
                                }
                            }
                        }
                        ImGui::TreePop();
                    }
                }
                else
                    changed |= reflectedValue(path, name, type, value, spec);
                ImGui::PopID();
                ImGui::EndDisabled();
            }
            return changed;
        }

    } // namespace

    bool drawComponentFields(GObject& object, const std::string& component, Level& level, SceneHistory& history,
                             const EditorFileService& files, std::string& error, const PropertyWidgets* widgets)
    {
        auto* instance = object.findComponent(component);
        if (!instance)
            return false;
        const auto meta = Reflection::TypeMeta::newMetaFromName(component);
        Inspector inspector {history, object.getID(), component, level, files, error, widgets};
        return inspector.drawFields(meta, dynamic_cast<void*>(instance));
    }
} // namespace Piccolo
