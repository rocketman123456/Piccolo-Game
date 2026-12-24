#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/engine.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_debug_config.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <algorithm>
#include <cstdio>
#include <imgui_internal.h>

namespace Piccolo
{
    using namespace EditorWidgets;

    void EditorUI::drawMenuBar(const Level* active)
    {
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
            if (ImGui::MenuItem("Story Studio  剧情工作台", nullptr, false, editing && !active->getStoryUrl().empty()))
                m_story_editor.open(active->getStoryUrl());
            if (editing && active->getStoryUrl().empty())
                ImGui::SetItemTooltip("当前关卡未设置 story_url");
            if (assetTool && ImGui::MenuItem(assetTool->title(), nullptr, false, g_is_editor_mode))
            {
                const auto object = scene()->getSelectedGObject().lock();
                assetTool->openAsset(object ? object->getDefinition() : "");
            }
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
            if (ImGui::MenuItem("Export render graph (JSON)"))
            {
                const auto path = g_runtime_global_context.m_config_manager->getRootFolder() / "render-graph.json";
                const bool saved = render->exportRenderGraph(path);
                notify((saved ? "Exported " : "Cannot write ") + path.lexically_normal().generic_string(), !saved);
            }
            ImGui::Separator();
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
            if (ImGui::BeginMenu("Collision shapes"))
            {
                using Mode = RenderDebugConfig::Collisions;
                ImGui::TextDisabled("F7 to cycle");
                if (ImGui::MenuItem("Off", nullptr, debug.collisions == Mode::Off)) debug.collisions = Mode::Off;
                if (ImGui::MenuItem("Wireframe", nullptr, debug.collisions == Mode::Wireframe)) debug.collisions = Mode::Wireframe;
                if (ImGui::MenuItem("Solid", nullptr, debug.collisions == Mode::Solid)) debug.collisions = Mode::Solid;
                ImGui::EndMenu();
            }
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
        const auto active = level();
        drawMenuBar(active.get());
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
            if (assetTool)
                ImGui::DockBuilderDockWindow(assetTool->title(), center);
            ImGui::DockBuilderFinish(dock);
        }
        ImGui::DockSpace(dock, area);
        if (assetTool)
        {
            const auto* central = ImGui::DockBuilderGetCentralNode(dock);
            m_tool_dock = central ? central->ID : dock;
        }
        auto*        draw = ImGui::GetWindowDrawList();
        const ImVec2 p(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - footer);
        const float  y = p.y + footer * .5f;
        draw->AddRectFilled(p, {p.x + area.x, p.y + footer}, IM_COL32(19, 24, 31, 255));
        const bool  message = ImGui::GetTime() < m_status_until;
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
} // namespace Piccolo
