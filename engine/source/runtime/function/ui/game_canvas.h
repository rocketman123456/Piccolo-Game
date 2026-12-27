#pragma once

#include "runtime/core/math/vector2.h"
#include "runtime/function/ui/window_ui.h"
#include <cstdint>
#include <string_view>

namespace Piccolo
{
    using UIColor = uint32_t;
    constexpr UIColor rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255)
    {
        return r | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
    }

    // Logical pixels in the active viewport. Measurement and drawing use the same font and wrapping.
    class GameCanvas
    {
    public:
        static void initialize(WindowUI& ui, const WindowUIInitInfo& info, float textSize);
        static Vector2 displaySize();
        static Vector2 pointerPosition();
        float fontSize() const;
        Vector2 measure(std::string_view text, float wrap = 0, float size = 0) const;
        void text(Vector2 at, UIColor color, std::string_view value, float wrap = 0, float size = 0) const;
        void fill(Vector2 min, Vector2 max, UIColor color, float rounding = 0) const;
        void outline(Vector2 min, Vector2 max, UIColor color) const;
        void circle(Vector2 center, float radius, UIColor color, float thickness = 0) const;
        void triangle(Vector2 a, Vector2 b, Vector2 c, UIColor color) const;
        void quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, UIColor color) const;
        class Clip
        {
        public:
            Clip(Vector2 min, Vector2 max);
            ~Clip();
            Clip(const Clip&) = delete;
            Clip& operator=(const Clip&) = delete;
        };
    };
}
