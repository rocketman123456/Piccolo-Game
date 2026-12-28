#pragma once

#include <memory>

namespace Piccolo
{
    class EditorAssetTool;
    std::unique_ptr<EditorAssetTool> makeUIEditor();
}
