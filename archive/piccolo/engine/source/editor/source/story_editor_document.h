#pragma once

#include "runtime/core/meta/json.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Piccolo
{
    // The source asset is authoritative; the deployed copy can be stale or missing.
    class StoryDocument
    {
    public:
        enum class Kind { Story, Table, Prefab, Material, UI };
        StoryDocument() = default;
        explicit StoryDocument(Kind kind) : m_kind(kind) {}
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
        struct Part
        {
            std::string key;
            Asset source, deployed;
            Json value;
        };
        std::vector<Part> parts;
        Json sections;
        bool separate {};
        Kind m_kind {Kind::Story};
    };
} // namespace Piccolo
