#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Piccolo
{
    class ConfigManager;

    struct GameProject
    {
        std::string id, name, menu, description, config, world, level, error;
        std::vector<std::string> levels;
        std::vector<std::filesystem::path> privateAssets;

        bool readConfig(ConfigManager& result, const ConfigManager& base) const;
    };

    struct EditorProjects
    {
        std::vector<GameProject> entries;
        const GameProject* current {};
        const GameProject* pending {};
        std::filesystem::path preference;

        bool initialize(std::filesystem::path& config, const std::string& requested, bool smoke);
        bool allows(const std::string& level) const;
        bool reserved(const std::filesystem::path& url) const;
        bool remember() const;
    };

    inline EditorProjects editorProjects;

#ifdef PICCOLO_GAME_RUNTIME
    std::filesystem::path authoringProject(const std::filesystem::path& url);
#endif
}
