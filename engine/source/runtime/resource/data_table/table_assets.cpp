#include "runtime/resource/data_table/table_assets.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>

namespace Piccolo
{
    void validateTableAssets(const Json& definition, std::vector<std::string>& errors)
    {
        const auto& assets = g_runtime_global_context.m_asset_manager;
        for (const auto& [table, spec] : definition["schema"].object_items())
            for (const auto& field : spec["fields"].array_items())
            {
                const auto& key = field["key"].string_value();
                if (field["type"] == "asset" && assets)
                {
                    if (!assets->registry().scanned()) assets->refreshRegistry();
                    const auto& registry = assets->registry();
                    const auto& type = field["asset_type"].string_value();
                    const auto& choices = registry.assetsOfType(type);
                    for (const auto& [id, row] : definition[table].object_items())
                    {
                        if (!row.object_items().count(key) && !field["required"].bool_value()) continue;
                        const auto* target = registry.resolve(row[key].string_value());
                        std::error_code ec;
                        if (!target || !std::binary_search(choices.begin(), choices.end(), target->path) ||
                            !std::filesystem::is_regular_file(assets->getFullPath(target->path), ec))
                            errors.push_back(table + "/" + id + "." + key + "：请选择有效的 " + type + " 资源");
                    }
                }
                if (!field.object_items().count("assets")) continue;
                const auto& patterns = field["assets"].array_items();
                const auto at = "schema/" + table + "." + key;
                if (patterns.empty()) errors.push_back(at + "：请填写资源路径模板");
                for (const auto& item : patterns)
                {
                    const auto& pattern = item.string_value();
                    const auto slot = pattern.find("{value}");
                    const std::filesystem::path path(pattern);
                    if (slot == std::string::npos || pattern.find("{value}", slot + 7) != std::string::npos ||
                        path.has_root_path() || path != path.lexically_normal() || *path.begin() == ".." ||
                        pattern.find('\0') != std::string::npos || pattern.find('\\') != std::string::npos)
                    {
                        errors.push_back(at + "：需要含一个 {value} 的相对资源路径");
                        continue;
                    }
                    for (const auto& [id, row] : definition[table].object_items())
                    {
                        if (!row.object_items().count(key) && !field["required"].bool_value()) continue;
                        const auto& value = row[key].string_value();
                        const auto location = table + "/" + id + "." + key;
                        if (value.empty() || value.find_first_of("/\\:") != std::string::npos ||
                            value.find('\0') != std::string::npos || value == "." || value == "..")
                        {
                            errors.push_back(location + "：无效的资源 ID");
                            continue;
                        }
                        auto url = pattern;
                        url.replace(slot, 7, value);
                        std::error_code ec;
                        if (!assets || !std::filesystem::is_regular_file(assets->getFullPath(url), ec))
                            errors.push_back(location + "：资源文件不存在 " + url);
                    }
                }
            }
    }
}
