#pragma once

#include "runtime/function/render/interface/rhi.h"
#include "debug_draw_primitive.h"

namespace Piccolo
{

    class RenderGraph;
    RHIRect2D collisionScissor(const RHIViewport& viewport, RHIExtent2D extent);

    struct DebugDrawFramebuffer
    {
        int           width;
        int           height;
        RHIRenderPass* render_pass = nullptr;

        std::vector<RHIFramebuffer*> framebuffers;
    };

    struct DebugDrawPipelineBase
    {
        RHIPipelineLayout* layout = nullptr;
        RHIPipeline* pipeline = nullptr;
    };

    enum DebugDrawPipelineType : uint8_t
    {
        _debug_draw_pipeline_type_point = 0,
        _debug_draw_pipeline_type_line,
        _debug_draw_pipeline_type_triangle,
        _debug_draw_pipeline_type_point_no_depth_test,
        _debug_draw_pipeline_type_line_no_depth_test,
        _debug_draw_pipeline_type_triangle_no_depth_test,
        _debug_draw_pipeline_type_count,
        // Embedded in the camera's final color subpass, not standalone overlays.
        _debug_draw_collision_depth,
        _debug_draw_collision_faces,
        _debug_draw_collision_edges,
    };

    class DebugDrawPipeline
    {
    public:
        DebugDrawPipelineType m_pipeline_type;
        DebugDrawPipeline(DebugDrawPipelineType pipelineType) {m_pipeline_type = pipelineType; }
        void initialize(const std::shared_ptr<RHI>& rhi);
        void initializeScene(const std::shared_ptr<RHI>& rhi, RHIRenderPass* render_pass, uint32_t subpass);
        DebugDrawPipeline(const DebugDrawPipeline&) = delete;
        DebugDrawPipeline& operator=(const DebugDrawPipeline&) = delete;
        ~DebugDrawPipeline();
        const DebugDrawPipelineBase &getPipeline() const;
        const DebugDrawFramebuffer &getFramebuffer() const;

        void recreateAfterSwapchain();
        static const RenderGraph& graph();

    private:
        void setupFramebuffer();
        void setupRenderPass();
        void setupDescriptorLayout();
        void setupPipelines(RHIRenderPass* render_pass, uint32_t subpass);

        RHIDescriptorSetLayout* m_descriptor_layout {};
        std::vector<DebugDrawPipelineBase> m_render_pipelines;
        DebugDrawFramebuffer m_framebuffer;
        std::shared_ptr<RHI> m_rhi;

    };
}
