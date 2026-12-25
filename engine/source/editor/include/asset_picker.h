#pragma once

#include <string>

namespace Piccolo
{
    class AssetRegistry;
    inline constexpr char assetDragPayload[] = "PICCOLO_ASSET_ID";
    // Returns a reference borrowed from the index until the next refresh, or nullptr if unchanged.
    // A healthy catalog supplies stable URLs; clicking a path-based selection upgrades that reference.
    const std::string* drawAssetPicker(const AssetRegistry& index, const char* assetType,
                                       const std::string& value, bool allowEmpty = true);
} // namespace Piccolo
