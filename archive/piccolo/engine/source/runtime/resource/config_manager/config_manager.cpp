#include "runtime/resource/config_manager/config_manager.h"

#include <map>
#include <utility>

#include <filesystem>
#include <fstream>
#include <string>

namespace Piccolo
{
    void ConfigManager::initialize(const std::filesystem::path& config_file_path)
    {
        // Resolve roots after parsing: paths in a project file need not follow BinaryRootFolder.
        std::ifstream input(config_file_path);
        std::map<std::string, std::string, std::less<>> values;
        for (std::string line; std::getline(input, line);)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            const auto split = line.find('=');
            if (split != std::string::npos && split && split + 1 < line.size())
                values.insert_or_assign(line.substr(0, split), line.substr(split + 1));
        }

        *this = ConfigManager {};
        if (auto root = values.find("BinaryRootFolder"); root != values.end())
            m_root_folder = config_file_path.parent_path() / root->second;
        const std::pair<const char*, std::filesystem::path*> paths[] = {
            {"AssetFolder", &m_asset_folder}, {"SchemaFolder", &m_schema_folder},
            {"BigIconFile", &m_editor_big_icon_path}, {"SmallIconFile", &m_editor_small_icon_path},
            {"FontFile", &m_editor_font_path},
#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
            {"JoltAssetFolder", &m_jolt_physics_asset_folder},
#endif
        };
        for (const auto& [key, target] : paths)
            if (auto it = values.find(key); it != values.end())
                *target = m_root_folder / it->second;
        const std::pair<const char*, std::string*> urls[] = {
            {"DefaultWorld", &m_default_world_url}, {"GlobalRenderingRes", &m_global_rendering_res_url},
            {"GlobalParticleRes", &m_global_particle_res_url}, {"ProjectSettings", &m_project_settings_url}};
        for (const auto& [key, target] : urls)
            if (auto it = values.find(key); it != values.end())
                *target = std::move(it->second);
    }

    const std::filesystem::path& ConfigManager::getRootFolder() const { return m_root_folder; }

    const std::filesystem::path& ConfigManager::getAssetFolder() const { return m_asset_folder; }

    const std::filesystem::path& ConfigManager::getSchemaFolder() const { return m_schema_folder; }

    const std::filesystem::path& ConfigManager::getEditorBigIconPath() const { return m_editor_big_icon_path; }

    const std::filesystem::path& ConfigManager::getEditorSmallIconPath() const { return m_editor_small_icon_path; }

    const std::filesystem::path& ConfigManager::getEditorFontPath() const { return m_editor_font_path; }

    const std::string& ConfigManager::getDefaultWorldUrl() const { return m_default_world_url; }

    const std::string& ConfigManager::getGlobalRenderingResUrl() const { return m_global_rendering_res_url; }

    const std::string& ConfigManager::getGlobalParticleResUrl() const { return m_global_particle_res_url; }

#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
    const std::filesystem::path& ConfigManager::getJoltPhysicsAssetFolder() const { return m_jolt_physics_asset_folder; }
#endif

} // namespace Piccolo
