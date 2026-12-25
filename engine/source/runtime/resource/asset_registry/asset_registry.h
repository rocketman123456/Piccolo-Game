#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Piccolo
{
    struct AssetRecord
    {
        std::string id, reference, path, type, error, fingerprint;
        // Root-relative paths, sorted and unique. Unresolved references remain visible.
        std::vector<std::string> dependencies, missing;
    };

    class AssetRegistry
    {
    public:
        using Paths = std::vector<std::string>;

        // Both the runtime and the editor feed their directory listing here. Only changed files are read.
        void refresh(const std::filesystem::path& root, const std::filesystem::path& assets,
                     const std::vector<std::filesystem::path>& files);
        const AssetRecord* find(const std::string& path) const;
        const AssetRecord* findById(const std::string& id) const;
        const AssetRecord* resolve(const std::string& reference) const;
        const AssetRecord* resolveTyped(const std::string& reference, const std::string& type) const;
        const Paths& assetsOfType(const std::string& type) const;
        const Paths& users(const std::string& path) const;
        const auto& types() const { return m_types; }
        // Returns the first owner that spells the path rather than its stable ID.
        const std::string* pathUser(const std::string& path) const;
        Paths takeChangedAssets();
        bool scanned() const { return m_scanned; }
        const std::string& storageError() const { return m_storage_error; }
        static std::string fileType(const std::filesystem::path& path);

    private:
        struct Identity { std::string id, fingerprint; bool present {false}; };
        struct Stamp
        {
            std::filesystem::file_time_type time;
            std::uintmax_t size;
        };
        struct Entry
        {
            AssetRecord record;
            Stamp stamp;
            Paths references; // Authored paths or asset:// IDs, resolved after discovery.
        };
        std::filesystem::path m_root, m_assets, m_manifest;
        std::map<std::string, Identity> m_catalog; // Retains identities of temporarily absent assets.
        std::map<std::string, Entry> m_entries;
        std::map<std::string, std::string> m_ids;
        std::map<std::string, Paths> m_types, m_users;
        std::set<std::string> m_changed;
        std::string m_storage_error;
        bool m_scanned {false}, m_dirty {false}, m_manifest_valid {true};
        std::string m_manifest_bytes;
        friend class AssetManager;
        void moved(const std::string& from, const std::string& to);
        void loadManifest();
        void saveManifest();
        void rebuildIndices();
    };
}
