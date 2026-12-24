#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/function/render/passes/pass_descriptors.h"

namespace Piccolo
{
    namespace
    {
        constexpr auto compute = RHI_SHADER_STAGE_COMPUTE_BIT;
        constexpr auto uniform = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        constexpr auto storage = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        constexpr auto sampled = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        constexpr RHIDescriptorSetLayoutBinding compute_bindings[] = {
            {0, uniform, 1, compute}, {1, storage, 1, compute}, {2, storage, 1, compute},
            {3, storage, 1, compute}, {4, storage, 1, compute}, {5, storage, 1, compute},
            {6, storage, 1, compute}, {7, storage, 1, compute}, {8, uniform, 1, compute},
            {9, storage, 1, compute}, {10, sampled, 1, compute}};
        constexpr RHIDescriptorSetLayoutBinding collision_bindings[] = {
            {0, RHI_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, compute}, {1, sampled, 1, compute}};
        constexpr RHIDescriptorSetLayoutBinding billboard_bindings[] = {
            {0, uniform, 1, RHI_SHADER_STAGE_VERTEX_BIT}, {1, storage, 1, RHI_SHADER_STAGE_VERTEX_BIT},
            {2, sampled, 1, RHI_SHADER_STAGE_FRAGMENT_BIT}};
    } // namespace

    void ParticlePass::setupDescriptorSetLayout()
    {
        using PassDescriptors::createLayout;
        m_descriptor_infos.resize(3);
        createLayout(*m_rhi, m_descriptor_infos[0].layout, compute_bindings, "create particle compute layout");
        createLayout(*m_rhi, m_descriptor_infos[1].layout, collision_bindings, "create scene normal and depth global layout");
        createLayout(*m_rhi, m_descriptor_infos[2].layout, billboard_bindings, "create particle billboard global layout");
    }

    void ParticlePass::updateCollisionDescriptors()
    {
        // One storage image is reserved in the pool. All emitters share this set.
        if (m_emitters.batches.empty())
            return;
        auto& set = m_descriptor_infos[1];
        if (!set.descriptor_set)
            PassDescriptors::allocate(*m_rhi, set.layout, set.descriptor_set, "allocate particle collision descriptor set");
        std::array<RHIDescriptorBufferInfo, 0> buffers {};
        std::array<RHIDescriptorImageInfo, 2> images {{
            {nullptr, m_src_normal_image_view, RHI_IMAGE_LAYOUT_GENERAL},
            {m_rhi->getOrCreateDefaultSampler(Default_Sampler_Nearest), m_src_depth_image_view,
             RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
        PassDescriptors::update(*m_rhi, set.descriptor_set, collision_bindings, buffers, images);
    }

    void ParticlePass::setupEmitterDescriptors(size_t first)
    {
        const auto& batches = m_emitters.batches;
        if (m_descriptor_infos.size() < 3 * batches.size())
            m_descriptor_infos.resize(3 * batches.size());
        if (first == 0)
            updateCollisionDescriptors();

        auto* sampler = m_rhi->getOrCreateDefaultSampler(Default_Sampler_Linear);
        constexpr auto read = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        std::array<RHIDescriptorImageInfo, 1> logo {{{sampler, m_piccolo_logo_texture_image_view, read}}};
        std::array<RHIDescriptorImageInfo, 1> texture {{{sampler, m_particle_billboard_texture_image_view, read}}};
        // Existing slots retain their buffers. Slots reclaimed after a level reload
        // can reuse their sets but must be rebound to the newly allocated buffers.
        for (size_t i = first; i < batches.size(); ++i)
        {
            auto& simulation = m_descriptor_infos[i * 3].descriptor_set;
            auto& billboard  = m_descriptor_infos[i * 3 + 2].descriptor_set;
            if (!simulation)
                PassDescriptors::allocate(*m_rhi, m_descriptor_infos[0].layout, simulation, "allocate compute descriptor set");
            if (!billboard)
                PassDescriptors::allocate(*m_rhi, m_descriptor_infos[2].layout, billboard,
                                          "allocate particle billboard global descriptor set");

            const auto& batch = batches[i];
            std::array<RHIDescriptorBufferInfo, 10> buffers {{
                {m_compute_uniform_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_position_device_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_counter_device_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_indirect_dispatch_argument_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_alive_list_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_dead_list_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_alive_list_next_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_particle_component_res_buffer, 0, RHI_WHOLE_SIZE},
                {m_scene_uniform_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_position_render_buffer, 0, RHI_WHOLE_SIZE}}};
            PassDescriptors::update(*m_rhi, simulation, compute_bindings, buffers, logo);
            std::array<RHIDescriptorBufferInfo, 2> draw_buffers {{
                {m_particle_billboard_uniform_buffer, 0, RHI_WHOLE_SIZE},
                {batch.m_position_render_buffer, 0, RHI_WHOLE_SIZE}}};
            PassDescriptors::update(*m_rhi, billboard, billboard_bindings, draw_buffers, texture);
        }
    }
} // namespace Piccolo
