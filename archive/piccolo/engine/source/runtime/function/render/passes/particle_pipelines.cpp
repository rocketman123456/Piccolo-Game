#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/function/render/passes/scene_pipeline.h"

#include <particle_emit_comp.h>
#include <particle_kickoff_comp.h>
#include <particle_simulate_comp.h>
#include <particlebillboard_frag.h>
#include <particlebillboard_vert.h>

#include <stdexcept>

namespace Piccolo
{
    void ParticlePass::setupPipelines()
    {
        m_render_pipelines.resize(2);
        auto& compute = m_render_pipelines[0];
        RHIDescriptorSetLayout* sets[] = {m_descriptor_infos[0].layout, m_descriptor_infos[1].layout};
        RHIPipelineLayoutCreateInfo layout {};
        layout.sType          = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout.setLayoutCount = 2;
        layout.pSetLayouts    = sets;
        if (!m_rhi->createPipelineLayout(&layout, compute.layout))
            throw std::runtime_error("create compute pass pipe layout");

        const auto create = [&](const std::vector<unsigned char>& code, RHIPipeline*& pipeline, const char* error) {
            RHIPipelineShaderStageCreateInfo stage {};
            stage.sType  = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            stage.stage  = RHI_SHADER_STAGE_COMPUTE_BIT;
            stage.pName  = "main";
            stage.module = m_rhi->createShaderModule(code);
            RHIComputePipelineCreateInfo info {};
            info.sType   = RHI_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
            info.layout  = compute.layout;
            info.pStages = &stage;
            const bool success = m_rhi->createComputePipelines(nullptr, 1, &info, pipeline);
            m_rhi->destroyShaderModule(stage.module);
            if (!success)
                throw std::runtime_error(error);
        };
        create(PARTICLE_KICKOFF_COMP, m_kickoff_pipeline, "create particle kickoff pipe");
        create(PARTICLE_EMIT_COMP, m_emit_pipeline, "create particle emit pipe");
        create(PARTICLE_SIMULATE_COMP, m_simulate_pipeline, "create particle simulate pipe");

        createScenePipeline(*m_rhi, m_render_pipelines[1], m_render_pass, m_subpass,
                            {m_descriptor_infos[2].layout}, PARTICLEBILLBOARD_VERT, PARTICLEBILLBOARD_FRAG,
                            {ScenePipelineState::Geometry::Billboard, ScenePipelineState::Depth::ReadOnly,
                             RHI_CULL_MODE_NONE, RHI_FRONT_FACE_CLOCKWISE}, "particle billboard");
    }
} // namespace Piccolo
