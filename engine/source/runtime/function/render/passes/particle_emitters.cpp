#include "runtime/function/render/passes/particle_pass.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <stdexcept>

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
                setupEmitterDescriptors(allocated);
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
} // namespace Piccolo
