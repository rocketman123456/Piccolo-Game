#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "editor/include/property_edit.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <imgui_internal.h>
#include <string_view>

namespace Piccolo
{
    using namespace EditorWidgets;

    namespace
    {
        std::string displayName(std::string name)
        {
            if (name.compare(0, 2, "m_") == 0)
                name.erase(0, 2);
            if (name.size() > 9 && name.compare(name.size() - 9, 9, "Component") == 0)
                name.erase(name.size() - 9);
            std::replace(name.begin(), name.end(), '_', ' ');
            if (!name.empty())
                name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
            return name;
        }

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

        struct Inspector
        {
            SceneHistory&      history;
            GObjectID          id;
            const std::string& component;

            bool drawFields(const Reflection::TypeMeta& meta, void* instance, const PropertyPath* parent = nullptr);
            bool reflectedValue(const PropertyPath& path, const std::string& label, const char* type,
                                void* value, bool flux = false);
        };

        template<class T>
        bool drawProperty(const char* label, T& value, bool flux)
        {
            if constexpr (std::is_same_v<T, Transform>)
                return editTransform(value);
            else if constexpr (std::is_same_v<T, bool>)
                return ImGui::Checkbox(label, &value);
            else if constexpr (std::is_same_v<T, Vector3>)
                return flux ? vectorField(label, value, 100.f, .5f, true) : vectorField(label, value, 0, .025f);
            else
            {
                ImGui::TextUnformatted(label);
                ImGui::SetNextItemWidth(-1);
                if constexpr (std::is_same_v<T, float>)
                    return ImGui::DragFloat("##value", &value, .01f);
                else if constexpr (std::is_same_v<T, int>)
                    return ImGui::DragInt("##value", &value);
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
                                       void* value, bool flux)
        {
            if (!value)
                return false;
            bool changed = false;
            if (PropertyEdit::visit(type, value, [&](auto& field) {
                    const auto before = field;
                    if (drawProperty(label.c_str(), field, flux))
                    {
                        PropertyEdit edit {component, {}, before, field};
                        if (!edit.empty())
                        {
                            path.append(edit.path);
                            history.record(history.target(id), label, ImGui::GetActiveID(), std::move(edit));
                            changed = true;
                        }
                    }
                    return true;
                }))
                return changed;
            if (std::string_view(type) == "std::string")
            {
                ImGui::TextDisabled("%s", label.c_str());
                ImGui::TextWrapped("%s", static_cast<std::string*>(value)->c_str());
            }
            else
            {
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
            for (const auto& field : meta.fields())
            {
                const auto name  = displayName(field.getFieldName());
                const auto type  = field.getFieldTypeName();
                const auto value = field.get(instance);
                PropertyPath path {parent, field.getFieldName()};
                ImGui::PushID(field.getFieldName());
                Reflection::ArrayAccessor array;
                if (std::string_view(field.getFieldName()) == "m_flux" && meta.getTypeName() == "PointLightComponent")
                    changed |= reflectedValue(path, "Radiant flux (W)", type, value, true);
                else if (field.isReflectionPtr())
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
                        for (int i = 0; i < count; ++i)
                        {
                            ImGui::PushID(i);
                            path.index = i;
                            changed |= reflectedValue(
                                path, "[" + std::to_string(i) + "]", array.getElementTypeName(), array.get(i, value));
                            ImGui::PopID();
                        }
                        ImGui::TreePop();
                    }
                }
                else
                    changed |= reflectedValue(path, name, type, value);
                ImGui::PopID();
            }
            return changed;
        }

        void summaryRow(const char* name, const std::string& value)
        {
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", name);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", value.c_str());
        }

        bool cameraSlider(const char* label, float& value, float minimum, float maximum, float step,
                          const char* format, ImGuiSliderFlags flags = 0)
        {
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            const float field = ImGui::CalcTextSize("100.0 units/s").x + 2 * ImGui::GetStyle().FramePadding.x;
            const float track = ImGui::GetContentRegionAvail().x - field - ImGui::GetStyle().ItemSpacing.x;
            bool changed = false;
            if (track >= 4 * ImGui::GetFontSize())
            {
                ImGui::SetNextItemWidth(track);
                changed = ImGui::SliderFloat("##track", &value, minimum, maximum, "",
                                             flags | ImGuiSliderFlags_NoInput | ImGuiSliderFlags_NoRoundToFormat);
                ImGui::SameLine();
            }
            ImGui::SetNextItemWidth(-1);
            changed |= ImGui::DragFloat("##value", &value, step, minimum, maximum, format, ImGuiSliderFlags_AlwaysClamp);
            ImGui::PopID();
            return changed;
        }

        template<typename T>
        std::string countComponents(const Level& level)
        {
            auto view = level.registry().view<const T>();
            return std::to_string(std::distance(view.begin(), view.end()));
        }
    } // namespace

    void EditorUI::drawLevelDetails(const Level& level)
    {
        auto* input  = g_editor_global_context.m_input_manager;
        auto  camera = g_editor_global_context.m_scene_manager->getEditorCamera();
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "ACTIVE LEVEL");
        ImGui::TextWrapped("%s", level.getLevelResUrl().c_str());
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Scene overview", ImGuiTreeNodeFlags_DefaultOpen) &&
            ImGui::BeginTable("##summary", 2))
        {
            ImGui::TableSetupColumn("##label", ImGuiTableColumnFlags_WidthStretch, 2);
            ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch, 1);
            summaryRow("Entities", std::to_string(level.getObjectIDs().size()));
            summaryRow("Meshes", countComponents<MeshComponent>(level));
            summaryRow("Point lights", countComponents<PointLightComponent>(level));
            summaryRow("Rigid bodies", countComponents<RigidBodyComponent>(level));
            summaryRow("Animations", countComponents<AnimationComponent>(level));
            summaryRow("Interactions", std::to_string(level.interactions().size()));
            ImGui::EndTable();
        }
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Editor camera", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::BeginDisabled(!g_is_editor_mode);
            float speed = input->getCameraSpeed(), fov = camera->getFOV().x;
            if (cameraSlider("Move speed", speed, .1f, 100.f, .1f, "%.1f units/s", ImGuiSliderFlags_Logarithmic))
                input->setCameraSpeed(speed);
            if (cameraSlider("Field of view", fov, RenderCamera::MIN_FOV, RenderCamera::MAX_FOV, 1.f, "%.0f deg"))
                camera->setFOVx(fov);
            ImGui::EndDisabled();
        }
        ImGui::Spacing();
        ImGui::Checkbox("Show interaction points", &m_show_triggers);
        ImGui::Spacing();
        if (ImGui::CollapsingHeader("Navigation", ImGuiTreeNodeFlags_DefaultOpen) && ImGui::BeginTable("##keys", 2))
        {
            summaryRow("W A S D", "Move");
            summaryRow("Q / E", "Up / Down");
            summaryRow("Right drag", "Look around");
            summaryRow("Scroll", "Zoom");
            summaryRow("F", "Frame selection");
            ImGui::EndTable();
        }
    }

    void EditorUI::drawObjectDetails(GObject& object)
    {
        auto* scene      = g_editor_global_context.m_scene_manager;
        auto  components = object.getComponents();
        ImGui::PushID(static_cast<int>(object.getID()));
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "%s", object.getName().c_str());
        ImGui::TextDisabled("Entity %zu    /    %zu components", object.getID(), components.size());
        ImGui::TextWrapped("%s", object.getDefinition().c_str());
        ImGui::BeginDisabled(!g_is_editor_mode);
        if (ImGui::Button("Frame"))
            scene->focusSelection();
        ImGui::SameLine();
        if (ImGui::Button("Delete"))
            requestDelete();
        ImGui::EndDisabled();
        ImGui::Spacing();

        if (auto* animation = object.tryGetComponent(AnimationComponent))
        {
            ImGui::PushID("AnimationComponent");
            if (ImGui::CollapsingHeader("Animation", ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::BeginDisabled(!g_is_editor_mode);
                drawAnimation(*animation);
                ImGui::EndDisabled();
                ImGui::Spacing();
            }
            ImGui::PopID();
        }
        for (const auto& component : components)
        {
            const auto type      = component.getTypeName();
            if (type == "AnimationComponent")
                continue;
            const bool transform = type == "TransformComponent";
            const bool light     = type == "PointLightComponent";
            const auto title     = light ? "Point light" : displayName(type);
            ImGui::PushID(type.c_str());
            if (ImGui::CollapsingHeader(title.c_str(), transform || light ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            {
                ImGui::BeginDisabled(!g_is_editor_mode);
                if (transform)
                {
                    const auto* pose   = object.tryGetComponent(TransformComponent);
                    Transform   edited = g_is_editor_mode ? pose->getAuthoredTransform() : pose->getTransformConst();
                    if (editTransform(edited))
                        scene->applyTransform(edited);
                }
                else
                {
                    auto meta = Reflection::TypeMeta::newMetaFromName(type);
                    if (meta.fields().empty())
                        ImGui::TextDisabled("No editable properties");
                    Inspector inspector {m_history, object.getID(), type};
                    if (inspector.drawFields(meta, component.getPtr()))
                    {
                        notify(light ? "Point light updated" :
                                       "Component changed. Save and reload to rebuild resources.");
                    }
                }
                ImGui::EndDisabled();
                ImGui::Spacing();
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }

    void EditorUI::drawInspector()
    {
        if (!m_show_inspector)
            return;
        if (ImGui::Begin("Inspector", &m_show_inspector))
        {
            auto* scene = g_editor_global_context.m_scene_manager;
            if (auto object = scene->getSelectedGObject().lock())
                drawObjectDetails(*object);
            else if (auto active = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock())
                drawLevelDetails(*active);
            else
                ImGui::TextDisabled("No active level");
        }
        ImGui::End();
    }
} // namespace Piccolo
