#pragma once

#include "editor/include/editor_asset_tool.h"

#include <memory>

namespace Piccolo
{
    // One tool for every standalone *.table.json document (schema + tables in a
    // single JSON file), sharing the story schema form and validation.
    std::unique_ptr<EditorAssetTool> makeDataTableEditor();
} // namespace Piccolo
