#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace Piccolo
{
    class Matrix4x4;
    struct VulkanScenePointLight;

    struct LightClusters
    {
        static constexpr uint32_t columns = 16, rows = 9, slices = 16;

        float depth_scale {0.f};
        float depth_bias {0.f};
        // Absolute offsets for each cluster plus a sentinel, then the light IDs.
        // Empty selects the full light list in the shader.
        std::vector<uint32_t> indices;

        void build(const std::vector<VulkanScenePointLight>& lights,
                   const Matrix4x4&                          proj_view,
                   float                                     near_clip,
                   float                                     far_clip,
                   std::size_t                               max_words);
    };
} // namespace Piccolo
