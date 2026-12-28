#include "editor/include/editor_input_manager.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_scene_manager.h"

#include "runtime/engine.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"

#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace Piccolo
{
    namespace
    {
        // ImGui can destroy a detached GLFW window while the scene is being re-docked.
        GLFWwindow* viewportWindow(ImGuiID id)
        {
            auto* viewport = id ? ImGui::FindViewportByID(id) : nullptr;
            return viewport ? static_cast<GLFWwindow*>(viewport->PlatformHandle) : nullptr;
        }
    } // namespace

    void EditorInputManager::setCameraSpeed(float speed)
    {
        if (std::isfinite(speed))
            m_camera_speed = std::clamp(speed, 0.1f, 100.f);
    }

    void EditorInputManager::releaseCamera()
    {
        if (!m_rotating_camera)
            return;

        m_rotating_camera = false;
        auto* window = viewportWindow(m_viewport_id);
        auto* main = g_editor_global_context.m_window_system;
        if (window && (window != main->getWindow() || !main->getFocusMode()))
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }

    void EditorInputManager::resetEditorCommand()
    {
        releaseCamera();
        m_viewport_id = 0;
        m_received_input = false;
        m_move_keys.fill(false);
        m_pending_pick.reset();
        m_drag_object = k_invalid_gobject_id;
    }

    void EditorInputManager::tick(float delta_time)
    {
        auto* window = viewportWindow(m_viewport_id);
        if (!g_is_editor_mode || !m_received_input || !window || !glfwGetWindowAttrib(window, GLFW_FOCUSED))
        {
            resetEditorCommand();
            return;
        }
        m_received_input = false;

        // Picking submits GPU work, so wait until the UI render pass has ended.
        if (m_pending_pick)
        {
            pickSceneObject(*m_pending_pick);
            m_pending_pick.reset();
        }

        const auto camera = g_editor_global_context.m_scene_manager->getEditorCamera();
        Vector3 direction = camera->forward() * (m_move_keys[0] - m_move_keys[1]) +
                            camera->right() * (m_move_keys[2] - m_move_keys[3]) +
                            Vector3::UNIT_Z * (m_move_keys[4] - m_move_keys[5]);
        if (!direction.isZeroLength())
            camera->move(direction.normalisedCopy() * (m_camera_speed * std::clamp(delta_time, 0.f, 0.1f)));
    }

    void EditorInputManager::handleSceneInput(Vector2 mouse, bool hovered)
    {
        const auto& io = ImGui::GetIO();
        const auto* viewport = ImGui::GetWindowViewport();
        if (viewport->ID != m_viewport_id)
            resetEditorCommand();

        auto* window = static_cast<GLFWwindow*>(viewport->PlatformHandle);
        if (!g_is_editor_mode || !window || !glfwGetWindowAttrib(window, GLFW_FOCUSED) ||
            io.WantTextInput || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) ||
            m_engine_window_size.x <= 0.f || m_engine_window_size.y <= 0.f)
        {
            resetEditorCommand();
            return;
        }

        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
            releaseCamera();
        auto* scene = g_editor_global_context.m_scene_manager;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || scene->getSelectedObjectID() != m_drag_object ||
            scene->getEditorAxisMode() != m_drag_mode)
            m_drag_object = k_invalid_gobject_id;

        // A scene drag may own ImGui's window move ID. All other active widgets
        // (including a text field in another viewport) take priority over the scene.
        const bool dragging = m_drag_object != k_invalid_gobject_id;
        if ((!hovered && !m_rotating_camera) || (!dragging && ImGui::IsAnyItemActive()))
        {
            resetEditorCommand();
            return;
        }

        m_viewport_id = viewport->ID;
        m_received_input = true;

        // Only a fresh press in the scene starts motion. Holding a key after
        // leaving a search box or releasing a shortcut modifier must not move it.
        constexpr ImGuiKey keys[] = {ImGuiKey_W, ImGuiKey_S, ImGuiKey_D, ImGuiKey_A, ImGuiKey_Q, ImGuiKey_E};
        const bool allow_movement = !io.WantCaptureKeyboard && !io.KeyCtrl && !io.KeySuper && !io.KeyAlt && !dragging;
        for (size_t i = 0; i < m_move_keys.size(); ++i)
            m_move_keys[i] = allow_movement && ImGui::IsKeyDown(keys[i]) &&
                             (m_move_keys[i] || ImGui::IsKeyPressed(keys[i], false));

        const auto camera = scene->getEditorCamera();
        if (!dragging && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        {
            m_rotating_camera = true;
            glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }
        else if (m_rotating_camera)
        {
            const float speed = 180.f / std::max(m_engine_window_size.x, m_engine_window_size.y);
            camera->rotate(Vector2(io.MouseDelta.y, io.MouseDelta.x) * speed);
        }
        else if (dragging)
        {
            if (io.MouseDelta.x != 0.f || io.MouseDelta.y != 0.f)
                scene->moveEntity(mouse.x, mouse.y, mouse.x - io.MouseDelta.x, mouse.y - io.MouseDelta.y,
                                  Vector2::ZERO, m_engine_window_size, m_drag_axis, scene->getSelectedObjectMatrix());
        }
        else if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            const Vector2 uv = mouse / m_engine_window_size;
            const auto selected = scene->getSelectedObjectID();
            const size_t axis = selected == k_invalid_gobject_id ? 3 : scene->updateCursorOnAxis(uv, m_engine_window_size);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                if (axis < 3)
                {
                    m_drag_object = selected;
                    m_drag_axis = axis;
                    m_drag_mode = scene->getEditorAxisMode();
                }
                else
                    m_pending_pick = uv;
            }
        }

        if (!dragging && io.MouseWheel != 0.f)
        {
            if (m_rotating_camera)
                setCameraSpeed(m_camera_speed * std::pow(1.2f, std::clamp(io.MouseWheel, -8.f, 8.f)));
            else
                camera->zoom(io.MouseWheel * 2.f);
        }
    }

    void EditorInputManager::pickSceneObject(Vector2 uv)
    {
        if (g_runtime_global_context.m_world_manager->getCurrentActiveLevel().expired())
            return;
        const auto mesh = g_editor_global_context.m_scene_manager->getGuidOfPickedMesh(uv);
        const auto object = g_editor_global_context.m_render_system->getGObjectIDByMeshID(mesh);
        g_editor_global_context.m_scene_manager->onGObjectSelected(object);
    }
} // namespace Piccolo
