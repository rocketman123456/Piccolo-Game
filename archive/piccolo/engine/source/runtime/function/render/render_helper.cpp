#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/render_scene.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    ClusterFrustum CreateClusterFrustumFromMatrix(const Matrix4x4& mat,
                                                  float            x_left,
                                                  float            x_right,
                                                  float            y_top,
                                                  float            y_bottom,
                                                  float            z_near,
                                                  float            z_far)
    {
        assert(x_left < x_right && y_top < y_bottom && z_near < z_far);
        // Outward-facing clip planes. Intersection uses only the sign of the
        // distance, so normalizing the planes would not change the result.
        const Vector4 x(mat[0]), y(mat[1]), z(mat[2]), w(mat[3]);
        return {x - w * x_right, w * x_left - x, w * y_top - y, y - w * y_bottom, w * z_near - z, z - w * z_far};
    }

    bool TiledFrustumIntersectBox(const ClusterFrustum& f, const BoundingBox& b)
    {
        // The nearest corner has the smallest signed distance to this plane.
        // Keep boxes touching a plane, including flat meshes on a boundary.
        const auto outside = [&](const Vector4& plane) {
            const float x = plane.x < 0.f ? b.max_bound.x : b.min_bound.x;
            const float y = plane.y < 0.f ? b.max_bound.y : b.min_bound.y;
            const float z = plane.z < 0.f ? b.max_bound.z : b.min_bound.z;
            return plane.x * x + plane.y * y + plane.z * z + plane.w > 0.f;
        };
        return !outside(f.m_plane_right) && !outside(f.m_plane_left) && !outside(f.m_plane_top) &&
               !outside(f.m_plane_bottom) && !outside(f.m_plane_near) && !outside(f.m_plane_far);
    }

    BoundingBox BoundingBoxTransform(const BoundingBox& b, const Matrix4x4& m)
    {
        const auto& lo = b.min_bound;
        const auto& hi = b.max_bound;
        if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z)
            return {};
        BoundingBox result;
        if (m.isAffine())
        {
            // Each row reaches its extrema at two opposite box corners.
            // This includes mirrored, non-uniformly scaled and sheared meshes.
            for (size_t i = 0; i < 3; ++i)
            {
                const auto* row = m[i];
                const float x0 = row[0] * lo.x, x1 = row[0] * hi.x;
                const float y0 = row[1] * lo.y, y1 = row[1] * hi.y;
                const float z0 = row[2] * lo.z, z1 = row[2] * hi.z;
                result.min_bound[i] = std::min(x0, x1) + std::min(y0, y1) + std::min(z0, z1) + row[3];
                result.max_bound[i] = std::max(x0, x1) + std::max(y0, y1) + std::max(z0, z1) + row[3];
            }
            return result;
        }

        for (int i = 0; i < 8; ++i)
        {
            const auto p = m * Vector4(i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z, 1.f);
            result.merge(Vector3(p.x / p.w, p.y / p.w, p.z / p.w));
        }
        return result;
    }

    bool BoxIntersectsWithSphere(const BoundingBox& b, const BoundingSphere& s)
    {
        // Check the closest point. Three independent interval tests also
        // accepted distant diagonal corners and dirtied unrelated shadow tiles.
        const auto& c  = s.m_center;
        const auto& lo = b.min_bound;
        const auto& hi = b.max_bound;
        const float dx = std::max(0.f, std::max(lo.x - c.x, c.x - hi.x));
        const float dy = std::max(0.f, std::max(lo.y - c.y, c.y - hi.y));
        const float dz = std::max(0.f, std::max(lo.z - c.z, c.z - hi.z));
        return s.m_radius >= 0.f && dx * dx + dy * dy + dz * dz <= s.m_radius * s.m_radius;
    }

    Matrix4x4 PointShadowMatrix(const Vector3& position, float radius, uint32_t face)
    {
        if (!(radius > 0.f) || !std::isfinite(radius) || face >= s_point_shadow_faces)
            return Matrix4x4::IDENTITY;

        // Cube face order and orientation match pointShadow() in mesh_lighting.h.
        const Vector3 x = Vector3::UNIT_X, y = Vector3::UNIT_Y, z = Vector3::UNIT_Z;
        const Vector3 forward[] = {x, -x, y, -y, z, -z};
        const Vector3 up[] = {-y, -y, z, -z, -y, -y};
        const auto view = Math::makeLookAtMatrix(position, position + forward[face], up[face]);
        return Math::makePerspectiveMatrix(Radian(Degree(90.f)), 1.f, radius * 0.01f, radius) * view;
    }

    Matrix4x4 CalculateDirectionalLightCamera(RenderScene& scene, RenderCamera&)
    {
        Vector3 light = scene.m_directional_light.m_direction;
        if (light.isZeroLength() || !std::isfinite(light.squaredLength()))
            light = Vector3::UNIT_Z;
        light.normalise();
        const Vector3 up = std::abs(light.z) > 0.99f ? Vector3::UNIT_Y : Vector3::UNIT_Z;
        Matrix4x4 view = Math::makeLookAtMatrix(Vector3::ZERO, -light, up);

        // Fit the whole level in a fixed light basis. Off-camera meshes can cast
        // onto visible receivers, and camera motion must leave static shadows fixed.
        BoundingBox bounds;
        for (const auto& entity : scene.m_render_entities)
        {
            const auto& lo = entity.localBounds().getMinCorner();
            const auto& hi = entity.localBounds().getMaxCorner();
            if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z)
                continue;

            const auto& model = entity.modelMatrix();
            const auto box = BoundingBoxTransform({lo, hi}, model.isAffine() ? view.concatenateAffine(model) : view * model);
            if (!std::isfinite(box.min_bound.squaredLength()) || !std::isfinite(box.max_bound.squaredLength()))
                continue;
            bounds.merge(box);
        }

        // Round the footprint outwards and leave four texels for filtering and
        // snapping. Minimum extents also cover empty, flat and point-sized scenes.
        const bool empty = bounds.min_bound.x > bounds.max_bound.x;
        const Vector3 center = empty ? Vector3::ZERO : 0.5f * (bounds.min_bound + bounds.max_bound);
        const Vector3 half   = empty ? Vector3::ZERO : center - bounds.min_bound;
        const float radius   = std::ceil(std::max({0.5f, half.x, half.y}) * 4.f) * 0.25f;
        const float texel    = 2.f * radius / (s_directional_light_shadow_map_dimension - 8);
        const float extent   = radius + 4.f * texel;
        const float depth    = half.z + 0.5f;
        view[0][3] = -std::round(center.x / texel) * texel;
        view[1][3] = -std::round(center.y / texel) * texel;
        view[2][3] = -center.z;
        return Math::makeOrthographicProjectionMatrix01(-extent, extent, -extent, extent, -depth, depth) * view;
    }
} // namespace Piccolo
