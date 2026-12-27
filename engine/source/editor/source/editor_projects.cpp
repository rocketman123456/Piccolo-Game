#include "editor/include/editor_projects.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>

namespace Piccolo
{
    namespace
    {
        namespace fs = std::filesystem;

        // Project selection runs before the engine and its AssetManager start.
        Json readJson(const fs::path& path)
        {
            std::ifstream file(path);
            if (!file) return {};
            std::string error;
            return Json::parse(std::string(std::istreambuf_iterator<char>(file), {}), error);
        }

        bool assetExists(const fs::path& root, const fs::path& url)
        {
            std::error_code ec;
            return !url.empty() && *url.begin() == "asset" && url == url.lexically_normal() &&
                   fs::is_regular_file(root / url, ec);
        }

        bool owns(const GameProject& project, const fs::path& url)
        {
            const auto& assets = project.privateAssets;
            return std::find(assets.begin(), assets.end(), url) != assets.end();
        }
    }

    bool GameProject::readConfig(ConfigManager& result, const ConfigManager& base) const
    {
        if (!error.empty()) return false;
        result.initialize(config);
        const auto& root = result.getRootFolder();
        return result.getAssetFolder().lexically_normal() == base.getAssetFolder().lexically_normal() &&
               result.getProjectSettingsUrl() == base.getProjectSettingsUrl() &&
               (world.empty() || result.getDefaultWorldUrl() == world) &&
               assetExists(root, result.getDefaultWorldUrl()) && assetExists(root, result.getGlobalRenderingResUrl());
    }

    bool EditorProjects::initialize(fs::path& config, const std::string& requested, bool smoke)
    {
        ConfigManager base;
        base.initialize(config);
        const auto root = base.getRootFolder().lexically_normal();
        if (base.getProjectSettingsUrl().empty()) return requested.empty();
        const auto settings = readJson(root / base.getProjectSettingsUrl());
        if (!settings.is_object()) return false;
        const auto& list = settings["projects"];
        if (list.is_null()) return requested.empty();
        if (!list.is_array()) return false;
        entries.reserve(list.array_items().size());
        for (const auto& item : list.array_items())
        {
            GameProject project;
            project.id = item["id"].string_value();
            project.name = item["name"].string_value();
            project.menu = "项目  /  " + project.name;
            project.description = item["description"].string_value();
            const auto& ini = item["config"].string_value();
            if (project.id.empty() || project.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos ||
                project.name.empty() || std::any_of(entries.begin(), entries.end(), [&](const auto& p) { return p.id == project.id; }))
                return false;
            if (!item["private_assets"].is_null() && !item["private_assets"].is_array()) return false;
            for (const auto& asset : item["private_assets"].array_items())
            {
                const fs::path path(asset.string_value());
                if (path.empty() || *path.begin() != "asset" || path != path.lexically_normal() || owns(project, path) ||
                    std::any_of(entries.begin(), entries.end(), [&](const auto& p) { return owns(p, path); })) return false;
                project.privateAssets.push_back(path);
            }
            project.config = (root / ini).lexically_normal().string();
            ConfigManager candidate;
            if (ini.empty() || fs::path(ini).filename() != ini || !project.readConfig(candidate, base))
                project.error = "请检查启动配置、世界和渲染资源：" + ini;
            else
            {
                project.world = candidate.getDefaultWorldUrl();
                const auto world = readJson(root / project.world);
                project.level = world["default_level_url"].string_value();
                if (!assetExists(root, project.level) || !world["level_urls"].is_array())
                    project.error = "请检查开局关卡：" + project.world;
                project.levels.push_back(project.level);
                for (const auto& levels : {world["level_urls"], item["extra_levels"]})
                    for (const auto& level : levels.array_items())
                        if (!level.string_value().empty() && level.string_value() != project.level)
                            project.levels.push_back(level.string_value());
            }
            if (!project.error.empty()) std::fprintf(stderr, "%s：%s\n", project.name.c_str(), project.error.c_str());
            entries.push_back(std::move(project));
        }
        if (entries.empty()) return requested.empty();
        preference = root / "editor-project.json";
        const auto selected = !smoke && requested.empty() ? readJson(preference).string_value() : requested;
        for (const auto& entry : entries)
        {
            if (!entry.error.empty()) continue;
            if (entry.id == selected)
            {
                current = &entry;
                break;
            }
            if (!current && requested.empty()) current = &entry;
        }
        if (!current) return false;
        config = current->config;
        return true;
    }

    bool EditorProjects::allows(const std::string& level) const
    {
        return !current || std::find(current->levels.begin(), current->levels.end(), level) != current->levels.end();
    }

    bool EditorProjects::reserved(const fs::path& url) const
    {
        for (const auto& entry : entries)
            if (entry.world == url || owns(entry, url) ||
                std::find(entry.levels.begin(), entry.levels.end(), url) != entry.levels.end()) return true;
        return false;
    }

#ifdef PICCOLO_GAME_RUNTIME
    fs::path authoringProject(const fs::path& url)
    {
        const fs::path shared(PICCOLO_GAME_SOURCE);
        for (const auto& entry : editorProjects.entries)
            if (owns(entry, url)) return shared.parent_path() / entry.id;
        return shared;
    }
#endif

    bool EditorProjects::remember() const
    {
        return AssetManager::writeJson(preference, Json(current->id).dump());
    }
}
