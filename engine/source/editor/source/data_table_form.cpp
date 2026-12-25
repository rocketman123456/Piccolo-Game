#include "data_table_form.h"
#include "story_editor_widgets.h"
#include "editor/include/editor_widgets.h"
#include "editor/include/asset_picker.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/data_table/data_table.h"

#include <algorithm>
#include <limits>

namespace Piccolo
{
    namespace
    {
        using namespace ImGui;
        using namespace StoryWidgets;

        bool pick(const char* label, String& value, const Object& options, String& search, bool optional = false)
        {
            Scope scope(label);
            const auto current = options.find(value);
            const String& name = current == options.end() ? value : current->second["name"].is_string() ?
                current->second["name"].string_value() : description(current->second);
            const auto preview = value.empty() ? String("（无）") : name.empty() || name == value ? value : name + "  /  " + value;
            if (!BeginCombo(label, preview.c_str(), ImGuiComboFlags_HeightLarge)) return false;
            if (IsWindowAppearing()) { search.clear(); SetKeyboardFocusHere(); }
            input("搜索", search);
            bool changed = false;
            if (optional && Selectable("（无）", value.empty())) { value.clear(); changed = true; }
            bool any = false;
            for (const auto& [key, row] : options)
            {
                const auto matches = [&](const String& s) { return EditorWidgets::matches(s, search.c_str()); };
                if (!search.empty() && !matches(key) && !matches(description(row)) &&
                    std::none_of(row.object_items().begin(), row.object_items().end(), [&](const auto& item) {
                        return item.second.is_string() && matches(item.second.string_value());
                    })) continue;
                any = true;
                Scope item(key.c_str());
                if (listed(key, row, value == key)) { value = key; changed = true; }
            }
            if (!any) TextDisabled("没有匹配的条目");
            EndCombo();
            return changed;
        }

        void drawField(const Json& root, Json& row, const Json& spec, String& search)
        {
            const auto& key = spec["key"].string_value();
            const auto* label = spec["label"].string_value().c_str();
            const auto& type = spec["type"];
            Scope cell(key.c_str());
            if (type == "asset")
            {
                const auto& registry = g_runtime_global_context.m_asset_manager->registry();
                TextUnformatted(label);
                SetNextItemWidth(-1);
                if (const auto* path = drawAssetPicker(registry, spec["asset_type"].string_value().c_str(),
                                                       row[key].string_value(), !spec["required"].bool_value()))
                    put(row, key, path->empty() ? Json() : Json(*path));
                return;
            }
            if (type == "ref")
            {
                String target = row[key].string_value();
                if (pick(label, target, root[spec["table"].string_value()].object_items(), search,
                         !spec["required"].bool_value())) put(row, key, target.empty() ? Json() : Json(target));
            }
            else if (type == "integer")
            {
                const double n = row[key].number_value();
                int value = static_cast<int>(std::clamp(n, double(std::numeric_limits<int>::min()),
                                                          double(std::numeric_limits<int>::max())));
                if (InputInt(label, &value)) put(row, key, value);
            }
            else if (type == "number")
            {
                double value = row[key].number_value();
                if (InputDouble(label, &value, .05, .5, "%.3f")) put(row, key, value);
            }
            else if (type == "bool")
            {
                bool value = row[key].bool_value();
                if (Checkbox(label, &value)) put(row, key, value);
            }
            else if (type == "text" || type == "time") field(row, key.c_str(), label);
            if (spec["min"].is_number() && spec["max"].is_number())
                SetItemTooltip("%g - %g", spec["min"].number_value(), spec["max"].number_value());
        }
    }

    bool drawDataTableForm(Json& draft, std::string& table, std::string& id, std::string& search, std::string* newId)
    {
        using namespace StoryWidgets;
        using namespace ImGui;
        const auto& tables = draft["schema"].object_items();
        if (tables.empty()) return false;
        if (!tables.count(table)) { table = tables.begin()->first; id.clear(); }
        if (pick("资源分类", table, tables, search)) id.clear();
        Json entries = draft[table];
        Scope scope(table.c_str());
        if (!has(entries, id)) id = entries.object_items().empty() ? String() : entries.object_items().begin()->first;
        if (!entries.object_items().empty()) pick("资源 ID", id, entries.object_items(), search);
        if (newId)
        {
            input("新条目 ID", *newId);
            SameLine();
            if (enabledButton("新增", unused(*newId, entries.object_items()) && newId->find('/') == String::npos))
            {
                id = *newId;
                newId->clear();
                put(entries, id, defaultTableEntry(draft["schema"][table]["fields"], draft, id));
                put(draft, table, entries);
                return true;
            }
            SameLine();
            if (enabledButton("删除条目", has(entries, id)))
            {
                put(entries, id, Json());
                put(draft, table, entries);
                id.clear();
                return true;
            }
        }
        if (!has(entries, id)) return false;
        Scope selected(id.c_str());
        Json row = entries[id];
        for (const auto& spec : draft["schema"][table]["fields"].array_items()) drawField(draft, row, spec, search);
        if (row == entries[id]) return false;
        put(entries, id, row);
        put(draft, table, entries);
        return true;
    }
}
