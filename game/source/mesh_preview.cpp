#include "mesh_preview.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Narusaka
{
    bool MeshPreview::loadFaces(const Json& result, size_t joints)
    {
        clear();
        const auto& faces = result["faces"].array_items();
        m_faces.reserve(faces.size());
        for (const auto& row : faces)
        {
            const auto& data = row.array_items();
            if (data.size() < 14 || data.size() > 53 || (data.size() - 5) % 3 != 0 ||
                size_t(data[1].int_value()) >= joints)
            {
                clear();
                return false;
            }
            const auto vector = [&](size_t i) {
                return Piccolo::Vector3 {float(data[i].number_value()), float(data[i + 1].number_value()),
                                         float(data[i + 2].number_value())};
            };
            m_faces.push_back({m_vertices.size(), (data.size() - 5) / 3, size_t(data[1].int_value()),
                               vector(2), unsigned(data[0].int_value())});
            for (size_t i = 5; i < data.size(); i += 3)
                m_vertices.push_back(vector(i));
        }
        return ready();
    }

    void MeshPreview::beginRaster(int width, int height)
    {
        m_width = width;
        m_height = height;
        m_pixels.assign(size_t(width) * height, {std::numeric_limits<float>::infinity(), 0});
    }

    // Orthographic projection: depth is linear along each edge and across each scanline.
    // Half-open pixel-center intervals make adjacent triangles share an edge without cracks.
    void MeshPreview::rasterize(Piccolo::Vector3 a, Piccolo::Vector3 b, Piccolo::Vector3 c, unsigned color)
    {
        if ((b.x - a.x) * (c.y - a.y) >= (c.x - a.x) * (b.y - a.y))
            return;
        if (a.y > b.y) std::swap(a, b);
        if (b.y > c.y) std::swap(b, c);
        if (a.y > b.y) std::swap(a, b);

        const auto boundary = [](float v, int limit) {
            return std::clamp(static_cast<int>(std::ceil(v - .5f)), 0, limit);
        };
        const int end = boundary(c.y, m_height);
        for (int y = boundary(a.y, m_height); y < end; ++y)
        {
            const float sample = y + .5f;
            const auto edge = [sample](const auto& p, const auto& q) {
                const float t = (sample - p.y) / (q.y - p.y);
                return ImVec2(p.x + t * (q.x - p.x), p.z + t * (q.z - p.z));
            };
            auto left = edge(a, c);
            auto right = sample < b.y ? edge(a, b) : edge(b, c);
            if (left.x > right.x) std::swap(left, right);
            const int first = boundary(left.x, m_width), last = boundary(right.x, m_width);
            if (first == last) continue;
            const float slope = (right.y - left.y) / (right.x - left.x);
            auto* row = m_pixels.data() + y * m_width;
            for (int x = first; x < last; ++x)
            {
                const float depth = left.y + (x + .5f - left.x) * slope;
                // Keep mesh order for coplanar details within the asset's six-decimal precision.
                if (depth < row[x].depth - 1.e-6f)
                    row[x] = {depth, color};
            }
        }
    }

    void MeshPreview::finishRaster()
    {
        // Cache visible flat-color runs. No texture uploads or depth work on stationary frames.
        m_spans.clear();
        for (int y = 0; y < m_height; ++y)
        {
            const auto* row = m_pixels.data() + y * m_width;
            for (int x = 0; x < m_width;)
            {
                const int first = x;
                const unsigned color = row[x++].color;
                while (x < m_width && row[x].color == color) ++x;
                if (color) m_spans.push_back({first, x, y, color});
            }
        }
        m_changed = false;
    }

    void MeshPreview::paint(ImVec2 p, float density) const
    {
        auto* draw = ImGui::GetWindowDrawList();
        const float pixel = 1.f / density;
        // PrimRect preserves one physical pixel on Retina. Reserve in 16-bit index batches.
        for (size_t start = 0; start < m_spans.size();)
        {
            const int count = static_cast<int>(std::min<size_t>(8192, m_spans.size() - start));
            draw->PrimReserve(count * 6, count * 4);
            for (int i = 0; i < count; ++i)
            {
                const auto& span = m_spans[start++];
                draw->PrimRect({p.x + span.left * pixel, p.y + span.row * pixel},
                               {p.x + span.right * pixel, p.y + (span.row + 1) * pixel}, span.color);
            }
        }
    }
}
