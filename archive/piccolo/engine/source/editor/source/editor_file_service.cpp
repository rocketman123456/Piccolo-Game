#include "editor/include/editor_file_service.h"

#include "runtime/function/global/global_context.h"
#include "runtime/platform/file_service/file_service.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/res_type/common/world.h"

#include <algorithm>
#include <filesystem>
#include <unordered_map>

namespace Piccolo
{
    namespace
    {
        namespace fs = std::filesystem;

        std::vector<fs::path> projectConfigs(const fs::path& root)
        {
            std::vector<fs::path>  paths;
            std::error_code        error;
            fs::directory_iterator entry(root, error), end;
            for (; !error && entry != end; entry.increment(error))
            {
                const auto&     path = entry->path();
                std::error_code status_error;
                if (path.extension() == ".ini" && path.filename() != "imgui.ini" &&
                    fs::is_regular_file(entry->symlink_status(status_error)))
                    paths.push_back(path);
            }
            std::sort(paths.begin(), paths.end());
            return paths;
        }

        void sortAndCollect(EditorFileNode& folder, EditorFileNodeArray& files)
        {
            auto& children = folder.m_child_nodes;
            std::sort(children.begin(), children.end(), [](const auto& a, const auto& b) {
                const bool a_folder = a->m_file_type == "Folder";
                const bool b_folder = b->m_file_type == "Folder";
                if (a_folder != b_folder)
                    return a_folder;
                return a->m_file_name < b->m_file_name;
            });
            for (const auto& child : children)
            {
                if (child->m_file_type == "Folder")
                    sortAndCollect(*child, files);
                else
                    files.push_back(child);
            }
        }
    } // namespace

    std::string EditorFileService::renderingProfileForLevel(const std::string& level_url) const
    {
        const auto&     config   = *g_runtime_global_context.m_config_manager;
        const auto&     fallback = config.getGlobalRenderingResUrl();
        const auto&     root     = config.getRootFolder();
        std::error_code error;
        const auto      assets = fs::canonical(config.getAssetFolder(), error);
        if (error || root.empty() || !g_runtime_global_context.m_asset_manager)
            return fallback;

        const auto projectAsset = [&](const fs::path& url) {
            if (url.empty() || url.has_root_path())
                return false;
            const auto file = fs::canonical(root / url, error);
            if (error || !fs::is_regular_file(file, error))
                return false;
            const auto relative = file.lexically_relative(assets);
            return !relative.empty() && *relative.begin() != "..";
        };
        if (!projectAsset(level_url))
            return fallback;

        const auto level         = fs::path(level_url).lexically_normal();
        const auto& settings = config.getProjectSettingsUrl();
        if (!settings.empty() && projectAsset(settings))
        {
            Json project;
            if (g_runtime_global_context.m_asset_manager->loadJson(settings, project))
            {
                const auto& url = project["rendering_profiles"][level.generic_string()].string_value();
                if (projectAsset(url))
                    return url;
            }
        }
        const auto matches       = [&](const std::string& url) { return fs::path(url).lexically_normal() == level; };
        const auto containsLevel = [&](const std::string& url) {
            WorldRes world;
            return AssetRegistry::fileType(url) == "world" && fs::path(url).extension() == ".json" && projectAsset(url) &&
                   g_runtime_global_context.m_asset_manager->loadAsset(url, world) &&
                   (matches(world.m_default_level_url) ||
                    std::any_of(world.m_level_urls.begin(), world.m_level_urls.end(), matches));
        };

        // The editor's own world wins if several launch configurations share a level.
        if (containsLevel(config.getDefaultWorldUrl()))
            return fallback;
        for (const auto& path : projectConfigs(root))
        {
            ConfigManager candidate;
            candidate.initialize(path);
            const auto& profile = candidate.getGlobalRenderingResUrl();
            if (candidate.getDefaultWorldUrl() == config.getDefaultWorldUrl() ||
                !fs::equivalent(root, candidate.getRootFolder(), error) ||
                !fs::equivalent(assets, candidate.getAssetFolder(), error))
                continue;
            if (projectAsset(profile) && containsLevel(candidate.getDefaultWorldUrl()))
                return profile;
        }
        return fallback;
    }

    const AssetRegistry& EditorFileService::registry() const
    {
        static const AssetRegistry empty;
        const auto& manager = g_runtime_global_context.m_asset_manager;
        return manager ? manager->registry() : empty;
    }

    std::vector<std::string> EditorFileService::takeChangedAssets()
    {
        const auto& manager = g_runtime_global_context.m_asset_manager;
        return manager ? manager->registry().takeChangedAssets() : std::vector<std::string>{};
    }

    void EditorFileService::buildEngineFileTree()
    {
        const auto& config = *g_runtime_global_context.m_config_manager;
        const auto& assets = config.getAssetFolder();
        auto        prefix = assets.lexically_relative(config.getRootFolder()).lexically_normal();
        if (prefix.filename().empty())
            prefix = prefix.parent_path();

        m_root_node = {prefix.filename().generic_string(), "Folder", prefix.generic_string(), -1};
        m_files.clear();

        // Two identically named folders at the same depth can have different parents.
        std::unordered_map<std::string, EditorFileNode*> folders;
        const auto listing = g_runtime_global_context.m_file_system->getFiles(assets);
        const auto& manager = g_runtime_global_context.m_asset_manager;
        if (manager) manager->registry().refresh(config.getRootFolder(), assets, listing);
        const auto& settings = config.getProjectSettingsUrl();
        if (manager && !settings.empty())
        {
            Json project;
            if (manager->loadJson(settings, project))
                m_presets = project["component_presets"];
        }
        for (const auto& path : listing)
        {
            const auto* record = manager ? registry().find(path.lexically_relative(config.getRootFolder()).generic_string()) : nullptr;
            if (manager && !record) continue;
            const std::string type = record ? record->type : AssetRegistry::fileType(path);
            if (type.empty())
                continue;

            const auto relative = path.lexically_relative(assets);
            auto       location = prefix;
            auto*      parent   = &m_root_node;
            for (const auto& segment : relative.parent_path())
            {
                location /= segment;
                auto& folder = folders[location.generic_string()];
                if (!folder)
                {
                    auto node = std::make_shared<EditorFileNode>(
                        segment.generic_string(), "Folder", location.generic_string(), parent->m_node_depth + 1);
                    folder = node.get();
                    parent->m_child_nodes.push_back(std::move(node));
                }
                parent = folder;
            }
            parent->m_child_nodes.push_back(std::make_shared<EditorFileNode>(path.filename().generic_string(),
                                                                             type,
                                                                             (prefix / relative).generic_string(),
                                                                             parent->m_node_depth + 1));
        }
        sortAndCollect(m_root_node, m_files);
    }
} // namespace Piccolo
