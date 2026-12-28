#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "editor/include/component_edit.h"
#include "editor/include/property_panel.h"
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
#include <imgui_internal.h>

namespace Piccolo
{
    using namespace EditorWidgets;

    namespace
    {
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
            const auto& focus = registry[EditorRegistry::Focus];
            summaryRow(ImGui::GetKeyChordName(focus.key), focus.label);
            ImGui::EndTable();
        }
    }

    void EditorUI::drawObjectDetails(GObject& object)
    {
        auto* scene      = g_editor_global_context.m_scene_manager;
        auto  components = object.getComponents();
        const auto active = level();
        if (!active)
            return;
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
        if (auto* editor = registry.find("object"); editor && editor->supports(object))
        {
            if (ImGui::GetContentRegionAvail().x > 225.f) ImGui::SameLine();
            if (ImGui::Button("Edit prefab")) editor->openAsset(object.getDefinition());
            ImGui::SetItemTooltip("Edit the source template or apply selected instance overrides");
        }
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
            const auto title     = propertyDisplayName(type);
            ImGui::PushID(type.c_str());
            if (ImGui::CollapsingHeader(title.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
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
                    std::string error;
                    if (drawComponentFields(object, type, *active, m_history, m_files, error, &propertyWidgets))
                        notify(title + " updated");
                    else if (!error.empty())
                        notify(std::move(error), true);
                }
                ImGui::EndDisabled();
                ImGui::Spacing();
            }
            ImGui::PopID();
        }
        if (g_is_editor_mode)
        {
            std::string message;
            drawComponentEdits(object, *active, m_history, message, m_files.componentPresets());
            if (!message.empty())
                notify(std::move(message));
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
