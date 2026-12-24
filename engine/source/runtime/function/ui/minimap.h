#pragma once

#include "runtime/core/math/vector2.h"
#include "runtime/function/ui/game_canvas.h"

namespace Piccolo
{
    // World XY in metres, +Y north. The screen rectangle uses absolute logical pixels.
    struct MapBounds
    {
        Vector2 min, max;
        bool contains(Vector2 p) const { return p.x >= min.x && p.y >= min.y && p.x <= max.x && p.y <= max.y; }
    };

    class MinimapView
    {
    public:
        // Zoom 1 fits the whole map. Higher zoom follows focus without scrolling past the edges.
        MinimapView(MapBounds world, MapBounds screen, Vector2 focus, float zoom);
        Vector2 project(Vector2 position) const;
        bool visible(Vector2 point, float inset = 0) const;
        Vector2 edge(Vector2 origin, Vector2 target, float inset) const;
        float scale() const { return m_scale; }
        MapBounds screen() const { return m_screen; }

    private:
        MapBounds m_screen;
        Vector2   m_center;
        float     m_scale;
    };

    // Draw calls compose in submission order and share one viewport-local scissor.
    class MinimapCanvas
    {
    public:
        MinimapCanvas(GameCanvas& draw, const MinimapView& view);
        ~MinimapCanvas() = default;
        MinimapCanvas(const MinimapCanvas&) = delete;
        MinimapCanvas& operator=(const MinimapCanvas&) = delete;
        void area(MapBounds bounds, UIColor fill, UIColor outline = 0) const;
        void dot(Vector2 position, float radius, UIColor color, UIColor outline) const;
        void arrow(Vector2 position, Vector2 direction, float radius, UIColor color, UIColor outline) const;
        void beacon(Vector2 origin, Vector2 target, float radius, UIColor color, UIColor outline) const;

    private:
        GameCanvas&       m_draw;
        const MinimapView m_view;
        GameCanvas::Clip  m_clip;
    };
} // namespace Piccolo
