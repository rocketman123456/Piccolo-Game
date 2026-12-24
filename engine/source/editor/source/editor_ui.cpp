#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/ui/ui_font.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <fstream>
#include <utility>
#include <imgui_internal.h>
#include <stb_image.h>

namespace Piccolo
{
    using namespace EditorWidgets;

    std::shared_ptr<Level> EditorUI::level() { return g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock(); }
    EditorSceneManager* EditorUI::scene() { return g_editor_global_context.m_scene_manager; }
    WindowSystem* EditorUI::window() { return g_editor_global_context.m_window_system; }

    namespace
    {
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
        if (g_is_editor_mode)
            m_story_editor.draw(scene()->getSelectedGObject().lock().get(), scene()->getEditorCamera().get());
        if (g_is_editor_mode && assetTool && assetTool->draw(m_tool_dock))
        {
            m_next_scan = 0;
            notify(assetTool->publishMessage());
        }
        drawConfirmation();
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) && !ImGui::IsAnyItemActive())
            m_history.finish();
    }
} // namespace Piccolo
