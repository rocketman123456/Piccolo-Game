#include "minimap.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    MinimapView::MinimapView(MapBounds world, MapBounds screen, Vector2 focus, float zoom) : m_screen(screen)
    {
        const auto size = screen.max - screen.min;
        const auto span = world.max - world.min;
        assert(size.x > 0 && size.y > 0 && span.x > 0 && span.y > 0 && zoom >= 1.f);
        m_scale = std::min(size.x / span.x, size.y / span.y) * zoom;
        const auto half = size / (2.f * m_scale);
        for (int i = 0; i < 2; ++i)
            m_center[i] = 2 * half[i] >= span[i] ? (world.min[i] + world.max[i]) * .5f :
                          std::clamp(focus[i], world.min[i] + half[i], world.max[i] - half[i]);
    }

    Vector2 MinimapView::project(Vector2 p) const
    {
        const auto center = (m_screen.min + m_screen.max) * .5f;
        return {center.x + (p.x - m_center.x) * m_scale, center.y - (p.y - m_center.y) * m_scale};
    }

    bool MinimapView::visible(Vector2 p, float inset) const
    {
        return p.x >= m_screen.min.x + inset && p.x <= m_screen.max.x - inset &&
               p.y >= m_screen.min.y + inset && p.y <= m_screen.max.y - inset;
    }

    Vector2 MinimapView::edge(Vector2 origin, Vector2 target, float inset) const
    {
        const auto start = project(origin), end = project(target);
        const auto lo = m_screen.min + inset, hi = m_screen.max - inset;
        assert(lo.x <= hi.x && lo.y <= hi.y);
        // Ray/rectangle intersection, not independent axis clamps: keep the bearing from the player.
        const Vector2 p {std::clamp(start.x, lo.x, hi.x), std::clamp(start.y, lo.y, hi.y)};
        const Vector2 d {end.x - p.x, end.y - p.y};
        float t = 1.f;
        for (int i = 0; i < 2; ++i)
            if (d[i] != 0.f)
                t = std::min(t, ((d[i] > 0 ? hi[i] : lo[i]) - p[i]) / d[i]);
        return {p.x + t*d.x, p.y + t*d.y};
    }

    MinimapCanvas::MinimapCanvas(GameCanvas& draw, const MinimapView& view) :
        m_draw(draw), m_view(view), m_clip(view.screen().min, view.screen().max)
    {


    }



    void MinimapCanvas::area(MapBounds bounds, UIColor fill, UIColor outline) const
    {
        const auto a = m_view.project({bounds.min.x, bounds.max.y});
        const auto b = m_view.project({bounds.max.x, bounds.min.y});
        const auto frame = m_view.screen();
        if (b.x < frame.min.x || a.x > frame.max.x || b.y < frame.min.y || a.y > frame.max.y)
            return;
        m_draw.fill(a, b, fill);
        if (outline)
            m_draw.outline(a, b, outline);
    }

    void MinimapCanvas::dot(Vector2 position, float r, UIColor color, UIColor outline) const
    {
        const auto p = m_view.project(position);
        if (!m_view.visible(p, -r)) return;
        m_draw.circle(p, r+1.5f, outline);
        m_draw.circle(p, r, color);
    }

    void MinimapCanvas::arrow(Vector2 position, Vector2 direction, float radius, UIColor color, UIColor outline) const
    {
        const auto p = m_view.project(position);
        const float length = direction.length();
        if (!m_view.visible(p, -radius) || length < .0001f) return;
        const float dx = direction.x/length, dy = -direction.y/length;
        auto triangle = [&](float r, UIColor ink) {
            m_draw.triangle({p.x+dx*r, p.y+dy*r},
                                     {p.x-(dx*.62f+dy*.69f)*r, p.y-(dy*.62f-dx*.69f)*r},
                                     {p.x-(dx*.62f-dy*.69f)*r, p.y-(dy*.62f+dx*.69f)*r}, ink);
        };
        triangle(radius+3.f, outline);
        triangle(radius, color);
    }

    void MinimapCanvas::beacon(Vector2 origin, Vector2 target, float r, UIColor color, UIColor outline) const
    {
        const auto p = m_view.edge(origin, target, r+3.f);
        auto diamond = [&](float size, UIColor ink) {
            m_draw.quad({p.x,p.y-size},{p.x+size,p.y},{p.x,p.y+size},{p.x-size,p.y},ink);
        };
        diamond(r+2,outline);
        diamond(r,color);
        diamond(r*.42f,outline);
    }
} // namespace Piccolo
