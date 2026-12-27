#include "story_editor_document.h"
#include "editor/include/editor_projects.h"

#include "runtime/core/meta/json_format.h"
#include "runtime/function/story/story_asset.h"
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
        const bool standalone = m_kind != Kind::Story;
        const char* suffix = m_kind == Kind::Table ? ".table" : m_kind == Kind::Prefab ? ".object" : ".material";
        message = m_kind == Kind::UI ? "请选择 asset/ui 下的 JSON 文件。" :
                  standalone ? std::string("请从 Assets 打开 *") + suffix + ".json。" : "请先打开配置了剧情 JSON 的关卡。";
        if (!context.m_asset_manager || !context.m_config_manager || relative.has_root_path() ||
            relative.extension() != ".json" || relative != relative.lexically_normal() || *relative.begin() == ".." ||
            url.find('\0') != std::string::npos ||
            (standalone && m_kind != Kind::UI && relative.stem().extension() != suffix) ||
            context.m_config_manager->getAssetFolder().empty())
            return false;
        const auto deployedRoot = context.m_config_manager->getAssetFolder();
        const auto deployedPath = context.m_asset_manager->getFullPath(url).lexically_normal();
        auto sourceRoot = deployedRoot, sourcePath = deployedPath;
#if defined(PICCOLO_AUTHORING_ROOT) || defined(PICCOLO_GAME_SOURCE)
        std::error_code ec;
#ifdef PICCOLO_AUTHORING_ROOT
        const auto project = fs::absolute(PICCOLO_AUTHORING_ROOT, ec);
#else
        const auto project = fs::absolute(PICCOLO_GAME_SOURCE, ec);
#endif
        if (ec) return false;
        sourceRoot = project / "asset";
        sourcePath = project / relative;
#endif
        separate = sourcePath != deployedPath;
        parts.clear();
        auto read = [&](const fs::path& path, Json& value, std::string& error) {
            const auto local = path.lexically_relative(relative.parent_path());
            Part part;
            part.source.root = sourceRoot;
            part.source.path = sourcePath.parent_path()/local;
#ifdef PICCOLO_GAME_RUNTIME
            const auto owner = authoringProject(path);
            part.source.root = owner / "asset";
            part.source.path = owner / path;
#endif
            part.deployed.root = deployedRoot;
            part.deployed.path = deployedPath.parent_path()/local;
            auto& a = part.source;
            auto& b = part.deployed;
            if (!a.read(a.original,a.exists) || (separate && !b.read(b.original,b.exists)) ||
                (!standalone && !a.exists && !b.exists))
            {
                error = "无法读取资源：" + path.generic_string();
                return false;
            }
            if (!a.exists && !b.exists)
            {
                value = Json();
                parts.push_back(std::move(part));
                return true;
            }
            value = Json::parse(a.exists ? a.original : b.original,error);
            if (!error.empty())
            {
                error = path.generic_string() + "：" + error;
                return false;
            }
            part.value = value;
            parts.push_back(std::move(part));
            return true;
        };
        if (standalone)
        {
            sections = Json();
            message.clear();
            if (!read(relative, draft, message)) return false;
        }
        else
        {
            if (!readStorySections(relative, read, draft, message, &sections)) return false;
            size_t index = 1;
            for (const auto& [key, _] : sections.object_items()) parts[index++].key = key;
        }
        if (!standalone)
        {
            if (!draft["states"].is_object())
            {
                message = "无法解析剧情，需包含 states 对象。";
                return false;
            }
            if (draft["states"].object_items().count(""))
            {
                message = "剧情含空状态 ID，请为其指定名称后重新打开。";
                return false;
            }
        }
        else if ((parts.front().source.exists || parts.front().deployed.exists) &&
                 (!draft.is_object() || (m_kind == Kind::Table && !draft["schema"].is_object())))
        {
            message = m_kind == Kind::Table ? "无法解析数据表，需包含 schema 对象。" : "资源根节点必须是 JSON 对象。";
            return false;
        }
        message.clear();
        return true;
    }

    bool StoryDocument::publish(const Json& draft, std::string& message)
    {
        for (const auto& part : parts)
            if (!part.source.unchanged() || (separate && !part.deployed.unchanged()))
            {
                message = "文件已被外部修改或正在保存，未覆盖：" + part.source.path.filename().string();
                return false;
            }
        auto entry = draft.object_items();
        for (const auto& [key, _] : sections.object_items()) entry.erase(key);
        if (sections.is_object()) entry["sections"] = sections;
        const Json main(std::move(entry));
        struct Write { Asset* asset; std::string bytes; };
        std::vector<Write> pending;
        for (auto& part : parts)
        {
            const auto& value = part.key.empty() ? main : draft[part.key];
            std::string bytes;
            if (part.source.exists && value == part.value)
            {
                bytes = part.source.original;
                if (bytes.back()!='\n') bytes += '\n';
            }
            else
            {
                formatJson(value,bytes);
                bytes += '\n';
            }
            if (!part.source.exists || part.source.original != bytes) pending.push_back({&part.source,bytes});
            if (separate && (!part.deployed.exists || part.deployed.original != bytes))
                pending.push_back({&part.deployed,std::move(bytes)});
        }
        std::error_code ec;
        size_t written = 0;
        for (const auto& edit : pending)
        {
            const auto& path = edit.asset->path;
            fs::create_directories(path.parent_path(),ec);
            if (ec || !edit.asset->unchanged() || !AssetManager::writeJson(path,edit.bytes.substr(0,edit.bytes.size()-1)))
            {
                message = "保存失败，保留草稿：" + path.filename().string();
                while (written)
                {
                    const auto& prior = *pending[--written].asset;
                    if (!prior.exists) fs::remove(prior.path,ec);
                    else
                    {
                        auto stage = prior.path;
                        stage += ".saving";
                        std::ofstream restore(stage,std::ios::binary);
                        restore << prior.original;
                        restore.close();
                        if (restore) fs::rename(stage,prior.path,ec);
                        else ec = std::make_error_code(std::errc::io_error);
                    }
                    if (ec) message += "；无法回滚：" + prior.path.generic_string();
                }
                return false;
            }
            ++written;
        }
        for (auto& edit : pending)
        {
            edit.asset->original = std::move(edit.bytes);
            edit.asset->exists = true;
        }
        for (auto& part : parts) part.value = part.key.empty() ? main : draft[part.key];
        message = m_kind == Kind::Story ? "已保存并发布。试玩将在空闲时更新。" : "已保存并发布。";
        return true;
    }
} // namespace Piccolo
