#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_debug_config.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/ui/ui_font.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <algorithm>
#include <fstream>
#include <utility>
#include <imgui_internal.h>
#include <stb_image.h>

namespace Piccolo
{
    using namespace EditorWidgets;
    namespace
    {
        auto  level() { return g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock(); }
        auto* scene() { return g_editor_global_context.m_scene_manager; }
        auto* window() { return g_editor_global_context.m_window_system; }

        void loadLayout(const std::string& path)
        {
            std::ifstream file(path);
            if (!file)
                file.open("imgui.ini");
            if (!file)
                return;
            std::string ini((std::istreambuf_iterator<char>(file)), {});
            // Migrate the existing dock IDs while leaving custom splits and detached panels in place.
            for (const auto& [old_name, name] : {std::pair {"World Objects", "Hierarchy"},
                                                 {"Components Details", "Inspector"},
                                                 {"Game Engine", "Scene"},
                                                 {"File Content", "Assets"}})
            {
                const std::string section = std::string("[Window][") + old_name + "]";
                auto              pos     = ini.find(section);
                if (pos != std::string::npos)
                    ini.replace(pos, section.size(), std::string("[Window][") + name + "]");
            }
            ImGui::LoadIniSettingsFromMemory(ini.c_str(), ini.size());
        }
    } // namespace

    void EditorUI::initialize(WindowUIInitInfo init_info)
    {
        auto config = g_runtime_global_context.m_config_manager;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        theme();
        auto& io = ImGui::GetIO();
        io.ConfigFlags |=
            ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable | ImGuiConfigFlags_NoMouseCursorChange;
        // Screen captures and scripted keyboard actions must not depend on the desktop cursor.
        if (m_smoke)
            io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
        io.ConfigDockingAlwaysTabBar         = true;
        io.ConfigWindowsMoveFromTitleBarOnly = true;
        m_ini_path     = (config->getRootFolder() / "imgui.ini").lexically_normal().generic_string();
        io.IniFilename = m_smoke ? nullptr : m_ini_path.c_str();
        if (!m_smoke)
            loadLayout(m_ini_path);

        loadUIFont(*config, 15.f);
        GLFWimage  icons[2] {};
        const auto load_icon = [](GLFWimage& image, const std::filesystem::path& path) {
            image.pixels = stbi_load(path.string().c_str(), &image.width, &image.height, nullptr, 4);
        };
        load_icon(icons[0], config->getEditorBigIconPath());
        load_icon(icons[1], config->getEditorSmallIconPath());
        if (icons[0].pixels && icons[1].pixels)
            glfwSetWindowIcon(init_info.window_system->getWindow(), 2, icons);
        for (auto& image : icons)
            stbi_image_free(image.pixels);
        init_info.render_system->initializeUIRenderBackend(this);
        scene()->onTransformEdited = [this](GObjectID id, const Transform& before, const Transform& after) {
            const char* label = before.m_position != after.m_position ? "Move" :
                                before.m_rotation != after.m_rotation ? "Rotate" : "Scale";
            const auto gesture = ImGui::GetActiveID();
            m_history.record(m_history.target(id), label, gesture ? gesture : ~0u, TransformEdit {before, after});
        };
    }

    void EditorUI::notify(std::string message, bool error)
    {
        m_status       = std::move(message);
        m_error        = error;
        m_status_until = ImGui::GetTime() + (error ? 8.0 : 4.0);
    }

    bool EditorUI::canClose()
    {
        if (m_exit_confirmed || !modified())
            return true;
        window()->cancelClose();
        if (m_confirm == Confirm::None)
            m_confirm = Confirm::Exit;
        return false;
    }

    void EditorUI::beforeTick()
    {
        if (m_smoke)
        {
            // Resize between frames, outside Vulkan command recording and ImGui callbacks.
            auto* handle = window()->getWindow();
            auto* render = g_editor_global_context.m_render_system;
            if (m_smoke_frame == 7 || m_smoke_frame == 24)
            {
                // Pick between frames, like EditorInputManager. A sky pixel is a valid miss.
                const auto mesh = render->getGuidOfPickedMesh({.5f, .7f});
                m_smoke_passed &= mesh == 0 || render->getGObjectIDByMeshID(mesh) != k_invalid_gobject_id;
                m_smoke_passed &= render->getGuidOfPickedMesh({-1.f, 0.f}) == 0;
            }
            if (m_smoke_frame == 35)
                render->setRenderPipelineType(RENDER_PIPELINE_TYPE::FORWARD_PIPELINE);
            if (m_smoke_frame == 39)
                render->setRenderPipelineType(RENDER_PIPELINE_TYPE::DEFERRED_PIPELINE);
            // One unshadowed reference between two shadowed frames in each path.
            if (m_smoke_frame >= 35 && m_smoke_frame <= 41)
                render->setDirectionalShadowsEnabled(m_smoke_frame != 37 && m_smoke_frame != 40);
            if (m_smoke_frame == 20)
            {
                glfwGetWindowSize(handle, &m_smoke_width, &m_smoke_height);
                glfwSetWindowSize(handle, 1040, 660);
            }
            if (m_smoke_frame == 27)
                glfwSetWindowSize(handle, m_smoke_width, m_smoke_height);
            // Exercise close without a UI frame, after all screenshot captures.
            if (m_smoke_frame == 42 && m_smoke_target.empty())
            {
                // A skipped render leaves the smoke frame unchanged. On the next tick
                // wait for the editor's restore request instead of minimizing again.
                const bool minimize = !modified();
                if (minimize)
                {
                    smokeEdit();
                    glfwIconifyWindow(handle);
                }
                const double deadline = glfwGetTime() + 2.0;
                while (glfwGetWindowAttrib(handle, GLFW_ICONIFIED) != minimize && glfwGetTime() < deadline)
                    glfwWaitEventsTimeout(.02);
                if (glfwGetWindowAttrib(handle, GLFW_ICONIFIED) != minimize)
                {
                    m_smoke_passed = false;
                    m_exit_confirmed = true;
                }
                if (minimize || m_exit_confirmed)
                    glfwSetWindowShouldClose(handle, GLFW_TRUE);
            }
        }
        if (m_load_pending)
            loadPendingLevel();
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

        g_editor_global_context.m_input_manager->resetEditorCommand();
        g_runtime_global_context.m_input_system->resetGameCommand();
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
        g_editor_global_context.m_input_manager->resetEditorCommand();
        g_runtime_global_context.m_input_system->resetGameCommand();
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
        if (!g_is_editor_mode)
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

    void EditorUI::drawMenuBar()
    {
        const auto  active  = level();
        const bool  editing = active && g_is_editor_mode;
        auto&       debug   = *g_runtime_global_context.m_render_debug_config;
        const float width   = ImGui::GetWindowWidth();
        if (!ImGui::BeginMenuBar())
            return;
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 5.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8, 5});
        if (width > 720)
        {
            auto pos = ImGui::GetCursorScreenPos();
            icon(Icon::Cube, {pos.x + 12, pos.y + ImGui::GetFrameHeight() * .5f}, 9, accent);
            ImGui::Dummy({25, 1});
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "PICCOLO");
            ImGui::Dummy({7, 1});
        }
#ifdef __APPLE__
        constexpr const char* open_key = "Cmd+O";
        constexpr const char* save_key = "Cmd+S";
        constexpr const char* undo_key = "Cmd+Z";
        constexpr const char* redo_key = "Cmd+Shift+Z";
#else
        constexpr const char* open_key = "Ctrl+O";
        constexpr const char* save_key = "Ctrl+S";
        constexpr const char* undo_key = "Ctrl+Z";
        constexpr const char* redo_key = "Ctrl+Shift+Z";
#endif
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Open Level...", open_key, false, g_is_editor_mode))
                m_open_picker = true;
            ImGui::Separator();
            if (ImGui::MenuItem("Save Current Level", save_key, false, editing))
                save(false);
#ifdef PICCOLO_GAME_SOURCE
            if (ImGui::MenuItem("Save Level to Project and Publish", nullptr, false, editing))
                save(true);
#endif
            if (ImGui::MenuItem("Reload Current Level", nullptr, false, editing))
            {
                if (modified())
                    m_confirm = Confirm::Reload;
                else
                    m_load_pending = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit"))
            {
                if (modified())
                    m_confirm = Confirm::Exit;
                else
                    glfwSetWindowShouldClose(window()->getWindow(), true);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit"))
        {
            for (bool redo : {false, true})
            {
                const auto* edit = m_history.next(redo);
                std::string label = redo ? "Redo" : "Undo";
                if (edit)
                    label += " " + edit->label;
                if (ImGui::MenuItem(label.c_str(), redo ? redo_key : undo_key, false, editing && edit))
                    replay(redo);
            }
            ImGui::Separator();
            const bool selected = editing && !scene()->getSelectedGObject().expired();
            if (ImGui::MenuItem("Frame selection", "F", false, selected))
                scene()->focusSelection();
            if (ImGui::MenuItem("Delete object", "Del", false, selected))
                requestDelete();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window"))
        {
            ImGui::MenuItem("Hierarchy", nullptr, &m_show_hierarchy);
            ImGui::MenuItem("Scene History", nullptr, &m_show_history);
            ImGui::MenuItem("Scene", nullptr, &m_show_scene, g_is_editor_mode);
            ImGui::MenuItem("Inspector", nullptr, &m_show_inspector);
            ImGui::MenuItem("Assets", nullptr, &m_show_assets);
            ImGui::Separator();
            if (ImGui::MenuItem("Wide viewport"))
                m_layout = Layout::Wide;
            if (ImGui::MenuItem("Reset layout"))
                m_layout = Layout::Default;
            if (ImGui::MenuItem("Save layout", nullptr, false, !m_smoke))
            {
                ImGui::SaveIniSettingsToDisk(m_ini_path.c_str());
                notify("Layout saved");
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Debug"))
        {
            auto* render = g_editor_global_context.m_render_system;
            bool shadows = render->directionalShadowsEnabled();
            if (ImGui::MenuItem("Directional shadows", nullptr, &shadows))
                render->setDirectionalShadowsEnabled(shadows);
            bool point_shadows = render->pointShadowsEnabled();
            if (ImGui::MenuItem("Point light shadows", nullptr, &point_shadows))
                render->setPointShadowsEnabled(point_shadows);
            const auto lights = render->pointLightStats();
            ImGui::TextDisabled("%zu visible point lights", lights.visible);
            ImGui::TextDisabled("%zu / %zu shadows, %zu redrawn", lights.allocated, lights.requested, lights.redrawn);
            if (lights.visible && !lights.clustered)
                ImGui::TextDisabled("Full light list in use");
            ImGui::Separator();
            ImGui::TextDisabled("During play");
            ImGui::MenuItem("Skeleton", nullptr, &debug.animation.show_skeleton);
            ImGui::MenuItem("Bone names", nullptr, &debug.animation.show_bone_name);
            ImGui::MenuItem("Bounding boxes", nullptr, &debug.gameObject.show_bounding_box);
            ImGui::MenuItem("Camera information", nullptr, &debug.camera.show_runtime_info);
            ImGui::EndMenu();
        }
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), width * .5f - 42));
        ImGui::BeginDisabled(!active);
        if (g_is_editor_mode ? tool(Icon::Play, "Play", "Play level  (F5)") :
                               tool(Icon::Stop, "Stop", "Stop  (Esc / F5)"))
            togglePlay();
        ImGui::EndDisabled();
        if (width > 690)
        {
            const std::string name = active ? levelName(active->getLevelResUrl()) + (modified() ? "  *" : "") :
                                              "Open Level";
            const float available = width - ImGui::GetCursorPosX() - 68.f;
            const float size = std::min(available, std::clamp(ImGui::CalcTextSize(name.c_str()).x + 43.f, 110.f, 260.f));
            if (size > 80.f)
            {
                ImGui::SetCursorPosX(width - size - 54.f);
                ImGui::BeginDisabled(!g_is_editor_mode);
                const auto start = ImGui::GetCursorScreenPos();
                const auto height = ImGui::GetFrameHeight();
                if (ImGui::Button("##open_level", {size, height}))
                    m_open_picker = true;
                const auto right = start.x + size;
                ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(), {start.x + 10.f, start.y + 5.f},
                                          {right - 25.f, start.y + height}, right - 25.f, name.c_str(), nullptr, nullptr);
                ImGui::RenderArrow(ImGui::GetWindowDrawList(), {right - 19.f, start.y + 7.f},
                                   ImGui::GetColorU32(ImGuiCol_Text), ImGuiDir_Down, .78f);
                ImGui::SetItemTooltip("%s", g_is_editor_mode ? "Open another level" : "Stop play to switch levels");
                ImGui::EndDisabled();
            }
            ImGui::SetCursorPosX(width - 41);
            ImGui::BeginDisabled(!editing);
            if (tool(Icon::Save, "Save", "Save to runtime only", false, true))
                save(false);
            ImGui::EndDisabled();
        }
        ImGui::PopStyleVar();
        ImGui::EndMenuBar();
    }

    void EditorUI::drawWorkspace()
    {
        auto* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowViewport(vp->ID);
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {10, 10});
        ImGui::Begin("Editor menu",
                     nullptr,
                     ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                         ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus |
                         ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings);
        ImGui::PopStyleVar(3);
        drawMenuBar();
        const auto  dock   = ImGui::GetID("Main Docking");
        const float footer = ImGui::GetFrameHeight() + 2;
        ImVec2      area   = ImGui::GetContentRegionAvail();
        area.y             = std::max(1.f, area.y - footer);
        if (m_layout != Layout::Saved || !ImGui::DockBuilderGetNode(dock))
        {
            const bool wide = m_layout == Layout::Wide;
            m_layout        = Layout::Saved;
            m_show_assets = m_show_scene = m_show_inspector = m_show_hierarchy = true;
            ImGui::DockBuilderRemoveNode(dock);
            ImGui::DockBuilderAddNode(dock, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodePos(dock, ImGui::GetCursorScreenPos());
            ImGui::DockBuilderSetNodeSize(dock, area);
            ImGuiID    center;
            const auto right = ImGui::DockBuilderSplitNode(dock, ImGuiDir_Right, wide ? .21f : .24f, nullptr, &center);
            auto       left  = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, wide ? .21f : .24f, nullptr, &center);
            const auto bottom = ImGui::DockBuilderSplitNode(
                wide ? left : center, ImGuiDir_Down, wide ? .44f : .29f, nullptr, wide ? &left : &center);
            ImGui::DockBuilderDockWindow("Hierarchy", left);
            ImGui::DockBuilderDockWindow("Scene History", left);
            ImGui::DockBuilderDockWindow("Inspector", right);
            ImGui::DockBuilderDockWindow("Assets", bottom);
            ImGui::DockBuilderDockWindow("Scene", center);
            ImGui::DockBuilderFinish(dock);
        }
        ImGui::DockSpace(dock, area);
        auto*        draw = ImGui::GetWindowDrawList();
        const ImVec2 p(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - footer);
        const float  y = p.y + footer * .5f;
        draw->AddRectFilled(p, {p.x + area.x, p.y + footer}, IM_COL32(19, 24, 31, 255));
        const bool  message = ImGui::GetTime() < m_status_until;
        const auto  active  = level();
        const char* label   = message           ? m_status.c_str() :
                              !active           ? "No active level" :
                              !g_is_editor_mode ? "Playing     /     Left Alt to release cursor     /     Esc to stop" :
                              modified()        ? "Unsaved changes" :
                                                  "Editing";
        draw->AddCircleFilled({p.x + 15, y}, 3.5f, (message ? m_error : modified()) ? warm : accent);
        draw->AddText({p.x + 27, y - ImGui::GetFontSize() * .5f}, ImGui::GetColorU32(ImGuiCol_Text), label);
        if (area.x > 650)
        {
            char metrics[128];
            auto size = g_editor_global_context.m_input_manager->getEngineWindowSize();
            std::snprintf(metrics,
                          sizeof(metrics),
                          "%zu objects      %.0f x %.0f      %.0f FPS",
                          active ? active->getObjectIDs().size() : 0,
                          size.x,
                          size.y,
                          ImGui::GetIO().Framerate);
            const float x = area.x - 16 - ImGui::CalcTextSize(metrics).x;
            if (x > ImGui::CalcTextSize(label).x + 45)
                draw->AddText({p.x + x, y - ImGui::GetFontSize() * .5f}, muted, metrics);
        }
        ImGui::End();
    }

    void EditorUI::preRender()
    {
        // Match the player's lens once per level. Keep manual editor zoom thereafter.
        if (auto active = level(); g_is_editor_mode && active && active != m_camera_level.lock())
        {
            m_history = {};
            m_camera_level = active;
            if (auto character = active->getCurrentActiveCharacter().lock())
            {
                if (auto object = character->getObject().lock())
                    if (auto* camera = object->tryGetComponent(CameraComponent))
                        scene()->getEditorCamera()->setFOVx(camera->getFOVx());
            }
        }
        if (m_smoke)
            runSmokeStep();
        else
            handleShortcuts();
        drawWorkspace();
        drawHistory();
        drawHierarchy();
        m_scene_in_main_window = false;
        drawScene();
        if (!m_scene_in_main_window)
        {
            auto* vp = ImGui::GetMainViewport();
            ImGui::GetBackgroundDrawList(vp)->AddRectFilled(
                vp->Pos, {vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y}, ImGui::GetColorU32(ImGuiCol_WindowBg));
        }
        drawAssets();
        drawInspector();
        drawLevelPicker();
        drawConfirmation();
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsAnyItemActive())
            m_history.finish();
    }
} // namespace Piccolo
