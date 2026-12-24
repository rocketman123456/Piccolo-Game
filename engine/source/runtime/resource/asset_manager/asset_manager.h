#pragma once

#include "runtime/core/base/macro.h"
#include "runtime/core/meta/serializer/serializer.h"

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

        static bool writeJson(const std::filesystem::path& path, const std::string& contents);
        std::filesystem::path getFullPath(const std::string& relative_path) const;

    };
} // namespace Piccolo
