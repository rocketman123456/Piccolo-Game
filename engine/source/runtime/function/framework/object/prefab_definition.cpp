#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/framework/object/prefab_patch.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <unordered_set>

namespace Piccolo
{
    namespace
    {
        Json writePath(const Json& node, const Json::array& path, size_t n, const Json& value)
        {
            if (n == path.size()) return value;
            auto fields = node.object_items();
            const auto& key = path[n].string_value();
            fields[key] = writePath(node[key], path, n + 1, value);
            return fields;
        }

        void checkRows(const Json& resolved, bool validateResources)
        {
            if (!resolved["components"].is_array()) throw SerializationError("Expected prefab components array");
            std::unordered_set<std::string> seen;
            bool needsTransform = false;
            for (const auto& row : resolved["components"].array_items())
            {
                const auto& name = row["$typeName"].string_value();
                const auto* meta = ComponentMeta::find(name);
                if (!meta || !seen.insert(name).second || !row["$context"].is_object())
                    throw SerializationError("Unknown, duplicate or malformed component: " + name);
                PrefabPatch::validateEntry(row, name, false);
                if (validateResources)
                {
                    try { meta->normalize(row["$context"], true); }
                    catch (const SerializationError& e) { throw SerializationError(name + ": " + e.what()); }
                    needsTransform |= meta->requires_transform;
                }
            }
            if (needsTransform && !seen.count("TransformComponent")) throw SerializationError("Missing required TransformComponent");
        }

        bool parentURL(const std::string& url)
        {
            if (url.find('\0') != std::string::npos) return false;
            if (url.compare(0, 8, "asset://") == 0) return url.size() > 8;
            std::filesystem::path path(url);
            return !path.has_root_path() && path == path.lexically_normal() && *path.begin() != ".." &&
                   path.extension() == ".json" && path.stem().extension() == ".object";
        }
    }

    Json applyPrefabFields(const std::string& type, const Json& context, const Json& edits)
    {
        const auto* meta = ComponentMeta::find(type);
        if (!meta || !context.is_object()) throw SerializationError("Missing prefab component: " + type);
        // Validate against the same default-expanded schema used by instance overrides.
        PrefabPatch::apply(meta->normalize(context, false), edits);
        Json result = context;
        for (const auto& edit : edits.array_items())
            result = writePath(result, edit["path"].array_items(), 0, edit["value"]);
        return result;
    }

    Json composePrefab(const Json& local, const Json& parent)
    {
        const auto& rows = local["components"];
        if (!rows.is_array()) throw SerializationError("Expected prefab components array");
        if (parent.is_null()) return local; // Legacy definitions retain their original data and order.
        auto effective = parent["components"].array_items();
        std::unordered_set<std::string> seen;
        for (const auto& row : rows.array_items())
        {
            const auto& type = row["$typeName"].string_value();
            if (type.empty() || !seen.insert(type).second) throw SerializationError("Invalid or duplicate component: " + type);
            auto base = std::find_if(effective.begin(), effective.end(), [&](const Json& item) { return item["$typeName"] == type; });
            PrefabPatch::validateEntry(row, type, base != effective.end());
            if (PrefabPatch::removed(row)) effective.erase(base);
            else if (row["$edit"].is_array())
            {
                auto item = base->object_items();
                item["$context"] = applyPrefabFields(type, (*base)["$context"], row["$edit"]);
                *base = std::move(item);
            }
            else if (base == effective.end()) effective.push_back(row);
            else *base = row;
        }
        auto result = local.object_items();
        result["components"] = std::move(effective);
        return result;
    }

    Json resolvePrefab(const std::string& url, const Json& local, const PrefabReader& read)
    {
        if (!local.object_items().count("parent")) return composePrefab(local, {});
        std::vector<Json> chain {local};
        std::unordered_set<std::string> seen {url};
        while (chain.back().object_items().count("parent"))
        {
            const auto ref = chain.back()["parent"].string_value();
            if (ref.empty() || !parentURL(ref)) throw SerializationError("Invalid parent prefab: " + ref);
            if (!seen.insert(ref).second) throw SerializationError("Prefab inheritance cycle: " + ref);
            Json ancestor;
            std::string error;
            if (!read(ref, ancestor, error)) throw SerializationError(error.empty() ? "Cannot read parent: " + ref : error);
            chain.push_back(std::move(ancestor));
        }
        Json resolved;
        for (auto it = chain.rbegin(); it != chain.rend(); ++it)
        {
            resolved = composePrefab(*it, resolved);
            // A child or level instance may supply the transform or replace resource data;
            // check ambiguity here and validate the actual composition at its point of use.
            checkRows(resolved, false);
        }
        return resolved;
    }

    bool loadPrefab(const AssetManager& assets, const std::string& url, Json& result, std::string& error)
    {
        try
        {
            Json local;
            if (!assets.loadJson(url, local)) throw SerializationError("Cannot read prefab: " + url);
            result = resolvePrefab(url, local, [&](const auto& ref, Json& out, std::string&) { return assets.loadJson(ref, out); });
            return true;
        }
        catch (const SerializationError& e) { error = e.what(); return false; }
    }

    void validatePrefab(const Json& resolved) { checkRows(resolved, true); }
}
