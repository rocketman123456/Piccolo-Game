#include "runtime/resource/asset_manager/asset_manager.h"

#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/function/global/global_context.h"

#include <filesystem>

namespace Piccolo
{
    bool AssetManager::loadJson(const std::string& asset_url, Json& asset_json) const
    {
        const auto path = getFullPath(asset_url);
        std::ifstream file(path);
        if (!file)
        {
            LOG_ERROR("Cannot open {}", path.generic_string());
            return false;
        }

        std::ostringstream buffer;
        buffer << file.rdbuf();
        std::string error;
        asset_json = Json::parse(buffer.str(), error);
        if (!error.empty())
        {
            LOG_ERROR("Cannot parse {} ({})", asset_url, error);
            return false;
        }
        return true;
    }

    bool AssetManager::writeJson(const std::filesystem::path& path, const std::string& contents)
    {
        auto staging = path;
        staging += ".saving";
        std::ofstream file(staging, std::ios::binary | std::ios::trunc);
        if (!file)
            return false;
        file << contents << '\n';
        file.close();
        std::error_code error;
        if (file)
        {
            std::filesystem::rename(staging, path, error);
            if (!error)
                return true;
        }
        std::filesystem::remove(staging, error);
        return false;
    }

    std::filesystem::path AssetManager::getFullPath(const std::string& relative_path) const
    {
        return std::filesystem::absolute(g_runtime_global_context.m_config_manager->getRootFolder() / relative_path);
    }
} // namespace Piccolo
