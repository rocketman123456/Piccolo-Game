#include "runtime/function/render/passes/pick_pass.h"

#include "runtime/function/render/render_mesh.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"
#include "runtime/function/render/render_helper.h"

#include <mesh_inefficient_pick_frag.h>
#include <mesh_inefficient_pick_vert.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <stdexcept>

namespace Piccolo
{
    PickPass::~PickPass()
    {
        if (!m_rhi)
            return;

        if (m_commands)
        {
            m_rhi->freeCommandBuffers(m_rhi->getCommandPoor(), 1, m_commands);
            delete static_cast<VulkanCommandBuffer*>(m_commands);
        }
        if (m_fence)
        {
            m_rhi->destroyFence(m_fence);
            delete static_cast<VulkanFence*>(m_fence);
        }
        if (m_mapped_readback)
            m_rhi->unmapMemory(m_readback_memory);
        if (m_readback)
            m_rhi->destroyBuffer(m_readback);
        if (m_readback_memory)
            m_rhi->freeMemory(m_readback_memory);
        if (m_mapped_upload)
            m_rhi->unmapMemory(m_upload_memory);
        if (m_upload)
            m_rhi->destroyBuffer(m_upload);
        if (m_upload_memory)
            m_rhi->freeMemory(m_upload_memory);
        releaseFramebuffer();

        // These Vulkan objects have no destruction entry points on RHI.
        const auto device = static_cast<VulkanRHI&>(*m_rhi).m_device;
        for (auto& pipeline : m_render_pipelines)
        {
            if (auto* handle = static_cast<VulkanPipeline*>(pipeline.pipeline))
            {
                vkDestroyPipeline(device, handle->getResource(), nullptr);
                delete handle;
            }
            if (auto* layout = static_cast<VulkanPipelineLayout*>(pipeline.layout))
            {
                vkDestroyPipelineLayout(device, layout->getResource(), nullptr);
                delete layout;
            }
        }
        for (auto& descriptor : m_descriptor_infos)
        {
            // The shared descriptor pool owns the VkDescriptorSet.
            delete static_cast<VulkanDescriptorSet*>(descriptor.descriptor_set);
            if (auto* layout = static_cast<VulkanDescriptorSetLayout*>(descriptor.layout))
            {
                vkDestroyDescriptorSetLayout(device, layout->getResource(), nullptr);
                delete layout;
            }
        }
        if (auto* pass = static_cast<VulkanRenderPass*>(m_framebuffer.render_pass))
        {
            vkDestroyRenderPass(device, pass->getResource(), nullptr);
            delete pass;
        }
    }

    void PickPass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(nullptr);
        m_per_mesh_layout = static_cast<const PickPassInitInfo*>(init_info)->per_mesh_layout;

        setupRenderPass();
        setupDescriptorSetLayout();
        setupPipelines();

        RHIDescriptorSetAllocateInfo descriptor {};
        descriptor.sType              = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        descriptor.descriptorPool     = m_rhi->getDescriptorPoor();
        descriptor.descriptorSetCount = 1;
        descriptor.pSetLayouts        = &m_descriptor_infos[0].layout;
        if (!m_rhi->allocateDescriptorSets(&descriptor, m_descriptor_infos[0].descriptor_set))
            throw std::runtime_error("allocate picking descriptor set");

        RHICommandBufferAllocateInfo commands {};
        commands.sType              = RHI_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        commands.commandPool        = m_rhi->getCommandPoor();
        commands.level              = RHI_COMMAND_BUFFER_LEVEL_PRIMARY;
        commands.commandBufferCount = 1;
        if (!m_rhi->allocateCommandBuffers(&commands, m_commands))
            throw std::runtime_error("allocate picking command buffer");

        RHIFenceCreateInfo fence {};
        fence.sType = RHI_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (!m_rhi->createFence(&fence, m_fence))
            throw std::runtime_error("create picking fence");
    }

    void PickPass::preparePassData(std::shared_ptr<RenderResourceBase> render_resource)
    {
        if (!render_resource)
            return;
        const auto& resource = static_cast<const RenderResource&>(*render_resource);
        m_camera.proj_view_matrix = resource.m_mesh_inefficient_pick_perframe_storage_buffer_object.proj_view_matrix;
    }

    void PickPass::setupAttachments()
    {
        // The ID pass may execute after camera rendering. Keep its depth clear local to picking.
        const auto extent = m_rhi->getSwapchainInfo().extent;
        m_framebuffer.width  = extent.width;
        m_framebuffer.height = extent.height;
        m_framebuffer.attachments.resize(2);
        const auto create = [&](FrameBufferAttachment& attachment, RHIFormat format,
                                RHIImageUsageFlags usage, RHIImageAspectFlagBits aspect) {
            attachment.format = format;
            m_rhi->createImage(extent.width, extent.height, format, RHI_IMAGE_TILING_OPTIMAL, usage,
                               RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, attachment.image, attachment.mem, 0, 1, 1);
            m_rhi->createImageView(attachment.image, format, aspect, RHI_IMAGE_VIEW_TYPE_2D, 1, 1, attachment.view);
        };
        create(m_framebuffer.attachments[0], RHI_FORMAT_R32_UINT, m_graph.usage(0), RHI_IMAGE_ASPECT_COLOR_BIT);
        create(m_framebuffer.attachments[1], m_rhi->getDepthImageInfo().depth_image_format,
               m_graph.usage(1), RHI_IMAGE_ASPECT_DEPTH_BIT);
    }

    RenderGraph PickPass::makeGraph()
    {
        constexpr auto stages = RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto writes = RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        return RenderGraph({{0, {}, {0}, 1}}, 0, 2,
                           {{0, RHI_IMAGE_USAGE_TRANSFER_SRC_BIT, RHI_PIPELINE_STAGE_TRANSFER_BIT,
                             RHI_ACCESS_TRANSFER_READ_BIT}},
                           {{0, stages | RHI_PIPELINE_STAGE_TRANSFER_BIT, stages, writes | RHI_ACCESS_TRANSFER_READ_BIT,
                             writes | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT}});
    }

    void PickPass::setupRenderPass()
    {
        m_framebuffer.render_pass = m_graph.createRenderPass(*m_rhi, {
            {RHI_FORMAT_R32_UINT, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL},
            {m_rhi->getDepthImageInfo().depth_image_format, RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}});
    }

    void PickPass::setupFramebuffer()
    {
        RHIImageView* attachments[2] = {m_framebuffer.attachments[0].view, m_framebuffer.attachments[1].view};

        RHIFramebufferCreateInfo framebuffer_create_info {};
        framebuffer_create_info.sType           = RHI_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebuffer_create_info.renderPass      = m_framebuffer.render_pass;
        framebuffer_create_info.attachmentCount = sizeof(attachments) / sizeof(attachments[0]);
        framebuffer_create_info.pAttachments    = attachments;
        framebuffer_create_info.width           = m_framebuffer.width;
        framebuffer_create_info.height          = m_framebuffer.height;
        framebuffer_create_info.layers          = 1;

        if (m_rhi->createFramebuffer(&framebuffer_create_info, m_framebuffer.framebuffer) != RHI_SUCCESS)
        {
            throw std::runtime_error("create inefficient pick framebuffer");
        }
    }
    void PickPass::setupDescriptorSetLayout()
    {
        m_descriptor_infos.resize(1);
        RHIDescriptorSetLayoutBinding bindings[3] {};
        for (uint32_t i = 0; i < 3; ++i)
        {
            bindings[i].binding         = i;
            bindings[i].descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags      = RHI_SHADER_STAGE_VERTEX_BIT;
        }

        RHIDescriptorSetLayoutCreateInfo info {};
        info.sType        = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        info.bindingCount = 3;
        info.pBindings    = bindings;
        if (!m_rhi->createDescriptorSetLayout(&info, m_descriptor_infos[0].layout))
            throw std::runtime_error("create picking descriptor layout");
    }

    void PickPass::setupPipelines()
    {
        m_render_pipelines.resize(1);

        RHIDescriptorSetLayout* descriptorset_layouts[] = {m_descriptor_infos[0].layout, m_per_mesh_layout};

        RHIPipelineLayoutCreateInfo pipeline_layout_create_info {};
        pipeline_layout_create_info.sType          = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout_create_info.setLayoutCount = sizeof(descriptorset_layouts) / sizeof(descriptorset_layouts[0]);
        pipeline_layout_create_info.pSetLayouts    = descriptorset_layouts;

        if (m_rhi->createPipelineLayout(&pipeline_layout_create_info, m_render_pipelines[0].layout) != RHI_SUCCESS)
        {
            throw std::runtime_error("create mesh inefficient pick pipeline layout");
        }

        RHIShader* vert_shader_module =
            m_rhi->createShaderModule(MESH_INEFFICIENT_PICK_VERT);
        RHIShader* frag_shader_module =
            m_rhi->createShaderModule(MESH_INEFFICIENT_PICK_FRAG);

        RHIPipelineShaderStageCreateInfo vert_pipeline_shader_stage_create_info {};
        vert_pipeline_shader_stage_create_info.sType  = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vert_pipeline_shader_stage_create_info.stage  = RHI_SHADER_STAGE_VERTEX_BIT;
        vert_pipeline_shader_stage_create_info.module = vert_shader_module;
        vert_pipeline_shader_stage_create_info.pName  = "main";

        RHIPipelineShaderStageCreateInfo frag_pipeline_shader_stage_create_info {};
        frag_pipeline_shader_stage_create_info.sType  = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        frag_pipeline_shader_stage_create_info.stage  = RHI_SHADER_STAGE_FRAGMENT_BIT;
        frag_pipeline_shader_stage_create_info.module = frag_shader_module;
        frag_pipeline_shader_stage_create_info.pName  = "main";

        RHIPipelineShaderStageCreateInfo shader_stages[] = {vert_pipeline_shader_stage_create_info,
                                                           frag_pipeline_shader_stage_create_info};

        auto vertex_binding_descriptions = MeshVertex::getBindingDescriptions();
        auto vertex_attribute_descriptions = MeshVertex::getAttributeDescriptions();
        RHIPipelineVertexInputStateCreateInfo vertex_input_state_create_info {};
        vertex_input_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertex_input_state_create_info.vertexBindingDescriptionCount   = 1;
        vertex_input_state_create_info.pVertexBindingDescriptions      = &vertex_binding_descriptions[0];
        vertex_input_state_create_info.vertexAttributeDescriptionCount = 1;
        vertex_input_state_create_info.pVertexAttributeDescriptions    = &vertex_attribute_descriptions[0];

        RHIPipelineInputAssemblyStateCreateInfo input_assembly_create_info {};
        input_assembly_create_info.sType                  = RHI_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        input_assembly_create_info.topology               = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        input_assembly_create_info.primitiveRestartEnable = RHI_FALSE;

        RHIPipelineViewportStateCreateInfo viewport_state_create_info {};
        viewport_state_create_info.sType         = RHI_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport_state_create_info.viewportCount = 1;
        viewport_state_create_info.pViewports    = m_rhi->getSwapchainInfo().viewport;
        viewport_state_create_info.scissorCount  = 1;
        viewport_state_create_info.pScissors     = m_rhi->getSwapchainInfo().scissor;

        RHIPipelineRasterizationStateCreateInfo rasterization_state_create_info {};
        rasterization_state_create_info.sType            = RHI_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterization_state_create_info.depthClampEnable = RHI_FALSE;
        rasterization_state_create_info.rasterizerDiscardEnable = RHI_FALSE;
        rasterization_state_create_info.polygonMode             = RHI_POLYGON_MODE_FILL;
        rasterization_state_create_info.lineWidth               = 1.0f;
        rasterization_state_create_info.cullMode                = RHI_CULL_MODE_BACK_BIT;
        rasterization_state_create_info.frontFace               = RHI_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterization_state_create_info.depthBiasEnable         = RHI_FALSE;
        rasterization_state_create_info.depthBiasConstantFactor = 0.0f;
        rasterization_state_create_info.depthBiasClamp          = 0.0f;
        rasterization_state_create_info.depthBiasSlopeFactor    = 0.0f;

        RHIPipelineMultisampleStateCreateInfo multisample_state_create_info {};
        multisample_state_create_info.sType                = RHI_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisample_state_create_info.sampleShadingEnable  = RHI_FALSE;
        multisample_state_create_info.rasterizationSamples = RHI_SAMPLE_COUNT_1_BIT;

        RHIPipelineColorBlendAttachmentState color_blend_attachment_state {};
        color_blend_attachment_state.colorWriteMask      = RHI_COLOR_COMPONENT_R_BIT;
        color_blend_attachment_state.blendEnable         = RHI_FALSE;
        color_blend_attachment_state.srcColorBlendFactor = RHI_BLEND_FACTOR_ONE;
        color_blend_attachment_state.dstColorBlendFactor = RHI_BLEND_FACTOR_ZERO;
        color_blend_attachment_state.colorBlendOp        = RHI_BLEND_OP_ADD;
        color_blend_attachment_state.srcAlphaBlendFactor = RHI_BLEND_FACTOR_ONE;
        color_blend_attachment_state.dstAlphaBlendFactor = RHI_BLEND_FACTOR_ZERO;
        color_blend_attachment_state.alphaBlendOp        = RHI_BLEND_OP_ADD;

        RHIPipelineColorBlendStateCreateInfo color_blend_state_create_info {};
        color_blend_state_create_info.sType             = RHI_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        color_blend_state_create_info.logicOpEnable     = RHI_FALSE;
        color_blend_state_create_info.logicOp           = RHI_LOGIC_OP_COPY;
        color_blend_state_create_info.attachmentCount   = 1;
        color_blend_state_create_info.pAttachments      = &color_blend_attachment_state;
        color_blend_state_create_info.blendConstants[0] = 0.0f;
        color_blend_state_create_info.blendConstants[1] = 0.0f;
        color_blend_state_create_info.blendConstants[2] = 0.0f;
        color_blend_state_create_info.blendConstants[3] = 0.0f;

        RHIPipelineDepthStencilStateCreateInfo depth_stencil_create_info {};
        depth_stencil_create_info.sType                 = RHI_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth_stencil_create_info.depthTestEnable       = RHI_TRUE;
        depth_stencil_create_info.depthWriteEnable      = RHI_TRUE;
        depth_stencil_create_info.depthCompareOp        = RHI_COMPARE_OP_LESS;
        depth_stencil_create_info.depthBoundsTestEnable = RHI_FALSE;
        depth_stencil_create_info.stencilTestEnable     = RHI_FALSE;

        RHIDynamicState                   dynamic_states[] = { RHI_DYNAMIC_STATE_VIEWPORT, RHI_DYNAMIC_STATE_SCISSOR};
        RHIPipelineDynamicStateCreateInfo dynamic_state_create_info {};
        dynamic_state_create_info.sType             = RHI_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
        dynamic_state_create_info.dynamicStateCount = 2;
        dynamic_state_create_info.pDynamicStates    = dynamic_states;

        RHIGraphicsPipelineCreateInfo pipelineInfo {};
        pipelineInfo.sType               = RHI_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipelineInfo.stageCount          = 2;
        pipelineInfo.pStages             = shader_stages;
        pipelineInfo.pVertexInputState   = &vertex_input_state_create_info;
        pipelineInfo.pInputAssemblyState = &input_assembly_create_info;
        pipelineInfo.pViewportState      = &viewport_state_create_info;
        pipelineInfo.pRasterizationState = &rasterization_state_create_info;
        pipelineInfo.pMultisampleState   = &multisample_state_create_info;
        pipelineInfo.pColorBlendState    = &color_blend_state_create_info;
        pipelineInfo.pDepthStencilState  = &depth_stencil_create_info;
        pipelineInfo.layout              = m_render_pipelines[0].layout;
        pipelineInfo.renderPass          = m_framebuffer.render_pass;
        pipelineInfo.subpass             = 0;
        pipelineInfo.basePipelineHandle  = RHI_NULL_HANDLE;
        pipelineInfo.pDynamicState       = &dynamic_state_create_info;

        if (m_rhi->createGraphicsPipelines(RHI_NULL_HANDLE, 1, &pipelineInfo, m_render_pipelines[0].pipeline) != RHI_SUCCESS)
        {
            throw std::runtime_error("create mesh inefficient pick graphics pipeline");
        }

        m_rhi->destroyShaderModule(vert_shader_module);
        m_rhi->destroyShaderModule(frag_shader_module);
    }

    void PickPass::ensureUploadBuffer(uint32_t bytes, uint32_t joint_range)
    {
        const uint32_t ranges[] = {
            sizeof(MeshInefficientPickPerframeStorageBufferObject),
            sizeof(MeshInefficientPickPerdrawcallStorageBufferObject),
            joint_range,
        };
        // The device limit applies to each descriptor range, not to the sum of all dynamic offsets.
        for (const auto range : ranges)
            if (range > m_global_render_resource->_storage_buffer._max_storage_buffer_range)
                throw std::runtime_error("picking descriptor exceeds maxStorageBufferRange");
        if (bytes <= m_upload_capacity && joint_range == m_joint_range)
            return;

        if (bytes > m_upload_capacity)
        {
            if (m_mapped_upload)
            {
                m_rhi->unmapMemory(m_upload_memory);
                m_mapped_upload = nullptr;
            }
            if (m_upload)
                m_rhi->destroyBuffer(m_upload);
            if (m_upload_memory)
                m_rhi->freeMemory(m_upload_memory);
            m_upload_capacity = 0;
            m_rhi->createBuffer(bytes, RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                m_upload, m_upload_memory);
            void* mapped = nullptr;
            if (!m_rhi->mapMemory(m_upload_memory, 0, bytes, 0, &mapped))
                throw std::runtime_error("map picking storage");
            m_mapped_upload   = mapped;
            m_upload_capacity = bytes;
        }
        m_joint_range = joint_range;

        RHIDescriptorBufferInfo buffers[3] {};
        RHIWriteDescriptorSet writes[3] {};
        for (uint32_t i = 0; i < 3; ++i)
        {
            buffers[i]                 = {m_upload, 0, ranges[i]};
            writes[i].sType            = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet           = m_descriptor_infos[0].descriptor_set;
            writes[i].dstBinding       = i;
            writes[i].descriptorType   = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
            writes[i].descriptorCount  = 1;
            writes[i].pBufferInfo      = &buffers[i];
        }
        m_rhi->updateDescriptorSets(3, writes, 0, nullptr);
    }

    void PickPass::releaseFramebuffer()
    {
        m_ids_valid = false;
        if (m_framebuffer.framebuffer)
        {
            m_rhi->destroyFramebuffer(m_framebuffer.framebuffer);
            m_framebuffer.framebuffer = nullptr;
        }
        for (auto& attachment : m_framebuffer.attachments)
        {
            if (attachment.view)
            {
                m_rhi->destroyImageView(attachment.view);
                delete static_cast<VulkanImageView*>(attachment.view);
            }
            if (attachment.image)
            {
                m_rhi->destroyImage(attachment.image);
                delete static_cast<VulkanImage*>(attachment.image);
            }
            if (attachment.mem)
                m_rhi->freeMemory(attachment.mem);
        }
        m_framebuffer.attachments.clear();
    }

    void PickPass::recreateFramebuffer()
    {
        // Reallocate lazily on the next ID draw. Most frames never request a pick.
        releaseFramebuffer();
    }

    void PickPass::beginCommands()
    {
        RHICommandBufferBeginInfo begin {};
        begin.sType = RHI_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin.flags = RHI_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (!m_rhi->beginCommandBufferPFN(m_commands, &begin))
            throw std::runtime_error("begin picking commands");
    }

    void PickPass::submitAndWait()
    {
        RHISubmitInfo submit {};
        submit.sType              = RHI_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers    = &m_commands;
        if (!m_rhi->endCommandBufferPFN(m_commands) ||
            !m_rhi->resetFencesPFN(1, &m_fence) ||
            !m_rhi->queueSubmit(m_rhi->getGraphicsQueue(), 1, &submit, m_fence) ||
            !m_rhi->waitForFencesPFN(1, &m_fence, RHI_TRUE, UINT64_MAX))
            throw std::runtime_error("submit picking commands");
    }

    void PickPass::drawIds()
    {
        m_ids_valid = false;
        const auto swapchain = m_rhi->getSwapchainInfo();
        const auto* visible = m_visiable_nodes.p_main_camera_visible_mesh_nodes;
        if (!visible || !swapchain.viewport || !swapchain.scissor || !swapchain.extent.width || !swapchain.extent.height)
            return;

        const auto viewport = *swapchain.viewport;
        if (!std::isfinite(viewport.x) || !std::isfinite(viewport.y) ||
            !std::isfinite(viewport.width) || !std::isfinite(viewport.height) ||
            viewport.width <= 0.f || viewport.height <= 0.f)
            return;

        if (m_framebuffer.framebuffer &&
            (swapchain.extent.width != static_cast<uint32_t>(m_framebuffer.width) ||
             swapchain.extent.height != static_cast<uint32_t>(m_framebuffer.height)))
            releaseFramebuffer();
        if (!m_framebuffer.framebuffer)
        {
            setupAttachments();
            setupFramebuffer();
        }

        // Picking only needs position, skinning and object ID. Materials do not split a batch.
        std::map<VulkanMesh*, std::vector<const RenderMeshNode*>> batches;
        for (const auto& node : *visible)
        {
            if (node.ref_mesh && node.model_matrix)
                batches[node.ref_mesh].push_back(&node);
        }

        using Instances = MeshInefficientPickPerdrawcallStorageBufferObject;
        constexpr auto max_instances = s_mesh_per_drawcall_max_instance_count;
        constexpr auto max_joints    = s_mesh_vertex_blending_max_joint_count;
        constexpr uint32_t joint_bytes = sizeof(Matrix4x4) * max_joints;
        const auto alignment = m_global_render_resource->_storage_buffer._min_storage_buffer_offset_alignment;
        const auto frame_stride = roundUp(sizeof(m_camera), alignment);
        const auto instance_stride = roundUp(sizeof(Instances), alignment);

        uint64_t bytes = frame_stride;
        // Keep a valid binding for rigid meshes. Skinned draws only upload their active instances.
        uint32_t joint_range = sizeof(Matrix4x4);
        uint64_t last_joint_offset = 0;
        for (const auto& [mesh, nodes] : batches)
        {
            for (size_t first = 0; first < nodes.size(); first += max_instances)
            {
                bytes += instance_stride;
                if (mesh->enable_vertex_blending)
                {
                    const auto count = static_cast<uint32_t>(std::min<size_t>(max_instances, nodes.size() - first));
                    joint_range = std::max(joint_range, count * joint_bytes);
                    last_joint_offset = bytes;
                    bytes += roundUp(count * joint_bytes, alignment);
                }
            }
        }
        // The largest joint descriptor must fit even when the final draw has fewer instances.
        bytes = std::max(bytes, last_joint_offset + joint_range);
        if (bytes > std::numeric_limits<uint32_t>::max())
            throw std::runtime_error("picking storage exceeds dynamic offset range");
        if (!batches.empty())
        {
            ensureUploadBuffer(static_cast<uint32_t>(bytes), joint_range);
            m_camera.rt_width  = swapchain.extent.width;
            m_camera.rt_height = swapchain.extent.height;
            std::memcpy(m_mapped_upload, &m_camera, sizeof(m_camera));
        }
        auto* upload = static_cast<uint8_t*>(m_mapped_upload);
        uint32_t cursor = frame_stride;

        beginCommands();
        RHIClearValue clear[2] {};
        clear[0].color.uint32[0] = 0; // GuidAllocator starts mesh IDs at one.
        clear[1].depthStencil = {1.f, 0};
        RHIRenderPassBeginInfo pass {};
        pass.sType             = RHI_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        pass.renderPass        = m_framebuffer.render_pass;
        pass.framebuffer       = m_framebuffer.framebuffer;
        pass.renderArea.extent = swapchain.extent;
        pass.clearValueCount   = 2;
        pass.pClearValues      = clear;
        m_rhi->cmdBeginRenderPassPFN(m_commands, &pass, RHI_SUBPASS_CONTENTS_INLINE);
        m_rhi->cmdBindPipelinePFN(m_commands, RHI_PIPELINE_BIND_POINT_GRAPHICS, m_render_pipelines[0].pipeline);
        m_rhi->cmdSetViewportPFN(m_commands, 0, 1, &viewport);
        m_rhi->cmdSetScissorPFN(m_commands, 0, 1, swapchain.scissor);

        for (const auto& [mesh, nodes] : batches)
        {
            const RHIDeviceSize vertex_offset = 0;
            m_rhi->cmdBindVertexBuffersPFN(m_commands, 0, 1, &mesh->mesh_vertex_position_buffer, &vertex_offset);
            m_rhi->cmdBindIndexBufferPFN(m_commands, mesh->mesh_index_buffer, 0, RHI_INDEX_TYPE_UINT16);
            const RHIDescriptorSet* sets[] = {m_descriptor_infos[0].descriptor_set,
                                              mesh->mesh_vertex_blending_descriptor_set};

            for (size_t first = 0; first < nodes.size(); first += max_instances)
            {
                const auto count = static_cast<uint32_t>(std::min<size_t>(max_instances, nodes.size() - first));
                const uint32_t instance_offset = cursor;
                cursor += instance_stride;
                const uint32_t joint_offset = mesh->enable_vertex_blending ? cursor : 0;
                if (mesh->enable_vertex_blending)
                    cursor += roundUp(count * joint_bytes, alignment);

                Instances instances {};
                for (uint32_t i = 0; i < count; ++i)
                {
                    const auto& node = *nodes[first + i];
                    const bool skinned = mesh->enable_vertex_blending && node.enable_vertex_blending &&
                                         node.joint_matrices && node.joint_count;
                    instances.model_matrices[i] = *node.model_matrix;
                    instances.node_ids[i] = node.node_id;
                    instances.enable_vertex_blendings[i] = skinned ? 1.f : -1.f;
                    if (skinned)
                    {
                        const auto joints = std::min(node.joint_count, max_joints);
                        std::memcpy(upload + joint_offset + sizeof(Matrix4x4) * max_joints * i,
                                    node.joint_matrices, sizeof(Matrix4x4) * joints);
                    }
                }
                std::memcpy(upload + instance_offset, &instances, sizeof(instances));
                const uint32_t offsets[] = {0, instance_offset, joint_offset};
                m_rhi->cmdBindDescriptorSetsPFN(m_commands, RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                                m_render_pipelines[0].layout, 0, 2, sets, 3, offsets);
                m_rhi->cmdDrawIndexedPFN(m_commands, mesh->mesh_index_count, count, 0, 0, 0);
            }
        }

        m_rhi->cmdEndRenderPassPFN(m_commands);
        submitAndWait();
        m_drawn_viewport = viewport;
        m_ids_valid = true;
    }

    uint32_t PickPass::readId(const Vector2& picked_uv)
    {
        // A positive range test also excludes NaN. Reject UVs before any float-to-integer conversion.
        if (!m_ids_valid || !(picked_uv.x >= 0.f && picked_uv.x < 1.f && picked_uv.y >= 0.f && picked_uv.y < 1.f))
            return 0;
        const double x = m_drawn_viewport.x + static_cast<double>(picked_uv.x) * m_drawn_viewport.width;
        const double y = m_drawn_viewport.y + static_cast<double>(picked_uv.y) * m_drawn_viewport.height;
        if (!(x >= 0 && x < m_framebuffer.width && y >= 0 && y < m_framebuffer.height))
            return 0;

        if (!m_readback)
            m_rhi->createBuffer(sizeof(uint32_t), RHI_BUFFER_USAGE_TRANSFER_DST_BIT,
                                RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                m_readback, m_readback_memory);
        if (!m_mapped_readback)
        {
            void* mapped = nullptr;
            if (!m_rhi->mapMemory(m_readback_memory, 0, sizeof(uint32_t), 0, &mapped))
                throw std::runtime_error("map picking readback");
            m_mapped_readback = mapped;
        }

        beginCommands();
        RHIBufferImageCopy pixel {};
        pixel.imageSubresource.aspectMask = RHI_IMAGE_ASPECT_COLOR_BIT;
        pixel.imageSubresource.layerCount = 1;
        pixel.imageOffset = {static_cast<int32_t>(x), static_cast<int32_t>(y), 0};
        pixel.imageExtent = {1, 1, 1};
        m_rhi->cmdCopyImageToBuffer(m_commands, m_framebuffer.attachments[0].image,
                                    RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, m_readback, 1, &pixel);

        RHIBufferMemoryBarrier host_read {};
        host_read.sType               = RHI_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        host_read.srcQueueFamilyIndex = RHI_QUEUE_FAMILY_IGNORED;
        host_read.dstQueueFamilyIndex = RHI_QUEUE_FAMILY_IGNORED;
        host_read.buffer              = m_readback;
        host_read.size                = sizeof(uint32_t);
        host_read.srcAccessMask       = RHI_ACCESS_TRANSFER_WRITE_BIT;
        host_read.dstAccessMask       = RHI_ACCESS_HOST_READ_BIT;
        m_rhi->cmdPipelineBarrier(m_commands, RHI_PIPELINE_STAGE_TRANSFER_BIT, RHI_PIPELINE_STAGE_HOST_BIT,
                                  0, 0, nullptr, 1, &host_read, 0, nullptr);
        submitAndWait();

        uint32_t node_id = 0;
        std::memcpy(&node_id, m_mapped_readback, sizeof(node_id));
        return node_id;
    }
} // namespace Piccolo
