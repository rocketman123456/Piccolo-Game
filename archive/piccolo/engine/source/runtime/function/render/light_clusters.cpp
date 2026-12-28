#include "runtime/function/render/light_clusters.h"
#include "runtime/function/render/render_common.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Piccolo
{
    namespace
    {
        struct Range
        {
            uint8_t first, last;
        };

        struct Coverage
        {
            Range x, y, z;

            uint32_t size() const { return (x.last - x.first + 1) * (y.last - y.first + 1) * (z.last - z.first + 1); }

            template<typename Visitor>
            void each(Visitor visit) const
            {
                for (uint32_t k = z.first; k <= z.last; ++k)
                    for (uint32_t j = y.first; j <= y.last; ++j)
                        for (uint32_t i = x.first; i <= x.last; ++i)
                            visit((k * LightClusters::rows + j) * LightClusters::columns + i);
            }
        };

        // Each tile boundary is a plane clip[axis] - ndc * clip.w = 0.
        // Test the sphere against its world-space normal, without dividing by w.
        // This also covers lights that straddle the eye or a flipped Y projection.
        template<uint32_t count>
        struct TilePlanes
        {
            struct Plane
            {
                float ndc, length;
            };
            std::array<Plane, count - 1> planes;

            TilePlanes(const Vector3& axis, const Vector3& w)
            {
                for (uint32_t i = 1; i < count; ++i)
                {
                    const float ndc = 2.f * i / count - 1.f;
                    planes[i - 1]   = {ndc, (axis - w * ndc).length()};
                }
            }

            Range intersect(float coord, float w, float radius) const
            {
                Range range {0, count - 1};
                for (uint8_t i = 0; i < planes.size(); ++i)
                {
                    const auto& plane    = planes[i];
                    const float distance = coord - plane.ndc * w;
                    if (distance > radius * plane.length)
                        range.first = i + 1;
                    else if (distance < -radius * plane.length)
                    {
                        range.last = i;
                        break;
                    }
                }
                return range;
            }
        };
    } // namespace

    void LightClusters::build(const std::vector<VulkanScenePointLight>& lights,
                              const Matrix4x4&                          proj_view,
                              float                                     near_clip,
                              float                                     far_clip,
                              std::size_t                               max_words)
    {
        constexpr uint32_t count  = columns * rows * slices;
        constexpr uint32_t header = count + 1;
        static_assert(columns <= 256 && rows <= 256 && slices <= 256);
        indices.clear();
        depth_scale = depth_bias = 0.f;
        max_words                = std::min<std::size_t>(max_words, std::numeric_limits<uint32_t>::max());
        if (lights.empty() || max_words <= header || lights.size() > max_words - header)
            return;

        if (far_clip < near_clip)
            std::swap(far_clip, near_clip);
        if (!(near_clip >= 1e-6f && far_clip > near_clip && std::isfinite(far_clip)))
            return;
        const float log_near  = std::log2(near_clip);
        const float log_range = std::log2(far_clip) - log_near;
        if (log_range <= 1e-6f)
            return;
        depth_scale      = slices / log_range;
        depth_bias       = -log_near * depth_scale;
        const auto slice = [&](float w, float margin) {
            const float z = std::log2(std::max(w, 1e-6f)) * depth_scale + depth_bias;
            return static_cast<uint8_t>(std::clamp(z + margin, 0.f, float(slices - 1)));
        };

        const auto  row      = [&](uint32_t i) { return Vector3(proj_view[i][0], proj_view[i][1], proj_view[i][2]); };
        const auto  w        = row(3);
        const float w_length = w.length();
        const TilePlanes<columns> horizontal(row(0), w);
        const TilePlanes<rows>    vertical(row(1), w);

        // Compute each bound once. Reject an oversized grid before enumerating
        // its individual cells or allocating the GPU payload.
        std::size_t           words = header;
        std::vector<Coverage> bounds;
        bounds.reserve(lights.size());
        for (const auto& light : lights)
        {
            const auto& p    = light.position;
            const auto  clip = proj_view * Vector4(p, 1.f);
            // Expand slightly for CPU/GPU rounding near cluster boundaries.
            const float radius = light.radius + 1e-6f * std::max({1.f, std::abs(p.x), std::abs(p.y), std::abs(p.z)});
            const float extent = radius * w_length;
            if (!(light.radius > 0.f && std::isfinite(extent) && std::isfinite(clip.w)))
                return;
            const Coverage box {horizontal.intersect(clip.x, clip.w, radius),
                                vertical.intersect(clip.y, clip.w, radius),
                                {slice(clip.w - extent, -1e-4f), slice(clip.w + extent, 1e-4f)}};
            if (box.size() > max_words - words)
                return;
            words += box.size();
            bounds.push_back(box);
        }

        // Count, prefix-sum and scatter the light IDs in source order.
        std::array<uint32_t, count> cursor {};
        for (const auto& box : bounds)
            box.each([&](uint32_t cell) { ++cursor[cell]; });
        indices.resize(words);
        indices[0] = header;
        for (uint32_t cell = 0; cell < count; ++cell)
        {
            indices[cell + 1] = indices[cell] + cursor[cell];
            cursor[cell]      = indices[cell];
        }
        for (uint32_t id = 0; id < bounds.size(); ++id)
            bounds[id].each([&](uint32_t cell) { indices[cursor[cell]++] = id; });
    }
} // namespace Piccolo
