#pragma once

#include "editor/include/editor_registry.h"
#include "editor/include/asset_browser.h"
#include "editor/include/render_graph_viewer.h"
#include "editor/include/property_panel.h"
#include "editor/include/editor_file_service.h"
#include "editor/include/navigation_overlay.h"
#include "editor/include/scene_history.h"
#include "editor/include/story_editor.h"
#include "runtime/function/ui/window_ui.h"

#include <functional>
#include <memory>
#include <string>

namespace Piccolo
{
    class Level;
    class GObject;
    class AnimationComponent;
    class EditorSceneManager;
    class WindowSystem;

    class EditorUI final : public WindowUI
    {
    public:
        std::function<bool(float,float,float,float)> gameOverlay;
        EditorRegistry registry;
        PropertyWidgets propertyWidgets;
        void initialize(WindowUIInitInfo init_info) override;
        void preRender() override;
        void beforeTick();
        bool canClose();
        void setStartup(bool smoke, const std::string& target, const std::string& tool, const std::string& asset)
        {
            m_smoke = smoke;
            m_smoke_target = target;
            m_startup_tool = tool;
            m_startup_asset = asset;
        }
        bool smokePassed() const { return m_smoke_passed && m_smoke_complete; }

    private:
        enum class Layout
        {
            Saved,
            Default,
            Wide
        };
        enum class Confirm
        {
            None,
            Delete,
            Reload,
            SwitchLevel,
            Exit
        };

        static std::shared_ptr<Level> level();
        static EditorSceneManager* scene();
        static WindowSystem* window();
        static void resetInputCommands();

        void drawWorkspace();
        void drawMenuBar(const Level* active);
        void drawScene();
        void drawHierarchy();
        void drawAssets();
        void drawInspector();
        void drawConfirmation();
        void drawLevelPicker();
        void requestLevel(const std::string& url);
        void loadPendingLevel();
        void drawLevelDetails(const Level& level);
        void drawObjectDetails(GObject& object);
        void drawAnimation(AnimationComponent& animation);
        void handleShortcuts();
        void togglePlay();
        bool save(bool publish);
        void requestDelete();
        bool replay(bool redo);
        void drawHistory();
        void smokeEdit();
        void addObject(const EditorFileNode& node);
        void notify(std::string message, bool error = false);
        void runSmokeStep();
        bool modified() const { return m_history.modified(); }

        std::string      m_ini_path;
        Layout           m_layout {Layout::Saved};
        bool             m_show_hierarchy {true}, m_show_scene {true}, m_show_inspector {true}, m_show_assets {true};
        bool             m_scene_in_main_window {};
        bool             m_show_triggers {};
        bool             m_show_navigation {};
        NavigationOverlay m_navigation;
        bool             m_load_pending {};
        bool             m_open_picker {};
        unsigned int     m_tool_dock {};
        bool             m_focus_scene {};
        std::string      m_target_level;
        char             m_level_search[128] {};
        Confirm          m_confirm {Confirm::None};
        bool             m_exit_confirmed {};
        SceneHistory     m_history;
        StoryEditor      m_story_editor;
        bool             m_show_history {};
        std::string      m_status;
        bool             m_error {};
        double           m_status_until {};
        Vector3          m_edit_camera_position {};
        float            m_edit_fov {};
        std::weak_ptr<Level> m_camera_level;

        char              m_object_search[128] {};
        bool              m_animated_only {};
        GObjectID         m_last_selection {k_invalid_gobject_id};
        EditorFileService m_files;
        double            m_next_scan {};
        char              m_asset_search[128] {};
        std::string       m_folder, m_selected_path;
        AssetBrowserState m_browser;
        RenderGraphViewer m_graph_viewer;

        std::string m_smoke_origin, m_smoke_target, m_startup_tool, m_startup_asset;
        bool m_ui_opened {};
        bool m_smoke {}, m_smoke_passed {}, m_smoke_complete {};
        int  m_smoke_frame {};
        int  m_smoke_width {}, m_smoke_height {};
    };
} // namespace Piccolo
