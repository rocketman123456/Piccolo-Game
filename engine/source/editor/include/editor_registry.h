#pragma once

#include "editor/include/editor_asset_tool.h"
#include "runtime/core/meta/json.h"
#include <imgui.h>
#include <array>
#include <memory>
#include <vector>

namespace Piccolo
{
    class StoryEditor;
    class EditorRegistry
    {
    public:
        enum Command { Open, Save, Undo, Redo, Translate, Rotate, Scale, Focus, Delete, Play, Count };
        struct Binding
        {
            const char* id;
            ImGuiKeyChord key;
            std::string label;
        };
        struct Panel
        {
            const char* title;
            bool* visible;
            bool initial;
        };
        EditorRegistry();
        void registerWindowSettings(StoryEditor& story);
        void restoreWindows(const std::string& storyUrl);
        bool add(std::unique_ptr<EditorAssetTool> tool);
        EditorAssetTool* find(const std::string& type) const;
        EditorAssetTool* dirty() const;
        bool focused() const;
        const auto& tools() const { return m_tools; }
        const Binding& operator[](Command command) const { return m_commands[command]; }
        bool pressed(Command command) const;
        bool configure(const Json& settings, std::string& error);
        std::vector<Panel> panels;

    private:
        StoryEditor* m_story {};
        std::vector<std::string> m_restore;
        std::vector<std::unique_ptr<EditorAssetTool>> m_tools;
        std::array<Binding, Count> m_commands;
    };
}
