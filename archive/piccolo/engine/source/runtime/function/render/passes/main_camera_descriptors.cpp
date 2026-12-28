#include "runtime/function/render/passes/main_camera_pass.h"
#include "runtime/function/render/passes/pass_descriptors.h"

#include <cassert>

namespace Piccolo
{
    namespace
    {
        constexpr auto vertex   = RHI_SHADER_STAGE_VERTEX_BIT;
        constexpr auto fragment = RHI_SHADER_STAGE_FRAGMENT_BIT;
        constexpr auto dynamic  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;
        constexpr auto sampled  = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;

        constexpr RHIDescriptorSetLayoutBinding mesh_bindings[] = {
            {0, RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, vertex}};
        constexpr RHIDescriptorSetLayoutBinding global_bindings[] = {
            {0, dynamic, 1, vertex | fragment}, {1, dynamic, 1, vertex}, {2, dynamic, 1, vertex},
            {3, sampled, 1, fragment}, {4, sampled, 1, fragment}, {5, sampled, 1, fragment},
            {6, sampled, 1, fragment}, {7, sampled, 1, fragment},
            {8, sampled, 1, fragment}, {9, sampled, 1, fragment}};
        constexpr RHIDescriptorSetLayoutBinding material_bindings[] = {
            {0, RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, fragment},
            {1, sampled, 1, fragment}, {2, sampled, 1, fragment}, {3, sampled, 1, fragment},
            {4, sampled, 1, fragment}, {5, sampled, 1, fragment}};
        constexpr RHIDescriptorSetLayoutBinding skybox_bindings[] = {
            {0, dynamic, 1, vertex | fragment}, {1, sampled, 1, fragment}, {2, sampled, 1, fragment}};
        constexpr RHIDescriptorSetLayoutBinding axis_bindings[] = {
            {0, dynamic, 1, vertex}, {1, dynamic, 1, vertex}};
        // Material inputs are local to the fragment; depth is sampled across pixels.
        constexpr RHIDescriptorSetLayoutBinding deferred_bindings[] = {
            {0, RHI_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1, fragment},
            {1, RHI_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1, fragment},
            {2, RHI_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1, fragment},
            {3, sampled, 1, fragment}};
    } // namespace

    void MainCameraPass::setupDescriptorSetLayout()
    {
        using PassDescriptors::createLayout;
        auto& sets = m_descriptor_infos;
        sets.resize(_layout_type_count);
        createLayout(*m_rhi, sets[_per_mesh].layout, mesh_bindings, "create mesh mesh layout");
        createLayout(*m_rhi, sets[_mesh_global].layout, global_bindings, "create mesh global layout");
        createLayout(*m_rhi, sets[_mesh_per_material].layout, material_bindings, "create mesh material layout");
        createLayout(*m_rhi, sets[_skybox].layout, skybox_bindings, "create skybox layout");
        createLayout(*m_rhi, sets[_axis].layout, axis_bindings, "create axis layout");
        createLayout(*m_rhi, sets[_deferred_lighting].layout, deferred_bindings, "create deferred lighting global layout");
    }

    void MainCameraPass::setupDescriptorSet()
    {
        const auto allocate = [this](LayoutType id, const char* error) {
            auto& set = m_descriptor_infos[id];
            PassDescriptors::allocate(*m_rhi, set.layout, set.descriptor_set, error);
        };
        allocate(_mesh_global, "allocate mesh global descriptor set");
        allocate(_skybox, "allocate skybox descriptor set");
        updateEnvironmentDescriptors();
        allocate(_axis, "allocate axis descriptor set");
        const auto& storage = m_global_render_resource->_storage_buffer;
        auto* ring = storage._global_upload_ringbuffer;
        std::array<RHIDescriptorBufferInfo, 2> buffers {{
            {ring, 0, sizeof(MeshPerframeStorageBufferObject)}, {ring, 0, sizeof(AxisStorageBufferObject)}}};
        std::array<RHIDescriptorImageInfo, 0> images {};
        PassDescriptors::update(*m_rhi, m_descriptor_infos[_axis].descriptor_set, axis_bindings, buffers, images);
        allocate(_deferred_lighting, "allocate gbuffer light global descriptor set");
    }

    void MainCameraPass::updateEnvironmentDescriptors()
    {
        const auto& storage = m_global_render_resource->_storage_buffer;
        const auto& ibl = m_global_render_resource->_ibl_resource;
        auto* ring = storage._global_upload_ringbuffer;
        std::array<RHIDescriptorBufferInfo, 3> buffers {{
            {ring, 0, storage.cameraRange()},
            {ring, 0, sizeof(MeshPerdrawcallStorageBufferObject)},
            {ring, 0, sizeof(MeshPerdrawcallVertexBlendingStorageBufferObject)}}};
        assert(buffers[0].range <= storage._max_storage_buffer_range);
        assert(buffers[1].range < storage._max_storage_buffer_range);
        assert(buffers[2].range < storage._max_storage_buffer_range);

        constexpr auto read = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        auto* nearest = m_rhi->getOrCreateDefaultSampler(Default_Sampler_Nearest);
        const RHIDescriptorImageInfo diffuse {ibl._irradiance_texture_sampler, ibl._irradiance_texture_image_view, read};
        const RHIDescriptorImageInfo specular {ibl._specular_texture_sampler, ibl._specular_texture_image_view, read};
        auto secondary_diffuse = diffuse;
        auto secondary_specular = specular;
        if (ibl.secondary_specular_view)
        {
            secondary_diffuse.imageView = ibl.secondary_irradiance_view;
            secondary_specular.imageView = ibl.secondary_specular_view;
        }
        std::array<RHIDescriptorImageInfo, 7> images {{
            {ibl._brdfLUT_texture_sampler, ibl._brdfLUT_texture_image_view, read}, diffuse, specular,
            {nearest, m_point_light_shadow_color_image_view, read},
            {nearest, m_directional_light_shadow_color_image_view, read}, secondary_diffuse, secondary_specular}};
        PassDescriptors::update(*m_rhi, m_descriptor_infos[_mesh_global].descriptor_set, global_bindings, buffers, images);

        std::array<RHIDescriptorBufferInfo, 1> sky_buffer {{{ring, 0, sizeof(MeshPerframeStorageBufferObject)}}};
        assert(sky_buffer[0].range < storage._max_storage_buffer_range);
        std::array<RHIDescriptorImageInfo, 2> sky_images {specular, secondary_specular};
        PassDescriptors::update(*m_rhi, m_descriptor_infos[_skybox].descriptor_set, skybox_bindings, sky_buffer, sky_images);
    }

    void MainCameraPass::setupFramebufferDescriptorSet()
    {
        std::array<RHIDescriptorBufferInfo, 0> buffers {};
        std::array<RHIDescriptorImageInfo, std::size(deferred_bindings)> images {};
        for (const auto& binding : deferred_bindings)
        {
            auto& image = images[binding.binding];
            if (binding.descriptorType == sampled)
                image.sampler = m_rhi->getOrCreateDefaultSampler(Default_Sampler_Nearest);
            image.imageView   = inputView(_main_camera_subpass_deferred_lighting, binding.binding);
            image.imageLayout = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        PassDescriptors::update(*m_rhi, m_descriptor_infos[_deferred_lighting].descriptor_set,
                                deferred_bindings, buffers, images);
    }
} // namespace Piccolo
