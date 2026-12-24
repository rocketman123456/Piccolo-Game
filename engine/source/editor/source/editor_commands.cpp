#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/engine.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/window_system.h"

#include <utility>

namespace Piccolo
{
    using namespace EditorWidgets;

    void EditorUI::resetInputCommands()
    {
        g_editor_global_context.m_input_manager->resetEditorCommand();
        g_runtime_global_context.m_input_system->resetGameCommand();
    }

    bool EditorUI::canClose()
    {
        if (m_story_editor.modified())
        {
            if (!g_is_editor_mode)
                togglePlay();
            m_story_editor.focusDraft();
            window()->cancelClose();
            notify("剧情草稿尚未保存，请先保存或放弃修改。", true);
            return false;
        }
        if (assetTool && assetTool->dirty())
        {
            if (!g_is_editor_mode)
                togglePlay();
            assetTool->focusDraft();
            window()->cancelClose();
            return false;
        }
        if (m_exit_confirmed || !modified())
            return true;
        window()->cancelClose();
        if (m_confirm == Confirm::None)
            m_confirm = Confirm::Exit;
        return false;
    }

    void EditorUI::requestLevel(const std::string& url)
    {
        const auto active = level();
        if (!g_is_editor_mode || m_load_pending || url.empty() || (active && url == active->getLevelResUrl()))
            return;
        m_history.finish();
        m_target_level = url;
        if (modified())
            m_confirm = Confirm::SwitchLevel;
        else
            m_load_pending = true;
    }

    void EditorUI::loadPendingLevel()
    {
        // Only commit between frames. The current frame may still refer to
        // components, selection handles, and descriptor sets from the old level.
        m_load_pending = false;
        const auto target = std::exchange(m_target_level, {});
        auto& world = *g_runtime_global_context.m_world_manager;
        if (!g_is_editor_mode)
            return;
        const bool success = target.empty() ? world.reloadCurrentLevel() :
                                              world.switchLevel(target, m_files.renderingProfileForLevel(target));
        if (!success)
        {
            notify(target.empty() ? "Reload failed. Current scene retained." :
                                    "Could not open " + levelName(target) + ". Current scene retained.", true);
            return;
        }

        resetInputCommands();
        scene()->onGObjectSelected(k_invalid_gobject_id);
        m_last_selection = k_invalid_gobject_id;
        m_object_search[0] = 0;
        m_animated_only = false;
        m_history = {};
        if (!target.empty())
        {
            m_show_scene = m_focus_scene = true;
            m_selected_path = target;
            scene()->getEditorCamera()->setCurrentCameraType(RenderCameraType::Editor);
        }
        notify(target.empty() ? "Level reloaded" : "Opened " + levelName(target));
    }

    bool EditorUI::save(bool publish)
    {
        if (!g_is_editor_mode || m_smoke)
            return false;
        std::string root;
#ifdef PICCOLO_GAME_SOURCE
        if (publish)
            root = PICCOLO_GAME_SOURCE;
#endif
        if (!g_runtime_global_context.m_world_manager->saveCurrentLevel(root))
        {
            const auto active = level();
            notify(active && !active->getSaveError().empty() ? active->getSaveError() :
                                                               "Save failed. Check the engine log.", true);
            return false;
        }
        m_history.markSaved();
        notify(publish ? "Saved to project and runtime" : "Saved to runtime only. A rebuild can overwrite this copy.");
        return true;
    }

    void EditorUI::togglePlay()
    {
        auto active = level();
        if (!active || m_load_pending)
            return;
        m_history.finish();
        resetInputCommands();
        auto camera = scene()->getEditorCamera();
        if (g_is_editor_mode)
        {
            m_edit_camera_position = camera->position();
            m_edit_fov             = camera->getFOV().x;
            m_show_scene           = true;
            g_is_editor_mode       = false;
            if (!m_smoke)
            {
                glfwFocusWindow(window()->getWindow());
                window()->setFocusMode(true);
            }
        }
        else
        {
            window()->setFocusMode(false);
            g_is_editor_mode = true;
            camera->setCurrentCameraType(RenderCameraType::Editor);
            camera->move(m_edit_camera_position - camera->position());
            camera->setFOVx(m_edit_fov);
        }
        scene()->setAxisHidden(false);
    }

    void EditorUI::requestDelete()
    {
        auto       active = level();
        const auto id     = scene()->getSelectedObjectID();
        if (!active || !g_is_editor_mode || id == k_invalid_gobject_id)
            return;
        if (active->canDeleteGObject(id))
            m_confirm = Confirm::Delete;
        else
            notify("This object is the player or an interaction target.", true);
    }

    bool EditorUI::replay(bool redo)
    {
        const auto active = level();
        const auto* edit = m_history.next(redo);
        if (!active || !edit || !g_is_editor_mode || m_load_pending || m_confirm != Confirm::None)
            return false;
        std::string message = (redo ? "Redid " : "Undid ") + edit->label;
        std::string error;
        GObjectID id;
        if (!m_history.replay(*active, redo, id, error))
        {
            notify(error, true);
            return false;
        }
        scene()->onGObjectSelected(id);
        scene()->drawSelectedEntityAxis();
        notify(std::move(message));
        return true;
    }

    void EditorUI::drawHistory()
    {
        if (!m_show_history)
            return;
        ImGui::SetNextWindowSize({310, 360}, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Scene History", &m_show_history))
        {
            ImGui::BeginDisabled(!g_is_editor_mode || m_load_pending || m_confirm != Confirm::None);
            if (const auto destination = drawHistoryEntries(m_history))
            {
                m_history.finish();
                while (*destination != m_history.cursor())
                    if (!replay(*destination > m_history.cursor()))
                        break;
            }
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    void EditorUI::handleShortcuts()
    {
        const auto& io = ImGui::GetIO();
        if (io.WantTextInput || ImGui::IsAnyItemActive() || ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))
            return;
        if (ImGui::IsKeyPressed(ImGuiKey_F5, false) ||
            (!g_is_editor_mode && ImGui::IsKeyPressed(ImGuiKey_Escape, false)))
        {
            togglePlay();
            return;
        }
        if (!g_is_editor_mode || m_story_editor.focused() || (assetTool && assetTool->focused()) || m_load_pending)
            return;
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
            m_open_picker = true;
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
            save(false);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Z))
            replay(false);
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z))
            replay(true);
        if (io.KeyMods != 0)
            return;
        if (ImGui::IsKeyPressed(ImGuiKey_T, false))
            scene()->setEditorAxisMode(EditorAxisMode::TranslateMode);
        if (ImGui::IsKeyPressed(ImGuiKey_R, false))
            scene()->setEditorAxisMode(EditorAxisMode::RotateMode);
        if (ImGui::IsKeyPressed(ImGuiKey_C, false))
            scene()->setEditorAxisMode(EditorAxisMode::ScaleMode);
        if (ImGui::IsKeyPressed(ImGuiKey_F, false))
            scene()->focusSelection();
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
            scene()->onGObjectSelected(k_invalid_gobject_id);
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false))
            requestDelete();
    }

    void EditorUI::drawConfirmation()
    {
        if (m_confirm == Confirm::None)
            return;
        const bool switching = m_confirm == Confirm::SwitchLevel;
        const char* title = m_confirm == Confirm::Delete ? "Delete object?" :
                            switching ? "Unsaved changes" : "Discard unsaved changes?";
        if (!ImGui::IsPopupOpen(title))
            ImGui::OpenPopup(title);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
        if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            const bool deleting = m_confirm == Confirm::Delete;
            auto       selected = scene()->getSelectedGObject().lock();
            ImGui::PushTextWrapPos(360);
            if (deleting && selected)
                ImGui::Text("Remove %s?", selected->getName().c_str());
            else if (switching)
                ImGui::Text("Save the current level to the runtime folder before opening %s?",
                            m_target_level.c_str());
            else
                ImGui::TextUnformatted("Changes made since the last save will be lost.");
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            if (ImGui::Button("Cancel", {120, 0}) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                m_target_level.clear();
                m_confirm = Confirm::None;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemDefaultFocus();
            ImGui::SameLine();
            if (ImGui::Button(deleting ? "Delete" : "Discard", {120, 0}))
            {
                if (m_confirm == Confirm::Delete && selected)
                {
                    auto id = selected->getID();
                    auto target = m_history.target(id);
                    std::string error;
                    const auto active = level();
                    auto edit = ObjectEdit::capture(*active, id, false, error);
                    if (edit && edit->apply(*active, id, true, error))
                    {
                        *target = id;
                        m_history.record(target, "Delete " + selected->getName(), 0, std::move(*edit));
                        scene()->onGObjectSelected(k_invalid_gobject_id);
                        notify("Object deleted");
                    }
                    else
                        notify(error, true);
                }
                else if (m_confirm == Confirm::Reload || m_confirm == Confirm::SwitchLevel)
                    m_load_pending = true;
                else if (m_confirm == Confirm::Exit)
                {
                    m_exit_confirmed = true;
                    glfwSetWindowShouldClose(window()->getWindow(), true);
                }
                m_confirm = Confirm::None;
                ImGui::CloseCurrentPopup();
            }
            if (switching)
            {
                ImGui::SameLine();
                if (ImGui::Button("Save and open", {140, 0}) && save(false))
                {
                    m_load_pending = true;
                    m_confirm = Confirm::None;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SetItemTooltip("Save to the runtime copy. Use File to publish changes to the project.");
            }
            ImGui::EndPopup();
        }
    }
} // namespace Piccolo
