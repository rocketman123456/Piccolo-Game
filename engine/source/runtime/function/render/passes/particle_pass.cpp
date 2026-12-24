#include "runtime/function/render/passes/particle_pass.h"

#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"
#include "runtime/function/render/interface/vulkan/vulkan_util.h"

#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"

#include "core/base/macro.h"
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <stdexcept>

#include "particle_emit_comp.h"
#include "particle_kickoff_comp.h"
#include "particle_simulate_comp.h"
#include <particlebillboard_frag.h>
#include <particlebillboard_vert.h>

namespace Piccolo
{
    void ParticleEmitterBufferBatch::freeUpBatch(RHI& rhi)
    {
        if (m_emitter_desc_mapped)
        {
            rhi.unmapMemory(m_particle_component_res_memory);
            m_emitter_desc_mapped = nullptr;
        }
        if (m_counter_mapped)
        {
            rhi.unmapMemory(m_counter_host_memory);
            m_counter_mapped = nullptr;
        }

        rhi.destroyBuffer(m_position_render_buffer);
        rhi.destroyBuffer(m_position_device_buffer);
        rhi.destroyBuffer(m_counter_device_buffer);
        rhi.destroyBuffer(m_counter_host_buffer);
        rhi.destroyBuffer(m_indirect_dispatch_argument_buffer);
        rhi.destroyBuffer(m_alive_list_buffer);
        rhi.destroyBuffer(m_alive_list_next_buffer);
        rhi.destroyBuffer(m_dead_list_buffer);
        rhi.destroyBuffer(m_particle_component_res_buffer);

        rhi.freeMemory(m_counter_host_memory);
        rhi.freeMemory(m_position_device_memory);
        rhi.freeMemory(m_counter_device_memory);
        rhi.freeMemory(m_indirect_dispatch_argument_memory);
        rhi.freeMemory(m_alive_list_memory);
        rhi.freeMemory(m_alive_list_next_memory);
        rhi.freeMemory(m_dead_list_memory);
        rhi.freeMemory(m_particle_component_res_memory);
        rhi.freeMemory(m_position_render_memory);
    }

    void ParticlePass::copyNormalAndDepthImage()
    {
        const uint8_t index =
            (m_rhi->getCurrentFrameIndex() + m_rhi->getMaxFramesInFlight() - 1) % m_rhi->getMaxFramesInFlight();

        // The main submission signals this binary semaphore even when no emitter needs simulation.
        // An empty wait submission consumes it without copying two full-size images.
        const RHIPipelineStageFlags transfer = RHI_PIPELINE_STAGE_TRANSFER_BIT;
        RHISubmitInfo submit_info {};
        submit_info.sType              = RHI_STRUCTURE_TYPE_SUBMIT_INFO;
        submit_info.waitSemaphoreCount = 1;
        submit_info.pWaitSemaphores    = &m_rhi->getTextureCopySemaphore(index);
        submit_info.pWaitDstStageMask  = &transfer;

        if (needsSimulation())
        {
            RHICommandBufferBeginInfo begin_info {};
            begin_info.sType = RHI_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            if (!m_rhi->beginCommandBufferPFN(m_copy_command_buffer, &begin_info))
                throw std::runtime_error("begin particle image copy");

            float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            m_rhi->pushEvent(m_copy_command_buffer, "Copy particle collision images", color);

            const auto barrier = [](RHIImage* image, RHIImageAspectFlags aspects, RHIImageLayout old_layout,
                                    RHIImageLayout new_layout, RHIAccessFlags src_access, RHIAccessFlags dst_access) {
                RHIImageMemoryBarrier info {};
                info.sType               = RHI_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
                info.srcQueueFamilyIndex = RHI_QUEUE_FAMILY_IGNORED;
                info.dstQueueFamilyIndex = RHI_QUEUE_FAMILY_IGNORED;
                info.image               = image;
                info.subresourceRange    = {aspects, 0, 1, 0, 1};
                info.oldLayout           = old_layout;
                info.newLayout           = new_layout;
                info.srcAccessMask       = src_access;
                info.dstAccessMask       = dst_access;
                return info;
            };

            // Combined depth/stencil formats transition both aspects, but only depth is copied.
            const auto depth_format = m_rhi->getDepthImageInfo().depth_image_format;
            RHIImageAspectFlags depth = RHI_IMAGE_ASPECT_DEPTH_BIT;
            if (depth_format == RHI_FORMAT_D32_SFLOAT_S8_UINT || depth_format == RHI_FORMAT_D24_UNORM_S8_UINT ||
                depth_format == RHI_FORMAT_D16_UNORM_S8_UINT)
                depth |= RHI_IMAGE_ASPECT_STENCIL_BIT;

            constexpr auto attachment_stages = RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                                               RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                                               RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                                               RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            constexpr auto read = RHI_ACCESS_TRANSFER_READ_BIT;
            constexpr auto write = RHI_ACCESS_TRANSFER_WRITE_BIT;
            constexpr auto normal_layout = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            constexpr auto depth_layout  = RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            // The camera stores the two sources. Only the fully overwritten destinations can discard old data.
            const RHIImageMemoryBarrier before[] = {
                barrier(m_src_depth_image, depth, depth_layout, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, read),
                barrier(m_src_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT, normal_layout, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT, read),
                barrier(m_dst_depth_image, depth, RHI_IMAGE_LAYOUT_UNDEFINED, RHI_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, write),
                barrier(m_dst_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT, RHI_IMAGE_LAYOUT_UNDEFINED,
                        RHI_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, write),
            };
            const auto previous = attachment_stages | transfer | RHI_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
            m_rhi->cmdPipelineBarrier(m_copy_command_buffer, previous, transfer,
                                      0, 0, nullptr, 0, nullptr, sizeof(before) / sizeof(before[0]), before);

            const auto extent = m_rhi->getSwapchainInfo().extent;
            m_rhi->cmdCopyImageToImage(m_copy_command_buffer,
                                       m_src_depth_image, RHI_IMAGE_ASPECT_DEPTH_BIT,
                                       m_dst_depth_image, RHI_IMAGE_ASPECT_DEPTH_BIT, extent.width, extent.height);
            m_rhi->cmdCopyImageToImage(m_copy_command_buffer,
                                       m_src_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT,
                                       m_dst_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT, extent.width, extent.height);

            const RHIImageMemoryBarrier after[] = {
                barrier(m_src_depth_image, depth, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, depth_layout, read,
                        RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT),
                barrier(m_src_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        normal_layout, read, RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT),
                barrier(m_dst_depth_image, depth, RHI_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, write, RHI_ACCESS_SHADER_READ_BIT),
                barrier(m_dst_normal_image, RHI_IMAGE_ASPECT_COLOR_BIT, RHI_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        RHI_IMAGE_LAYOUT_GENERAL, write, RHI_ACCESS_SHADER_READ_BIT),
            };
            m_rhi->cmdPipelineBarrier(m_copy_command_buffer, transfer, attachment_stages | RHI_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                      0, 0, nullptr, 0, nullptr, sizeof(after) / sizeof(after[0]), after);
            m_rhi->popEvent(m_copy_command_buffer);

            if (!m_rhi->endCommandBufferPFN(m_copy_command_buffer))
                throw std::runtime_error("end particle image copy");
            submit_info.commandBufferCount = 1;
            submit_info.pCommandBuffers    = &m_copy_command_buffer;
        }

        // A following simulation on this same queue waits for the image barriers and
        // fences both submissions. Without simulation we still consume the semaphore
        // and finish reading the single-buffered billboard uniforms before reuse.
        if (needsSimulation())
        {
            if (!m_rhi->queueSubmit(m_rhi->getGraphicsQueue(), 1, &submit_info, nullptr))
                throw std::runtime_error("submit particle image copy");
            return;
        }
        if (!m_rhi->resetFencesPFN(1, &m_fence) ||
            !m_rhi->queueSubmit(m_rhi->getGraphicsQueue(), 1, &submit_info, m_fence) ||
            !m_rhi->waitForFencesPFN(1, &m_fence, RHI_TRUE, UINT64_MAX))
            throw std::runtime_error("synchronize particle image copy");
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
        updateDescriptorSet();
        updateUniformBuffer();
    }

    void ParticlePass::draw()
    {
        for (size_t i = 0; i < m_emitters.batches.size(); ++i)
        {
            if (!m_emitters.batches[i].m_num_particle)
                continue;
            float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
            m_rhi->pushEvent(m_render_command_buffer, "ParticleBillboard", color);

            m_rhi->cmdBindPipelinePFN(
                m_render_command_buffer, RHI_PIPELINE_BIND_POINT_GRAPHICS, m_render_pipelines[1].pipeline);
            m_rhi->cmdSetViewportPFN(m_render_command_buffer, 0, 1, m_rhi->getSwapchainInfo().viewport);
            m_rhi->cmdSetScissorPFN(m_render_command_buffer, 0, 1, m_rhi->getSwapchainInfo().scissor);
            m_rhi->cmdBindDescriptorSetsPFN(m_render_command_buffer,
                                            RHI_PIPELINE_BIND_POINT_GRAPHICS,
                                            m_render_pipelines[1].layout,
                                            0,
                                            1,
                                            &m_descriptor_infos[i * 3 + 2].descriptor_set,
                                            0,
                                            NULL);

            m_rhi->cmdDraw(m_render_command_buffer, 4, m_emitters.batches[i].m_num_particle, 0, 0);

            m_rhi->popEvent(m_render_command_buffer);
        }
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

    void ParticlePass::setupParticleDescriptorSet()
    {
        for (size_t eid = 0; eid < m_emitters.batches.size(); ++eid)
        {
            RHIDescriptorSetAllocateInfo particlebillboard_global_descriptor_set_alloc_info;
            particlebillboard_global_descriptor_set_alloc_info.sType = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            particlebillboard_global_descriptor_set_alloc_info.pNext = NULL;
            particlebillboard_global_descriptor_set_alloc_info.descriptorPool     = m_rhi->getDescriptorPoor();
            particlebillboard_global_descriptor_set_alloc_info.descriptorSetCount = 1;
            particlebillboard_global_descriptor_set_alloc_info.pSetLayouts        = &m_descriptor_infos[2].layout;

            if (!m_descriptor_infos[eid * 3 + 2].descriptor_set &&
                RHI_SUCCESS != m_rhi->allocateDescriptorSets(&particlebillboard_global_descriptor_set_alloc_info,
                                                             m_descriptor_infos[eid * 3 + 2].descriptor_set))
            {
                throw std::runtime_error("allocate particle billboard global descriptor set");
            }

            RHIDescriptorBufferInfo particlebillboard_perframe_storage_buffer_info = {};
            particlebillboard_perframe_storage_buffer_info.offset                  = 0;
            particlebillboard_perframe_storage_buffer_info.range                   = RHI_WHOLE_SIZE;
            particlebillboard_perframe_storage_buffer_info.buffer = m_particle_billboard_uniform_buffer;

            RHIDescriptorBufferInfo particlebillboard_perdrawcall_storage_buffer_info = {};
            particlebillboard_perdrawcall_storage_buffer_info.offset                  = 0;
            particlebillboard_perdrawcall_storage_buffer_info.range                   = RHI_WHOLE_SIZE;
            particlebillboard_perdrawcall_storage_buffer_info.buffer =
                m_emitters.batches[eid].m_position_render_buffer;

            RHIWriteDescriptorSet particlebillboard_descriptor_writes_info[3];

            particlebillboard_descriptor_writes_info[0].sType      = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            particlebillboard_descriptor_writes_info[0].pNext      = NULL;
            particlebillboard_descriptor_writes_info[0].dstSet     = m_descriptor_infos[eid * 3 + 2].descriptor_set;
            particlebillboard_descriptor_writes_info[0].dstBinding = 0;
            particlebillboard_descriptor_writes_info[0].dstArrayElement = 0;
            particlebillboard_descriptor_writes_info[0].descriptorType  = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            particlebillboard_descriptor_writes_info[0].descriptorCount = 1;
            particlebillboard_descriptor_writes_info[0].pBufferInfo = &particlebillboard_perframe_storage_buffer_info;

            particlebillboard_descriptor_writes_info[1].sType      = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            particlebillboard_descriptor_writes_info[1].pNext      = NULL;
            particlebillboard_descriptor_writes_info[1].dstSet     = m_descriptor_infos[eid * 3 + 2].descriptor_set;
            particlebillboard_descriptor_writes_info[1].dstBinding = 1;
            particlebillboard_descriptor_writes_info[1].dstArrayElement = 0;
            particlebillboard_descriptor_writes_info[1].descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            particlebillboard_descriptor_writes_info[1].descriptorCount = 1;
            particlebillboard_descriptor_writes_info[1].pBufferInfo =
                &particlebillboard_perdrawcall_storage_buffer_info;

            RHIDescriptorImageInfo particle_texture_image_info = {};
            particle_texture_image_info.sampler                = m_rhi->getOrCreateDefaultSampler(Default_Sampler_Linear);
            particle_texture_image_info.imageView              = m_particle_billboard_texture_image_view;
            particle_texture_image_info.imageLayout            = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

            particlebillboard_descriptor_writes_info[2].sType      = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            particlebillboard_descriptor_writes_info[2].pNext      = NULL;
            particlebillboard_descriptor_writes_info[2].dstSet     = m_descriptor_infos[eid * 3 + 2].descriptor_set;
            particlebillboard_descriptor_writes_info[2].dstBinding = 2;
            particlebillboard_descriptor_writes_info[2].dstArrayElement = 0;
            particlebillboard_descriptor_writes_info[2].descriptorType  = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            particlebillboard_descriptor_writes_info[2].descriptorCount = 1;
            particlebillboard_descriptor_writes_info[2].pImageInfo      = &particle_texture_image_info;

            m_rhi->updateDescriptorSets(3, particlebillboard_descriptor_writes_info, 0, NULL);
        }
    }

    bool ParticleEmitterPool::find(ParticleEmitterID id, size_t& slot) const
    {
        if (!m_slots.getElementGuid(id, slot))
            return false;
        --slot; // GuidAllocator reserves zero.
        return true;
    }

    ParticleEmitterBufferBatch& ParticleEmitterPool::acquire(ParticleEmitterID id)
    {
        const size_t slot = m_slots.allocGuid(id) - 1;
        if (slot == batches.size())
            batches.emplace_back();
        return batches[slot];
    }

    void ParticleEmitterPool::remove(ParticleEmitterID id)
    {
        size_t slot;
        if (!find(id, slot))
            return;
        batches[slot].m_num_particle = 0;
        m_slots.freeGuid(slot + 1);
    }

    void ParticleEmitterPool::clear()
    {
        m_slots.clear();
        for (auto& batch : batches)
            batch.m_num_particle = 0;
    }

    void ParticlePass::clearForLevelReloading(size_t next_count)
    {
        m_emitter_tick_indices.clear();
        auto& batches = m_emitters.batches;
        while (batches.size() > next_count)
        {
            batches.back().freeUpBatch(*m_rhi);
            batches.pop_back();
        }
        m_emitters.clear();
    }

    void ParticlePass::allocateEmitterBuffers(ParticleEmitterBufferBatch& batch)
    {
        constexpr auto host = RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        constexpr auto local = RHI_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        constexpr auto storage = RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT;

        m_rhi->createBuffer(sizeof(IndirectArgumemt), storage | RHI_BUFFER_USAGE_INDIRECT_BUFFER_BIT, host,
                            batch.m_indirect_dispatch_argument_buffer, batch.m_indirect_dispatch_argument_memory);
        constexpr RHIDeviceSize list_bytes = s_max_particles * sizeof(uvec4);
        constexpr RHIDeviceSize particle_bytes = s_max_particles * sizeof(Particle);
        m_rhi->createBuffer(list_bytes, storage, host, batch.m_dead_list_buffer, batch.m_dead_list_memory);
        m_rhi->createBuffer(list_bytes, storage, local, batch.m_alive_list_buffer, batch.m_alive_list_memory);
        m_rhi->createBuffer(list_bytes, storage, local, batch.m_alive_list_next_buffer, batch.m_alive_list_next_memory);
        m_rhi->createBuffer(particle_bytes, storage, local, batch.m_position_device_buffer, batch.m_position_device_memory);
        m_rhi->createBuffer(particle_bytes, storage, local, batch.m_position_render_buffer, batch.m_position_render_memory);

        // Upload the initial count with the first simulation. Reuse the same mapped
        // staging buffer for readback once the GPU has finished reading it.
        constexpr auto transfer = RHI_BUFFER_USAGE_TRANSFER_SRC_BIT | RHI_BUFFER_USAGE_TRANSFER_DST_BIT;
        m_rhi->createBuffer(sizeof(ParticleCounter), transfer, host, batch.m_counter_host_buffer, batch.m_counter_host_memory);
        m_rhi->createBuffer(sizeof(ParticleCounter), transfer | storage, local,
                            batch.m_counter_device_buffer, batch.m_counter_device_memory);
        m_rhi->createBuffer(sizeof(ParticleEmitterDesc), storage, host,
                            batch.m_particle_component_res_buffer, batch.m_particle_component_res_memory);
        if (!m_rhi->mapMemory(batch.m_counter_host_memory, 0, RHI_WHOLE_SIZE, 0, &batch.m_counter_mapped))
            throw std::runtime_error("map particle counter");
        if (!m_rhi->mapMemory(batch.m_particle_component_res_memory, 0, RHI_WHOLE_SIZE, 0, &batch.m_emitter_desc_mapped))
            throw std::runtime_error("map particle emitter");
    }

    void ParticlePass::resetEmitter(ParticleEmitterBufferBatch& batch, const ParticleEmitterDesc& desc)
    {
        // A previous simulation may have changed every free-list index, both
        // dispatch counts, the emission countdown and the alive-list selector.
        void* mapped = nullptr;
        if (!m_rhi->mapMemory(batch.m_indirect_dispatch_argument_memory, 0, RHI_WHOLE_SIZE, 0, &mapped))
            throw std::runtime_error("map particle dispatch arguments");
        IndirectArgumemt arguments {};
        arguments.alive_flap_bit = 1;
        std::memcpy(mapped, &arguments, sizeof(arguments));
        m_rhi->unmapMemory(batch.m_indirect_dispatch_argument_memory);

        if (!m_rhi->mapMemory(batch.m_dead_list_memory, 0, RHI_WHOLE_SIZE, 0, &mapped))
            throw std::runtime_error("map particle free list");
        auto* dead = static_cast<uvec4*>(mapped);
        for (uint32_t i = 0; i < s_max_particles; ++i)
            dead[i] = {s_max_particles - 1u - i, 0, 0, 0};
        m_rhi->unmapMemory(batch.m_dead_list_memory);

        // Emit writes positions and live indices before simulation reads them.
        const ParticleCounter counter {s_max_particles, 0, 0, 0};
        std::memcpy(batch.m_counter_mapped, &counter, sizeof(counter));
        batch.m_upload_counter = true;
        batch.m_num_particle = 0;
        std::memcpy(batch.m_emitter_desc_mapped, &desc, sizeof(desc));
    }

    void ParticlePass::processEmitters(const RenderSwapData& data)
    {
        // The previous frame finished with the simulation or empty-copy fence
        // on the shared graphics/compute queue. No batch is still in flight.
        m_emitter_tick_indices.clear();
        if (const auto& request = data.m_particle_submit_request)
        {
            for (auto id : request->m_removed)
                m_emitters.remove(id);
            const size_t allocated = m_emitters.batches.size();
            for (const auto& emitter : request->m_emitter_descs)
            {
                auto& batch = m_emitters.acquire(emitter.id);
                if (!batch.m_position_device_buffer)
                    allocateEmitterBuffers(batch);
                resetEmitter(batch, emitter.desc);
            }
            if (m_emitters.batches.size() > allocated)
            {
                allocateDescriptorSet();
                updateDescriptorSet();
                setupParticleDescriptorSet();
            }
        }

        // Commit to coherent memory before acquiring the swapchain image. An
        // aborted frame cannot lose a movement that logic already marked clean.
        if (const auto& transforms = data.m_emitter_transform_request)
            m_emitters.applyTransforms(transforms->m_transform_descs);

        if (const auto& ticks = data.m_emitter_tick_request)
        {
            auto& slots = m_emitter_tick_indices;
            for (auto id : ticks->m_emitter_indices)
            {
                size_t slot;
                if (m_emitters.find(id, slot))
                    slots.push_back(slot);
            }
            // Concurrent dispatches must never write the same batch twice.
            std::sort(slots.begin(), slots.end());
            slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
        }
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

    void ParticlePass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(init_info);

        const ParticlePassInitInfo* _init_info = static_cast<const ParticlePassInitInfo*>(init_info);
        m_particle_manager                     = _init_info->m_particle_manager;
    }

    void ParticlePass::setupDescriptorSetLayout()
    {
        m_descriptor_infos.resize(3);

        // compute descriptor sets
        {
            RHIDescriptorSetLayoutBinding particle_layout_bindings[11] = {};
            {
                RHIDescriptorSetLayoutBinding& uniform_layout_bingding = particle_layout_bindings[0];
                uniform_layout_bingding.binding                        = 0;
                uniform_layout_bingding.descriptorType                 = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                uniform_layout_bingding.descriptorCount                = 1;
                uniform_layout_bingding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& storage_position_layout_binding = particle_layout_bindings[1];
                storage_position_layout_binding.binding                        = 1;
                storage_position_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                storage_position_layout_binding.descriptorCount                = 1;
                storage_position_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& storage_counter_layout_binding = particle_layout_bindings[2];
                storage_counter_layout_binding.binding                        = 2;
                storage_counter_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                storage_counter_layout_binding.descriptorCount                = 1;
                storage_counter_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& storage_indirectargument_layout_binding = particle_layout_bindings[3];
                storage_indirectargument_layout_binding.binding                        = 3;
                storage_indirectargument_layout_binding.descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                storage_indirectargument_layout_binding.descriptorCount = 1;
                storage_indirectargument_layout_binding.stageFlags      = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& alive_list_layout_binding = particle_layout_bindings[4];
                alive_list_layout_binding.binding                        = 4;
                alive_list_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                alive_list_layout_binding.descriptorCount                = 1;
                alive_list_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& dead_list_layout_binding = particle_layout_bindings[5];
                dead_list_layout_binding.binding                        = 5;
                dead_list_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                dead_list_layout_binding.descriptorCount                = 1;
                dead_list_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& alive_list_next_layout_binding = particle_layout_bindings[6];
                alive_list_next_layout_binding.binding                        = 6;
                alive_list_next_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                alive_list_next_layout_binding.descriptorCount                = 1;
                alive_list_next_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& particle_res_layout_binding = particle_layout_bindings[7];
                particle_res_layout_binding.binding                        = 7;
                particle_res_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                particle_res_layout_binding.descriptorCount                = 1;
                particle_res_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& scene_uniformbuffer_layout_binding = particle_layout_bindings[8];
                scene_uniformbuffer_layout_binding.binding                        = 8;
                scene_uniformbuffer_layout_binding.descriptorType                 = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                scene_uniformbuffer_layout_binding.descriptorCount                = 1;
                scene_uniformbuffer_layout_binding.stageFlags                     = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& storage_render_position_layout_binding = particle_layout_bindings[9];
                storage_render_position_layout_binding.binding                        = 9;
                storage_render_position_layout_binding.descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                storage_render_position_layout_binding.descriptorCount = 1;
                storage_render_position_layout_binding.stageFlags      = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            {
                RHIDescriptorSetLayoutBinding& piccolo_texture_layout_binding = particle_layout_bindings[10];
                piccolo_texture_layout_binding.binding                        = 10;
                piccolo_texture_layout_binding.descriptorType  = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                piccolo_texture_layout_binding.descriptorCount = 1;
                piccolo_texture_layout_binding.stageFlags      = RHI_SHADER_STAGE_COMPUTE_BIT;
            }

            RHIDescriptorSetLayoutCreateInfo particle_descriptor_layout_create_info;
            particle_descriptor_layout_create_info.sType = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            particle_descriptor_layout_create_info.pNext = NULL;
            particle_descriptor_layout_create_info.flags = 0;
            particle_descriptor_layout_create_info.bindingCount =
                sizeof(particle_layout_bindings) / sizeof(particle_layout_bindings[0]);
            particle_descriptor_layout_create_info.pBindings = particle_layout_bindings;

            if (RHI_SUCCESS !=
                m_rhi->createDescriptorSetLayout(&particle_descriptor_layout_create_info, m_descriptor_infos[0].layout))
            {
                throw std::runtime_error("setup particle compute Descriptor done");
            }
            LOG_INFO("setup particle compute Descriptor done");
        }
        // scene depth and normal binding
        {
            RHIDescriptorSetLayoutBinding scene_global_layout_bindings[2] = {};

            RHIDescriptorSetLayoutBinding& gbuffer_normal_global_layout_input_attachment_binding =
                scene_global_layout_bindings[0];
            gbuffer_normal_global_layout_input_attachment_binding.binding         = 0;
            gbuffer_normal_global_layout_input_attachment_binding.descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            gbuffer_normal_global_layout_input_attachment_binding.descriptorCount = 1;
            gbuffer_normal_global_layout_input_attachment_binding.stageFlags      = RHI_SHADER_STAGE_COMPUTE_BIT;

            RHIDescriptorSetLayoutBinding& gbuffer_depth_global_layout_input_attachment_binding =
                scene_global_layout_bindings[1];
            gbuffer_depth_global_layout_input_attachment_binding.binding = 1;
            gbuffer_depth_global_layout_input_attachment_binding.descriptorType =
                RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            gbuffer_depth_global_layout_input_attachment_binding.descriptorCount = 1;
            gbuffer_depth_global_layout_input_attachment_binding.stageFlags      = RHI_SHADER_STAGE_COMPUTE_BIT;

            RHIDescriptorSetLayoutCreateInfo gbuffer_lighting_global_layout_create_info;
            gbuffer_lighting_global_layout_create_info.sType = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            gbuffer_lighting_global_layout_create_info.pNext = NULL;
            gbuffer_lighting_global_layout_create_info.flags = 0;
            gbuffer_lighting_global_layout_create_info.bindingCount =
                sizeof(scene_global_layout_bindings) / sizeof(scene_global_layout_bindings[0]);
            gbuffer_lighting_global_layout_create_info.pBindings = scene_global_layout_bindings;

            if (RHI_SUCCESS != m_rhi->createDescriptorSetLayout(&gbuffer_lighting_global_layout_create_info,
                                                                m_descriptor_infos[1].layout))
                throw std::runtime_error("create scene normal and depth global layout");
        }

        {
            RHIDescriptorSetLayoutBinding particlebillboard_global_layout_bindings[3];

            RHIDescriptorSetLayoutBinding& particlebillboard_global_layout_perframe_storage_buffer_binding =
                particlebillboard_global_layout_bindings[0];
            particlebillboard_global_layout_perframe_storage_buffer_binding.binding = 0;
            particlebillboard_global_layout_perframe_storage_buffer_binding.descriptorType =
                RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            particlebillboard_global_layout_perframe_storage_buffer_binding.descriptorCount = 1;
            particlebillboard_global_layout_perframe_storage_buffer_binding.stageFlags = RHI_SHADER_STAGE_VERTEX_BIT;
            particlebillboard_global_layout_perframe_storage_buffer_binding.pImmutableSamplers = NULL;

            RHIDescriptorSetLayoutBinding& particlebillboard_global_layout_perdrawcall_storage_buffer_binding =
                particlebillboard_global_layout_bindings[1];
            particlebillboard_global_layout_perdrawcall_storage_buffer_binding.binding = 1;
            particlebillboard_global_layout_perdrawcall_storage_buffer_binding.descriptorType =
                RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            particlebillboard_global_layout_perdrawcall_storage_buffer_binding.descriptorCount = 1;
            particlebillboard_global_layout_perdrawcall_storage_buffer_binding.stageFlags = RHI_SHADER_STAGE_VERTEX_BIT;
            particlebillboard_global_layout_perdrawcall_storage_buffer_binding.pImmutableSamplers = NULL;

            RHIDescriptorSetLayoutBinding& particlebillboard_global_layout_texture_binding =
                particlebillboard_global_layout_bindings[2];
            particlebillboard_global_layout_texture_binding.binding        = 2;
            particlebillboard_global_layout_texture_binding.descriptorType = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            particlebillboard_global_layout_texture_binding.descriptorCount    = 1;
            particlebillboard_global_layout_texture_binding.stageFlags         = RHI_SHADER_STAGE_FRAGMENT_BIT;
            particlebillboard_global_layout_texture_binding.pImmutableSamplers = NULL;

            RHIDescriptorSetLayoutCreateInfo particlebillboard_global_layout_create_info;
            particlebillboard_global_layout_create_info.sType = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            particlebillboard_global_layout_create_info.pNext = NULL;
            particlebillboard_global_layout_create_info.flags = 0;
            particlebillboard_global_layout_create_info.bindingCount = 3;
            particlebillboard_global_layout_create_info.pBindings    = particlebillboard_global_layout_bindings;

            if (RHI_SUCCESS != m_rhi->createDescriptorSetLayout(&particlebillboard_global_layout_create_info,
                                                                m_descriptor_infos[2].layout))
            {
                throw std::runtime_error("create particle billboard global layout");
            }
        }
    }

    void ParticlePass::setupPipelines()
    {
        m_render_pipelines.resize(2);

        // compute pipeline
        {
            RHIDescriptorSetLayout*     descriptorset_layouts[2] = {m_descriptor_infos[0].layout,
                                                                    m_descriptor_infos[1].layout};
            RHIPipelineLayoutCreateInfo pipeline_layout_create_info {};
            pipeline_layout_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            pipeline_layout_create_info.setLayoutCount =
                sizeof(descriptorset_layouts) / sizeof(descriptorset_layouts[0]);
            pipeline_layout_create_info.pSetLayouts = descriptorset_layouts;

            if (m_rhi->createPipelineLayout(&pipeline_layout_create_info, m_render_pipelines[0].layout) != RHI_SUCCESS)
                throw std::runtime_error("create compute pass pipe layout");
            LOG_INFO("compute pipe layout done");
        }
        /*
        VkPipelineCache           pipelineCache;
        VkPipelineCacheCreateInfo pipelineCacheCreateInfo = {};
        pipelineCacheCreateInfo.sType                     = RHI_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
        if (RHI_SUCCESS != vkCreatePipelineCache(m_vulkan_rhi->m_device, &pipelineCacheCreateInfo, nullptr,
        &pipelineCache))
        {
            throw std::runtime_error("create particle cache");
        }*/

        struct SpecializationData
        {
            uint32_t BUFFER_ELEMENT_COUNT = 32;
        } specializationData;

        VkSpecializationMapEntry specializationMapEntry {};
        specializationMapEntry.constantID = 0;
        specializationMapEntry.offset     = 0;
        specializationMapEntry.size       = sizeof(uint32_t);

        VkSpecializationInfo specializationInfo {};
        specializationInfo.mapEntryCount = 1;
        specializationInfo.pMapEntries   = &specializationMapEntry;
        specializationInfo.dataSize      = sizeof(specializationData);
        specializationInfo.pData         = &specializationData;

        RHIComputePipelineCreateInfo computePipelineCreateInfo {};

        computePipelineCreateInfo.sType  = RHI_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        computePipelineCreateInfo.layout = m_render_pipelines[0].layout;
        computePipelineCreateInfo.flags  = 0;

        RHIPipelineShaderStageCreateInfo shaderStage = {};
        shaderStage.sType                            = RHI_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        shaderStage.stage                            = RHI_SHADER_STAGE_COMPUTE_BIT;
        shaderStage.pName                            = "main";

        {
            shaderStage.module              = m_rhi->createShaderModule(PARTICLE_KICKOFF_COMP);
            shaderStage.pSpecializationInfo = nullptr;
            assert(shaderStage.module != RHI_NULL_HANDLE);

            computePipelineCreateInfo.pStages = &shaderStage;
            if (RHI_SUCCESS != m_rhi->createComputePipelines(
                                   /*pipelineCache*/ nullptr, 1, &computePipelineCreateInfo, m_kickoff_pipeline))
            {
                throw std::runtime_error("create particle kickoff pipe");
            }
        }

        {
            shaderStage.module              = m_rhi->createShaderModule(PARTICLE_EMIT_COMP);
            shaderStage.pSpecializationInfo = nullptr;
            assert(shaderStage.module != RHI_NULL_HANDLE);

            computePipelineCreateInfo.pStages = &shaderStage;
            if (RHI_SUCCESS != m_rhi->createComputePipelines(
                                   /*pipelineCache*/ nullptr, 1, &computePipelineCreateInfo, m_emit_pipeline))
            {
                throw std::runtime_error("create particle emit pipe");
            }
        }

        {
            shaderStage.module              = m_rhi->createShaderModule(PARTICLE_SIMULATE_COMP);
            shaderStage.pSpecializationInfo = nullptr;
            assert(shaderStage.module != RHI_NULL_HANDLE);

            computePipelineCreateInfo.pStages = &shaderStage;

            if (RHI_SUCCESS != m_rhi->createComputePipelines(
                                   /*pipelineCache*/ nullptr, 1, &computePipelineCreateInfo, m_simulate_pipeline))
            {
                throw std::runtime_error("create particle simulate pipe");
            }
        }

        // particle billboard
        {
            RHIDescriptorSetLayout*     descriptorset_layouts[1] = {m_descriptor_infos[2].layout};
            RHIPipelineLayoutCreateInfo pipeline_layout_create_info {};
            pipeline_layout_create_info.sType          = RHI_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            pipeline_layout_create_info.setLayoutCount = 1;
            pipeline_layout_create_info.pSetLayouts    = descriptorset_layouts;

            if (m_rhi->createPipelineLayout(&pipeline_layout_create_info, m_render_pipelines[1].layout) != RHI_SUCCESS)
            {
                throw std::runtime_error("create particle billboard pipeline layout");
            }

            RHIShader* vert_shader_module = m_rhi->createShaderModule(PARTICLEBILLBOARD_VERT);
            RHIShader* frag_shader_module = m_rhi->createShaderModule(PARTICLEBILLBOARD_FRAG);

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

            RHIPipelineVertexInputStateCreateInfo vertex_input_state_create_info {};
            vertex_input_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            vertex_input_state_create_info.vertexBindingDescriptionCount   = 0;
            vertex_input_state_create_info.pVertexBindingDescriptions      = NULL;
            vertex_input_state_create_info.vertexAttributeDescriptionCount = 0;
            vertex_input_state_create_info.pVertexAttributeDescriptions    = NULL;

            RHIPipelineInputAssemblyStateCreateInfo input_assembly_create_info {};
            input_assembly_create_info.sType    = RHI_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            input_assembly_create_info.topology = RHI_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            // Metal requires restart on strips. This non-indexed draw has no restart indices.
            input_assembly_create_info.primitiveRestartEnable = RHI_TRUE;

            RHIPipelineViewportStateCreateInfo viewport_state_create_info {};
            viewport_state_create_info.sType         = RHI_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewport_state_create_info.viewportCount = 1;
            viewport_state_create_info.pViewports    = m_rhi->getSwapchainInfo().viewport;
            viewport_state_create_info.scissorCount  = 1;
            viewport_state_create_info.pScissors     = m_rhi->getSwapchainInfo().scissor;

            RHIPipelineRasterizationStateCreateInfo rasterization_state_create_info {};
            rasterization_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterization_state_create_info.depthClampEnable        = RHI_FALSE;
            rasterization_state_create_info.rasterizerDiscardEnable = RHI_FALSE;
            rasterization_state_create_info.polygonMode             = RHI_POLYGON_MODE_FILL;
            rasterization_state_create_info.lineWidth               = 1.0f;
            rasterization_state_create_info.cullMode                = RHI_CULL_MODE_NONE;
            rasterization_state_create_info.frontFace               = RHI_FRONT_FACE_CLOCKWISE;
            rasterization_state_create_info.depthBiasEnable         = RHI_FALSE;
            rasterization_state_create_info.depthBiasConstantFactor = 0.0f;
            rasterization_state_create_info.depthBiasClamp          = 0.0f;
            rasterization_state_create_info.depthBiasSlopeFactor    = 0.0f;

            RHIPipelineMultisampleStateCreateInfo multisample_state_create_info {};
            multisample_state_create_info.sType = RHI_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            multisample_state_create_info.sampleShadingEnable  = RHI_FALSE;
            multisample_state_create_info.rasterizationSamples = RHI_SAMPLE_COUNT_1_BIT;

            RHIPipelineColorBlendAttachmentState color_blend_attachments[1] = {};
            color_blend_attachments[0].colorWriteMask = RHI_COLOR_COMPONENT_R_BIT | RHI_COLOR_COMPONENT_G_BIT |
                                                        RHI_COLOR_COMPONENT_B_BIT | RHI_COLOR_COMPONENT_A_BIT;
            color_blend_attachments[0].blendEnable         = RHI_TRUE;
            color_blend_attachments[0].srcColorBlendFactor = RHI_BLEND_FACTOR_ONE;
            color_blend_attachments[0].dstColorBlendFactor = RHI_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            color_blend_attachments[0].colorBlendOp        = RHI_BLEND_OP_ADD;
            color_blend_attachments[0].srcAlphaBlendFactor = RHI_BLEND_FACTOR_ONE;
            color_blend_attachments[0].dstAlphaBlendFactor = RHI_BLEND_FACTOR_ZERO;
            color_blend_attachments[0].alphaBlendOp        = RHI_BLEND_OP_ADD;

            RHIPipelineColorBlendStateCreateInfo color_blend_state_create_info = {};
            color_blend_state_create_info.sType         = RHI_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            color_blend_state_create_info.logicOpEnable = RHI_FALSE;
            color_blend_state_create_info.logicOp       = RHI_LOGIC_OP_COPY;
            color_blend_state_create_info.attachmentCount =
                sizeof(color_blend_attachments) / sizeof(color_blend_attachments[0]);
            color_blend_state_create_info.pAttachments      = &color_blend_attachments[0];
            color_blend_state_create_info.blendConstants[0] = 0.0f;
            color_blend_state_create_info.blendConstants[1] = 0.0f;
            color_blend_state_create_info.blendConstants[2] = 0.0f;
            color_blend_state_create_info.blendConstants[3] = 0.0f;

            RHIPipelineDepthStencilStateCreateInfo depth_stencil_create_info {};
            depth_stencil_create_info.sType            = RHI_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depth_stencil_create_info.depthTestEnable  = RHI_TRUE;
            depth_stencil_create_info.depthWriteEnable = RHI_FALSE;
            depth_stencil_create_info.depthCompareOp   = RHI_COMPARE_OP_LESS;
            depth_stencil_create_info.depthBoundsTestEnable = RHI_FALSE;
            depth_stencil_create_info.stencilTestEnable     = RHI_FALSE;

            RHIDynamicState dynamic_states[] = {RHI_DYNAMIC_STATE_VIEWPORT, RHI_DYNAMIC_STATE_SCISSOR};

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
            pipelineInfo.layout              = m_render_pipelines[1].layout;
            pipelineInfo.renderPass          = m_render_pass;
            pipelineInfo.subpass             = m_subpass;
            pipelineInfo.basePipelineHandle  = RHI_NULL_HANDLE;
            pipelineInfo.pDynamicState       = &dynamic_state_create_info;

            if (m_rhi->createGraphicsPipelines(RHI_NULL_HANDLE, 1, &pipelineInfo, m_render_pipelines[1].pipeline) !=
                RHI_SUCCESS)
            {
                throw std::runtime_error("create particle billboard graphics pipeline");
            }

            m_rhi->destroyShaderModule(vert_shader_module);
            m_rhi->destroyShaderModule(frag_shader_module);
        }
    }

    void ParticlePass::allocateDescriptorSet()
    {
        if (m_emitters.batches.empty())
            return;

        // The descriptor pool reserves one storage image. Every emitter shares the
        // same collision images, including after the swapchain changes size.
        RHIDescriptorSetAllocateInfo info {};
        info.sType              = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        info.descriptorPool     = m_rhi->getDescriptorPoor();
        info.descriptorSetCount = 1;
        const size_t required = 3 * m_emitters.batches.size();
        if (required > m_descriptor_infos.size())
            m_descriptor_infos.resize(required);

        info.pSetLayouts = &m_descriptor_infos[1].layout;
        auto& images = m_descriptor_infos[1].descriptor_set;
        if (!images && !m_rhi->allocateDescriptorSets(&info, images))
            throw std::runtime_error("allocate particle collision descriptor set");

        info.pSetLayouts = &m_descriptor_infos[0].layout;
        for (size_t eid = 0; eid < m_emitters.batches.size(); ++eid)
        {
            auto& compute = m_descriptor_infos[eid * 3].descriptor_set;
            if (!compute && !m_rhi->allocateDescriptorSets(&info, compute))
                throw std::runtime_error("allocate compute descriptor set");
        }
    }

    void ParticlePass::updateDescriptorSet()
    {
        for (size_t eid = 0; eid < m_emitters.batches.size(); ++eid)
        {
            // compute part
            {
                std::vector<RHIWriteDescriptorSet> computeWriteDescriptorSets {
                    {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}};

                RHIDescriptorBufferInfo uniformbufferDescriptor = {m_compute_uniform_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[0];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                    descriptorset.dstBinding             = 0;
                    descriptorset.pBufferInfo            = &uniformbufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo positionBufferDescriptor = {
                    m_emitters.batches[eid].m_position_device_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[1];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 1;
                    descriptorset.pBufferInfo            = &positionBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo counterBufferDescriptor = {
                    m_emitters.batches[eid].m_counter_device_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[2];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 2;
                    descriptorset.pBufferInfo            = &counterBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo indirectArgumentBufferDescriptor = {
                    m_emitters.batches[eid].m_indirect_dispatch_argument_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[3];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 3;
                    descriptorset.pBufferInfo            = &indirectArgumentBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo aliveListBufferDescriptor = {
                    m_emitters.batches[eid].m_alive_list_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[4];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 4;
                    descriptorset.pBufferInfo            = &aliveListBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo deadListBufferDescriptor = {
                    m_emitters.batches[eid].m_dead_list_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[5];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 5;
                    descriptorset.pBufferInfo            = &deadListBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo aliveListNextBufferDescriptor = {
                    m_emitters.batches[eid].m_alive_list_next_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[6];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 6;
                    descriptorset.pBufferInfo            = &aliveListNextBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo particleComponentResBufferDescriptor = {
                    m_emitters.batches[eid].m_particle_component_res_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[7];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 7;
                    descriptorset.pBufferInfo            = &particleComponentResBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo particleSceneUniformBufferDescriptor = {
                    m_scene_uniform_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[8];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                    descriptorset.dstBinding             = 8;
                    descriptorset.pBufferInfo            = &particleSceneUniformBufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorBufferInfo positionRenderbufferDescriptor = {
                    m_emitters.batches[eid].m_position_render_buffer, 0, RHI_WHOLE_SIZE};
                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[9];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    descriptorset.dstBinding             = 9;
                    descriptorset.pBufferInfo            = &positionRenderbufferDescriptor;
                    descriptorset.descriptorCount        = 1;
                }

                RHIDescriptorImageInfo piccolo_texture_image_info = {};
                piccolo_texture_image_info.sampler                = m_rhi->getOrCreateDefaultSampler(Default_Sampler_Linear);
                piccolo_texture_image_info.imageView              = m_piccolo_logo_texture_image_view;
                piccolo_texture_image_info.imageLayout            = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

                {
                    RHIWriteDescriptorSet& descriptorset = computeWriteDescriptorSets[10];
                    descriptorset.sType                  = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                    descriptorset.dstSet                 = m_descriptor_infos[eid * 3].descriptor_set;
                    descriptorset.descriptorType         = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                    descriptorset.dstBinding             = 10;
                    descriptorset.pImageInfo             = &piccolo_texture_image_info;
                    descriptorset.descriptorCount        = 1;
                }

                m_rhi->updateDescriptorSets(static_cast<uint32_t>(computeWriteDescriptorSets.size()),
                                            computeWriteDescriptorSets.data(),
                                            0,
                                            NULL);
            }
        }

        if (m_emitters.batches.empty())
            return;
        RHIDescriptorImageInfo images[] = {
            {nullptr, m_src_normal_image_view, RHI_IMAGE_LAYOUT_GENERAL},
            {m_rhi->getOrCreateDefaultSampler(Default_Sampler_Nearest), m_src_depth_image_view,
             RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
        RHIWriteDescriptorSet writes[2] {};
        for (uint32_t i = 0; i < 2; ++i)
        {
            writes[i].sType           = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet          = m_descriptor_infos[1].descriptor_set;
            writes[i].dstBinding      = i;
            writes[i].descriptorType  = i == 0 ? RHI_DESCRIPTOR_TYPE_STORAGE_IMAGE :
                                                 RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            writes[i].descriptorCount = 1;
            writes[i].pImageInfo      = &images[i];
        }
        m_rhi->updateDescriptorSets(2, writes, 0, nullptr);
    }

    void ParticlePass::simulate()
    {
        if (!needsSimulation())
            return;

        auto* commands = m_compute_command_buffer;
        RHICommandBufferBeginInfo begin_info {};
        begin_info.sType = RHI_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        begin_info.flags = RHI_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        if (!m_rhi->beginCommandBuffer(commands, &begin_info))
            throw std::runtime_error("begin particle simulation");

        const auto barrier = [&](RHIPipelineStageFlags src, RHIPipelineStageFlags dst,
                                 RHIAccessFlags writes, RHIAccessFlags reads) {
            RHIMemoryBarrier memory {};
            memory.sType         = RHI_STRUCTURE_TYPE_MEMORY_BARRIER;
            memory.srcAccessMask = writes;
            memory.dstAccessMask = reads;
            m_rhi->cmdPipelineBarrier(commands, src, dst, 0, 1, &memory, 0, nullptr, 0, nullptr);
        };
        constexpr auto compute = RHI_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
        constexpr auto transfer = RHI_PIPELINE_STAGE_TRANSFER_BIT;
        constexpr auto shader_access = RHI_ACCESS_SHADER_READ_BIT | RHI_ACCESS_SHADER_WRITE_BIT;

        RHIBufferCopy counter_copy {0, 0, sizeof(ParticleCounter)};
        bool uploaded = false;
        for (const auto id : m_emitter_tick_indices)
        {
            auto& batch = m_emitters.batches[id];
            if (batch.m_upload_counter)
            {
                m_rhi->cmdCopyBuffer(commands, batch.m_counter_host_buffer, batch.m_counter_device_buffer, 1, &counter_copy);
                batch.m_upload_counter = false;
                uploaded = true;
            }
        }
        if (uploaded)
            barrier(transfer, compute, RHI_ACCESS_TRANSFER_WRITE_BIT, shader_access);

        // Each emitter has its own buffers. Dispatch all emitters for each stage,
        // then publish that stage's writes once for the entire batch.
        const auto dispatch = [&](const char* label, RHIPipeline* pipeline, bool indirect, RHIDeviceSize offset) {
            float color[4] = {1.f, 1.f, 1.f, 1.f};
            m_rhi->pushEvent(commands, label, color);
            m_rhi->cmdBindPipelinePFN(commands, RHI_PIPELINE_BIND_POINT_COMPUTE, pipeline);
            for (const auto id : m_emitter_tick_indices)
            {
                const RHIDescriptorSet* sets[] = {m_descriptor_infos[id * 3].descriptor_set,
                                                  m_descriptor_infos[1].descriptor_set};
                m_rhi->cmdBindDescriptorSetsPFN(commands, RHI_PIPELINE_BIND_POINT_COMPUTE,
                                                m_render_pipelines[0].layout, 0, 2, sets, 0, nullptr);
                if (indirect)
                    m_rhi->cmdDispatchIndirect(commands, m_emitters.batches[id].m_indirect_dispatch_argument_buffer,
                                               offset);
                else
                    m_rhi->cmdDispatch(commands, 1, 1, 1);
            }
            m_rhi->popEvent(commands);
        };
        dispatch("Particle Kickoff", m_kickoff_pipeline, false, 0);
        barrier(compute, compute | RHI_PIPELINE_STAGE_DRAW_INDIRECT_BIT, RHI_ACCESS_SHADER_WRITE_BIT,
                shader_access | RHI_ACCESS_INDIRECT_COMMAND_READ_BIT);
        dispatch("Particle Emit", m_emit_pipeline, true, s_argument_offset_emit);
        barrier(compute, compute, RHI_ACCESS_SHADER_WRITE_BIT, shader_access);
        dispatch("Particle Simulate", m_simulate_pipeline, true, s_argument_offset_simulate);

        // Counter readback, the next billboard draw and the next tick all consume these writes.
        barrier(compute, transfer | RHI_PIPELINE_STAGE_VERTEX_SHADER_BIT | compute, RHI_ACCESS_SHADER_WRITE_BIT,
                RHI_ACCESS_TRANSFER_READ_BIT | shader_access);
        for (const auto id : m_emitter_tick_indices)
        {
            const auto& batch = m_emitters.batches[id];
            m_rhi->cmdCopyBuffer(commands, batch.m_counter_device_buffer, batch.m_counter_host_buffer, 1, &counter_copy);
        }
        barrier(transfer, RHI_PIPELINE_STAGE_HOST_BIT, RHI_ACCESS_TRANSFER_WRITE_BIT, RHI_ACCESS_HOST_READ_BIT);
        if (!m_rhi->endCommandBuffer(commands))
            throw std::runtime_error("end particle simulation");

        RHISubmitInfo submit {};
        submit.sType              = RHI_STRUCTURE_TYPE_SUBMIT_INFO;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers    = &commands;
        if (!m_rhi->resetFencesPFN(1, &m_fence) ||
            !m_rhi->queueSubmit(m_rhi->getComputeQueue(), 1, &submit, m_fence) ||
            !m_rhi->waitForFencesPFN(1, &m_fence, RHI_TRUE, UINT64_MAX))
            throw std::runtime_error("synchronize particle simulation and counter readback");

        for (const auto id : m_emitter_tick_indices)
        {
            auto& batch = m_emitters.batches[id];
            ParticleCounter counter {};
            std::memcpy(&counter, batch.m_counter_mapped, sizeof(counter));
            if constexpr (s_verbose_particle_alive_info)
                LOG_INFO("{} {} {} {}", counter.dead_count, counter.alive_count,
                         counter.alive_count_after_sim, counter.emit_count);
            batch.m_num_particle = counter.alive_count_after_sim;
        }
        m_emitter_tick_indices.clear();
    }

    void ParticlePass::prepareUniformBuffer()
    {
        RHIDeviceMemory* d_mem;
        m_rhi->createBuffer(sizeof(m_particle_collision_perframe_storage_buffer_object),
                            RHI_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                            RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                            m_scene_uniform_buffer,
                            d_mem);

        if (RHI_SUCCESS != m_rhi->mapMemory(d_mem, 0, RHI_WHOLE_SIZE, 0, &m_scene_uniform_buffer_mapped))
        {
            throw std::runtime_error("map billboard uniform buffer");
        }
        RHIDeviceMemory* d_uniformdmemory;

        m_rhi->createBufferAndInitialize(RHI_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                         RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                         m_compute_uniform_buffer,
                                         d_uniformdmemory,
                                         sizeof(m_ubo));

        if (RHI_SUCCESS != m_rhi->mapMemory(d_uniformdmemory, 0, RHI_WHOLE_SIZE, 0, &m_particle_compute_buffer_mapped))
        {
            throw std::runtime_error("map buffer");
        }

        const GlobalParticleRes& global_res = m_particle_manager->getGlobalParticleRes();

        m_ubo.emit_gap  = static_cast<float>(global_res.m_emit_gap);
        m_ubo.time_step = global_res.m_time_step;
        m_ubo.max_life  = global_res.m_max_life;
        m_ubo.gravity   = global_res.m_gravity;
        std::random_device r;
        std::seed_seq      seed {r()};
        m_random_engine.seed(seed);
        float rnd0        = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        float rnd1        = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        float rnd2        = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        m_ubo.pack        = Vector4 {rnd0, static_cast<float>(m_rhi->getCurrentFrameIndex()), rnd1, rnd2};
        m_ubo.xemit_count = std::clamp(global_res.m_emit_count, 0, s_max_particles);

        m_viewport_params = *m_rhi->getSwapchainInfo().viewport;
        m_ubo.viewport.x  = m_viewport_params.x;
        m_ubo.viewport.y  = m_viewport_params.y;
        m_ubo.viewport.z  = m_viewport_params.width;
        m_ubo.viewport.w  = m_viewport_params.height;
        m_ubo.extent.x    = m_rhi->getSwapchainInfo().scissor->extent.width;
        m_ubo.extent.y    = m_rhi->getSwapchainInfo().scissor->extent.height;

        memcpy(m_particle_compute_buffer_mapped, &m_ubo, sizeof(m_ubo));

        {
            RHIDeviceMemory* d_mem;
            m_rhi->createBuffer(sizeof(m_particlebillboard_perframe_storage_buffer_object),
                                RHI_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                m_particle_billboard_uniform_buffer,
                                d_mem);

            if (RHI_SUCCESS !=
                m_rhi->mapMemory(d_mem, 0, RHI_WHOLE_SIZE, 0, &m_particle_billboard_uniform_buffer_mapped))
            {
                throw std::runtime_error("map billboard uniform buffer");
            }
        }
    }

    void ParticleEmitterPool::applyTransforms(const std::vector<ParticleEmitterTransformDesc>& transforms)
    {
        for (const auto& transform : transforms)
        {
            size_t slot;
            if (!find(transform.m_id, slot))
                continue;
            auto* mapped = static_cast<std::byte*>(batches[slot].m_emitter_desc_mapped);
            std::memcpy(mapped + offsetof(ParticleEmitterDesc, m_position), &transform.m_position, sizeof(transform.m_position));
            std::memcpy(mapped + offsetof(ParticleEmitterDesc, m_rotation), &transform.m_rotation, sizeof(transform.m_rotation));
        }
    }

    void ParticlePass::updateUniformBuffer()
    {
        std::random_device r;
        std::seed_seq      seed {r()};
        m_random_engine.seed(seed);
        float rnd0 = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        float rnd1 = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        float rnd2 = m_random_engine.uniformDistribution<float>(0, 1000) * 0.001f;
        m_ubo.pack = Vector4 {rnd0, rnd1, rnd2, static_cast<float>(m_rhi->getCurrentFrameIndex())};

        m_ubo.viewport.x = m_rhi->getSwapchainInfo().viewport->x;
        m_ubo.viewport.y = m_rhi->getSwapchainInfo().viewport->y;
        m_ubo.viewport.z = m_rhi->getSwapchainInfo().viewport->width;
        m_ubo.viewport.w = m_rhi->getSwapchainInfo().viewport->height;
        m_ubo.extent.x   = m_rhi->getSwapchainInfo().scissor->extent.width;
        m_ubo.extent.y   = m_rhi->getSwapchainInfo().scissor->extent.height;

        m_ubo.extent.z = g_runtime_global_context.m_render_system->getRenderCamera()->m_znear;
        m_ubo.extent.w = g_runtime_global_context.m_render_system->getRenderCamera()->m_zfar;
        memcpy(m_particle_compute_buffer_mapped, &m_ubo, sizeof(m_ubo));
    }

    void ParticlePass::preparePassData(std::shared_ptr<RenderResourceBase> render_resource)
    {
        const RenderResource* vulkan_resource = static_cast<const RenderResource*>(render_resource.get());
        if (vulkan_resource)
        {
            m_particle_collision_perframe_storage_buffer_object =
                vulkan_resource->m_particle_collision_perframe_storage_buffer_object;
            memcpy(m_scene_uniform_buffer_mapped,
                   &m_particle_collision_perframe_storage_buffer_object,
                   sizeof(ParticleCollisionPerframeStorageBufferObject));

            m_particlebillboard_perframe_storage_buffer_object =
                vulkan_resource->m_particlebillboard_perframe_storage_buffer_object;
            memcpy(m_particle_billboard_uniform_buffer_mapped,
                   &m_particlebillboard_perframe_storage_buffer_object,
                   sizeof(m_particlebillboard_perframe_storage_buffer_object));

            m_viewport_params = *m_rhi->getSwapchainInfo().viewport;
            updateUniformBuffer();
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
