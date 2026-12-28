#include "runtime/resource/asset_registry/asset_registry.h"

#include "runtime/core/meta/json.h"
#include "runtime/platform/path/path.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>

namespace Piccolo
{
    namespace fs = std::filesystem;
    namespace
    {
        using Paths = AssetRegistry::Paths;
        constexpr std::uint64_t basis = 14695981039346656037ULL;
        std::uint64_t hashBytes(std::uint64_t hash, const char* data, size_t size)
        {
            for (size_t i = 0; i < size; ++i)
                hash = (hash ^ static_cast<unsigned char>(data[i])) * 1099511628211ULL;
            return hash;
        }
        std::string normalize(const std::string& path) { return fs::path(path).lexically_normal().generic_string(); }
        void unique(Paths& paths)
        {
            std::sort(paths.begin(), paths.end());
            paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
        }
        const Paths& indexed(const std::map<std::string, Paths>& index, const std::string& key)
        {
            static const Paths empty;
            const auto it = index.find(key);
            return it == index.end() ? empty : it->second;
        }
        const char* pickerType(const std::string& type)
        {
            if (type == "wav" || type == "flac" || type == "mp3") return "AudioClip";
            if (type == "png" || type == "jpg" || type == "jpeg" || type == "tga" || type == "bmp") return "Texture";
            if (type == "obj" || type == "mesh_bind" || type == "mesh") return "Mesh";
            if (type == "material") return "Material";
            if (type == "animation_clip") return "AnimationClip";
            if (type == "skeleton") return "Skeleton";
            if (type == "skeleton_mask") return "SkeletonMask";
            return nullptr;
        }
        void collect(const Json& value, const std::string& prefix, Paths& refs)
        {
            if (value.is_string())
            {
                const auto& s = value.string_value();
                if (s.find("{value}") != std::string::npos) return;
                if (s.compare(0, 8, "asset://") == 0) refs.push_back(s);
                else if (!s.empty() && (s.compare(0, prefix.size(), prefix) == 0 || s.compare(0, 2, "./") == 0))
                {
                    const auto path = normalize(s);
                    if (!prefix.empty() || (!fs::path(path).has_root_path() && fs::path(path).has_extension()))
                        refs.push_back(path);
                }
            }
            else if (value.is_array())
                for (const auto& item : value.array_items()) collect(item, prefix, refs);
            else if (value.is_object())
                for (const auto& [key, item] : value.object_items())
                {
                    // Project settings also use asset URLs as dictionary keys.
                    if (!prefix.empty() && key.compare(0, prefix.size(), prefix) == 0) refs.push_back(normalize(key));
                    collect(item, prefix, refs);
                }
        }
        std::string inspect(const fs::path& file, const std::string& url, const std::string& prefix,
                            Paths& refs, std::string& error)
        {
            std::ifstream input(file, std::ios::binary);
            if (!input) { error = "Cannot read asset"; return {}; }
            std::uint64_t hash = basis;
            // Mesh payloads contain only numeric buffers. Do not materialize millions of JSON
            // nodes just to discover that they have no outgoing references.
            const auto subtype = file.stem().extension();
            if (file.extension() == ".json" && subtype != ".mesh" && subtype != ".mesh_bind")
            {
                std::string bytes(std::istreambuf_iterator<char>(input), {});
                hash = hashBytes(hash, bytes.data(), bytes.size());
                const auto doc = Json::parse(bytes, error);
                if (error.empty())
                {
                    collect(doc, prefix, refs);
                    for (const auto& [table, spec] : doc["schema"].object_items())
                        for (const auto& field : spec["fields"].array_items())
                            for (const auto& pattern : field["assets"].array_items())
                            {
                                const auto& text = pattern.string_value();
                                const auto slot = text.find("{value}");
                                if (slot == std::string::npos) continue;
                                for (const auto& [row, data] : doc[table].object_items())
                                {
                                    const auto& value = data[field["key"].string_value()].string_value();
                                    if (!value.empty()) collect(text.substr(0, slot) + value + text.substr(slot + 7), prefix, refs);
                                }
                            }
                    // Story section URLs are relative to the entry document, unlike resource URLs.
                    for (const auto& [name, ref] : doc["sections"].object_items())
                    {
                        const fs::path part(ref.string_value());
                        if (!part.has_root_path() && part.extension() == ".json" && *part.begin() != "..")
                            refs.push_back((fs::path(url).parent_path() / part).lexically_normal().generic_string());
                    }
                }
            }
            else
            {
                std::array<char, 32768> buffer;
                do
                {
                    input.read(buffer.data(), buffer.size());
                    hash = hashBytes(hash, buffer.data(), static_cast<size_t>(input.gcount()));
                } while (input);
            }
            if (input.bad()) { error = "Cannot read asset"; return {}; }
            unique(refs);
            return std::to_string(hash);
        }
    }

    std::string AssetRegistry::fileType(const fs::path& path)
    {
        auto [extension, subtype, component] = Path::getFileExtensions(path);
        if (extension == ".json" && subtype.size() > 1)
            extension = subtype == ".component" && component.size() > 1 ? component + subtype : subtype;
        return extension.empty() ? "" : extension.substr(1);
    }

    void AssetRegistry::loadManifest()
    {
        std::error_code ec;
        if (!fs::exists(m_manifest, ec) && !ec) return;
        std::ifstream file(m_manifest, std::ios::binary);
        std::string bytes(std::istreambuf_iterator<char>(file), {}), error;
        const auto doc = Json::parse(bytes, error);
        std::set<std::string> ids;
        m_manifest_valid = file.is_open() && !file.bad() && error.empty() && doc["version"].int_value() == 1 && doc["assets"].is_object();
        if (m_manifest_valid)
            for (const auto& [path, item] : doc["assets"].object_items())
            {
                const auto& id = item["id"].string_value();
                if (id.empty() || !ids.insert(id).second || !item["fingerprint"].is_string())
                { m_manifest_valid = false; break; }
                m_catalog.emplace(path, Identity{id, item["fingerprint"].string_value(), item["present"].bool_value()});
            }
        m_manifest_bytes = std::move(bytes);
        if (!m_manifest_valid)
        {
            m_catalog.clear();
            m_storage_error = "Cannot read identity catalog: " + m_manifest.generic_string();
        }
    }

    void AssetRegistry::moved(const std::string& from, const std::string& to)
    {
        auto identity = m_catalog.extract(from);
        identity.key() = to;
        m_catalog.erase(to); // An explicit move supersedes any deleted asset at that destination.
        m_catalog.insert(std::move(identity));
        m_dirty = true;
    }

    void AssetRegistry::saveManifest()
    {
        if (!m_dirty || !m_manifest_valid) return;
        Json::object values;
        for (const auto& [path, item] : m_catalog)
            values.emplace(path, Json::object{{"id", item.id}, {"fingerprint", item.fingerprint}, {"present", item.present}});
        const Json doc = Json::object{{"version", 1}, {"assets", std::move(values)}};
        std::error_code ec;
        const auto status = fs::symlink_status(m_manifest, ec);
        if (status.type() != fs::file_type::not_found)
        {
            std::ifstream input(m_manifest, std::ios::binary);
            if (!fs::is_regular_file(status) || !input ||
                std::string(std::istreambuf_iterator<char>(input), {}) != m_manifest_bytes || input.bad())
            { m_storage_error = "Identity catalog changed externally: " + m_manifest.generic_string(); return; }
        }
        else if (!m_manifest_bytes.empty())
        { m_storage_error = "Identity catalog was removed externally: " + m_manifest.generic_string(); return; }
        if (fs::symlink_status(m_manifest.string() + ".saving", ec).type() != fs::file_type::not_found)
        { m_storage_error = "Identity catalog staging file already exists: " + m_manifest.generic_string(); return; }
        auto bytes = doc.dump();
        if (AssetManager::writeJson(m_manifest, bytes)) { m_dirty = false; m_storage_error.clear(); bytes += '\n'; m_manifest_bytes = std::move(bytes); }
        else m_storage_error = "Cannot save identity catalog: " + m_manifest.generic_string();
    }

    void AssetRegistry::refresh(const fs::path& root, const fs::path& assets, const std::vector<fs::path>& files)
    {
        const auto base = root.lexically_normal(), folder = assets.lexically_normal();
        if (!m_scanned || base != m_root || folder != m_assets)
        {
            *this = AssetRegistry{};
            m_root = base; m_assets = folder;
            // Keep the catalog in the project, including when AssetFolder is the root itself.
            auto relative = folder.lexically_relative(base).generic_string();
            if (!relative.empty() && relative.back() == '/') relative.pop_back();
            m_manifest = (base / (".asset-registry-" + std::to_string(hashBytes(basis, relative.data(), relative.size())) + ".json")).lexically_normal();
            loadManifest();
        }
        auto prefix = folder.lexically_relative(base).generic_string();
        if (prefix == "." || prefix == "./") prefix.clear();
        else if (!prefix.empty() && prefix.back() != '/') prefix += '/';
        std::set<std::string> seen;
        std::map<std::string, std::string> fingerprints;
        bool changed = false;
        for (const auto& file : files)
        {
            if (file.lexically_normal() == m_manifest || file.extension() == ".saving") continue;
            const auto path = file.lexically_normal().lexically_relative(base).generic_string();
            if (!seen.insert(path).second) continue;
            std::error_code ec;
            const auto size = fs::file_size(file, ec);
            if (ec) continue;
            const auto time = fs::last_write_time(file, ec);
            if (ec) continue;
            auto [it, added] = m_entries.try_emplace(path);
            auto& entry = it->second;
            if (!added && entry.stamp.time == time && entry.stamp.size == size) continue;
            entry.stamp = {time, size};
            entry.record.path = path;
            entry.record.type = fileType(file);
            entry.record.error.clear(); entry.references.clear();
            fingerprints.emplace(path, inspect(file, path, prefix, entry.references, entry.record.error));
            changed = true;
            if (m_scanned) m_changed.insert(path);
        }
        for (auto it = m_entries.begin(); it != m_entries.end();)
        {
            if (seen.count(it->first)) { ++it; continue; }
            if (m_scanned) m_changed.insert(it->first);
            it = m_entries.erase(it); changed = true;
        }
        if (changed || !m_scanned)
        {
            // Pair only unambiguous disappearances/arrivals in this scan. Do not steal
            // a long-deleted asset's ID when unrelated equal content appears elsewhere.
            std::map<std::string, Paths> gone, arrived;
            std::set<std::string> used;
            for (const auto& [path, identity] : m_catalog)
            {
                used.insert(identity.id);
                if (identity.present && !identity.fingerprint.empty() && !seen.count(path)) gone[identity.fingerprint].push_back(path);
            }
            for (const auto& [path, fp] : fingerprints)
                if (!fp.empty() && !m_catalog.count(path)) arrived[fp].push_back(path);
            for (const auto& [fp, paths] : arrived)
            {
                const auto& old = indexed(gone, fp);
                if (old.size() != 1 || paths.size() != 1) continue;
                auto mapping = m_catalog.extract(old.front());
                mapping.key() = paths.front(); m_catalog.insert(std::move(mapping)); m_dirty = true;
            }
            for (const auto& [path, fp] : fingerprints)
            {
                auto& identity = m_catalog[path];
                if (identity.id.empty())
                {
                    auto number = hashBytes(basis, path.data(), path.size());
                    do { identity.id = std::to_string(number++); } while (!used.insert(identity.id).second);
                    m_dirty = true;
                }
                if (identity.fingerprint != fp) { identity.fingerprint = fp; m_dirty = true; }
                m_entries.at(path).record.id = identity.id;
                m_entries.at(path).record.reference = "asset://" + identity.id;
                m_entries.at(path).record.fingerprint = fp;
            }
            for (auto& [path, identity] : m_catalog)
            {
                const bool present = m_entries.count(path) != 0;
                if (present != identity.present) { identity.present = present; m_dirty = true; }
            }
            rebuildIndices();
        }
        saveManifest();
        m_scanned = true;
    }

    void AssetRegistry::rebuildIndices()
    {
        m_ids.clear(); m_types.clear(); m_users.clear();
        for (const auto& [path, entry] : m_entries)
        {
            m_ids.emplace(entry.record.id, path);
            m_types[entry.record.type].push_back(path);
            if (const auto* type = pickerType(entry.record.type)) m_types[type].push_back(path);
        }
        for (auto& [path, entry] : m_entries)
        {
            auto& record = entry.record;
            record.dependencies.clear(); record.missing.clear();
            for (const auto& ref : entry.references)
            {
                const auto* target = resolve(ref);
                record.dependencies.push_back(target ? target->path : ref);
                if (!target) record.missing.push_back(ref);
            }
            unique(record.dependencies);
            for (const auto& ref : record.dependencies) m_users[ref].push_back(path);
        }
    }
    const AssetRecord* AssetRegistry::find(const std::string& path) const
    {
        auto it = m_entries.find(path);
        if (it == m_entries.end()) it = m_entries.find(normalize(path));
        return it == m_entries.end() ? nullptr : &it->second.record;
    }
    const AssetRecord* AssetRegistry::resolve(const std::string& reference) const
    {
        return reference.compare(0, 8, "asset://") == 0 ? findById(reference.substr(8)) : find(reference);
    }
    const AssetRecord* AssetRegistry::resolveTyped(const std::string& reference, const std::string& type) const
    {
        const auto* record = resolve(reference);
        const auto& accepted = assetsOfType(type);
        return record && std::binary_search(accepted.begin(), accepted.end(), record->path) ? record : nullptr;
    }
    const AssetRecord* AssetRegistry::findById(const std::string& id) const
    {
        const auto it = m_ids.find(id);
        return it == m_ids.end() ? nullptr : &m_entries.at(it->second).record;
    }
    const std::string* AssetRegistry::pathUser(const std::string& path) const
    {
        for (const auto& owner : users(path))
        {
            const auto& refs = m_entries.at(owner).references;
            if (std::binary_search(refs.begin(), refs.end(), path)) return &owner;
        }
        return nullptr;
    }
    const AssetRegistry::Paths& AssetRegistry::assetsOfType(const std::string& type) const { return indexed(m_types, type); }
    const AssetRegistry::Paths& AssetRegistry::users(const std::string& path) const { return indexed(m_users, path); }
    AssetRegistry::Paths AssetRegistry::takeChangedAssets()
    {
        Paths paths(m_changed.begin(), m_changed.end());
        m_changed.clear();
        return paths;
    }
}
