#include "runtime/function/render/passes/shadow_pass.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/render_mesh.h"
#include "runtime/function/render/render_resource.h"

#include <mesh_shadow_frag.h>
#include <mesh_shadow_vert.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace Piccolo
{
    struct ShadowViewData
    {
        Matrix4x4 light_proj_view;
        Vector4   wind_params;
    };
    static_assert(sizeof(ShadowViewData) == 80 && offsetof(ShadowViewData, wind_params) == 64);

    RenderGraph ShadowPass::makeGraph()
    {
        constexpr auto stages = RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto writes = RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        // Reuse across frames must wait for the camera's last sample. Only the
        // R32 depth value in the color attachment is consumed by the camera.
        return RenderGraph(
            {{0, {}, {0}, 1}},
            0,
            2,
            {{0, RHI_IMAGE_USAGE_SAMPLED_BIT, RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, RHI_ACCESS_SHADER_READ_BIT}},
            {{0,
              stages | RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
              stages,
              writes | RHI_ACCESS_SHADER_READ_BIT,
              writes | RHI_ACCESS_COLOR_ATTACHMENT_READ_BIT}});
    }

    void ShadowPass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(init_info);
        const bool point = m_light == Light::Point;
        m_dimension      = point ? PointShadowTile::max_side : s_directional_light_shadow_map_dimension;
        m_extent         = point ? RHIExtent2D {PointShadowTile::width, PointShadowTile::height} :
                                   RHIExtent2D {m_dimension, m_dimension};
        setupTarget();
    }

    void ShadowPass::postInitialize()
    {
        setupDescriptors();
        setupPipelines();
    }

    void ShadowPass::setupTarget()
    {
        const auto graph     = makeGraph();
        m_framebuffer.width  = m_extent.width;
        m_framebuffer.height = m_extent.height;
        m_framebuffer.attachments.resize(graph.attachments().size());
        std::vector<RenderGraph::Target> targets {
            {RHI_FORMAT_R32_SFLOAT, RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {m_rhi->getDepthImageInfo().depth_image_format, RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}};
        RHIImageView* views[2] {};
        for (const auto slot : graph.attachments())
        {
            auto&      target = m_framebuffer.attachments[slot];
            const bool depth  = (graph.usage(slot) & RHI_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0;
            target.format     = targets[slot].format;
            m_rhi->createImage(m_extent.width,
                               m_extent.height,
                               target.format,
                               RHI_IMAGE_TILING_OPTIMAL,
                               graph.usage(slot),
                               RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                               target.image,
                               target.mem,
                               0,
                               1,
                               1);
            m_rhi->createImageView(target.image,
                                   target.format,
                                   depth ? RHI_IMAGE_ASPECT_DEPTH_BIT : RHI_IMAGE_ASPECT_COLOR_BIT,
                                   RHI_IMAGE_VIEW_TYPE_2D,
                                   1,
                                   1,
                                   target.view);
            views[slot] = target.view;
        }

        m_framebuffer.render_pass = graph.createRenderPass(*m_rhi, targets);
        if (m_light == Light::Point)
        {
            // Same attachments and subpass. Load cached R32 tiles, clear only
            // changed rectangles, and always start with fresh transient depth.
            targets[0].initial_layout = targets[0].final_layout;
            m_preserve_pass           = graph.createRenderPass(*m_rhi, targets);
        }

        RHIFramebufferCreateInfo framebuffer {};
        framebuffer.sType           = RHI_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebuffer.renderPass      = m_framebuffer.render_pass;
        framebuffer.attachmentCount = static_cast<uint32_t>(graph.attachments().size());
        framebuffer.pAttachments    = views;
        framebuffer.width           = m_extent.width;
        framebuffer.height          = m_extent.height;
        framebuffer.layers          = 1;
        if (!m_rhi->createFramebuffer(&framebuffer, m_framebuffer.framebuffer))
            throw std::runtime_error("create shadow framebuffer");
    }

    void ShadowPass::setupDescriptors()
    {
        m_descriptor_infos.resize(1);
        auto&                               descriptor = m_descriptor_infos.front();
        constexpr auto                      type       = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        const RHIDescriptorSetLayoutBinding bindings[] = {{0, type, 1, RHI_SHADER_STAGE_VERTEX_BIT},
                                                          {1, type, 1, RHI_SHADER_STAGE_VERTEX_BIT},
                                                          {2, type, 1, RHI_SHADER_STAGE_VERTEX_BIT}};
        RHIDescriptorSetLayoutCreateInfo    layout {};
        layout.sType        = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        layout.bindingCount = 3;
        layout.pBindings    = bindings;
        if (!m_rhi->createDescriptorSetLayout(&layout, descriptor.layout))
            throw std::runtime_error("create shadow descriptor layout");

        RHIDescriptorSetAllocateInfo allocation {};
        allocation.sType              = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        allocation.descriptorPool     = m_rhi->getDescriptorPoor();
        allocation.descriptorSetCount = 1;
        allocation.pSetLayouts        = &descriptor.layout;
        if (!m_rhi->allocateDescriptorSets(&allocation, descriptor.descriptor_set))
            throw std::runtime_error("allocate shadow descriptors");

        const auto&             storage  = m_global_render_resource->_storage_buffer;
        const RHIDeviceSize     ranges[] = {sizeof(ShadowViewData),
                                            sizeof(MeshPerdrawcallStorageBufferObject),
                                            sizeof(MeshPerdrawcallVertexBlendingStorageBufferObject)};
        RHIDescriptorBufferInfo buffers[3] {};
        RHIWriteDescriptorSet   writes[3] {};
        for (uint32_t i = 0; i < 3; ++i)
        {
            if (ranges[i] > storage._max_storage_buffer_range)
                throw std::runtime_error("shadow descriptor exceeds device storage buffer range");
            buffers[i]                = {storage._global_upload_ringbuffer, 0, ranges[i]};
            writes[i].sType           = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet          = descriptor.descriptor_set;
            writes[i].dstBinding      = i;
            writes[i].descriptorType  = type;
            writes[i].descriptorCount = 1;
            writes[i].pBufferInfo     = &buffers[i];
        }
        m_rhi->updateDescriptorSets(3, writes, 0, nullptr);
    }

    void ShadowPass::setupPipelines()
    {
        m_render_pipelines.resize(1);
        auto&                       pipeline  = m_render_pipelines.front();
        RHIDescriptorSetLayout*     layouts[] = {m_descriptor_infos.front().layout, m_per_mesh_layout};
        RHIPipelineLayoutCreateInfo layout {};
        layout.sType          = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout.setLayoutCount = 2;
        layout.pSetLayouts    = layouts;
        if (!m_rhi->createPipelineLayout(&layout, pipeline.layout))
            throw std::runtime_error("create shadow pipeline layout");

        RHIPipelineShaderStageCreateInfo shaders[2] {};
        uint32_t                         count = 0;
        const auto add = [&](RHIShaderStageFlagBits stage, const std::vector<unsigned char>& code) {
            auto& shader  = shaders[count++];
            shader.sType  = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            shader.stage  = stage;
            shader.module = m_rhi->createShaderModule(code);
            shader.pName  = "main";
        };
        add(RHI_SHADER_STAGE_VERTEX_BIT, MESH_SHADOW_VERT);
        add(RHI_SHADER_STAGE_FRAGMENT_BIT, MESH_SHADOW_FRAG);

        const auto                            bindings   = MeshVertex::getBindingDescriptions();
        const auto                            attributes = MeshVertex::getAttributeDescriptions();
        RHIPipelineVertexInputStateCreateInfo vertex {};
        vertex.sType                           = RHI_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertex.vertexBindingDescriptionCount   = 1;
        vertex.pVertexBindingDescriptions      = bindings.data();
        vertex.vertexAttributeDescriptionCount = 1;
        vertex.pVertexAttributeDescriptions    = attributes.data();
        RHIPipelineInputAssemblyStateCreateInfo assembly {};
        assembly.sType    = RHI_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        assembly.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        const float                        size = static_cast<float>(m_dimension);
        RHIViewport                        viewport {0, 0, size, size, 0, 1};
        RHIRect2D                          scissor {{0, 0}, {m_dimension, m_dimension}};
        RHIPipelineViewportStateCreateInfo view {};
        view.sType         = RHI_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        view.viewportCount = view.scissorCount = 1;
        view.pViewports                        = &viewport;
        view.pScissors                         = &scissor;

        RHIPipelineRasterizationStateCreateInfo raster {};
        raster.sType       = RHI_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        raster.polygonMode = RHI_POLYGON_MODE_FILL;
        raster.lineWidth   = 1.f;
        // The sun uses a non-flipped projection. Thin and mirrored meshes also cast shadows.
        raster.cullMode  = RHI_CULL_MODE_NONE;
        raster.frontFace = RHI_FRONT_FACE_COUNTER_CLOCKWISE;

        RHIPipelineMultisampleStateCreateInfo samples {};
        samples.sType                = RHI_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        samples.rasterizationSamples = RHI_SAMPLE_COUNT_1_BIT;
        RHIPipelineColorBlendAttachmentState color {};
        color.colorWriteMask = RHI_COLOR_COMPONENT_R_BIT;
        RHIPipelineColorBlendStateCreateInfo blend {};
        blend.sType           = RHI_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        blend.attachmentCount = 1;
        blend.pAttachments    = &color;
        RHIPipelineDepthStencilStateCreateInfo depth {};
        depth.sType           = RHI_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth.depthTestEnable = depth.depthWriteEnable = RHI_TRUE;
        depth.depthCompareOp                           = RHI_COMPARE_OP_LESS;
        const RHIDynamicState             states[]     = {RHI_DYNAMIC_STATE_VIEWPORT, RHI_DYNAMIC_STATE_SCISSOR};
        RHIPipelineDynamicStateCreateInfo dynamic {};
        dynamic.dynamicStateCount = 2;
        dynamic.pDynamicStates    = states;
        dynamic.sType             = RHI_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;

        RHIGraphicsPipelineCreateInfo info {};
        info.sType               = RHI_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        info.stageCount          = count;
        info.pStages             = shaders;
        info.pVertexInputState   = &vertex;
        info.pInputAssemblyState = &assembly;
        info.pViewportState      = &view;
        info.pRasterizationState = &raster;
        info.pMultisampleState   = &samples;
        info.pColorBlendState    = &blend;
        info.pDepthStencilState  = &depth;
        info.pDynamicState       = &dynamic;
        info.layout              = pipeline.layout;
        info.renderPass          = m_framebuffer.render_pass;
        const bool success       = m_rhi->createGraphicsPipelines(nullptr, 1, &info, pipeline.pipeline);
        for (uint32_t i = 0; i < count; ++i)
            m_rhi->destroyShaderModule(shaders[i].module);
        if (!success)
            throw std::runtime_error("create shadow pipeline");
    }

    void ShadowPass::draw()
    {
        const bool  point       = m_light == Light::Point;
        const auto* visible     = point ? m_visiable_nodes.p_point_lights_visible_mesh_nodes :
                                          m_visiable_nodes.p_directional_light_visible_mesh_nodes;
        const bool  has_casters = visible && !visible->empty();
        // Clear on creation and once when the last caster disappears, so the
        // descriptor always points to valid, fully lit data when disabled.
        if (!has_casters && m_shadow_map_is_clear)
            return;

        PointShadowCache::Update update;
        if (point)
        {
            if (has_casters)
            {
                auto& resource = static_cast<RenderResource&>(*m_render_resource);
                update = m_cache.update(
                    resource.m_point_lights, *visible, resource.m_mesh_perframe_storage_buffer_object.wind_params);
                resource.m_point_light_stats.redrawn = update.redraw.size();
                if (update.redraw.empty())
                    return;
            }
            else
                m_cache = {};
        }

        auto*           command = m_rhi->getCurrentCommandBuffer();
        constexpr float color[] = {1.f, 1.f, 1.f, 1.f};
        m_rhi->pushEvent(command, point ? "Point Light Shadow" : "Directional Light Shadow", color);
        RHIClearValue clear[2] {};
        clear[0].color        = {{1.f, 0.f, 0.f, 0.f}};
        clear[1].depthStencil = {1.f, 0};
        RHIRenderPassBeginInfo info {};
        info.sType             = RHI_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        info.renderPass        = update.preserve ? m_preserve_pass : m_framebuffer.render_pass;
        info.framebuffer       = m_framebuffer.framebuffer;
        info.renderArea.extent = m_extent;
        info.clearValueCount   = 2;
        info.pClearValues      = clear;
        m_rhi->cmdBeginRenderPassPFN(command, &info, RHI_SUBPASS_CONTENTS_INLINE);
        if (update.preserve)
        {
            std::vector<RHIClearRect> rectangles;
            rectangles.reserve(update.redraw.size());
            for (const auto& light : update.redraw)
            {
                const auto      tile = PointShadowTile::unpack(light.shadow_tile);
                const RHIRect2D area {{static_cast<int32_t>(tile.x), static_cast<int32_t>(tile.y)},
                                      {tile.side * s_point_shadow_faces, tile.side}};
                rectangles.push_back({area, 0, 1});
            }
            const RHIClearAttachment attachment {RHI_IMAGE_ASPECT_COLOR_BIT, 0, clear[0]};
            m_rhi->cmdClearAttachmentsPFN(
                command, 1, &attachment, static_cast<uint32_t>(rectangles.size()), rectangles.data());
        }
        if (has_casters)
            drawModel(*visible, update.redraw);
        m_rhi->cmdEndRenderPassPFN(command);
        m_shadow_map_is_clear = !has_casters;
        m_rhi->popEvent(command);
    }

    void ShadowPass::drawModel(const std::vector<RenderMeshNode>&        visible,
                               const std::vector<VulkanScenePointLight>& redraw)
    {
        // Materials never enter the shadow shaders. Batch all instances of each mesh together.
        m_draws.clear();
        for (const auto& node : visible)
        {
            if (!node.ref_mesh || !node.model_matrix)
                continue;
            if (m_light == Light::Point && std::none_of(redraw.begin(), redraw.end(), [&](const auto& light) {
                    return BoxIntersectsWithSphere({node.world_min, node.world_max}, {light.position, light.radius});
                }))
                continue;
            m_draws.add(node);
        }
        if (m_draws.empty())
            return;
        m_draws.sort(MeshDrawList::Key::Mesh);

        auto&      storage = m_global_render_resource->_storage_buffer;
        const auto frame   = m_rhi->getCurrentFrameIndex();
        auto* upload = static_cast<uint8_t*>(storage._global_upload_ringbuffer_memory_pointer);
        auto* commands = m_rhi->getCurrentCommandBuffer();
        m_rhi->cmdBindPipelinePFN(commands, RHI_PIPELINE_BIND_POINT_GRAPHICS, m_render_pipelines[0].pipeline);
        // Upload each light matrix once. A face has its own viewport and scissor,
        // so clipping and depth testing cannot affect adjacent tiles.
        struct View
        {
            uint32_t       matrix_offset;
            RHIViewport    viewport;
            RHIRect2D      scissor;
            ClusterFrustum frustum;
        };
        std::vector<View> views;
        views.reserve(m_light == Light::Directional ? 1 : redraw.size() * s_point_shadow_faces);
        const auto& resource = static_cast<const RenderResource&>(*m_render_resource);
        const auto add_view = [&](const Matrix4x4& matrix, uint32_t x, uint32_t y, uint32_t side) {
            const ShadowViewData data {matrix, resource.m_mesh_perframe_storage_buffer_object.wind_params};
            const auto offset = storage.reserveFrameBytes(frame, sizeof(data), sizeof(data));
            std::memcpy(upload + offset, &data, sizeof(data));
            const auto size = static_cast<float>(side);
            views.push_back({offset,
                             {static_cast<float>(x), static_cast<float>(y), size, size, 0.f, 1.f},
                             {{static_cast<int32_t>(x), static_cast<int32_t>(y)}, {side, side}},
                             CreateClusterFrustumFromMatrix(matrix, -1, 1, -1, 1, 0, 1)});
        };
        if (m_light == Light::Directional)
            add_view(resource.m_mesh_perframe_storage_buffer_object.directional_light_proj_view, 0, 0, m_dimension);
        else
        {
            for (const auto& light : redraw)
            {
                const auto tile = PointShadowTile::unpack(light.shadow_tile);
                for (uint32_t face = 0; face < s_point_shadow_faces; ++face)
                    add_view(PointShadowMatrix(light.position, light.radius, face),
                             tile.x + face * tile.side,
                             tile.y,
                             tile.side);
            }
        }

        // Reuse the same instance and skinning uploads for every light and face.
        for (size_t cursor = 0; cursor < m_draws.size();)
        {
            auto group = m_draws.nextGroup(cursor);
            auto* mesh = group.nodes[0]->ref_mesh;
            const RHIDeviceSize vertex_offset = 0;
            m_rhi->cmdBindVertexBuffersPFN(commands, 0, 1, &mesh->mesh_vertex_position_buffer, &vertex_offset);
            m_rhi->cmdBindIndexBufferPFN(commands, mesh->mesh_index_buffer, 0, RHI_INDEX_TYPE_UINT16);
            const RHIDescriptorSet* sets[] = {m_descriptor_infos[0].descriptor_set,
                                              mesh->mesh_vertex_blending_descriptor_set};

            while (group.remaining)
            {
                const auto [nodes, count] = group.takeBatch();
                const auto batch = storage.uploadMeshBatch(frame, nodes, count);
                for (const auto& view : views)
                {
                    // Skip faces that cannot contain any rigid instance in this batch.
                    // Skinned vertices may leave the bind-pose bounds during animation.
                    if (m_light == Light::Point && !batch.joints &&
                        std::none_of(nodes, nodes + count, [&](const auto* node) {
                            return TiledFrustumIntersectBox(view.frustum, {node->world_min, node->world_max});
                        }))
                        continue;
                    m_rhi->cmdSetViewportPFN(commands, 0, 1, &view.viewport);
                    m_rhi->cmdSetScissorPFN(commands, 0, 1, &view.scissor);
                    const uint32_t offsets[] = {view.matrix_offset, batch.instances, batch.joints};
                    m_rhi->cmdBindDescriptorSetsPFN(commands,
                                                    RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                                    m_render_pipelines[0].layout,
                                                    0,
                                                    2,
                                                    sets,
                                                    3,
                                                    offsets);
                    m_rhi->cmdDrawIndexedPFN(commands, mesh->mesh_index_count, count, 0, 0, 0);
                }
            }
        }
    }
} // namespace Piccolo
