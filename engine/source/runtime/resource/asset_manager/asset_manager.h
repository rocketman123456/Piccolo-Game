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
    class AssetManager
    {
    public:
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

        bool loadJson(const std::string& asset_url, Json& asset_json) const;

        template<typename AssetType>
        bool saveAsset(const AssetType& out_asset, const std::string& asset_url) const
        {
            return writeJson(getFullPath(asset_url), Serializer::write(out_asset).dump());
        }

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
        mutable AssetRegistry m_registry;

    };
} // namespace Piccolo
