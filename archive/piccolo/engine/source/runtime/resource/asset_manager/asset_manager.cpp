#include "runtime/resource/asset_manager/asset_manager.h"

#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/function/global/global_context.h"
#include "runtime/platform/file_service/file_service.h"

#include <filesystem>

namespace Piccolo
{
    // Layer 1 (IO). size is probed via the "read at end" open so an empty
    // result distinguishes "cannot open" from "cannot read".
    bool AssetManager::loadJson(const std::string& asset_url, Json& asset_json) const
    {
        const auto path = getFullPath(asset_url);
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const std::streamsize size = file.tellg();
        if (size < 0)
        {
            LOG_ERROR("Cannot open {}", path.generic_string());
            return false;
        }

        std::string buffer(static_cast<size_t>(size), '\0');
        if (!file.seekg(0) || !file.read(buffer.data(), size))
        {
            LOG_ERROR("Cannot read {}", path.generic_string());
            return false;
        }
        std::string error;
        asset_json = Json::parse(buffer, error);
        if (!error.empty())
        {
            LOG_ERROR("Cannot parse {} ({})", asset_url, error);
            return false;
        }
        return true;
    }

    // Atomic write: stage under a sibling "<name>.saving" file, flush, then
    // rename over the target. Readers therefore never observe a torn file,
    // and the staging name is what makes the ".saving" checks in
    // asset_move.cpp and AssetRegistry meaningful.
    bool AssetManager::writeJson(const std::filesystem::path& path, const std::string& contents)
    {
        if (path.empty()) return false;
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

    void AssetManager::refreshRegistry() const
    {
        const auto& config = *g_runtime_global_context.m_config_manager;
        if (!config.getAssetFolder().empty())
            m_registry.refresh(config.getRootFolder(), config.getAssetFolder(), FileSystem{}.getFiles(config.getAssetFolder()));
    }

    // Layer 3 (address resolution):
    //   "asset://<id>"   -> registry-resolved project file path, lazily
    //                      scanning once; an unknown ID yields an empty path
    //                      (callers report their own load failure).
    //   "<relative path>" -> rooted at the project root, no registry lookup,
    //                      so authoring paths keep working without a scan.
    std::filesystem::path AssetManager::getFullPath(const std::string& relative_path) const
    {
        const auto& root = g_runtime_global_context.m_config_manager->getRootFolder();
        if (relative_path.compare(0, 8, "asset://") == 0)
        {
            if (!m_registry.scanned()) refreshRegistry();
            const auto* asset = m_registry.resolve(relative_path);
            return asset ? std::filesystem::absolute(root / asset->path) : std::filesystem::path{};
        }
        return std::filesystem::absolute(root / relative_path);
    }
} // namespace Piccolo
