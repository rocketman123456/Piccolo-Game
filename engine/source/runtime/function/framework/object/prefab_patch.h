#pragma once

#include "runtime/core/meta/serializer/serializer.h"

#include <set>

namespace Piccolo::PrefabPatch
{
    // Paths use serialized field names. Arrays and polymorphic values are indivisible fields:
    // replacing one never accidentally merges elements from two revisions of a definition.
    inline bool record(const Json& node) { return node.is_object() && !node.object_items().count("$typeName"); }

    inline void differences(const Json& base, const Json& value, Json::array& path, Json::array& edits)
    {
        if (base == value)
            return;
        if (record(base) && record(value))
        {
            for (const auto& [key, child] : value.object_items())
            {
                path.emplace_back(key);
                differences(base[key], child, path, edits);
                path.pop_back();
            }
        }
        else
            edits.emplace_back(Json::object {{"path", path}, {"value", value}});
    }

    inline Json replace(const Json& base, const Json::array& path, size_t depth, const Json& value)
    {
        if (depth == path.size())
        {
            if (record(base) || (!base.is_null() && !value.is_null() && base.type() != value.type()))
                throw SerializationError("Incompatible prefab field value");
            return value;
        }
        const auto& key = path[depth].string_value();
        if (key.empty() || !record(base) || !base.object_items().count(key))
            throw SerializationError("Unknown prefab field: " + key);
        auto result = base.object_items();
        result[key] = replace(base[key], path, depth + 1, value);
        return result;
    }

    inline Json apply(Json base, const Json& edits)
    {
        if (!edits.is_array() || edits.array_items().empty())
            throw SerializationError("Expected nonempty prefab field edits");
        std::set<Json> seen;
        for (const auto& edit : edits.array_items())
        {
            const auto& path = edit["path"];
            if (!path.is_array() || path.array_items().empty() || edit.object_items().size() != 2 || !edit.object_items().count("value") ||
                !seen.insert(path).second)
                throw SerializationError("Invalid or duplicate prefab field path");
            base = replace(base, path.array_items(), 0, edit["value"]);
        }
        return base;
    }

    inline bool removed(const Json& entry) { return entry["$remove"].bool_value(); }

    inline void validateEntry(const Json& entry, const std::string& name, bool hasDefinition)
    {
        if (entry.is_null()) return;
        const auto& keys = entry.object_items();
        if (entry["$typeName"].string_value() != name ||
            (keys.count("$context") + keys.count("$edit") + keys.count("$remove") != 1) ||
            !(entry["$context"].is_object() || (hasDefinition && (entry["$edit"].is_array() || removed(entry)))))
            throw SerializationError("Invalid component override: " + name);
    }
}
