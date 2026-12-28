#pragma once

#include "runtime/core/base/macro.h"
#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/resource/asset_registry/asset_registry.h"

#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>

#include "_generated/serializer/all_serializer.h"

namespace Piccolo
{
    // Disk-to-memory boundary for assets, on three layers:
    //   1. IO: loadJson/writeJson read and atomically write raw files;
    //   2. decode: loadAsset/saveAsset move between Json and reflected types;
    //   3. address resolution: getFullPath maps relative paths and stable
    //      asset:// references to project files via AssetRegistry (the cache).
    // The registry is the only cached state; decoded assets themselves are not
    // cached here - systems own their copies and reload through this manager.
    class AssetManager
    {
    public:
        // Full pipeline: resolve the URL, parse the file, decode into a
        // default-constructed out_asset. Missing fields keep their defaults;
        // a malformed file logs the URL plus the nested field error and
        // leaves out_asset partially decoded but returns false.
        template<typename AssetType>
        bool loadAsset(const std::string& asset_url, AssetType& out_asset) const
        {
            Json asset_json;
            if (!loadJson(asset_url, asset_json))
                return false;
            try
            {
                Serializer::read(asset_json, out_asset);
                return true;
            }
            catch (const SerializationError& error)
            {
                LOG_ERROR("Cannot decode {} ({})", asset_url, error.what());
                return false;
            }
        }

        // Raw file access: resolve the URL, read the bytes, parse. Fails
        // (with a log) on unopenable, unreadable, or malformed files; on
        // failure asset_json is left untouched.
        bool loadJson(const std::string& asset_url, Json& asset_json) const;

        // Inverse of loadAsset. No validation: whatever the in-memory value
        // holds is written, so callers validate before saving.
        template<typename AssetType>
        bool saveAsset(const AssetType& out_asset, const std::string& asset_url) const
        {
            return writeJson(getFullPath(asset_url), Serializer::write(out_asset).dump());
        }

        // Registry access doubles as the cache boundary: refreshes are lazy
        // (asset:// resolution triggers one) and cheap for unchanged files.
        AssetRegistry& registry() { return m_registry; }
        const AssetRegistry& registry() const { return m_registry; }
        void refreshRegistry() const;
        // No overwrite or reference rewriting. A separate authoring tree must agree with the deployment.
        bool moveAsset(const std::string& from, const std::string& to, std::string& error,
                       const std::filesystem::path& authoringRoot = {}, const std::string& expectedId = {},
                       const std::string& expectedFingerprint = {});

        static bool writeJson(const std::filesystem::path& path, const std::string& contents);
        std::filesystem::path getFullPath(const std::string& relative_path) const;
    private:
        // Mutable so const load/getFullPath paths can lazily scan once.
        mutable AssetRegistry m_registry;
    };
} // namespace Piccolo
