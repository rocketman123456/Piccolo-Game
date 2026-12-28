#include "debug_draw_pipeline.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"
#include "runtime/function/render/render_graph.h"
#include <algorithm>
#include <cmath>
#include <debugdraw_vert.h>
#include <debugdraw_frag.h>
namespace Piccolo
{
    RHIRect2D collisionScissor(const RHIViewport& viewport, RHIExtent2D extent)
    {
        const auto x = std::clamp(std::ceil(viewport.x), 0.f, float(extent.width));
        const auto y = std::clamp(std::ceil(viewport.y), 0.f, float(extent.height));
        const auto right = std::clamp(std::floor(viewport.x + viewport.width), x, float(extent.width));
        const auto bottom = std::clamp(std::floor(viewport.y + viewport.height), y, float(extent.height));
        return {{int32_t(x), int32_t(y)}, {uint32_t(right - x), uint32_t(bottom - y)}};
    }

    void DebugDrawPipeline::initialize(const std::shared_ptr<RHI>& rhi)
    {
        m_rhi = rhi;
        setupRenderPass();
        setupFramebuffer();
        setupDescriptorLayout();
        setupPipelines(m_framebuffer.render_pass, 0);
    }

    void DebugDrawPipeline::initializeScene(const std::shared_ptr<RHI>& rhi, RHIRenderPass* render_pass, uint32_t subpass)
    {
        m_rhi = rhi;
        setupDescriptorLayout();
        setupPipelines(render_pass, subpass);
    }
    
    void DebugDrawPipeline::recreateAfterSwapchain()
    {
        for (auto framebuffer : m_framebuffer.framebuffers)
        {
            m_rhi->destroyFramebuffer(framebuffer);
        }

        m_framebuffer.framebuffers.clear();
        setupFramebuffer();
    }

    const RenderGraph& DebugDrawPipeline::graph()
    {
        // Each overlay loads the color and depth stored by the camera or the preceding overlay.
        constexpr auto stages = RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto writes = RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        constexpr auto reads  = RHI_ACCESS_COLOR_ATTACHMENT_READ_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
        static const RenderGraph graph({{0, {}, {0}, 1}}, 0, 2,
                                {{0, 0, stages, reads | writes}, {1, 0, stages, reads | writes}},
                                {{0, stages, stages, writes, reads | writes}});
        return graph;
    }

    void DebugDrawPipeline::setupRenderPass()
    {
        constexpr auto color = RHI_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        constexpr auto depth = RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        m_framebuffer.render_pass = graph().createRenderPass(*m_rhi, {
            {m_rhi->getSwapchainInfo().image_format, color, color},
            {m_rhi->getDepthImageInfo().depth_image_format, depth, depth}});
    }

    void DebugDrawPipeline::setupFramebuffer()
    {
        const auto& imageViews = m_rhi->getSwapchainImageViews();
        const auto  extent = m_rhi->getSwapchainInfo().extent;
        const auto  depth = m_rhi->getDepthImageInfo().depth_image_view;
        m_framebuffer.framebuffers.resize(imageViews.size());
        for (size_t i = 0; i < m_framebuffer.framebuffers.size(); i++) {

            RHIImageView* attachments[2] = {imageViews[i], depth};

            RHIFramebufferCreateInfo framebuffer_create_info{};
            framebuffer_create_info.sType = RHI_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebuffer_create_info.renderPass = m_framebuffer.render_pass;
            framebuffer_create_info.attachmentCount = sizeof(attachments) / sizeof(attachments[0]);
            framebuffer_create_info.pAttachments = attachments;
            framebuffer_create_info.width = extent.width;
            framebuffer_create_info.height = extent.height;
            framebuffer_create_info.layers = 1;
            
            if (m_rhi->createFramebuffer(&framebuffer_create_info, m_framebuffer.framebuffers[i]) !=RHI_SUCCESS)
            {
                delete static_cast<VulkanFramebuffer*>(m_framebuffer.framebuffers[i]);
                m_framebuffer.framebuffers[i] = nullptr;
                throw std::runtime_error("create debug overlay framebuffer");
            }
        }
    }

    void DebugDrawPipeline::setupDescriptorLayout()
    {
        RHIDescriptorSetLayoutBinding uboLayoutBinding[3];
        uboLayoutBinding[0].binding = 0;
        uboLayoutBinding[0].descriptorType = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        uboLayoutBinding[0].descriptorCount = 1;
        uboLayoutBinding[0].stageFlags = RHI_SHADER_STAGE_VERTEX_BIT;
        uboLayoutBinding[0].pImmutableSamplers = nullptr;

        uboLayoutBinding[1].binding = 1;
        uboLayoutBinding[1].descriptorType = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
        uboLayoutBinding[1].descriptorCount = 1;
        uboLayoutBinding[1].stageFlags = RHI_SHADER_STAGE_VERTEX_BIT;
        uboLayoutBinding[1].pImmutableSamplers = nullptr;

        uboLayoutBinding[2].binding = 2;
        uboLayoutBinding[2].descriptorType = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        uboLayoutBinding[2].descriptorCount = 1;
        uboLayoutBinding[2].stageFlags = RHI_SHADER_STAGE_FRAGMENT_BIT;
        uboLayoutBinding[2].pImmutableSamplers = nullptr;

        RHIDescriptorSetLayoutCreateInfo layoutInfo{};
        layoutInfo.sType = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layoutInfo.bindingCount = 3;
        layoutInfo.pBindings = uboLayoutBinding;

        if (m_rhi->createDescriptorSetLayout(&layoutInfo, m_descriptor_layout) != RHI_SUCCESS)
        {
            delete static_cast<VulkanDescriptorSetLayout*>(m_descriptor_layout);
            m_descriptor_layout = nullptr;
            throw std::runtime_error("create debug draw layout");
        }
    }

    void DebugDrawPipeline::setupPipelines(RHIRenderPass* render_pass, uint32_t subpass)
    {
        m_render_pipelines.resize(1);

        RHIPipelineLayoutCreateInfo pipeline_layout_create_info{};
        pipeline_layout_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout_create_info.setLayoutCount = 1;
        pipeline_layout_create_info.pSetLayouts = &m_descriptor_layout;
        pipeline_layout_create_info.pushConstantRangeCount = 0;
        pipeline_layout_create_info.pPushConstantRanges = nullptr;

        if (m_rhi->createPipelineLayout(&pipeline_layout_create_info, m_render_pipelines[0].layout) != RHI_SUCCESS)
        {
            delete static_cast<VulkanPipelineLayout*>(m_render_pipelines[0].layout);
            m_render_pipelines[0].layout = nullptr;
            throw std::runtime_error("create debug draw pipeline layout");
        }

        const auto release = [this](RHIShader* shader) { m_rhi->destroyShaderModule(shader); };
        using Shader = std::unique_ptr<RHIShader, decltype(release)>;
        Shader vertex(m_rhi->createShaderModule(DEBUGDRAW_VERT), release);
        Shader fragment(m_rhi->createShaderModule(DEBUGDRAW_FRAG), release);

        RHIPipelineShaderStageCreateInfo vert_pipeline_shader_stage_create_info{};
        vert_pipeline_shader_stage_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vert_pipeline_shader_stage_create_info.stage = RHI_SHADER_STAGE_VERTEX_BIT;
        vert_pipeline_shader_stage_create_info.module = vertex.get();
        vert_pipeline_shader_stage_create_info.pName = "main";

        RHIPipelineShaderStageCreateInfo frag_pipeline_shader_stage_create_info{};
        frag_pipeline_shader_stage_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        frag_pipeline_shader_stage_create_info.stage = RHI_SHADER_STAGE_FRAGMENT_BIT;
        frag_pipeline_shader_stage_create_info.module = fragment.get();
        frag_pipeline_shader_stage_create_info.pName = "main";

        RHIPipelineShaderStageCreateInfo shader_stages[] = { vert_pipeline_shader_stage_create_info,
                                                           frag_pipeline_shader_stage_create_info };

        auto vertex_binding_descriptions = DebugDrawVertex::getBindingDescriptions();
        auto vertex_attribute_descriptions = DebugDrawVertex::getAttributeDescriptions();
        RHIPipelineVertexInputStateCreateInfo vertex_input_state_create_info{};
        vertex_input_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertex_input_state_create_info.vertexBindingDescriptionCount = static_cast<uint32_t>(vertex_binding_descriptions.size());
        vertex_input_state_create_info.pVertexBindingDescriptions = vertex_binding_descriptions.data();
        vertex_input_state_create_info.vertexAttributeDescriptionCount = static_cast<uint32_t>(vertex_attribute_descriptions.size());
        vertex_input_state_create_info.pVertexAttributeDescriptions = vertex_attribute_descriptions.data();

        RHIPipelineInputAssemblyStateCreateInfo input_assembly_create_info{};
        input_assembly_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_LINE_LIST;
        input_assembly_create_info.primitiveRestartEnable = RHI_FALSE;

        RHIPipelineViewportStateCreateInfo viewport_state_create_info{};
        viewport_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport_state_create_info.viewportCount = 1;
        viewport_state_create_info.pViewports = m_rhi->getSwapchainInfo().viewport;
        viewport_state_create_info.scissorCount = 1;
        viewport_state_create_info.pScissors = m_rhi->getSwapchainInfo().scissor;

        RHIPipelineRasterizationStateCreateInfo rasterization_state_create_info{};
        rasterization_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterization_state_create_info.depthClampEnable = RHI_FALSE;
        rasterization_state_create_info.rasterizerDiscardEnable = RHI_FALSE;
        rasterization_state_create_info.polygonMode = RHI_POLYGON_MODE_FILL;
        rasterization_state_create_info.lineWidth = 1.0f;
        rasterization_state_create_info.cullMode = RHI_CULL_MODE_NONE;
        rasterization_state_create_info.frontFace = RHI_FRONT_FACE_CLOCKWISE;
        rasterization_state_create_info.depthBiasEnable = RHI_FALSE;
        rasterization_state_create_info.depthBiasConstantFactor = 0.0f;
        rasterization_state_create_info.depthBiasClamp = 0.0f;
        rasterization_state_create_info.depthBiasSlopeFactor = 0.0f;

        RHIPipelineMultisampleStateCreateInfo multisample_state_create_info{};
        multisample_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample_state_create_info.sampleShadingEnable = RHI_FALSE;
        multisample_state_create_info.rasterizationSamples = RHI_SAMPLE_COUNT_1_BIT;

        RHIPipelineColorBlendAttachmentState color_blend_attachment_state{};
        // Detached editor windows use the scene alpha when sampling the texture.
        color_blend_attachment_state.colorWriteMask = RHI_COLOR_COMPONENT_R_BIT | RHI_COLOR_COMPONENT_G_BIT | RHI_COLOR_COMPONENT_B_BIT;
        color_blend_attachment_state.blendEnable = RHI_TRUE;
        color_blend_attachment_state.srcColorBlendFactor = RHI_BLEND_FACTOR_SRC_ALPHA;
        color_blend_attachment_state.dstColorBlendFactor = RHI_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        color_blend_attachment_state.colorBlendOp = RHI_BLEND_OP_ADD;
        color_blend_attachment_state.srcAlphaBlendFactor = RHI_BLEND_FACTOR_ONE;
        color_blend_attachment_state.dstAlphaBlendFactor = RHI_BLEND_FACTOR_ZERO;
        color_blend_attachment_state.alphaBlendOp = RHI_BLEND_OP_ADD;

        RHIPipelineColorBlendStateCreateInfo color_blend_state_create_info{};
        color_blend_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        color_blend_state_create_info.logicOpEnable = RHI_FALSE;
        color_blend_state_create_info.logicOp = RHI_LOGIC_OP_COPY;
        color_blend_state_create_info.attachmentCount = 1;
        color_blend_state_create_info.pAttachments = &color_blend_attachment_state;
        color_blend_state_create_info.blendConstants[0] = 0.0f;
        color_blend_state_create_info.blendConstants[1] = 0.0f;
        color_blend_state_create_info.blendConstants[2] = 0.0f;
        color_blend_state_create_info.blendConstants[3] = 0.0f;

        RHIPipelineDepthStencilStateCreateInfo depth_stencil_create_info{};
        depth_stencil_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth_stencil_create_info.depthTestEnable = RHI_TRUE;
        depth_stencil_create_info.depthWriteEnable = RHI_TRUE;
        depth_stencil_create_info.depthCompareOp = RHI_COMPARE_OP_LESS;
        depth_stencil_create_info.depthBoundsTestEnable = RHI_FALSE;
        depth_stencil_create_info.stencilTestEnable = RHI_FALSE;

        RHIDynamicState                   dynamic_states[] = { RHI_DYNAMIC_STATE_VIEWPORT, RHI_DYNAMIC_STATE_SCISSOR };
        RHIPipelineDynamicStateCreateInfo dynamic_state_create_info{};
        dynamic_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic_state_create_info.dynamicStateCount = 2;
        dynamic_state_create_info.pDynamicStates = dynamic_states;

        RHIGraphicsPipelineCreateInfo pipelineInfo{};
        pipelineInfo.sType = RHI_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount = 2;
        pipelineInfo.pStages = shader_stages;
        pipelineInfo.pVertexInputState = &vertex_input_state_create_info;
        pipelineInfo.pInputAssemblyState = &input_assembly_create_info;
        pipelineInfo.pViewportState = &viewport_state_create_info;
        pipelineInfo.pRasterizationState = &rasterization_state_create_info;
        pipelineInfo.pMultisampleState = &multisample_state_create_info;
        pipelineInfo.pColorBlendState = &color_blend_state_create_info;
        pipelineInfo.pDepthStencilState = &depth_stencil_create_info;
        pipelineInfo.layout = m_render_pipelines[0].layout;
        pipelineInfo.renderPass = render_pass;
        pipelineInfo.subpass = subpass;
        pipelineInfo.basePipelineHandle = RHI_NULL_HANDLE;
        pipelineInfo.pDynamicState = &dynamic_state_create_info;

        if (m_pipeline_type == _debug_draw_pipeline_type_point)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_POINT_LIST;
        }
        else if (m_pipeline_type == _debug_draw_pipeline_type_line)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_LINE_LIST;
        }
        else if (m_pipeline_type == _debug_draw_pipeline_type_triangle)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        }
        else if (m_pipeline_type == _debug_draw_pipeline_type_point_no_depth_test)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_POINT_LIST;
            depth_stencil_create_info.depthTestEnable = RHI_FALSE;
        }
        else if (m_pipeline_type == _debug_draw_pipeline_type_line_no_depth_test)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_LINE_LIST;
            depth_stencil_create_info.depthTestEnable = RHI_FALSE;
        }
        else if (m_pipeline_type == _debug_draw_pipeline_type_triangle_no_depth_test)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            depth_stencil_create_info.depthTestEnable = RHI_FALSE;
        }

        else if (m_pipeline_type == _debug_draw_collision_depth)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            color_blend_attachment_state.colorWriteMask = 0;
            color_blend_attachment_state.blendEnable = RHI_FALSE;
        }
        else if (m_pipeline_type == _debug_draw_collision_faces)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            depth_stencil_create_info.depthWriteEnable = RHI_FALSE;
            depth_stencil_create_info.depthCompareOp = RHI_COMPARE_OP_EQUAL;
        }
        else if (m_pipeline_type == _debug_draw_collision_edges)
        {
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_LINE_LIST;
            depth_stencil_create_info.depthWriteEnable = RHI_FALSE;
            depth_stencil_create_info.depthCompareOp = RHI_COMPARE_OP_LESS_OR_EQUAL;
            rasterization_state_create_info.depthBiasEnable = RHI_TRUE;
            rasterization_state_create_info.depthBiasConstantFactor = -2.f;
            rasterization_state_create_info.depthBiasSlopeFactor = -1.f;
        }
        if (m_rhi->createGraphicsPipelines(
            RHI_NULL_HANDLE, 1, &pipelineInfo, m_render_pipelines[0].pipeline) !=
            RHI_SUCCESS)
        {
            throw std::runtime_error("create debug draw graphics pipeline");
        }

    }

    DebugDrawPipeline::~DebugDrawPipeline()
    {
        if (!m_rhi)
            return;
        auto device = static_cast<VulkanRHI&>(*m_rhi).m_device;
        for (auto* framebuffer : m_framebuffer.framebuffers)
            if (framebuffer)
                m_rhi->destroyFramebuffer(framebuffer);
        for (auto& entry : m_render_pipelines)
        {
            if (auto* pipeline = static_cast<VulkanPipeline*>(entry.pipeline))
            {
                vkDestroyPipeline(device, pipeline->getResource(), nullptr);
                delete pipeline;
            }
            if (auto* layout = static_cast<VulkanPipelineLayout*>(entry.layout))
            {
                vkDestroyPipelineLayout(device, layout->getResource(), nullptr);
                delete layout;
            }
        }
        if (auto* layout = static_cast<VulkanDescriptorSetLayout*>(m_descriptor_layout))
        {
            vkDestroyDescriptorSetLayout(device, layout->getResource(), nullptr);
            delete layout;
        }
        // initializeScene borrows the camera pass; only the overlay stores a pass here.
        if (auto* pass = static_cast<VulkanRenderPass*>(m_framebuffer.render_pass))
        {
            vkDestroyRenderPass(device, pass->getResource(), nullptr);
            delete pass;
        }
    }
    const DebugDrawPipelineBase &DebugDrawPipeline::getPipeline() const
    {
        return m_render_pipelines[0];
    }
    const DebugDrawFramebuffer &DebugDrawPipeline::getFramebuffer() const
    {
        return m_framebuffer;
    }
}
