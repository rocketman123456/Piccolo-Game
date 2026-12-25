#pragma once

#include "runtime/function/render/render_pass.h"

#include <initializer_list>

namespace Piccolo
{
    struct ScenePipelineState
    {
        enum class Geometry { Mesh, Generated, Billboard };
        enum class Depth { ReadWrite, ReadOnly, Disabled };

        Geometry geometry;
        Depth depth;
        RHICullModeFlags cull = RHI_CULL_MODE_BACK_BIT;
        RHIFrontFace front = RHI_FRONT_FACE_COUNTER_CLOCKWISE;
        uint32_t color_count = 1;
        RHICompareOp compare = RHI_COMPARE_OP_LESS;
        bool premultiplied_alpha = false;
    };

    void createScenePipeline(RHI& rhi, RenderPass::RenderPipelineBase& pipeline, RHIRenderPass* pass,
                             uint32_t subpass, std::initializer_list<RHIDescriptorSetLayout*> layouts,
                             const std::vector<unsigned char>& vertex, const std::vector<unsigned char>& fragment,
                             ScenePipelineState state, const char* name);
} // namespace Piccolo
