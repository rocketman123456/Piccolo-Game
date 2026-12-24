#pragma once

#include "runtime/core/meta/json.h"

#include <filesystem>
#include <string>

namespace Piccolo
{
    // The source asset is authoritative; the deployed copy can be stale or missing.
    class StoryDocument
    {
    public:
        bool load(const std::string& url, Json& draft, std::string& message);
        bool publish(const Json& draft, std::string& message);

    private:
        struct Asset
        {
            std::filesystem::path root, path;
            std::string original;
            bool exists {};
            bool read(std::string& contents, bool& present) const;
            bool unchanged() const;
        };
        Asset source, deployed;
        bool separate {};
    };
} // namespace Piccolo
