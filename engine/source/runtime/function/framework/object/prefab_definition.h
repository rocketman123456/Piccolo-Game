#pragma once

#include "runtime/core/meta/json.h"
#include <functional>
#include <string>

namespace Piccolo
{
    class AssetManager;
    using PrefabReader = std::function<bool(const std::string&, Json&, std::string&)>;

    // Only local components are stored on disk. A derived definition uses the same
    // $context / $edit / $remove representation as a level instance.
    Json composePrefab(const Json& local, const Json& parent);
    Json resolvePrefab(const std::string& url, const Json& local, const PrefabReader& read);
    bool loadPrefab(const AssetManager& assets, const std::string& url, Json& result, std::string& error);
    void validatePrefab(const Json& resolved);

    // Write only selected fields into authored JSON (including fields implicit in defaults),
    // keeping unrelated keys that a typed serializer would otherwise strip.
    Json applyPrefabFields(const std::string& type, const Json& context, const Json& edits);
}
