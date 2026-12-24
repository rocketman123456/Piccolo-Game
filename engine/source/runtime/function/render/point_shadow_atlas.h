#pragma once

#include "runtime/function/render/light.h"
#include "runtime/function/render/render_common.h"

#include <unordered_map>
#include <vector>

namespace Piccolo
{
    struct BoundingBox;

    // A tile holds six square faces side by side. Splitting a tile halves each
    // face dimension in both axes and gives four complete, independent cubes.
    struct PointShadowTile
    {
        static constexpr uint32_t max_side = 512;
        static constexpr uint32_t min_side = 32;
        static constexpr uint32_t width    = s_point_shadow_faces * max_side;
        static constexpr uint32_t height   = 2048;
        static constexpr uint32_t capacity = width * height / (s_point_shadow_faces * min_side * min_side);
        static_assert(width <= 4096 && height <= 4096 && min_side >= 16);
        uint32_t x, y, side;

        // Origin in 16-pixel units, then the face size in pixels. See pointShadow().
        uint32_t               pack() const { return (x / 16) | ((y / 16) << 8) | (side << 16); }
        static PointShadowTile unpack(uint32_t tile)
        {
            return {(tile & 255u) * 16, ((tile >> 8) & 255u) * 16, tile >> 16};
        }
    };

    // Tracks shadow contents, independently of light colour and camera motion.
    class PointShadowCache
    {
    public:
        struct Update
        {
            std::vector<VulkanScenePointLight> redraw;
            bool                               preserve {false};
        };
        Update update(const std::vector<VulkanScenePointLight>& lights,
                      const std::vector<RenderMeshNode>&        nodes,
                      const Vector4&                            wind_params = {});

    private:
        struct Caster
        {
            bool                   seen {};
            const VulkanMesh*      mesh {};
            Matrix4x4              model {Matrix4x4::IDENTITY};
            Vector3                lo, hi;
            std::vector<Matrix4x4> joints;
        };
        struct Projection
        {
            Vector3 position;
            float   radius;
            bool    seen {};
        };

        std::vector<BoundingBox> collectChangedBounds(const std::vector<RenderMeshNode>& nodes, const Vector4& wind);

        Vector4                                  m_wind_params {};
        std::unordered_map<uint32_t, Caster>     m_casters;
        std::unordered_map<uint32_t, Projection> m_tiles;
    };

    PointLightStats preparePointLights(const std::vector<PointLight>&      sources,
                                       const Matrix4x4&                    proj_view,
                                       const Vector3&                      camera,
                                       std::vector<VulkanScenePointLight>& lights,
                                       bool                                shadows_enabled = true);
} // namespace Piccolo
