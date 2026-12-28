#pragma once

#include "runtime/function/ui/game_canvas.h"

#include <filesystem>

namespace Piccolo
{
    void drawUIImage(const std::filesystem::path& file, Vector2 pos, Vector2 size, float slice, UIColor tint, float scale);

    struct UIFontScope
    {
        explicit UIFontScope(const std::filesystem::path& file);
        ~UIFontScope();
        UIFontScope(const UIFontScope&) = delete;
        UIFontScope& operator=(const UIFontScope&) = delete;

    private:
        bool m_pushed = false;
    };
}
