#include "editor/include/editor_ui.h"
#ifdef PICCOLO_GAME_RUNTIME
#include "game_controls.h"
#include <cstdio>
#include "runtime/function/input/input_system.h"
#endif
#include "editor/include/editor_projects.h"
#include "runtime/function/story/story.h"
#include "editor/include/editor_global_context.h"
#include "editor/include/editor_input_manager.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"

#include "runtime/engine.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_debug_config.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/ui/world_overlay.h"

#include <algorithm>
#include <imgui_internal.h>

namespace Piccolo
{
    using namespace EditorWidgets;

    void EditorUI::drawScene()
    {
        if (!m_show_scene)
            return;
        if (m_focus_scene)
        {
            ImGui::SetNextWindowFocus();
            m_focus_scene = false;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8, 8});
        const bool visible = ImGui::Begin("Scene",
                                          g_is_editor_mode ? &m_show_scene : nullptr,
                                          ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_MenuBar |
                                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar(2);
        if (!visible)
        {
            ImGui::End();
            return;
        }
        auto* input  = g_editor_global_context.m_input_manager;
        auto* scene  = g_editor_global_context.m_scene_manager;
        auto* render = g_editor_global_context.m_render_system;
        auto  level  = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        if (ImGui::BeginMenuBar())
        {
            if (g_is_editor_mode)
            {
                const float width   = ImGui::GetWindowWidth();
                const bool  compact = width < 495.f;
                const auto  mode    = scene->getEditorAxisMode();
                const auto button = [&](Icon icon, EditorAxisMode axis, EditorRegistry::Command command) {
                    const auto& binding = registry[command];
                    if (tool(icon, binding.label.c_str(), ImGui::GetKeyChordName(binding.key), mode == axis && !scene->axisHidden(), compact))
                        scene->setEditorAxisMode(axis);
                };
                button(Icon::Move, EditorAxisMode::TranslateMode, EditorRegistry::Translate);
                button(Icon::Rotate, EditorAxisMode::RotateMode, EditorRegistry::Rotate);
                button(Icon::Scale, EditorAxisMode::ScaleMode, EditorRegistry::Scale);
                if (width > 265)
                {
                    ImGui::Separator();
                    ImGui::BeginDisabled(scene->getSelectedGObject().expired());
                    if (tool(Icon::Focus, "Frame", ImGui::GetKeyChordName(registry[EditorRegistry::Focus].key), false, compact))
                        scene->focusSelection();
                    ImGui::EndDisabled();
                }
                if (level && width > 225)
                {
                    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), width - 92));
                    ImGui::SetNextItemWidth(83);
                    const bool alternate = level->isAlternateLayer();
                    if (ImGui::BeginCombo("##layer", alternate ? "Side B" : "Side A"))
                    {
                        if (ImGui::Selectable("Side A", !alternate))
                            level->setAlternateLayer(false);
                        if (ImGui::Selectable("Side B", alternate))
                            level->setAlternateLayer(true);
                        ImGui::EndCombo();
                    }
                    ImGui::SetItemTooltip("Preview layer visibility and collision");
                }
            }
            else
            {
#ifdef PICCOLO_GAME_RUNTIME
                using Narusaka::Text::get;
                ImGui::TextDisabled("%s",get("play.bar",{{"keys",get("play.keys")}}).c_str());
#else
                ImGui::TextDisabled("Play mode     /     Left Alt to release cursor     /     Esc to stop");
#endif
            }
            ImGui::EndMenuBar();
        }

        auto*        main     = ImGui::GetMainViewport();
        auto*        viewport = ImGui::GetWindowViewport();
        const bool   detached = viewport != main;
        auto*        draw     = ImGui::GetWindowDrawList();
        const auto   start    = ImGui::GetCursorScreenPos();
        const auto   area     = ImGui::GetContentRegionAvail();
        const ImVec2 end(start.x + area.x, start.y + area.y);
        const auto   scale = viewport->FramebufferScale;
        const float  width = area.x * scale.x, height = area.y * scale.y;
        if (width > 0 && height > 0 && m_scene_texture.width && m_scene_texture.height)
        {
            m_scene_in_main_window = !detached;
            const Vector2 local(start.x - main->Pos.x, start.y - main->Pos.y);
            input->setEngineWindowPos(local);
            input->setEngineWindowSize({area.x, area.y});
            // The main swapchain uses framebuffer pixels. Only detached windows sample it.
            const float fit = std::min({1.f, m_scene_texture.width / width, m_scene_texture.height / height});
            render->updateEngineContentViewport(
                detached ? 0 : local.x * scale.x, detached ? 0 : local.y * scale.y, width * fit, height * fit);
            const auto mouse   = ImGui::GetIO().MousePos;
            const bool hovered = ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(start, end);
            const bool picking = g_is_editor_mode && level && m_story_editor.pickingAnchor(level->getStoryUrl());
            input->handleSceneInput({mouse.x - start.x, mouse.y - start.y}, hovered && !picking);

            if (detached)
            {
                const auto   rect = render->getEngineContentViewport();
                const ImVec2 uv0(rect.x / m_scene_texture.width, rect.y / m_scene_texture.height);
                const ImVec2 uv1((rect.x + rect.width) / m_scene_texture.width,
                                 (rect.y + rect.height) / m_scene_texture.height);
                draw->AddImage(m_scene_texture.id, start, end, uv0, uv1);
            }
            draw->PushClipRect(start, end, true);
            if (g_runtime_global_context.m_render_debug_config->sound_sources)
                drawSoundSources(*draw, *g_runtime_global_context.m_audio_system, *render->getRenderCamera(),
                                 {start.x,start.y}, {area.x,area.y});
            const bool modal = level && !g_is_editor_mode && gameOverlay && gameOverlay(start.x,start.y,area.x,area.y);
            if (level && !g_is_editor_mode && !modal && !level->getInteractionPrompt().empty())
            {
                const char* text = level->getInteractionPrompt().c_str();
                const auto  size = ImGui::CalcTextSize(text);
                const float x = start.x + (area.x - size.x) * .5f, y = end.y - size.y - 32;
                draw->AddRectFilled({x - 15, y - 8}, {x + size.x + 15, y + size.y + 8}, IM_COL32(15, 26, 34, 230), 6);
                draw->AddText({x, y}, IM_COL32(255, 235, 182, 255), text);
            }
            const bool annotations = level && g_is_editor_mode &&
                g_runtime_global_context.m_render_debug_config->collisions != RenderDebugConfig::Collisions::PhysicsOnly;
            if (annotations && m_show_navigation && !level->getStoryUrl().empty())
                m_navigation.draw(level, m_story_editor, scene->getSelectedGObject().lock().get(),
                                  *scene->getEditorCamera(), start, area);
            if (picking || (annotations && m_show_navigation))
                m_story_editor.drawAnchors(*level, *scene->getEditorCamera(), start.x, start.y, area.x, area.y, hovered);
            if (annotations && m_show_triggers)
            {
                const auto camera = scene->getEditorCamera();
                const auto vp     = camera->getPersProjMatrix() * camera->getLookAtMatrix();
                for (size_t i = 0; i < level->interactions().size(); ++i)
                {
                    const auto& trigger = level->interactions().config(i);
                    if (!level->interactions().isActive(i, level->isAlternateLayer()))
                        continue;
                    const auto clip = vp * Vector4(trigger.m_center + Vector3::UNIT_Z, 1.f);
                    if (clip.w <= .05f)
                        continue;
                    const ImVec2 pos(start.x + (clip.x / clip.w + 1) * area.x * .5f,
                                     start.y + (clip.y / clip.w + 1) * area.y * .5f);
                    const auto   color = trigger.m_target.empty() ? warm : accent;
                    draw->AddCircleFilled(pos, 6, IM_COL32(13, 20, 28, 220));
                    draw->AddCircle(pos, 5, color, 16, 2);
                    if (std::hypot(mouse.x - pos.x, mouse.y - pos.y) < 8 && hovered)
                    {
                        const auto& prompt = level->isAlternateLayer() && !trigger.m_alternate_prompt.empty() ?
                                                 trigger.m_alternate_prompt :
                                                 trigger.m_prompt;
                        ImGui::SetTooltip("%s\nRadius  %.1f", prompt.c_str(), trigger.m_radius);
                    }
                }
            }
            draw->PopClipRect();
        }
        ImGui::End();
    }

    void EditorUI::smokeEdit()
    {
        auto active = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        auto* scene = g_editor_global_context.m_scene_manager;
        for (auto id : active->getObjectIDs())
        {
            auto object = active->getGObjectByID(id).lock();
            if (auto* pose = object->tryGetComponent(TransformComponent))
            {
                scene->onGObjectSelected(id);
                auto value = pose->getAuthoredTransform();
                value.m_position.x += .5f;
                scene->applyTransform(value);
                m_history.finish();
                return;
            }
        }
        m_smoke_passed = false;
    }

    void EditorUI::runSmokeStep()
    {
        auto  level  = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        auto* scene  = g_editor_global_context.m_scene_manager;
        auto* window = g_editor_global_context.m_window_system->getWindow();
        ++m_smoke_frame;
        if (!level || level->getObjectIDs().empty())
        {
            m_smoke_passed = false;
            m_exit_confirmed = true;
            glfwSetWindowShouldClose(window, true);
            return;
        }
        if (m_smoke_target.rfind("project:", 0) == 0)
        {
            auto& projects = editorProjects;
            const auto dest = std::find_if(projects.entries.begin(), projects.entries.end(), [&](const auto& entry) {
                return entry.id == m_smoke_target.substr(8);
            });
            if (!projects.current || dest == projects.entries.end() || !dest->error.empty())
            {
                glfwSetWindowShouldClose(window, true);
                return;
            }
            if (m_smoke_frame == 1)
            {
                m_smoke_origin = projects.current->id;
                m_smoke_passed = projects.current != &*dest;
                m_story_editor.open(level->getStoryUrl());
                m_story_editor.open(level->getStoryUrl(), StoryEditor::Workspace::Resources);
            }
            if (m_smoke_frame == 2 || m_smoke_frame == 4)
            {
                if (m_smoke_frame == 2) smokeEdit();
                projects.pending = &*dest;
                m_load_pending = true;
            }
            if (m_smoke_frame == 3)
            {
                m_smoke_passed &= modified() && projects.current->id == m_smoke_origin && m_error;
                m_smoke_passed &= replay(false) && !modified();
            }
            if (m_smoke_frame == 6)
            {
                m_smoke_passed &= projects.current == &*dest && level->getLevelResUrl() == dest->level &&
                                  !modified() && !m_error && m_story_editor.residentDraft(level->getStoryUrl()) &&
                                  m_story_editor.visible(StoryEditor::Workspace::Story) &&
                                  m_story_editor.visible(StoryEditor::Workspace::Resources);
                togglePlay();
            }
            if (m_smoke_frame == 9 || m_smoke_frame == 14)
            {
                const auto state = g_runtime_global_context.m_world_manager->gameState();
                const auto* residents = m_story_editor.residentDraft(level->getStoryUrl());
                m_smoke_passed &= !g_is_editor_mode && state && residents && *residents == state->definition()["residents"];
                togglePlay();
            }
            if (m_smoke_frame == 11 || m_smoke_frame == 16)
            {
                m_smoke_passed &= g_is_editor_mode && !g_runtime_global_context.m_world_manager->gameState() && !modified();
                if (m_smoke_frame == 11) return togglePlay();
                m_smoke_complete = true;
                glfwSetWindowShouldClose(window, true);
            }
            return;
        }
        if (m_smoke_frame == 5)
        {
            for (auto id : level->getObjectIDs())
            {
                auto object = level->getGObjectByID(id).lock();
                if (auto* pose = object->tryGetComponent(TransformComponent))
                {
                    scene->onGObjectSelected(id);
                    const Transform before = pose->getAuthoredTransform();
                    auto            edit   = before;
                    edit.m_position.x += .5f;
                    scene->applyTransform(edit);
                    replay(false);
                    const bool undone = pose->getAuthoredTransform().m_position == before.m_position;
                    replay(true);
                    const bool redone = pose->getAuthoredTransform().m_position == edit.m_position;
                    replay(false);
                    m_smoke_passed = undone && redone && !modified();
                    break;
                }
            }
        }
        if (m_smoke_frame == 6 || m_smoke_frame == 8 || m_smoke_frame == 11)
        {
            auto object = scene->getSelectedGObject().lock();
            auto* animation = object ? object->tryGetComponent(AnimationComponent) : nullptr;
            if (animation && animation->resource().locomotion)
            {
                if (m_smoke_frame == 6)
                {
                    scene->setAxisHidden(true);
                    animation->soloLayer(2);
                    animation->setPaused(true);
                    animation->seek(.25f);
                }
                else if (m_smoke_frame == 8)
                    m_smoke_passed &= animation->layers()[2].phase == .25f && !modified() && scene->axisHidden();
                else
                    m_smoke_passed &= !animation->paused() && animation->soloLayer() == -1 && !scene->axisHidden();
            }
        }
        if (m_smoke_frame == 9)
            togglePlay();
#ifdef PICCOLO_GAME_RUNTIME
        if (gameOverlay && m_smoke_target.empty())
        {
            auto& events=ImGui::GetIO();
            if (m_smoke_frame==10)
            {
                glfwFocusWindow(window);
                g_runtime_global_context.m_window_system->setFocusMode(true);
                ImGuiContextHook script;
                script.Type=ImGuiContextHookType_EndFramePost;
                script.UserData=this;
                script.Callback=[](ImGuiContext* ctx,ImGuiContextHook* hook) {
                    auto& io=ctx->IO;
                    const int frame=static_cast<EditorUI*>(hook->UserData)->m_smoke_frame;
                    if (frame>=14) { ImGui::RemoveContextHook(ctx,hook->HookId); return; }
                    io.BackendFlags|=ImGuiBackendFlags_HasGamepad;
                    io.ConfigFlags&=~ImGuiConfigFlags_NavEnableGamepad;
                    if (frame==10) io.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,true,1.f);
                };
                ImGui::AddContextHook(ImGui::GetCurrentContext(),&script);
            }
            if (m_smoke_frame==12)
            {
                const auto commands=g_runtime_global_context.m_input_system->getGameCommand();
                if (!Narusaka::Controls::usingPad() || !(commands & unsigned(GameCommand::forward)))
                {
                    std::fprintf(stderr,"Play input failed: pad=%d command=%u capture=%d focused=%d\n",Narusaka::Controls::usingPad(),commands,
                                 g_runtime_global_context.m_window_system->getFocusMode(),glfwGetWindowAttrib(window,GLFW_FOCUSED));
                    m_smoke_passed=false;
                }
                events.AddKeyAnalogEvent(ImGuiKey_GamepadLStickUp,false,0.f);
                events.AddKeyEvent(ImGuiKey_W,true);
            }
            if (m_smoke_frame==14)
            {
                m_smoke_passed &= !Narusaka::Controls::usingPad() &&
                    !(g_runtime_global_context.m_input_system->getGameCommand() & unsigned(GameCommand::forward));
                events.AddKeyEvent(ImGuiKey_W,false);
            }
        }
#endif
        if (m_smoke_frame == 15)
            togglePlay();
        if (m_smoke_frame == 18)
        {
            m_smoke_passed &= g_is_editor_mode && m_scene_in_main_window &&
                              (scene->getEditorCamera()->position() - m_edit_camera_position).length() < .001f;
            level->setAlternateLayer(true);
            m_layout        = Layout::Wide;
            m_show_triggers = true;
            m_show_navigation = true;
            scene->onGObjectSelected(k_invalid_gobject_id);
            // Keep the configured camera for lighting and level-switch comparisons.
            if (!level->getStoryUrl().empty())
                scene->getEditorCamera()->lookAt({46, -43, 96}, {46, 0, 0}, Vector3::UNIT_Z);
        }
        if (m_smoke_frame == 26 && !level->getStoryUrl().empty())
        {
            for (const auto& [id, object] : level->getAllGObjects())
                if (m_navigation.contains(object->getName()))
                {
                    scene->onGObjectSelected(id);
                    break;
                }
        }
        if (m_smoke_frame == 26 || m_smoke_frame == 32)
        {
            int w, h;
            glfwGetFramebufferSize(window, &w, &h);
            const auto rect = g_editor_global_context.m_render_system->getEngineContentViewport();
            m_smoke_passed &= m_scene_in_main_window && level->isAlternateLayer() && w > 0 && h > 0 &&
                              m_scene_texture.width == static_cast<unsigned>(w) &&
                              m_scene_texture.height == static_cast<unsigned>(h) && rect.width > 0 && rect.height > 0 &&
                              rect.x + rect.width <= w + 1 && rect.y + rect.height <= h + 1;
        }
        if (m_smoke_frame == 33)
        {
            m_layout         = Layout::Default;
            m_show_navigation = false;
            m_load_pending = true;
        }
        if (m_smoke_frame == 42)
        {
            m_smoke_passed &= !level->isAlternateLayer() && !m_load_pending && !m_error && !modified() &&
                              m_scene_in_main_window && scene->getSelectedGObject().expired();
            if (!m_smoke_target.empty())
            {
                m_smoke_origin = level->getLevelResUrl();
                m_smoke_passed &= m_smoke_origin != m_smoke_target;
                requestLevel(m_smoke_target);
            }
        }
        auto& io = ImGui::GetIO();
        if (m_smoke_target.empty())
        {
            if (m_smoke_frame == 44)
            {
                m_smoke_passed &= modified() && !glfwWindowShouldClose(window) &&
                                  !glfwGetWindowAttrib(window, GLFW_ICONIFIED) && m_confirm == Confirm::Exit &&
                                  ImGui::IsPopupOpen("Discard unsaved changes?");
                io.AddKeyEvent(ImGuiKey_Escape, true);
            }
            if (m_smoke_frame == 45)
                io.AddKeyEvent(ImGuiKey_Escape, false);
            if (m_smoke_frame == 46)
            {
                m_smoke_passed &= modified() && m_confirm == Confirm::None && !glfwWindowShouldClose(window);
                m_smoke_passed &= replay(false) && !modified();
                m_smoke_complete = true;
                glfwSetWindowShouldClose(window, true);
            }
            return;
        }
        if (m_smoke_frame == 46 || m_smoke_frame == 59)
        {
            const bool done = m_smoke_frame == 59;
            m_smoke_passed &= level->getLevelResUrl() == (done ? m_smoke_origin : m_smoke_target) &&
                              !level->isAlternateLayer() && !m_load_pending && !m_error && !modified() &&
                              m_scene_in_main_window && scene->getSelectedGObject().expired();
            if (done)
            {
                m_smoke_complete = true;
                glfwSetWindowShouldClose(window, true);
            }
        }
        // Cancel a switch with unsaved changes, then return through the real
        // shortcut, searchable picker and Enter key. Never write a level in smoke mode.
        if (m_smoke_frame == 47)
        {
            smokeEdit();
            requestLevel(m_smoke_origin);
            m_smoke_passed &= m_confirm == Confirm::SwitchLevel && !m_load_pending;
        }
        if (m_smoke_frame == 48 || m_smoke_frame == 49)
            io.AddKeyEvent(ImGuiKey_Escape, m_smoke_frame == 48);
        if (m_smoke_frame == 50)
        {
            m_smoke_passed &= modified() && m_confirm == Confirm::None && m_target_level.empty() &&
                              !m_load_pending && level->getLevelResUrl() == m_smoke_target;
            m_smoke_passed &= replay(false) && !modified();
            io.AddKeyEvent(io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl, true);
            io.AddKeyEvent(ImGuiKey_O, true);
        }
        if (m_smoke_frame == 51)
        {
            handleShortcuts();
            m_smoke_passed &= m_open_picker;
            io.AddKeyEvent(ImGuiKey_O, false);
            io.AddKeyEvent(io.ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl, false);
        }
        if (m_smoke_frame == 53)
            io.AddInputCharactersUTF8(m_smoke_origin.c_str());
        if (m_smoke_frame == 55)
            m_smoke_passed &= m_smoke_origin == m_level_search;
        if (m_smoke_frame == 54 || m_smoke_frame == 55)
            io.AddKeyEvent(ImGuiKey_Enter, m_smoke_frame == 54);
    }
} // namespace Piccolo
