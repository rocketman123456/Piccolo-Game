#pragma once

#include "runtime/core/meta/json.h"

#include <cstddef>
#include <string>

namespace Piccolo
{
    // Append indented JSON in map order. AssetManager::writeJson supplies the final newline.
    inline void formatJson(const Json& node, std::string& out, std::size_t depth = 0)
    {
        if (node.object_items().empty() && node.array_items().empty())
            return node.dump(out);
        out += node.is_object() ? "{\n" : "[\n";
        for (const auto& [key, value] : node.object_items())
        {
            out.append(depth + 2, ' ');
            Json(key).dump(out);
            out += ": ";
            formatJson(value, out, depth + 2);
            out += ",\n";
        }
        for (const auto& value : node.array_items())
        {
            out.append(depth + 2, ' ');
            formatJson(value, out, depth + 2);
            out += ",\n";
        }
        out.pop_back();
        out.back() = '\n';
        out.append(depth, ' ');
        out += node.is_object() ? '}' : ']';
    }
} // namespace Piccolo
