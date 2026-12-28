#include "runtime/resource/data_table/data_table.h"
#include <limits>

#include <cmath>
#include <set>

namespace Piccolo
{
    namespace
    {
        bool has(const Json& value, const std::string& key) { return value.object_items().count(key) != 0; }
        bool identifier(const std::string& s)
        {
            return s.find_first_not_of(" \t\r\n") != s.npos && s.find('\0') == s.npos;
        }
        bool dailyTime(const std::string& s)
        {
            return s.size() == 5 && s[2] == ':' && s.find_first_not_of("0123456789") == 2 &&
                   s.find_first_not_of("0123456789", 3) == s.npos && s.compare(0, 2, "23") <= 0 && s[3] <= '5';
        }

        bool validFieldType(const std::string& type)
        {
            return type == "text" || type == "integer" || type == "number" || type == "time" || type == "asset" ||
                   type == "ref" || type == "bool";
        }

        // Schema messages keep the wording story validation has always produced.
        void validateSchema(const Json& root, std::vector<std::string>& errors)
        {
            const auto& schema = root["schema"];
            if (has(root, "schema") && !schema.is_object())
                errors.emplace_back("schema：需要资源类型表");
            for (const auto& [table, spec] : schema.object_items())
            {
                const auto prefix = "schema/" + table;
                if (!identifier(table) || !identifier(spec["label"].string_value()) ||
                    spec["fields"].array_items().empty())
                    errors.push_back(prefix + "：缺少分类、名称或字段");
                if (!root[table].is_object())
                    errors.push_back(prefix + "：对应的资源表不存在");
                std::set<std::string> seen;
                for (const auto& field : spec["fields"].array_items())
                {
                    const auto& key = field["key"].string_value();
                    const auto& type = field["type"].string_value();
                    const auto& target = field["table"].string_value();
                    if (!identifier(key) || !seen.insert(key).second ||
                        !identifier(field["label"].string_value()) || !validFieldType(type) ||
                        (type == "ref" && !root[target].is_object()) ||
                        (type == "asset" && !identifier(field["asset_type"].string_value())) ||
                        (has(field, "required") && !field["required"].is_bool()) ||
                        (has(field, "min") && !field["min"].is_number()) ||
                        (has(field, "max") && !field["max"].is_number()) ||
                        (has(field, "min") && has(field, "max") && field["max"].number_value() < field["min"].number_value()))
                    {
                        errors.push_back(prefix + "." + key + "：字段重复、类型或范围无效");
                        continue;
                    }
                    for (const auto& [id, entry] : root[table].object_items())
                    {
                        const auto at = table + "/" + id + "." + key;
                        if (!has(entry, key) && !field["required"].bool_value())
                            continue;
                        const auto& v = entry[key];
                        const auto& text = v.string_value();
                        const double n = v.number_value();
                        if (type == "ref" && (!v.is_string() || !has(root[target], text)))
                            errors.push_back(at + "：找不到 " + target + "/" + text);
                        if (((type == "text" || type == "asset") &&
                             (!v.is_string() || (field["required"].bool_value() && !identifier(text)))) ||
                            (type == "time" && !dailyTime(text)) || (type == "bool" && !v.is_bool()) ||
                            ((type == "number" || type == "integer") &&
                             (!v.is_number() || !std::isfinite(n) ||
                              (type == "integer" && (std::trunc(n) != n || n < std::numeric_limits<int>::min() ||
                                                     n > std::numeric_limits<int>::max())) ||
                              (has(field, "min") && n < field["min"].number_value()) ||
                              (has(field, "max") && n > field["max"].number_value()))))
                            errors.push_back(at + "：" + field["label"].string_value() + " 缺失、类型或范围无效");
                    }
                }
                for (const auto& [id, entry] : root[table].object_items())
                    if (!identifier(id) || id.find('/') != std::string::npos || !entry.is_object())
                        errors.push_back(table + "/" + id + "：资源 ID 或内容无效");
            }
        }
    } // namespace

    void validateDataTable(const Json& root, std::vector<std::string>& errors)
    {
        if (!root.is_object())
        {
            errors.emplace_back("文档：需要 JSON 对象");
            return;
        }
        validateSchema(root, errors);
    }

    Json defaultTableEntry(const Json& fields, const Json& root, const std::string& id)
    {
        Json::object entry;
        for (const auto& field : fields.array_items())
        {
            const auto& key = field["key"].string_value();
            const auto& type = field["type"].string_value();
            if (!field["required"].bool_value())
                continue;
            if (type == "ref")
            {
                const auto& options = root[field["table"].string_value()].object_items();
                if (!options.empty())
                    entry[key] = options.begin()->first;
            }
            else if (type == "asset")
                continue; // A required asset must be selected explicitly.
            else if (type == "integer" || type == "number")
            {
                double n = field["min"].is_number() ? field["min"].number_value() : 0.;
                if (type == "integer") n = std::ceil(n);
                if (field["max"].is_number() && n > field["max"].number_value())
                    n = type == "integer" ? std::floor(field["max"].number_value()) : field["max"].number_value();
                entry[key] = n;
            }
            else if (type == "bool")
                entry[key] = false;
            else if (type == "time")
                entry[key] = "08:00";
            else
                entry[key] = id;
        }
        return entry;
    }
} // namespace Piccolo
