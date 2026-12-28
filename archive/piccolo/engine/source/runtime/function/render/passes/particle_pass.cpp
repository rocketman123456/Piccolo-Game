#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/core/base/macro.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi_resource.h"
#include "runtime/function/render/render_camera.h"

#include <algorithm>
#include <cstring>
#include <random>
#include <stdexcept>

namespace Piccolo
{
    void ParticlePass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(init_info);

        const auto& info = static_cast<const ParticlePassInitInfo&>(*init_info);
        m_particle_manager = info.m_particle_manager;
        m_camera = info.camera;
    }

    void ParticlePass::setupParticlePass()
    {
        prepareUniformBuffer();
        setupDescriptorSetLayout();
        setupPipelines();

        const auto& resources = m_particle_manager->getGlobalParticleRes();
        const auto upload = [this](const std::string& path, const std::shared_ptr<TextureData>& texture,
                                   RHIImage*& image, RHIImageView*& view, VmaAllocation& allocation) {
            if (texture && texture->m_pixels && texture->m_width && texture->m_height)
            {
                m_rhi->createGlobalImage(image, view, allocation, texture->m_width, texture->m_height,
                                         texture->m_pixels, texture->m_format);
                return;
            }

            LOG_WARN("Particle texture '{}' unavailable, using a white pixel", path);
            uint8_t white[] = {255, 255, 255, 255};
            m_rhi->createGlobalImage(image, view, allocation, 1, 1, white, RHI_FORMAT_R8G8B8A8_UNORM);
        };
        upload(resources.m_particle_billboard_texture_path,
               m_render_resource->loadTextureHDR(resources.m_particle_billboard_texture_path),
               m_particle_billboard_texture_image, m_particle_billboard_texture_image_view,
               m_particle_billboard_texture_vma_allocation);
        upload(resources.m_piccolo_logo_texture_path,
               m_render_resource->loadTexture(resources.m_piccolo_logo_texture_path, true),
               m_piccolo_logo_texture_image, m_piccolo_logo_texture_image_view, m_piccolo_logo_texture_vma_allocation);
        setupAttachments();

        RHICommandBufferAllocateInfo cmdBufAllocateInfo {};
        cmdBufAllocateInfo.sType              = RHI_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        cmdBufAllocateInfo.commandPool        = m_rhi->getCommandPoor();
        cmdBufAllocateInfo.level              = RHI_COMMAND_BUFFER_LEVEL_PRIMARY;
        cmdBufAllocateInfo.commandBufferCount = 1;
        if (RHI_SUCCESS != m_rhi->allocateCommandBuffers(&cmdBufAllocateInfo, m_compute_command_buffer))
            throw std::runtime_error("alloc compute command buffer");
        if (RHI_SUCCESS != m_rhi->allocateCommandBuffers(&cmdBufAllocateInfo, m_copy_command_buffer))
            throw std::runtime_error("alloc copy command buffer");

        RHIFenceCreateInfo fenceCreateInfo {};
        fenceCreateInfo.sType = RHI_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        fenceCreateInfo.flags = 0;
        if (RHI_SUCCESS != m_rhi->createFence(&fenceCreateInfo, m_fence))
            throw std::runtime_error("create fence");
    }

    void ParticlePass::setupAttachments()
    {
        const auto extent = m_rhi->getSwapchainInfo().extent;
        const auto depth_format = m_rhi->getDepthImageInfo().depth_image_format;
        m_rhi->createImage(extent.width,
                           extent.height,
                           depth_format,
                           RHI_IMAGE_TILING_OPTIMAL,
                           RHI_IMAGE_USAGE_SAMPLED_BIT | RHI_IMAGE_USAGE_TRANSFER_DST_BIT,
                           RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                           m_dst_depth_image,
                           m_dst_depth_image_memory,
                           0,
                           1,
                           1);

        m_rhi->createImage(extent.width,
                           extent.height,
                           RHI_FORMAT_R8G8B8A8_UNORM,
                           RHI_IMAGE_TILING_OPTIMAL,
                           RHI_IMAGE_USAGE_STORAGE_BIT | RHI_IMAGE_USAGE_TRANSFER_DST_BIT,
                           RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                           m_dst_normal_image,
                           m_dst_normal_image_memory,
                           0,
                           1,
                           1);

        m_rhi->createImageView(m_dst_depth_image,
                               depth_format,
                               RHI_IMAGE_ASPECT_DEPTH_BIT,
                               RHI_IMAGE_VIEW_TYPE_2D,
                               1,
                               1,
                               m_src_depth_image_view);

        m_rhi->createImageView(m_dst_normal_image,
                               RHI_FORMAT_R8G8B8A8_UNORM,
                               RHI_IMAGE_ASPECT_COLOR_BIT,
                               RHI_IMAGE_VIEW_TYPE_2D,
                               1,
                               1,
                               m_src_normal_image_view);
    }

    void ParticlePass::updateAfterFramebufferRecreate()
    {
        // The shader views reference the particle copies.
        m_rhi->destroyImageView(m_src_depth_image_view);
        m_rhi->destroyImageView(m_src_normal_image_view);
        delete static_cast<VulkanImageView*>(m_src_depth_image_view);
        delete static_cast<VulkanImageView*>(m_src_normal_image_view);
        m_rhi->destroyImage(m_dst_depth_image);
        m_rhi->destroyImage(m_dst_normal_image);
        delete static_cast<VulkanImage*>(m_dst_depth_image);
        delete static_cast<VulkanImage*>(m_dst_normal_image);
        m_rhi->freeMemory(m_dst_depth_image_memory);
        m_rhi->freeMemory(m_dst_normal_image_memory);

        setupAttachments();
        updateCollisionDescriptors();
        updateUniformBuffer();
    }

    void ParticlePass::prepareUniformBuffer()
    {
        const auto allocate = [this](RHIDeviceSize size, RHIBuffer*& buffer, void*& mapped) {
            RHIDeviceMemory* memory = nullptr;
            m_rhi->createBuffer(size, RHI_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                buffer, memory);
            if (!m_rhi->mapMemory(memory, 0, RHI_WHOLE_SIZE, 0, &mapped))
                throw std::runtime_error("map particle uniform buffer");
        };
        allocate(sizeof(ParticleCollisionPerframeStorageBufferObject), m_scene_uniform_buffer, m_scene_uniform_buffer_mapped);
        allocate(sizeof(m_ubo), m_compute_uniform_buffer, m_particle_compute_buffer_mapped);
        allocate(sizeof(ParticleBillboardPerframeStorageBufferObject), m_particle_billboard_uniform_buffer,
                 m_particle_billboard_uniform_buffer_mapped);

        const auto& settings = m_particle_manager->getGlobalParticleRes();
        m_ubo.emit_gap    = static_cast<float>(settings.m_emit_gap);
        m_ubo.time_step   = settings.m_time_step;
        m_ubo.max_life    = settings.m_max_life;
        m_ubo.gravity     = settings.m_gravity;
        m_ubo.xemit_count = std::clamp(settings.m_emit_count, 0, s_max_particles);
        m_random_engine.seed(std::random_device {}());
        updateUniformBuffer();
    }

    void ParticlePass::updateUniformBuffer()
    {
        const auto random = [this] { return m_random_engine.uniformDistribution<float>(0, 1000) * .001f; };
        m_ubo.pack = Vector4 {random(), random(), random(), static_cast<float>(m_rhi->getCurrentFrameIndex())};

        const auto swapchain = m_rhi->getSwapchainInfo();
        const auto& viewport = *swapchain.viewport;
        m_ubo.viewport.x = viewport.x;
        m_ubo.viewport.y = viewport.y;
        m_ubo.viewport.z = viewport.width;
        m_ubo.viewport.w = viewport.height;
        m_ubo.extent.x = swapchain.scissor->extent.width;
        m_ubo.extent.y = swapchain.scissor->extent.height;
        m_ubo.extent.z = m_camera->m_znear;
        m_ubo.extent.w = m_camera->m_zfar;
        std::memcpy(m_particle_compute_buffer_mapped, &m_ubo, sizeof(m_ubo));
    }

    void ParticlePass::preparePassData(std::shared_ptr<RenderResourceBase> render_resource)
    {
        if (!render_resource || m_emitters.batches.empty())
            return;
        const auto& resource = static_cast<const RenderResource&>(*render_resource);
        // Billboards from a previous tick still follow the camera when simulation is paused.
        const auto& billboard = resource.m_particlebillboard_perframe_storage_buffer_object;
        std::memcpy(m_particle_billboard_uniform_buffer_mapped, &billboard, sizeof(billboard));
        if (needsSimulation())
        {
            const auto& collision = resource.m_particle_collision_perframe_storage_buffer_object;
            std::memcpy(m_scene_uniform_buffer_mapped, &collision, sizeof(collision));
            updateUniformBuffer();
        }
    }

    void ParticlePass::draw()
    {
        bool bound = false;
        auto* commands = m_render_command_buffer;
        const auto& pipeline = m_render_pipelines[1];
        constexpr auto graphics = RHI_PIPELINE_BIND_POINT_GRAPHICS;
        for (size_t i = 0; i < m_emitters.batches.size(); ++i)
        {
            const auto count = m_emitters.batches[i].m_num_particle;
            if (!count)
                continue;
            if (!bound)
            {
                const auto swapchain = m_rhi->getSwapchainInfo();
                m_rhi->cmdBindPipelinePFN(commands, graphics, pipeline.pipeline);
                m_rhi->cmdSetViewportPFN(commands, 0, 1, swapchain.viewport);
                m_rhi->cmdSetScissorPFN(commands, 0, 1, swapchain.scissor);
                bound = true;
            }
            float color[4] = {1.f, 1.f, 1.f, 1.f};
            m_rhi->pushEvent(commands, "ParticleBillboard", color);
            m_rhi->cmdBindDescriptorSetsPFN(commands, graphics, pipeline.layout, 0, 1,
                                            &m_descriptor_infos[i * 3 + 2].descriptor_set, 0, nullptr);
            m_rhi->cmdDraw(commands, 4, count, 0, 0);
            m_rhi->popEvent(commands);
        }
    }

    void ParticlePass::setDepthAndNormalImage(RHIImage* depth_image, RHIImage* normal_image)
    {
        m_src_depth_image  = depth_image;
        m_src_normal_image = normal_image;
    }

    void ParticlePass::setRenderCommandBufferHandle(RHICommandBuffer* command_buffer)
    {
        m_render_command_buffer = command_buffer;
    }

    void ParticlePass::setRenderPassHandle(RHIRenderPass* render_pass) { m_render_pass = render_pass; }
} // namespace Piccolo
