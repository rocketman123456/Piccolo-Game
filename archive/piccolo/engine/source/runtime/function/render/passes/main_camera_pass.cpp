#include "runtime/function/render/passes/main_camera_pass.h"
#include "runtime/function/render/debugdraw/debug_draw_manager.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi_resource.h"

#include <array>
#include <cstring>
#include <stdexcept>

namespace Piccolo
{
    void MainCameraPass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(nullptr);

        setupAttachments();
        setupRenderPass();
        m_collision_depth.initializeScene(m_rhi, m_framebuffer.render_pass, m_scene_color_subpass);
        m_collision_edges.initializeScene(m_rhi, m_framebuffer.render_pass, m_scene_color_subpass);
        m_collision_faces.initializeScene(m_rhi, m_framebuffer.render_pass, m_scene_color_subpass);
        setupDescriptorSetLayout();
        setupPipelines();
        setupDescriptorSet();
        setupFramebufferDescriptorSet();
        setupSwapchainFramebuffers();

        setupParticlePass();
    }

    void MainCameraPass::preparePassData(std::shared_ptr<RenderResourceBase> render_resource)
    {
        const auto& resource = static_cast<const RenderResource&>(*render_resource);

        // Upload once before any shadow draws. All camera subpasses share the
        // same dynamic offset and the same header, light records and cluster data.
        auto&        storage     = m_global_render_resource->_storage_buffer;
        const auto   frame       = m_rhi->getCurrentFrameIndex();
        const auto&  header      = resource.m_mesh_perframe_storage_buffer_object;
        const auto&  lights      = resource.m_point_lights;
        const auto&  indices     = resource.m_light_clusters.indices;
        const size_t light_bytes = lights.size() * sizeof(VulkanScenePointLight);
        const size_t index_bytes = indices.size() * sizeof(uint32_t);
        const size_t bytes       = sizeof(header) + light_bytes + ((index_bytes + 15) / 16) * 16;
        const auto   offset      = storage.reserveFrameBytes(frame, bytes, storage.cameraRange());

        auto* dst = static_cast<uint8_t*>(storage._global_upload_ringbuffer_memory_pointer) + offset;
        std::memcpy(dst, &header, sizeof(header));
        if (light_bytes)
            std::memcpy(dst + sizeof(header), lights.data(), light_bytes);
        if (index_bytes)
        {
            auto* table = dst + sizeof(header) + light_bytes;
            std::memcpy(table, indices.data(), index_bytes);
            std::memset(table + index_bytes, 0, bytes - sizeof(header) - light_bytes - index_bytes);
        }
        m_perframe_dynamic_offset = offset;
    }

    void MainCameraPass::setupAttachments()
    {
        // Depth and the acquired image are imported from the RHI.
        const auto extent = m_rhi->getSwapchainInfo().extent;
        m_framebuffer.attachments.resize(_main_camera_pass_depth);
        for (auto slot : m_graph.attachments())
        {
            if (slot == _main_camera_pass_depth || slot == _main_camera_pass_swap_chain_image)
                continue;
            auto& target = m_framebuffer.attachments[slot];
            switch (slot)
            {
                case _main_camera_pass_gbuffer_a:
                case _main_camera_pass_gbuffer_b: target.format = RHI_FORMAT_R8G8B8A8_UNORM; break;
                case _main_camera_pass_gbuffer_c: target.format = RHI_FORMAT_R8G8B8A8_SRGB; break;
                case _main_camera_pass_collision_depth: target.format = m_rhi->getDepthImageInfo().depth_image_format; break;
                default: target.format = RHI_FORMAT_R16G16B16A16_SFLOAT; break;
            }
            m_rhi->createImage(extent.width, extent.height, target.format, RHI_IMAGE_TILING_OPTIMAL,
                               m_graph.usage(slot), RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                               target.image, target.mem, 0, 1, 1);
            m_rhi->createImageView(target.image, target.format,
                                   slot == _main_camera_pass_collision_depth ? RHI_IMAGE_ASPECT_DEPTH_BIT : RHI_IMAGE_ASPECT_COLOR_BIT,
                                   RHI_IMAGE_VIEW_TYPE_2D, 1, 1, target.view);
        }
    }

    void MainCameraPass::setupRenderPass()
    {
        const auto& slots = m_graph.attachments();
        std::vector<RenderGraph::Target> targets(_main_camera_pass_attachment_count);
        m_clear_values.resize(slots.size());
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const auto slot = slots[i];
            auto& clear = m_clear_values[i];
            if (slot == _main_camera_pass_depth || slot == _main_camera_pass_collision_depth)
                clear.depthStencil = {1.f, 0};
            else if (slot == _main_camera_pass_backup_buffer_odd || slot == _main_camera_pass_backup_buffer_even ||
                     slot == _main_camera_pass_post_process_buffer_odd || slot == _main_camera_pass_swap_chain_image)
                clear.color = {{0.f, 0.f, 0.f, 1.f}};

            if (slot == _main_camera_pass_swap_chain_image)
                targets[slot] = {m_rhi->getSwapchainInfo().image_format, RHI_IMAGE_LAYOUT_PRESENT_SRC_KHR};
            else if (slot == _main_camera_pass_depth || slot == _main_camera_pass_collision_depth)
                targets[slot] = {m_rhi->getDepthImageInfo().depth_image_format,
                                 RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
            else
                targets[slot] = {m_framebuffer.attachments[slot].format, RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        }
        m_framebuffer.render_pass = m_graph.createRenderPass(*m_rhi, targets);
    }

    void MainCameraPass::setupSwapchainFramebuffers()
    {
        const auto& images = m_rhi->getSwapchainImageViews();
        const auto extent = m_rhi->getSwapchainInfo().extent;
        const auto depth = m_rhi->getDepthImageInfo().depth_image_view;
        const auto& slots = m_graph.attachments();
        m_swapchain_framebuffers.resize(images.size());

        // The graph may cull attachments. Its compact order is shared by all swapchain images.
        std::array<RHIImageView*, _main_camera_pass_attachment_count> views {};
        size_t output = 0;
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const auto slot = slots[i];
            if (slot == _main_camera_pass_swap_chain_image)
                output = i;
            else
                views[i] = slot == _main_camera_pass_depth ? depth : m_framebuffer.attachments[slot].view;
        }
        RHIFramebufferCreateInfo info {};
        info.sType           = RHI_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        info.renderPass      = m_framebuffer.render_pass;
        info.attachmentCount = static_cast<uint32_t>(slots.size());
        info.pAttachments    = views.data();
        info.width           = extent.width;
        info.height          = extent.height;
        info.layers          = 1;
        for (size_t i = 0; i < images.size(); ++i)
        {
            views[output] = images[i];
            if (!m_rhi->createFramebuffer(&info, m_swapchain_framebuffers[i]))
                throw std::runtime_error("create main camera framebuffer");
        }
    }

    void MainCameraPass::updateAfterFramebufferRecreate()
    {
        for (auto framebuffer : m_swapchain_framebuffers)
        {
            m_rhi->destroyFramebuffer(framebuffer);
        }
        m_swapchain_framebuffers.clear();

        for (auto& attachment : m_framebuffer.attachments)
        {
            if (!attachment.view)
                continue;
            m_rhi->destroyImageView(attachment.view);
            delete static_cast<VulkanImageView*>(attachment.view);
            m_rhi->destroyImage(attachment.image);
            delete static_cast<VulkanImage*>(attachment.image);
            m_rhi->freeMemory(attachment.mem);
        }
        m_framebuffer.attachments.clear();

        setupAttachments();
        setupFramebufferDescriptorSet();
        setupSwapchainFramebuffers();
        setupParticlePass();
    }

    void MainCameraPass::drawFrame(uint32_t image_index, bool deferred, ToneMappingPass& tone_mapping,
                                   ColorGradingPass& color_grading, FXAAPass& fxaa, UIPass& ui, CombineUIPass& combine,
                                   DebugDrawManager& debug)
    {
        auto* command = m_rhi->getCurrentCommandBuffer();
        m_particle_pass->setRenderCommandBufferHandle(command);
        RHIRenderPassBeginInfo info {};
        info.sType             = RHI_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        info.renderPass        = m_framebuffer.render_pass;
        info.framebuffer       = m_swapchain_framebuffers[image_index];
        info.renderArea.extent = m_rhi->getSwapchainInfo().extent;
        info.clearValueCount   = static_cast<uint32_t>(m_clear_values.size());
        info.pClearValues      = m_clear_values.data();

        m_rhi->cmdBeginRenderPassPFN(command, &info, RHI_SUBPASS_CONTENTS_INLINE);
        float color[4] = {1.f, 1.f, 1.f, 1.f};
        const auto& passes = m_graph.passes();
        for (size_t i = 0; i < passes.size(); ++i)
        {
            if (i != 0)
                m_rhi->cmdNextSubpassPFN(command, RHI_SUBPASS_CONTENTS_INLINE);
            // Still enter every Vulkan subpass, but leave scene and post-processing draws out.
            if (debug.physicsOnly() && i < m_scene_color_subpass)
                continue;
            // Forward rendering shares the clear operations and pipeline layouts
            // of the deferred path, but submits opaque geometry in Forward Lighting.
            switch (passes[i].id)
            {
                case _main_camera_subpass_basepass:
                    if (deferred)
                    {
                        m_rhi->pushEvent(command, "BasePass", color);
                        drawMeshes(_render_pipeline_type_mesh_gbuffer);
                        m_rhi->popEvent(command);
                    }
                    break;
                case _main_camera_subpass_deferred_lighting:
                    if (deferred)
                    {
                        m_rhi->pushEvent(command, "Deferred Lighting", color);
                        drawDeferredLighting();
                        m_rhi->popEvent(command);
                    }
                    break;
                case _main_camera_subpass_forward_lighting:
                    m_rhi->pushEvent(command, "Forward Lighting", color);
                    if (!deferred)
                    {
                        drawMeshes(_render_pipeline_type_mesh_lighting);
                        drawSkybox();
                    }
                    drawMeshes(_render_pipeline_type_mesh_blend);
                    m_particle_pass->draw();
                    m_rhi->popEvent(command);
                    break;
                case _main_camera_subpass_tone_mapping: tone_mapping.draw(); break;
                case _main_camera_subpass_color_grading:
                    if (!debug.physicsOnly()) color_grading.draw();
                    break;
                case _main_camera_subpass_fxaa:
                    if (!debug.physicsOnly()) fxaa.draw();
                    break;
                case _main_camera_subpass_ui:
                    if (!debug.physicsOnly()) drawAxis();
                    ui.draw();
                    break;
                case _main_camera_subpass_combine_ui: combine.draw(); break;
                default: throw std::logic_error("Unbound main camera pass");
            }
            if (i == m_scene_color_subpass)
                debug.drawCollisions(m_collision_depth.getPipeline(), m_collision_faces.getPipeline(),
                                     m_collision_edges.getPipeline());
        }
        m_rhi->cmdEndRenderPassPFN(command);
    }

    void MainCameraPass::drawMeshes(RenderPipeLineType type)
    {
        // Forward and deferred geometry differ only in their pipeline.
        m_draws.clear();
        const bool blend = type == _render_pipeline_type_mesh_blend;
        for (const auto& node : *m_visiable_nodes.p_main_camera_visible_mesh_nodes)
            if (node.blend == blend)
                m_draws.add(node);
        if (!m_draws.size())
            return;
        m_draws.sort(MeshDrawList::Key::MaterialAndMesh);

        const auto&    pipeline = m_render_pipelines[type];
        auto*          command  = m_rhi->getCurrentCommandBuffer();
        const auto     frame    = m_rhi->getCurrentFrameIndex();
        auto&          storage  = m_global_render_resource->_storage_buffer;
        constexpr auto graphics = RHI_PIPELINE_BIND_POINT_GRAPHICS;
        m_rhi->cmdBindPipelinePFN(command, graphics, pipeline.pipeline);
        const auto swapchain = m_rhi->getSwapchainInfo();
        m_rhi->cmdSetViewportPFN(command, 0, 1, swapchain.viewport);
        m_rhi->cmdSetScissorPFN(command, 0, 1, swapchain.scissor);

        VulkanPBRMaterial* material = nullptr;
        for (size_t cursor = 0; cursor < m_draws.size();)
        {
            auto        group = m_draws.nextGroup(cursor);
            const auto& first = *group.nodes[0];
            if (material != first.ref_material)
            {
                material = first.ref_material;
                m_rhi->cmdBindDescriptorSetsPFN(
                    command, graphics, pipeline.layout, 2, 1, &material->material_descriptor_set, 0, nullptr);
            }
            auto* mesh = first.ref_mesh;
            m_rhi->cmdBindDescriptorSetsPFN(
                command, graphics, pipeline.layout, 1, 1, &mesh->mesh_vertex_blending_descriptor_set, 0, nullptr);
            RHIBuffer*          buffers[] = {mesh->mesh_vertex_position_buffer,
                                             mesh->mesh_vertex_varying_enable_blending_buffer,
                                             mesh->mesh_vertex_varying_buffer};
            const RHIDeviceSize offsets[] = {0, 0, 0};
            m_rhi->cmdBindVertexBuffersPFN(command, 0, 3, buffers, offsets);
            m_rhi->cmdBindIndexBufferPFN(command, mesh->mesh_index_buffer, 0, RHI_INDEX_TYPE_UINT16);

            while (group.remaining)
            {
                const auto [nodes, count] = group.takeBatch();
                const auto batch = storage.uploadMeshBatch(frame, nodes, count);
                const uint32_t dynamic_offsets[] = {m_perframe_dynamic_offset, batch.instances, batch.joints};
                m_rhi->cmdBindDescriptorSetsPFN(command,
                                                graphics,
                                                pipeline.layout,
                                                0,
                                                1,
                                                &m_descriptor_infos[_mesh_global].descriptor_set,
                                                3,
                                                dynamic_offsets);
                m_rhi->cmdDrawIndexedPFN(command, mesh->mesh_index_count, count, 0, 0, 0);
            }
        }
    }

    void MainCameraPass::drawDeferredLighting()
    {
        m_rhi->cmdBindPipelinePFN(m_rhi->getCurrentCommandBuffer(),
            RHI_PIPELINE_BIND_POINT_GRAPHICS,
            m_render_pipelines[_render_pipeline_type_deferred_lighting].pipeline);

        const auto swapchain = m_rhi->getSwapchainInfo();
        m_rhi->cmdSetViewportPFN(m_rhi->getCurrentCommandBuffer(), 0, 1, swapchain.viewport);
        m_rhi->cmdSetScissorPFN(m_rhi->getCurrentCommandBuffer(), 0, 1, swapchain.scissor);

        RHIDescriptorSet* descriptor_sets[3] = {m_descriptor_infos[_mesh_global].descriptor_set,
                                              m_descriptor_infos[_deferred_lighting].descriptor_set,
                                              m_descriptor_infos[_skybox].descriptor_set};
        uint32_t        dynamic_offsets[4] = {m_perframe_dynamic_offset, 0, 0, m_perframe_dynamic_offset};
        m_rhi->cmdBindDescriptorSetsPFN(m_rhi->getCurrentCommandBuffer(),
                                        RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                        m_render_pipelines[_render_pipeline_type_deferred_lighting].layout,
                                        0,
                                        3,
                                        descriptor_sets,
                                        4,
                                        dynamic_offsets);

        m_rhi->cmdDraw(m_rhi->getCurrentCommandBuffer(), 3, 1, 0, 0);
    }

    void MainCameraPass::drawSkybox()
    {
        float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        m_rhi->pushEvent(m_rhi->getCurrentCommandBuffer(), "Skybox", color);

        m_rhi->cmdBindPipelinePFN(m_rhi->getCurrentCommandBuffer(),
                                  RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                  m_render_pipelines[_render_pipeline_type_skybox].pipeline);
        m_rhi->cmdBindDescriptorSetsPFN(m_rhi->getCurrentCommandBuffer(),
                                        RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                        m_render_pipelines[_render_pipeline_type_skybox].layout,
                                        0,
                                        1,
                                        &m_descriptor_infos[_skybox].descriptor_set,
                                        1,
                                        &m_perframe_dynamic_offset);
        m_rhi->cmdDraw(m_rhi->getCurrentCommandBuffer(), 36, 1, 0, 0); // 2 triangles(6 vertex) each face, 6 faces

        m_rhi->popEvent(m_rhi->getCurrentCommandBuffer());
    }

    void MainCameraPass::drawAxis()
    {
        if (!m_is_show_axis)
            return;

        float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        m_rhi->pushEvent(m_rhi->getCurrentCommandBuffer(), "Axis", color);

        m_rhi->cmdBindPipelinePFN(m_rhi->getCurrentCommandBuffer(),
                                  RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                  m_render_pipelines[_render_pipeline_type_axis].pipeline);
        const auto swapchain = m_rhi->getSwapchainInfo();
        m_rhi->cmdSetViewportPFN(m_rhi->getCurrentCommandBuffer(), 0, 1, swapchain.viewport);
        m_rhi->cmdSetScissorPFN(m_rhi->getCurrentCommandBuffer(), 0, 1, swapchain.scissor);
        // The gizmo changes while dragging. Keep its data alive until this frame's fence signals.
        const AxisStorageBufferObject axis {m_visiable_nodes.p_axis_node->model_matrix,
                                            static_cast<uint32_t>(m_selected_axis)};
        auto&                         storage = m_global_render_resource->_storage_buffer;
        const auto offset = storage.reserveFrameBytes(m_rhi->getCurrentFrameIndex(), sizeof(axis), sizeof(axis));
        std::memcpy(
            static_cast<uint8_t*>(storage._global_upload_ringbuffer_memory_pointer) + offset, &axis, sizeof(axis));
        const uint32_t dynamic_offsets[] = {m_perframe_dynamic_offset, offset};
        m_rhi->cmdBindDescriptorSetsPFN(m_rhi->getCurrentCommandBuffer(),
                                        RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                        m_render_pipelines[_render_pipeline_type_axis].layout,
                                        0,
                                        1,
                                        &m_descriptor_infos[_axis].descriptor_set,
                                        2,
                                        dynamic_offsets);

        RHIBuffer* vertex_buffers[3] = {
            m_visiable_nodes.p_axis_node->ref_mesh->mesh_vertex_position_buffer,
            m_visiable_nodes.p_axis_node->ref_mesh->mesh_vertex_varying_enable_blending_buffer,
            m_visiable_nodes.p_axis_node->ref_mesh->mesh_vertex_varying_buffer};
        RHIDeviceSize offsets[3]        = {0, 0, 0};
        m_rhi->cmdBindVertexBuffersPFN(m_rhi->getCurrentCommandBuffer(),
                                       0,
                                       (sizeof(vertex_buffers) / sizeof(vertex_buffers[0])),
                                       vertex_buffers,
                                       offsets);
        m_rhi->cmdBindIndexBufferPFN(m_rhi->getCurrentCommandBuffer(),
                                     m_visiable_nodes.p_axis_node->ref_mesh->mesh_index_buffer,
                                     0,
                                     RHI_INDEX_TYPE_UINT16);
        m_rhi->cmdDrawIndexedPFN(m_rhi->getCurrentCommandBuffer(),
                                 m_visiable_nodes.p_axis_node->ref_mesh->mesh_index_count,
                                 1,
                                 0,
                                 0,
                                 0);

        m_rhi->popEvent(m_rhi->getCurrentCommandBuffer());
    }

    void MainCameraPass::setupParticlePass()
    {
        m_particle_pass->setDepthAndNormalImage(m_rhi->getDepthImageInfo().depth_image,
                                                m_framebuffer.attachments[_main_camera_pass_gbuffer_a].image);

        m_particle_pass->setRenderPassHandle(m_framebuffer.render_pass);
    }

    void MainCameraPass::setParticlePass(std::shared_ptr<ParticlePass> pass) { m_particle_pass = pass; }
} // namespace Piccolo
