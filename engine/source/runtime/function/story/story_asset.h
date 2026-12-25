#pragma once

#include "runtime/core/meta/json.h"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace Piccolo
{
    // Sections are siblings of the entry file, named by their root field. No nested imports.
    using StoryReader = std::function<bool(const std::filesystem::path&, Json&, std::string&)>;
    bool readStorySections(const std::filesystem::path& entry, const StoryReader& read, Json& definition,
                           std::string& error, Json* sections = nullptr);
    bool loadStoryAsset(const std::string& url, Json& definition, std::string& error);
    void checkStoryFiles(const Json& definition, std::vector<std::string>& errors);
    void validateStorySchema(const Json& definition, std::vector<std::string>& errors);
    void validateLifeAssets(const Json& definition, std::vector<std::string>& errors);
    struct StoryReference
    {
        std::string source, target;
    };
    std::vector<StoryReference> storyReferences(const Json& definition);

    class StoryWatch
    {
    public:
        void bind(const std::string& url);
        bool changed();
    private:
        struct File
        {
            std::filesystem::path path;
            std::filesystem::file_time_type time;
        };
        std::vector<File> m_files;
    };
}
