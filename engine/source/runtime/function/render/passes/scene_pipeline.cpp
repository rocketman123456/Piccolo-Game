#include "runtime/function/render/passes/scene_pipeline.h"
#include "runtime/function/render/render_mesh.h"

#include <array>
#include <stdexcept>
#include <string>

namespace Piccolo
{
    void createScenePipeline(RHI& rhi, RenderPass::RenderPipelineBase& pipeline, RHIRenderPass* pass,
                             uint32_t subpass, std::initializer_list<RHIDescriptorSetLayout*> layouts,
                             const std::vector<unsigned char>& vertex, const std::vector<unsigned char>& fragment,
                             ScenePipelineState state, const char* name)
    {
        using Geometry = ScenePipelineState::Geometry;
        using Depth    = ScenePipelineState::Depth;
        const bool billboard = state.geometry == Geometry::Billboard;

        RHIPipelineLayoutCreateInfo layout {};
        layout.sType          = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout.setLayoutCount = static_cast<uint32_t>(layouts.size());
        layout.pSetLayouts    = layouts.begin();
        if (!rhi.createPipelineLayout(&layout, pipeline.layout))
            throw std::runtime_error(std::string("create ") + name + " pipeline layout");

        static const auto bindings   = MeshVertex::getBindingDescriptions();
        static const auto attributes = MeshVertex::getAttributeDescriptions();
        RHIPipelineVertexInputStateCreateInfo input {};
        input.sType = RHI_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        if (state.geometry == Geometry::Mesh)
        {
            input.vertexBindingDescriptionCount   = bindings.size();
            input.pVertexBindingDescriptions      = bindings.data();
            input.vertexAttributeDescriptionCount = attributes.size();
            input.pVertexAttributeDescriptions    = attributes.data();
        }
        RHIPipelineInputAssemblyStateCreateInfo assembly {};
        assembly.sType    = RHI_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = billboard ? RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        // Metal requires restart on strips. Billboards use a non-indexed draw.
        assembly.primitiveRestartEnable = billboard;

        const auto swapchain = rhi.getSwapchainInfo();
        RHIPipelineViewportStateCreateInfo view {};
        view.sType         = RHI_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        view.viewportCount = view.scissorCount = 1;
        view.pViewports    = swapchain.viewport;
        view.pScissors     = swapchain.scissor;
        const RHIDynamicState states[] = {RHI_DYNAMIC_STATE_VIEWPORT, RHI_DYNAMIC_STATE_SCISSOR};
        RHIPipelineDynamicStateCreateInfo dynamic {};
        dynamic.sType             = RHI_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates    = states;

        RHIPipelineRasterizationStateCreateInfo raster {};
        raster.sType       = RHI_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = RHI_POLYGON_MODE_FILL;
        raster.lineWidth   = 1.f;
        raster.cullMode    = state.cull;
        raster.frontFace   = state.front;
        RHIPipelineMultisampleStateCreateInfo samples {};
        samples.sType                = RHI_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = RHI_SAMPLE_COUNT_1_BIT;
        RHIPipelineDepthStencilStateCreateInfo depth {};
        depth.sType            = RHI_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth.depthTestEnable  = state.depth != Depth::Disabled;
        depth.depthWriteEnable = state.depth == Depth::ReadWrite;
        depth.depthCompareOp   = state.compare;

        // Three outputs for the G-buffer, one everywhere else.
        std::array<RHIPipelineColorBlendAttachmentState, 3> colors {};
        for (auto& color : colors)
        {
            color.colorWriteMask = RHI_COLOR_COMPONENT_R_BIT | RHI_COLOR_COMPONENT_G_BIT |
                                   RHI_COLOR_COMPONENT_B_BIT | RHI_COLOR_COMPONENT_A_BIT;
            color.blendEnable         = billboard || state.premultiplied_alpha;
            color.srcColorBlendFactor = RHI_BLEND_FACTOR_ONE;
            color.dstColorBlendFactor = color.blendEnable ? RHI_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : RHI_BLEND_FACTOR_ZERO;
            color.colorBlendOp        = RHI_BLEND_OP_ADD;
            color.srcAlphaBlendFactor = RHI_BLEND_FACTOR_ONE;
            color.dstAlphaBlendFactor = RHI_BLEND_FACTOR_ZERO;
            color.alphaBlendOp        = RHI_BLEND_OP_ADD;
        }
        RHIPipelineColorBlendStateCreateInfo blend {};
        blend.sType           = RHI_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.logicOp         = RHI_LOGIC_OP_COPY;
        blend.attachmentCount = state.color_count;
        blend.pAttachments    = colors.data();

        RHIPipelineShaderStageCreateInfo shaders[2] {};
        shaders[0].sType  = shaders[1].sType = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        shaders[0].pName = shaders[1].pName = "main";
        shaders[0].stage  = RHI_SHADER_STAGE_VERTEX_BIT;
        shaders[1].stage  = RHI_SHADER_STAGE_FRAGMENT_BIT;
        shaders[0].module = rhi.createShaderModule(vertex);
        shaders[1].module = rhi.createShaderModule(fragment);

        RHIGraphicsPipelineCreateInfo info {};
        info.sType               = RHI_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.stageCount          = 2;
        info.pStages             = shaders;
        info.pVertexInputState   = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState      = &view;
        info.pRasterizationState = &raster;
        info.pMultisampleState   = &samples;
        info.pColorBlendState    = &blend;
        info.pDepthStencilState  = &depth;
        info.pDynamicState       = &dynamic;
        info.layout              = pipeline.layout;
        info.renderPass          = pass;
        info.subpass             = subpass;
        const bool success = rhi.createGraphicsPipelines(nullptr, 1, &info, pipeline.pipeline);
        for (auto& shader : shaders)
            rhi.destroyShaderModule(shader.module);
        if (!success)
            throw std::runtime_error(std::string("create ") + name + " graphics pipeline");
    }
} // namespace Piccolo
