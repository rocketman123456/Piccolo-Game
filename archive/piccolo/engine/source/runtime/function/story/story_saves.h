#pragma once

#include <filesystem>
#include <string>

namespace Piccolo
{
    class Level;
    class StoryRuntime;

    // Operate after the world tick. Slot 0 is automatic, slots 1–3 are manual.
    class StorySaves
    {
    public:
        explicit StorySaves(std::filesystem::path directory);
        bool exists(int slot) const;
        bool save(int slot, const std::string& story_url, const StoryRuntime& story, const Level& level,
                  std::string& message);
        bool load(int slot, const std::string& story_url, StoryRuntime& story, Level& level, std::string& message);

    private:
        std::filesystem::path m_directory;
    };
} // namespace Piccolo
