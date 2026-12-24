#include "story_editor_document.h"

#include "runtime/core/meta/json_format.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace Piccolo
{
    namespace fs = std::filesystem;
    namespace
    {
        bool missing(const fs::path& path)
        {
            std::error_code ec;
            return fs::symlink_status(path, ec).type() == fs::file_type::not_found;
        }
    } // namespace

    bool StoryDocument::Asset::read(std::string& contents, bool& present) const
    {
        std::error_code ec;
        const auto absoluteRoot = fs::absolute(root, ec);
        if (ec)
            return false;
        const auto base = fs::weakly_canonical(absoluteRoot, ec);
        if (ec || base.empty())
            return false;
        const auto parent = fs::weakly_canonical(path.parent_path(), ec);
        const auto relative = parent.lexically_relative(base);
        if (ec || relative.empty() || *relative.begin() == "..")
            return false;
        present = !missing(path);
        if (!present)
            return true;
        if (!fs::is_regular_file(fs::symlink_status(path, ec)))
            return false;
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return false;
        std::ostringstream buffer;
        buffer << input.rdbuf();
        contents = buffer.str();
        return !input.bad() && !buffer.bad();
    }

    bool StoryDocument::Asset::unchanged() const
    {
        std::string bytes;
        bool present;
        auto staging = path;
        staging += ".saving";
        return read(bytes, present) && present == exists && bytes == original && missing(staging);
    }

    bool StoryDocument::load(const std::string& url, Json& draft, std::string& message)
    {
        const auto& context = g_runtime_global_context;
        const fs::path relative(url);
        message = "请先打开配置了剧情 JSON 的关卡。";
        if (!context.m_asset_manager || !context.m_config_manager || relative.has_root_path() ||
            relative.extension() != ".json" || relative != relative.lexically_normal() || *relative.begin() == ".." ||
            url.find('\0') != std::string::npos ||
            context.m_config_manager->getAssetFolder().empty())
            return false;
        deployed.root = context.m_config_manager->getAssetFolder();
        deployed.path = context.m_asset_manager->getFullPath(url).lexically_normal();
#ifdef PICCOLO_GAME_SOURCE
        std::error_code ec;
        const auto project = fs::absolute(PICCOLO_GAME_SOURCE, ec);
        if (ec)
            return false;
        source.root = project / "asset";
        source.path = project / relative;
        const auto canonical = fs::weakly_canonical(source.path, ec);
        if (ec)
            return false;
        separate = canonical != fs::weakly_canonical(deployed.path, ec);
        if (ec)
            return false;
#else
        source.root = deployed.root;
        source.path = deployed.path;
#endif
        message = "无法读取项目资产目录中的剧情：" + url;
        if (!source.read(source.original, source.exists) ||
            (separate && !deployed.read(deployed.original, deployed.exists)) || (!source.exists && !deployed.exists))
            return false;
        std::string error;
        draft = Json::parse(source.exists ? source.original : deployed.original, error);
        if (!error.empty() || !draft.is_object() || !draft["states"].is_object())
        {
            message = "无法解析剧情，需包含 states 对象：" + error;
            return false;
        }
        if (draft["states"].object_items().count(""))
        {
            message = "剧情含空状态 ID，请为其指定名称后重新打开。";
            return false;
        }
        message.clear();
        return true;
    }

    bool StoryDocument::publish(const Json& draft, std::string& message)
    {
        if (!source.unchanged() || (separate && !deployed.unchanged()))
        {
            message = "文件已被外部修改、不可访问或正在保存。未覆盖，请先备份并重新打开。";
            return false;
        }
        std::string bytes;
        formatJson(draft, bytes);
        std::error_code ec;
        fs::create_directories(source.path.parent_path(), ec);
        if (!ec && separate)
            fs::create_directories(deployed.path.parent_path(), ec);
        if (ec || (separate && !AssetManager::writeJson(deployed.path, bytes)))
        {
            message = "无法写入运行目录，请检查权限。";
            return false;
        }
        if (!AssetManager::writeJson(source.path, bytes))
        {
            message = "项目写入失败，草稿已保留。";
            if (separate)
            {
                // AssetManager appends a newline. Restore the prior bytes exactly, including its line ending.
                if (!deployed.exists)
                    fs::remove(deployed.path, ec);
                else
                {
                    auto staging = deployed.path;
                    staging += ".saving";
                    std::ofstream backup(staging, std::ios::binary | std::ios::trunc);
                    backup << deployed.original;
                    backup.close();
                    if (backup)
                        fs::rename(staging, deployed.path, ec);
                    else
                        ec = std::make_error_code(std::errc::io_error);
                }
                if (ec)
                    message += "运行副本未能回滚，请检查文件。";
            }
            return false;
        }
        bytes += '\n';
        if (separate)
        {
            deployed.original = bytes;
            deployed.exists = true;
        }
        source.original = std::move(bytes);
        source.exists = true;
        message = "已保存并发布。重新载入关卡后生效。";
        return true;
    }
} // namespace Piccolo
