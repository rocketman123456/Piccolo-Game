#include "editor/include/editor_registry.h"
#include "editor/include/story_editor.h"

#include <algorithm>
#include <imgui_internal.h>
#include <string_view>

namespace Piccolo
{
    namespace
    {
        ImGuiKeyChord parse(std::string_view text)
        {
            ImGuiKeyChord mods = 0;
            while (true)
            {
                const auto split = text.find('+');
                if (split == text.npos) break;
                const auto part = text.substr(0, split);
                if (part == "Primary" || part == "Ctrl" || part == "Cmd") mods |= ImGuiMod_Ctrl;
                else if (part == "Shift") mods |= ImGuiMod_Shift;
                else if (part == "Alt") mods |= ImGuiMod_Alt;
                else return 0;
                text.remove_prefix(split + 1);
            }
            for (int key = ImGuiKey_Tab; key <= ImGuiKey_F24; ++key)
            {
                if (key >= ImGuiKey_LeftCtrl && key <= ImGuiKey_RightSuper) continue;
                if (text == ImGui::GetKeyName(static_cast<ImGuiKey>(key))) return mods | key;
            }
            return 0;
        }
    }

    EditorRegistry::EditorRegistry() : m_commands {{
        {"open", ImGuiMod_Ctrl | ImGuiKey_O, "Open Level..."},
        {"save", ImGuiMod_Ctrl | ImGuiKey_S, "Save Current Level"},
        {"undo", ImGuiMod_Ctrl | ImGuiKey_Z, "Undo"},
        {"redo", ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, "Redo"},
        {"translate", ImGuiKey_T, "Move"}, {"rotate", ImGuiKey_R, "Rotate"}, {"scale", ImGuiKey_C, "Scale"},
        {"focus", ImGuiKey_F, "Frame selection"}, {"delete", ImGuiKey_Delete, "Delete object"},
        {"play", ImGuiKey_F5, "Play"}
    }} {}

    void EditorRegistry::registerWindowSettings(StoryEditor& story)
    {
        m_story = &story;
        ImGuiSettingsHandler handler;
        handler.TypeName = "PiccoloPanels";
        handler.TypeHash = ImHashStr(handler.TypeName);
        handler.UserData = this;
        handler.ReadOpenFn = [](ImGuiContext*, ImGuiSettingsHandler* h, const char* name) -> void* {
            return std::string_view(name) == "Visibility" ? h->UserData : nullptr;
        };
        handler.ReadLineFn = [](ImGuiContext*, ImGuiSettingsHandler*, void* entry, const char* line) {
            auto& registry = *static_cast<EditorRegistry*>(entry);
            const std::string_view setting(line);
            const auto split = setting.rfind('=');
            if (split == setting.npos) return;
            const auto name = setting.substr(0, split);
            const auto value = setting.substr(split + 1);
            if (value != "1" && value != "0") return;
            for (const auto& panel : registry.panels)
                if (name == panel.title)
                {
                    *panel.visible = value == "1";
                    return;
                }
            // Project tools register after ImGui loads the layout. Story windows also need a level.
            if (value == "1") registry.m_restore.emplace_back(name);
        };
        handler.WriteAllFn = [](ImGuiContext*, ImGuiSettingsHandler* h, ImGuiTextBuffer* out) {
            const auto& registry = *static_cast<EditorRegistry*>(h->UserData);
            out->append("[PiccoloPanels][Visibility]\n");
            for (const auto& panel : registry.panels) out->appendf("%s=%d\n", panel.title, *panel.visible);
            for (auto workspace : {StoryEditor::Workspace::Story, StoryEditor::Workspace::Resources})
                out->appendf("%s=%d\n", StoryEditor::title(workspace), registry.m_story->visible(workspace));
            for (const auto& tool : registry.tools()) out->appendf("%s=%d\n", tool->title(), tool->visible());
            out->append("\n");
        };
        ImGui::AddSettingsHandler(&handler);
    }

    void EditorRegistry::restoreWindows(const std::string& storyUrl)
    {
        for (const auto& name : m_restore)
        {
            for (const auto& tool : m_tools)
                if (name == tool->title() && !tool->visible()) tool->openAsset("");
            if (!storyUrl.empty())
                for (auto workspace : {StoryEditor::Workspace::Story, StoryEditor::Workspace::Resources})
                    if (name == StoryEditor::title(workspace)) m_story->open(storyUrl, workspace);
        }
        m_restore.clear();
    }

    bool EditorRegistry::add(std::unique_ptr<EditorAssetTool> tool)
    {
        if (!tool || !*tool->assetType() || !*tool->title() || find(tool->assetType())) return false;
        for (const auto& existing : m_tools)
            if (std::string_view(existing->title()) == tool->title()) return false;
        m_tools.push_back(std::move(tool));
        return true;
    }

    EditorAssetTool* EditorRegistry::find(const std::string& type) const
    {
        for (const auto& tool : m_tools)
            if (type == tool->assetType()) return tool.get();
        return nullptr;
    }

    EditorAssetTool* EditorRegistry::dirty() const
    {
        for (const auto& tool : m_tools)
            if (tool->dirty()) return tool.get();
        return nullptr;
    }

    bool EditorRegistry::focused() const
    {
        return std::any_of(m_tools.begin(), m_tools.end(), [](const auto& tool) { return tool->focused(); });
    }

    bool EditorRegistry::pressed(Command command) const
    {
        return ImGui::IsKeyChordPressed(m_commands[command].key);
    }

    bool EditorRegistry::configure(const Json& settings, std::string& error)
    {
        auto commands = m_commands;
        auto layout = panels;
        error.clear();
        if ((!settings.is_null() && !settings.is_object()) ||
            (!settings["commands"].is_null() && !settings["commands"].is_object()) ||
            (!settings["panels"].is_null() && !settings["panels"].is_object()))
        {
            error = "Expected editor, commands and panels to be objects";
            return false;
        }
        for (const auto& [id, config] : settings["commands"].object_items())
        {
            auto it = std::find_if(commands.begin(), commands.end(), [&key = id](const Binding& b) { return key == b.id; });
            if (it == commands.end() || !config.is_object()) { error = "Unknown command: " + id; return false; }
            if (config.object_items().count("label"))
            {
                it->label = config["label"].string_value();
                if (it->label.empty()) { error = "Expected menu label for " + id; return false; }
            }
            if (config.object_items().count("shortcut"))
            {
                it->key = parse(config["shortcut"].string_value());
                if (!it->key || it->key == ImGuiKey_Escape || it->key == ImGuiKey_Backspace)
                { error = "Invalid or reserved shortcut: " + id; return false; }
            }
        }
        for (auto it = commands.begin(); it != commands.end(); ++it)
            if (std::any_of(commands.begin(), it, [&](const Binding& b) { return b.key == it->key; }))
            { error = std::string("Conflicting shortcut: ") + it->id; return false; }
        for (const auto& [name, enabled] : settings["panels"].object_items())
        {
            auto it = std::find_if(layout.begin(), layout.end(), [&key = name](const Panel& p) { return key == p.title; });
            if (it == layout.end() || !enabled.is_bool()) { error = "Invalid panel setting: " + name; return false; }
            it->initial = enabled.bool_value();
        }
        m_commands = std::move(commands);
        panels = std::move(layout);
        for (const auto& panel : panels) *panel.visible = panel.initial;
        return true;
    }
}
