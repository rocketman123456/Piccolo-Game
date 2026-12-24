#include "runtime/function/render/point_shadow_atlas.h"
#include "runtime/function/render/render_helper.h"

#include <algorithm>
#include <cmath>
#include <deque>

namespace Piccolo
{
    PointShadowCache::Update PointShadowCache::update(const std::vector<VulkanScenePointLight>& lights,
                                                      const std::vector<RenderMeshNode>&        nodes)
    {
        // Store one snapshot per caster, even if it affects many lights. Both the
        // old and new bounds invalidate tiles when an object moves between rooms.
        std::vector<BoundingBox> changed;
        decltype(m_casters)      current;
        current.reserve(nodes.size());
        for (const auto& node : nodes)
        {
            if (!node.model_matrix || !node.ref_mesh)
                continue;
            const auto previous = m_casters.find(node.node_id);
            const bool known    = previous != m_casters.end();
            auto&      state    = current[node.node_id];
            if (known)
            {
                state = std::move(previous->second);
                m_casters.erase(previous);
            }
            const auto count = node.enable_vertex_blending && node.joint_matrices ? node.joint_count : 0u;
            if (known && state.mesh == node.ref_mesh && state.model == *node.model_matrix &&
                state.lo == node.world_min && state.hi == node.world_max && state.joints.size() == count &&
                (!count || std::equal(state.joints.begin(), state.joints.end(), node.joint_matrices)))
                continue;
            if (known)
                changed.emplace_back(state.lo, state.hi);
            state.mesh  = node.ref_mesh;
            state.model = *node.model_matrix;
            state.lo    = node.world_min;
            state.hi    = node.world_max;
            state.joints.clear();
            if (count)
                state.joints.assign(node.joint_matrices, node.joint_matrices + count);
            changed.emplace_back(state.lo, state.hi);
        }
        for (const auto& removed : m_casters)
            changed.emplace_back(removed.second.lo, removed.second.hi);
        m_casters.swap(current);

        Update            result;
        decltype(m_tiles) active;
        for (const auto& light : lights)
        {
            if (!light.shadow_tile)
                continue;
            active.emplace(light.shadow_tile, Projection {light.position, light.radius});
            const auto old = m_tiles.find(light.shadow_tile);
            if (old == m_tiles.end() || old->second.position != light.position || old->second.radius != light.radius ||
                std::any_of(changed.begin(), changed.end(), [&](const auto& bounds) {
                    return BoxIntersectsWithSphere(bounds, {light.position, light.radius});
                }))
                result.redraw.push_back(light);
            else
                result.preserve = true;
        }
        // Forget removed tiles. A differently sized tile may now overlap their pixels.
        m_tiles.swap(active);
        return result;
    }

    PointLightStats preparePointLights(const std::vector<PointLight>&      sources,
                                       const Matrix4x4&                    proj_view,
                                       const Vector3&                      camera,
                                       std::vector<VulkanScenePointLight>& lights,
                                       bool                                shadows_enabled)
    {
        lights.clear();
        if (sources.empty())
            return {};

        struct Request
        {
            size_t index;
            float  coverage;
        };
        std::vector<Request> requests;
        const auto           frustum = CreateClusterFrustumFromMatrix(proj_view, -1, 1, -1, 1, 0, 1);
        for (const auto& source : sources)
        {
            const float radius   = source.calculateRadius();
            const auto& position = source.m_position;
            if (!(radius > 0.f) || !std::isfinite(position.squaredLength()))
                continue;
            // A light whose centre is off-screen may still illuminate visible surfaces.
            const Vector3 half {radius, radius, radius};
            if (!TiledFrustumIntersectBox(frustum, {position - half, position + half}))
                continue;
            if (source.m_cast_shadows)
            {
                const float distance2 = (position - camera).squaredLength();
                requests.push_back({lights.size(), radius * radius / std::max(1.e-6f, distance2)});
            }
            lights.push_back({position, radius, source.m_flux / (4.f * Math_PI), 0});
        }
        if (requests.empty() || !shadows_enabled)
            return {lights.size(), requests.size(), 0};

        // Split the largest tiles first. Adjacent resolution levels differ by at
        // most 2x, and adding a fifth lamp doesn't demote all four existing lamps.
        using Tile             = PointShadowTile;
        const auto       count = std::min<size_t>(requests.size(), Tile::capacity);
        std::deque<Tile> tiles;
        for (uint32_t y = 0; y < Tile::height; y += Tile::max_side)
            tiles.push_back({0, y, Tile::max_side});
        while (tiles.size() < count)
        {
            const auto parent = tiles.front();
            tiles.pop_front();
            const auto side = parent.side / 2;
            for (uint32_t row = 0; row < 2; ++row)
                for (uint32_t col = 0; col < 2; ++col)
                    tiles.push_back({parent.x + col * side * s_point_shadow_faces, parent.y + row * side, side});
        }
        // Rank only shadow requests. Keep lighting accumulation in scene order.
        // Within one resolution tier, retain scene order to keep tiles stable.
        const auto priority = [](const Request& a, const Request& b) {
            return a.coverage > b.coverage || (a.coverage == b.coverage && a.index < b.index);
        };
        if (requests.size() > count || tiles.front().side != tiles.back().side)
        {
            std::partial_sort(requests.begin(), requests.begin() + count, requests.end(), priority);
            for (size_t first = 0; first < count;)
            {
                size_t end = first + 1;
                while (end < count && tiles[first].side == tiles[end].side)
                    ++end;
                std::sort(requests.begin() + first, requests.begin() + end, [](const Request& a, const Request& b) {
                    return a.index < b.index;
                });
                first = end;
            }
        }
        for (size_t i = 0; i < count; ++i)
            lights[requests[i].index].shadow_tile = tiles[i].pack();
        return {lights.size(), requests.size(), count};
    }
} // namespace Piccolo
