#pragma once

#include "runtime/function/render/mesh_draw_list.h"
#include "runtime/function/render/point_shadow_atlas.h"
#include "runtime/function/render/render_graph.h"
#include "runtime/function/render/render_pass.h"

namespace Piccolo
{
    // One graph node per light type. Both use the same mesh layout, shadow
    // attachment lifetimes and batching. Point lights use six views in a 2D atlas.
    class ShadowPass final : public RenderPass
    {
    public:
        enum class Light
        {
            Directional,
            Point
        };

        explicit ShadowPass(Light light) : m_light(light) {}
        void               initialize(const RenderPassInitInfo* init_info) override;
        void               postInitialize() override;
        void               draw() override;
        void               invalidateCache() { m_cache = {}; }
        void               setPerMeshLayout(RHIDescriptorSetLayout* layout) { m_per_mesh_layout = layout; }
        RHIImageView*      shadowView() const { return m_framebuffer.attachments[0].view; }
        static RenderGraph makeGraph();

    private:
        void setupTarget();
        void setupDescriptors();
        void setupPipelines();
        void drawModel(const std::vector<RenderMeshNode>& visible, const std::vector<VulkanScenePointLight>& redraw);

        MeshDrawList            m_draws;
        PointShadowCache        m_cache;
        RHIRenderPass*          m_preserve_pass {nullptr};
        const Light             m_light;
        bool                    m_shadow_map_is_clear {false};
        uint32_t                m_dimension {1};
        RHIExtent2D             m_extent {};
        RHIDescriptorSetLayout* m_per_mesh_layout {nullptr};
    };
} // namespace Piccolo
