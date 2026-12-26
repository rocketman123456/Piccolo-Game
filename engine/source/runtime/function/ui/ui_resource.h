#pragma once

#include "runtime/core/meta/json.h"
#include <filesystem>
#include <map>

namespace Piccolo::UI
{
    struct Resources
    {
        using Path = std::filesystem::path;
        std::map<Path, std::filesystem::file_time_type> files;
        Json root;
        bool changed() const;
        void compile(const Json* source, const Path& file);
    };
}
