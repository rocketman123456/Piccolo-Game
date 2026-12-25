#include "prefab_draft.h"
#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/object/prefab_patch.h"
#include <algorithm>

namespace Piccolo::PrefabDraft
{
    const Json& component(const Json& definition, const std::string& type)
    {
        for (const auto& row : definition["components"].array_items())
            if (row["$typeName"] == type) return row;
        static const Json none;
        return none;
    }

    Json set(const Json& definition, const std::string& type, const Json& entry)
    {
        auto rows = definition["components"].array_items();
        auto it = std::find_if(rows.begin(), rows.end(), [&](const Json& row) { return row["$typeName"] == type; });
        if (it == rows.end()) { if (!entry.is_null()) rows.push_back(entry); }
        else if (entry.is_null()) rows.erase(it);
        else *it = entry;
        auto doc = definition.object_items();
        doc["components"] = std::move(rows);
        return doc;
    }

    Json promote(const Json& local, const Json& parent, const Json& entry)
    {
        const auto& type = entry["$typeName"].string_value();
        if (type == "TransformComponent") throw SerializationError("Scene placement stays on the instance");
        const auto resolved = composePrefab(local, parent);
        const auto& target = component(resolved, type);
        const auto& inherited = component(parent, type);
        const auto& authored = component(local, type);
        if (PrefabPatch::removed(entry) && target.is_null()) return local;
        PrefabPatch::validateEntry(entry, type, !target.is_null());
        if (PrefabPatch::removed(entry)) return set(local, type, inherited.is_null() ? Json() : entry);
        if (entry["$context"].is_object())
        {
            if (target.is_null()) return set(local, type, entry);
            // A live whole-context override contains reflected fields only. Apply the
            // differences instead of stripping unrelated authored metadata and defaults.
            const auto* meta = ComponentMeta::find(type);
            if (!meta) throw SerializationError("Unknown component: " + type);
            Json::array path, differences;
            PrefabPatch::differences(meta->normalize(target["$context"], false), entry["$context"], path, differences);
            if (differences.empty()) return local;
            return promote(local, parent, Json::object {{"$typeName", type}, {"$edit", std::move(differences)}});
        }
        const auto& fields = entry["$edit"];
        const auto context = applyPrefabFields(type, target["$context"], fields);
        if (!inherited.is_null() && !authored["$context"].is_object())
        {
            // Keep other inherited fields live instead of freezing the parent's current values.
            auto edits = authored["$edit"].array_items();
            for (const auto& field : fields.array_items())
            {
                auto pos = std::find_if(edits.begin(), edits.end(), [&](const Json& old) { return old["path"] == field["path"]; });
                if (pos == edits.end()) edits.push_back(field); else *pos = field;
            }
            return set(local, type, Json::object {{"$typeName", type}, {"$edit", std::move(edits)}});
        }
        auto item = target.object_items();
        item["$context"] = context;
        return set(local, type, item);
    }
}
