#include "runtime/function/render/point_shadow_atlas.h"
#include "runtime/function/render/render_helper.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Piccolo
{
    std::vector<BoundingBox> PointShadowCache::collectChangedBounds(const std::vector<RenderMeshNode>& nodes,
                                                               const Vector4&                     wind_params)
    {
        // Ignore a running clock in still air, but redraw once when the wind stops.
        const bool wind_changed = (wind_params.z > 0.f || m_wind_params.z > 0.f) && wind_params != m_wind_params;
        m_wind_params = wind_params;
        // Store one snapshot per caster, even if it affects many lights. Both the
        // old and new bounds invalidate tiles when an object moves between rooms.
        std::vector<BoundingBox> changed;
        for (const auto& node : nodes)
        {
            if (!node.model_matrix || !node.ref_mesh)
                continue;
            const auto [it, inserted] = m_casters.try_emplace(node.node_id);
            auto& state = it->second;
            state.seen = true;
            const bool same_bounds = !inserted && state.lo == node.world_min && state.hi == node.world_max;
            const auto count = node.enable_vertex_blending && node.joint_matrices ? node.joint_count : 0u;
            if (same_bounds && state.mesh == node.ref_mesh && state.model == *node.model_matrix &&
                state.joints.size() == count &&
                (!count || std::equal(state.joints.begin(), state.joints.end(), node.joint_matrices)))
            {
                if (wind_changed && node.ref_mesh->has_wind)
                    changed.emplace_back(state.lo, state.hi);
                continue;
            }
            if (!inserted && !same_bounds)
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
        // Retain map nodes and joint storage for surviving casters across frames.
        for (auto it = m_casters.begin(); it != m_casters.end();)
        {
            auto& state = it->second;
            if (!state.seen)
            {
                changed.emplace_back(state.lo, state.hi);
                it = m_casters.erase(it);
            }
            else
            {
                state.seen = false;
                ++it;
            }
        }

        return changed;
    }

    PointShadowCache::Update PointShadowCache::update(const std::vector<VulkanScenePointLight>& lights,
                                                      const std::vector<RenderMeshNode>&        nodes,
                                                      const Vector4&                            wind_params)
    {
        const auto changed = collectChangedBounds(nodes, wind_params);
        Update     result;
        for (const auto& light : lights)
        {
            if (!light.shadow_tile)
                continue;
            const auto [it, inserted] = m_tiles.try_emplace(light.shadow_tile);
            auto& tile = it->second;
            if (inserted || tile.position != light.position || tile.radius != light.radius ||
                std::any_of(changed.begin(), changed.end(), [&](const auto& bounds) {
                    return BoxIntersectsWithSphere(bounds, {light.position, light.radius});
                }))
                result.redraw.push_back(light);
            else
                result.preserve = true;
            tile = {light.position, light.radius, true};
        }
        // Forget removed tiles. A differently sized tile may now overlap their pixels.
        for (auto it = m_tiles.begin(); it != m_tiles.end();)
        {
            if (!it->second.seen)
                it = m_tiles.erase(it);
            else
            {
                it->second.seen = false;
                ++it;
            }
        }
        return result;
    }

    namespace
    {
        struct ShadowRequest
        {
            size_t index;
            float  coverage;
        };

        // Breadth-first subdivision is independent of scene contents. Each split consumes
        // one tile at the front and appends four, gaining three slots.
        constexpr size_t root_count = PointShadowTile::height / PointShadowTile::max_side;

        constexpr auto makeTileTree()
        {
            using Tile              = PointShadowTile;
            constexpr size_t splits = (Tile::capacity - root_count) / 3;
            std::array<Tile, Tile::capacity + splits> tree {};
            size_t next = 0;
            for (uint32_t y = 0; y < Tile::height; y += Tile::max_side)
                tree[next++] = {0, y, Tile::max_side};
            for (size_t i = 0; i < splits; ++i)
            {
                const auto parent = tree[i];
                const auto side   = parent.side / 2;
                for (uint32_t row = 0; row < 2; ++row)
                    for (uint32_t col = 0; col < 2; ++col)
                        tree[next++] = {parent.x + col * side * s_point_shadow_faces, parent.y + row * side, side};
            }
            return tree;
        }

        size_t assignShadowTiles(std::vector<ShadowRequest>& requests, std::vector<VulkanScenePointLight>& lights)
        {
            if (requests.empty())
                return 0;

            static constexpr auto tree   = makeTileTree();
            const auto            count  = std::min<size_t>(requests.size(), PointShadowTile::capacity);
            const auto            splits = count > root_count ? (count - root_count + 2) / 3 : 0;
            const auto*           tiles  = tree.data() + splits;

            // Only rank shadow requests. Within each resolution tier keep scene order
            // so camera motion doesn't unnecessarily invalidate cached tiles.
            if (requests.size() > count || tiles[0].side != tiles[count - 1].side)
            {
                const auto priority = [](const ShadowRequest& a, const ShadowRequest& b) {
                    return a.coverage > b.coverage || (a.coverage == b.coverage && a.index < b.index);
                };
                const auto scene_order = [](const ShadowRequest& a, const ShadowRequest& b) { return a.index < b.index; };
                std::partial_sort(requests.begin(), requests.begin() + count, requests.end(), priority);
                for (size_t first = 0; first < count;)
                {
                    size_t end = first + 1;
                    while (end < count && tiles[first].side == tiles[end].side)
                        ++end;
                    std::sort(requests.begin() + first, requests.begin() + end, scene_order);
                    first = end;
                }
            }
            for (size_t i = 0; i < count; ++i)
                lights[requests[i].index].shadow_tile = tiles[i].pack();
            return count;
        }
    } // namespace

    PointLightStats preparePointLights(const std::vector<PointLight>&      sources,
                                       const Matrix4x4&                    proj_view,
                                       const Vector3&                      camera,
                                       std::vector<VulkanScenePointLight>& lights,
                                       bool                                shadows_enabled)
    {
        lights.clear();
        if (sources.empty())
            return {};

        std::vector<ShadowRequest> requests;
        size_t                     requested = 0;
        const auto                 frustum   = CreateClusterFrustumFromMatrix(proj_view, -1, 1, -1, 1, 0, 1);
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
                ++requested;
                if (shadows_enabled)
                {
                    if (requests.empty())
                        requests.reserve(std::min<size_t>(sources.size(), PointShadowTile::capacity));
                    const float distance2 = (position - camera).squaredLength();
                    requests.push_back({lights.size(), radius * radius / std::max(1.e-6f, distance2)});
                }
            }
            lights.push_back({position, radius, source.m_flux / (4.f * Math_PI), 0});
        }
        return {lights.size(), requested, assignShadowTiles(requests, lights)};
    }
} // namespace Piccolo
