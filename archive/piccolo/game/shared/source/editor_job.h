#pragma once
#include "runtime/core/meta/json.h"
#include <filesystem>

namespace Narusaka
{
    Json readAssetJson(const std::filesystem::path& path);
    Json runEditorJob(const std::filesystem::path& script, Json::object request, std::string& error);
}
