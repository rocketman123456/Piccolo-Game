#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/core/base/macro.h"

#include <cstring>
#include <stdexcept>

namespace Piccolo
{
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
} // namespace Piccolo
