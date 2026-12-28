#include "runtime/function/render/passes/main_camera_pass.h"
#include "runtime/function/render/passes/scene_pipeline.h"

#include <axis_frag.h>
#include <axis_vert.h>
#include <deferred_lighting_frag.h>
#include <deferred_lighting_vert.h>
#include <mesh_frag.h>
#include <mesh_blend_frag.h>
#include <mesh_gbuffer_frag.h>
#include <mesh_vert.h>
#include <skybox_frag.h>
#include <skybox_vert.h>

namespace Piccolo
{
    void MainCameraPass::setupPipelines()
    {
        using Geometry = ScenePipelineState::Geometry;
        using Depth    = ScenePipelineState::Depth;
        m_render_pipelines.resize(_render_pipeline_type_count);
        auto* pass = m_framebuffer.render_pass;
        const auto& sets = m_descriptor_infos;
        const auto mesh = {sets[_mesh_global].layout, sets[_per_mesh].layout, sets[_mesh_per_material].layout};
        const auto forward = m_graph.subpass(_main_camera_subpass_forward_lighting);

        ScenePipelineState gbuffer {Geometry::Mesh, Depth::ReadWrite};
        gbuffer.color_count = 3;
        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_mesh_gbuffer], pass,
                            m_graph.subpass(_main_camera_subpass_basepass), mesh,
                            MESH_VERT, MESH_GBUFFER_FRAG, gbuffer, "mesh gbuffer");

        ScenePipelineState lighting {Geometry::Generated, Depth::Disabled};
        lighting.front   = RHI_FRONT_FACE_CLOCKWISE;
        lighting.compare = RHI_COMPARE_OP_ALWAYS;
        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_deferred_lighting], pass,
                            m_graph.subpass(_main_camera_subpass_deferred_lighting),
                            {sets[_mesh_global].layout, sets[_deferred_lighting].layout, sets[_skybox].layout},
                            DEFERRED_LIGHTING_VERT, DEFERRED_LIGHTING_FRAG, lighting, "deferred lighting");

        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_mesh_lighting], pass, forward, mesh,
                            MESH_VERT, MESH_FRAG, {Geometry::Mesh, Depth::ReadWrite}, "mesh lighting");
        ScenePipelineState blend {Geometry::Mesh, Depth::ReadOnly, RHI_CULL_MODE_NONE};
        blend.premultiplied_alpha = true;
        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_mesh_blend], pass, forward, mesh,
                            MESH_VERT, MESH_BLEND_FRAG, blend, "unlit translucent mesh");
        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_skybox], pass, forward,
                            {sets[_skybox].layout}, SKYBOX_VERT, SKYBOX_FRAG,
                            {Geometry::Generated, Depth::ReadWrite}, "skybox");
        createScenePipeline(*m_rhi, m_render_pipelines[_render_pipeline_type_axis], pass,
                            m_graph.subpass(_main_camera_subpass_ui), {sets[_axis].layout}, AXIS_VERT, AXIS_FRAG,
                            {Geometry::Mesh, Depth::Disabled, RHI_CULL_MODE_NONE}, "axis");
    }
} // namespace Piccolo
