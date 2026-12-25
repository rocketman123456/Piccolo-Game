#pragma once

#include "runtime/function/render/mesh_draw_list.h"
#include "runtime/function/render/passes/main_camera_graph.h"
#include "runtime/function/render/debugdraw/debug_draw_pipeline.h"
#include "runtime/function/render/render_pass.h"

#include "runtime/function/render/passes/color_grading_pass.h"
#include "runtime/function/render/passes/combine_ui_pass.h"
#include "runtime/function/render/passes/fxaa_pass.h"
#include "runtime/function/render/passes/tone_mapping_pass.h"
#include "runtime/function/render/passes/ui_pass.h"
#include "runtime/function/render/passes/particle_pass.h"

namespace Piccolo
{
    class RenderResourceBase;
    class DebugDrawManager;

    class MainCameraPass : public RenderPass
    {
    public:
        explicit MainCameraPass(bool enable_fxaa) : m_graph(makeMainCameraGraph(enable_fxaa)) {}

        enum LayoutType : uint8_t
        {
            _per_mesh = 0,
            _mesh_global,
            _mesh_per_material,
            _skybox,
            _axis,
            _deferred_lighting,
            _layout_type_count
        };

        enum RenderPipeLineType : uint8_t
        {
            _render_pipeline_type_mesh_gbuffer = 0,
            _render_pipeline_type_deferred_lighting,
            _render_pipeline_type_mesh_lighting,
            _render_pipeline_type_mesh_blend,
            _render_pipeline_type_skybox,
            _render_pipeline_type_axis,
            _render_pipeline_type_count
        };

        void initialize(const RenderPassInitInfo* init_info) override final;

        void preparePassData(std::shared_ptr<RenderResourceBase> render_resource) override final;

        void drawFrame(uint32_t          image_index,
                       bool              deferred,
                       ToneMappingPass&  tone_mapping,
                       ColorGradingPass& color_grading,
                       FXAAPass&         fxaa,
                       UIPass&           ui,
                       CombineUIPass&    combine,
                       DebugDrawManager& debug);

        const RenderGraph& graph() const { return m_graph; }
        RHIImageView*      inputView(uint32_t pass, size_t slot = 0) const
        {
            const auto attachment = m_graph.input(pass, slot);
            if (attachment == _main_camera_pass_depth)
                return m_rhi->getDepthImageInfo().depth_image_view;
            return m_framebuffer.attachments.at(attachment).view;
        }

        RHIImageView* m_point_light_shadow_color_image_view;
        RHIImageView* m_directional_light_shadow_color_image_view;

        bool                            m_is_show_axis {false};
        size_t                          m_selected_axis {3};

        // The UI and detached viewports must sample the same final, display-space image.
        RHIImageView* sceneView() const { return inputView(_main_camera_subpass_combine_ui); }

        void updateAfterFramebufferRecreate();
        void updateEnvironmentDescriptors();

        void setParticlePass(std::shared_ptr<ParticlePass> pass);

    private:
        void setupParticlePass();
        void setupAttachments();
        void setupRenderPass();
        void setupDescriptorSetLayout();
        void setupPipelines();
        void setupDescriptorSet();
        void setupFramebufferDescriptorSet();
        void setupSwapchainFramebuffers();

        void drawMeshes(RenderPipeLineType type);
        void drawDeferredLighting();
        void drawSkybox();
        void drawAxis();

        MeshDrawList                  m_draws;
        uint32_t                      m_perframe_dynamic_offset {0};
        const RenderGraph             m_graph;
        const uint32_t                m_scene_color_subpass {sceneColorSubpass(m_graph)};
        DebugDrawPipeline             m_collision_depth {_debug_draw_collision_depth};
        DebugDrawPipeline             m_collision_faces {_debug_draw_collision_faces};
        DebugDrawPipeline             m_collision_edges {_debug_draw_collision_edges};
        std::vector<RHIClearValue>    m_clear_values;
        std::vector<RHIFramebuffer*>  m_swapchain_framebuffers;
        std::shared_ptr<ParticlePass> m_particle_pass;
    };
} // namespace Piccolo
