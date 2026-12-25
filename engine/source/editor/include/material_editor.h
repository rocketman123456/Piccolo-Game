#pragma once

#include "editor/include/editor_asset_tool.h"
#include <memory>

namespace Piccolo
{
    std::unique_ptr<EditorAssetTool> makeMaterialEditor();
}
