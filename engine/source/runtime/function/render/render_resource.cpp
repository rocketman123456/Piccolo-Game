#include "runtime/function/render/render_resource.h"

#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/point_shadow_atlas.h"

#include "runtime/function/render/render_mesh.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"
#include "runtime/function/render/interface/vulkan/vulkan_util.h"

#include "runtime/function/render/passes/main_camera_pass.h"

#include "runtime/core/base/macro.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stb_image.h>
#include <stdexcept>

namespace Piccolo
{
    namespace
    {
        using CubeFaces = std::array<std::shared_ptr<TextureData>, 6>;

        void destroyAssetBuffer(VulkanRHI& rhi, RHIBuffer* buffer, VmaAllocation allocation)
        {
            if (!buffer)
                return;
            auto* vk = static_cast<VulkanBuffer*>(buffer);
            vmaDestroyBuffer(rhi.m_assets_allocator, vk->getResource(), allocation);
            delete vk;
        }

        RHIDescriptorSet* acquireSet(VulkanRHI& rhi, RHIDescriptorSetLayout* const* layout,
                                     std::vector<RHIDescriptorSet*>& free_sets)
        {
            if (!free_sets.empty())
            {
                auto* set = free_sets.back();
                free_sets.pop_back();
                return set;
            }
            RHIDescriptorSetAllocateInfo info {RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            info.descriptorPool     = rhi.m_descriptor_pool;
            info.descriptorSetCount = 1;
            info.pSetLayouts        = layout;
            RHIDescriptorSet* set = nullptr;
            if (!rhi.allocateDescriptorSets(&info, set))
                throw std::runtime_error("Cannot allocate asset descriptor set");
            return set;
        }

        void destroyMesh(VulkanRHI& rhi, VulkanMesh& mesh)
        {
            destroyAssetBuffer(rhi, mesh.mesh_vertex_position_buffer, mesh.mesh_vertex_position_buffer_allocation);
            destroyAssetBuffer(rhi,
                               mesh.mesh_vertex_varying_enable_blending_buffer,
                               mesh.mesh_vertex_varying_enable_blending_buffer_allocation);
            destroyAssetBuffer(rhi, mesh.mesh_vertex_varying_buffer, mesh.mesh_vertex_varying_buffer_allocation);
            destroyAssetBuffer(
                rhi, mesh.mesh_vertex_joint_binding_buffer, mesh.mesh_vertex_joint_binding_buffer_allocation);
            destroyAssetBuffer(rhi, mesh.mesh_index_buffer, mesh.mesh_index_buffer_allocation);
            // Descriptor sets belong to the pool. Only the wrapper is owned by this mesh.
            delete static_cast<VulkanDescriptorSet*>(mesh.mesh_vertex_blending_descriptor_set);
        }

        void destroyAssetImage(VulkanRHI& rhi, RHIImage* image, RHIImageView* view, VmaAllocation allocation)
        {
            if (view)
            {
                rhi.destroyImageView(view);
                delete static_cast<VulkanImageView*>(view);
            }
            if (image)
            {
                auto* texture = static_cast<VulkanImage*>(image);
                vmaDestroyImage(rhi.m_assets_allocator, texture->getResource(), allocation);
                delete texture;
            }
        }

        void destroyEnvironmentImages(VulkanRHI& rhi, IBLResource& ibl, ColorGradingResource& lut)
        {
            destroyAssetImage(rhi,
                              ibl._irradiance_texture_image,
                              ibl._irradiance_texture_image_view,
                              ibl._irradiance_texture_image_allocation);
            destroyAssetImage(rhi,
                              ibl._specular_texture_image,
                              ibl._specular_texture_image_view,
                              ibl._specular_texture_image_allocation);
            destroyAssetImage(rhi,
                              ibl._brdfLUT_texture_image,
                              ibl._brdfLUT_texture_image_view,
                              ibl._brdfLUT_texture_image_allocation);
            destroyAssetImage(rhi,
                              lut._color_grading_LUT_texture_image,
                              lut._color_grading_LUT_texture_image_view,
                              lut._color_grading_LUT_texture_image_allocation);
            lut = {};
        }

        void destroyMaterial(VulkanRHI& rhi, VulkanPBRMaterial& material)
        {
            destroyAssetImage(rhi,
                              material.base_color_texture_image,
                              material.base_color_image_view,
                              material.base_color_image_allocation);
            destroyAssetImage(rhi,
                              material.metallic_roughness_texture_image,
                              material.metallic_roughness_image_view,
                              material.metallic_roughness_image_allocation);
            destroyAssetImage(
                rhi, material.normal_texture_image, material.normal_image_view, material.normal_image_allocation);
            destroyAssetImage(rhi,
                              material.occlusion_texture_image,
                              material.occlusion_image_view,
                              material.occlusion_image_allocation);
            destroyAssetImage(
                rhi, material.emissive_texture_image, material.emissive_image_view, material.emissive_image_allocation);
            destroyAssetBuffer(rhi, material.material_uniform_buffer, material.material_uniform_buffer_allocation);
            delete static_cast<VulkanDescriptorSet*>(material.material_descriptor_set);
        }

        void
        uploadCube(RHI& rhi, const CubeFaces& faces, RHIImage*& image, RHIImageView*& view, VmaAllocation& allocation)
        {
            std::array<void*, 6> pixels {};
            for (size_t i = 0; i < faces.size(); ++i)
                pixels[i] = faces[i]->m_pixels;
            const auto& face = *faces.front();
            const auto  mips = static_cast<uint32_t>(std::log2(face.m_width)) + 1;
            rhi.createCubeMap(image, view, allocation, face.m_width, face.m_height, pixels, face.m_format, mips);
        }
    } // namespace

    uint32_t StorageBuffer::reserveFrameBytes(uint32_t frame, size_t bytes, size_t descriptor_range)
    {
        auto&          cursor    = _global_upload_ringbuffers_end.at(frame);
        const uint64_t begin     = _global_upload_ringbuffers_begin.at(frame);
        const uint64_t limit     = begin + _global_upload_ringbuffers_size.at(frame);
        const uint64_t alignment = _min_storage_buffer_offset_alignment;
        if (!alignment || cursor < begin || !bytes)
            throw std::runtime_error("Invalid frame storage reservation");
        const uint64_t offset = (cursor + alignment - 1) / alignment * alignment;
        if (bytes > descriptor_range || descriptor_range > _max_storage_buffer_range || offset > limit ||
            descriptor_range > limit - offset || offset + bytes > UINT32_MAX)
            throw std::runtime_error("Draw upload exceeds frame storage or descriptor range");
        cursor = static_cast<uint32_t>(offset + bytes);
        return static_cast<uint32_t>(offset);
    }

    MeshBatchOffsets StorageBuffer::uploadMeshBatch(uint32_t frame, const RenderMeshNode* const* nodes, uint32_t count)
    {
        if (!count || count > s_mesh_per_drawcall_max_instance_count)
            throw std::runtime_error("Invalid mesh instance count");

        // The shader uses gl_InstanceIndex for both arrays. A rigid instance
        // in a mixed draw still occupies a slot in the joint array.
        constexpr uint32_t stride = sizeof(Matrix4x4) * s_mesh_vertex_blending_max_joint_count;
        const auto         instances =
            reserveFrameBytes(frame, count * sizeof(VulkanMeshInstance), sizeof(MeshPerdrawcallStorageBufferObject));
        uint32_t joints = 0;
        auto*    upload = static_cast<uint8_t*>(_global_upload_ringbuffer_memory_pointer);
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto&              node    = *nodes[i];
            const bool               skinned = node.ref_mesh->enable_vertex_blending && node.enable_vertex_blending &&
                                               node.joint_matrices && node.joint_count;
            const VulkanMeshInstance instance {
                skinned ? 1.f : -1.f, node.occlusion_distance, node.occlusion_radius, 0.f, *node.model_matrix};
            std::memcpy(upload + instances + i * sizeof(instance), &instance, sizeof(instance));
            if (!skinned)
                continue;
            if (node.joint_count > s_mesh_vertex_blending_max_joint_count)
                throw std::runtime_error("Skeleton exceeds the shader joint limit");
            if (!joints)
                joints =
                    reserveFrameBytes(frame, count * stride, sizeof(MeshPerdrawcallVertexBlendingStorageBufferObject));
            std::memcpy(upload + joints + i * stride, node.joint_matrices, sizeof(Matrix4x4) * node.joint_count);
        }
        return {instances, joints};
    }

    void RenderResource::clearLevelAssets(const std::array<size_t, 3>& axes)
    {
        if (m_vulkan_meshes.empty() && m_vulkan_pbr_materials.empty())
            return;
        auto& rhi = static_cast<VulkanRHI&>(*m_environment_rhi);
        vkDeviceWaitIdle(rhi.m_device);
        for (auto it = m_vulkan_meshes.begin(); it != m_vulkan_meshes.end();)
        {
            if (std::find(axes.begin(), axes.end(), it->first) != axes.end())
            {
                ++it;
                continue;
            }
            auto& mesh = it->second;
            m_free_mesh_sets.push_back(mesh.mesh_vertex_blending_descriptor_set);
            mesh.mesh_vertex_blending_descriptor_set = nullptr;
            destroyMesh(rhi, mesh);
            it = m_vulkan_meshes.erase(it);
        }
        for (auto& [id, material] : m_vulkan_pbr_materials)
        {
            m_free_material_sets.push_back(material.material_descriptor_set);
            material.material_descriptor_set = nullptr;
            destroyMaterial(rhi, material);
        }
        m_vulkan_pbr_materials.clear();
    }

    void RenderResource::clear()
    {
        if (!m_environment_rhi)
            return;
        auto& rhi = static_cast<VulkanRHI&>(*m_environment_rhi);
        vkDeviceWaitIdle(rhi.m_device);
        auto& ibl = m_global_render_resource._ibl_resource;
        destroyEnvironmentImages(rhi, ibl, m_global_render_resource._color_grading_resource);
        for (auto* sampler :
             {ibl._brdfLUT_texture_sampler, ibl._irradiance_texture_sampler, ibl._specular_texture_sampler})
        {
            if (sampler)
            {
                rhi.destroySampler(sampler);
                delete static_cast<VulkanSampler*>(sampler);
            }
        }
        ibl = {};
        for (auto& entry : m_vulkan_meshes)
            destroyMesh(rhi, entry.second);
        m_vulkan_meshes.clear();
        for (auto& entry : m_vulkan_pbr_materials)
            destroyMaterial(rhi, entry.second);
        m_vulkan_pbr_materials.clear();
        for (auto* sets : {&m_free_mesh_sets, &m_free_material_sets})
        {
            for (auto* set : *sets)
                delete static_cast<VulkanDescriptorSet*>(set);
            sets->clear();
        }

        auto&      storage = m_global_render_resource._storage_buffer;
        const auto release = [&](RHIBuffer*& buffer, RHIDeviceMemory*& memory, void* mapped = nullptr) {
            if (mapped)
                rhi.unmapMemory(memory);
            if (buffer)
                rhi.destroyBuffer(buffer);
            if (memory)
                rhi.freeMemory(memory);
        };
        release(storage._global_upload_ringbuffer,
                storage._global_upload_ringbuffer_memory,
                storage._global_upload_ringbuffer_memory_pointer);
        release(storage._global_null_descriptor_storage_buffer, storage._global_null_descriptor_storage_buffer_memory);
        storage = {};
        m_environment_rhi.reset();
    }

    void RenderResource::uploadGlobalRenderResource(std::shared_ptr<RHI> rhi, LevelResourceDesc desc)
    {
        const bool initializing = !m_environment_rhi;
        if (!replaceEnvironment(rhi, desc))
            throw std::runtime_error("Failed to load environment textures");
        if (initializing)
        {
            try
            {
                createIBLSamplers(rhi);
                createAndMapStorageBuffer(rhi);
            }
            catch (...)
            {
                clear();
                throw;
            }
        }
    }

    bool RenderResource::replaceEnvironment(std::shared_ptr<RHI> rhi, const LevelResourceDesc& desc)
    {
        if (!rhi || (m_environment_rhi && m_environment_rhi != rhi))
            return false;

        auto& vk = static_cast<VulkanRHI&>(*rhi);
        IBLResource next {};
        ColorGradingResource grading {};
        try
        {
            RHIPhysicalDeviceProperties properties {};
            rhi->getPhysicalDeviceProperties(&properties);
            const auto& limits = properties.limits;
            const auto load_hdr = [&](const std::string& file) {
                // stbi_loadf also accepts LDR images by converting their samples.
                const auto path = g_runtime_global_context.m_asset_manager->getFullPath(file).generic_string();
                if (file.empty() || !stbi_is_hdr(path.c_str()))
                    throw std::runtime_error("Missing or invalid environment HDR file: " + file);
                auto image = loadTextureHDR(file);
                if (!image || !image->isValid() || !image->m_width || !image->m_height ||
                    image->m_width > limits.maxImageDimension2D || image->m_height > limits.maxImageDimension2D ||
                    image->m_format != RHI_FORMAT_R32G32B32A32_SFLOAT)
                    throw std::runtime_error("Invalid environment HDR image: " + file);
                return image;
            };
            const auto load_cube = [&](const auto& map) {
                // Engine space is Z-up. Cubemap faces use +X, -X, +Z, -Z, +Y, -Y.
                CubeFaces faces {load_hdr(map.m_positive_x_map), load_hdr(map.m_negative_x_map),
                                 load_hdr(map.m_positive_z_map), load_hdr(map.m_negative_z_map),
                                 load_hdr(map.m_positive_y_map), load_hdr(map.m_negative_y_map)};
                const auto size = faces.front()->m_width;
                for (const auto& face : faces)
                    if (size > limits.maxImageDimensionCube || face->m_width != size || face->m_height != size)
                        throw std::runtime_error("Invalid cubemap face dimensions: " + map.m_positive_x_map);
                return faces;
            };

            const auto& ibl_desc = desc.m_ibl_resource_desc;
            const auto irradiance = load_cube(ibl_desc.m_skybox_irradiance_map);
            const auto specular = load_cube(ibl_desc.m_skybox_specular_map);
            const auto brdf = load_hdr(ibl_desc.m_brdf_map);
            const auto& lut_desc = desc.m_color_grading_resource_desc;
            if (!std::isfinite(lut_desc.m_color_grading_strength))
                throw std::runtime_error("Invalid color grading strength");
            const float strength = std::clamp(lut_desc.m_color_grading_strength, 0.f, 1.f);

            std::shared_ptr<TextureData> lut;
            if (!lut_desc.m_color_grading_map.empty())
                lut = loadTexture(lut_desc.m_color_grading_map);
            if (!lut || !lut->isValid() || lut->m_format != RHI_FORMAT_R8G8B8A8_UNORM ||
                lut->m_height < 2 || lut->m_width > limits.maxImageDimension2D ||
                lut->m_width != uint64_t(lut->m_height) * lut->m_height)
            {
                // Keep the startup fallback for legacy profiles. A bad replacement
                // must leave the active environment and its descriptors untouched.
                if (strength > 0.f || !lut_desc.m_color_grading_map.empty())
                {
                    if (m_environment_rhi)
                        throw std::runtime_error("Invalid color grading strip: " + lut_desc.m_color_grading_map);
                    LOG_WARN("Missing or invalid color grading strip, disabling color grading");
                }
                lut.reset();
            }
            if (strength == 0.f)
                lut.reset();
            if (lut)
            {
                // The LUT stores RGB only. Encode its blend weight in unused alpha.
                auto* rgba = static_cast<uint8_t*>(lut->m_pixels);
                for (size_t i = 0; i < size_t(lut->m_width) * lut->m_height; ++i)
                    rgba[i * 4 + 3] = static_cast<uint8_t>(strength * 255.f + 0.5f);
            }

            // Finish validating CPU data before allocating any replacement images.
            uploadCube(*rhi, irradiance, next._irradiance_texture_image, next._irradiance_texture_image_view,
                       next._irradiance_texture_image_allocation);
            uploadCube(*rhi, specular, next._specular_texture_image, next._specular_texture_image_view,
                       next._specular_texture_image_allocation);
            rhi->createGlobalImage(next._brdfLUT_texture_image, next._brdfLUT_texture_image_view,
                                   next._brdfLUT_texture_image_allocation, brdf->m_width, brdf->m_height,
                                   brdf->m_pixels, brdf->m_format, 1);
            // A one-texel image selects passthrough while keeping the descriptor valid.
            uint32_t placeholder = 0;
            rhi->createGlobalImage(grading._color_grading_LUT_texture_image,
                                   grading._color_grading_LUT_texture_image_view,
                                   grading._color_grading_LUT_texture_image_allocation,
                                   lut ? lut->m_width : 1, lut ? lut->m_height : 1,
                                   lut ? lut->m_pixels : &placeholder, RHI_FORMAT_R8G8B8A8_UNORM, 1);

            if (m_environment_rhi && vkDeviceWaitIdle(vk.m_device) != VK_SUCCESS)
                throw std::runtime_error("Failed to wait for previous environment draws");
        }
        catch (const std::exception& error)
        {
            destroyEnvironmentImages(vk, next, grading);
            LOG_ERROR("Environment upload failed: {}", error.what());
            return false;
        }

        auto& current = m_global_render_resource._ibl_resource;
        next._brdfLUT_texture_sampler = current._brdfLUT_texture_sampler;
        next._irradiance_texture_sampler = current._irradiance_texture_sampler;
        next._specular_texture_sampler = current._specular_texture_sampler;
        std::swap(current, next);
        std::swap(m_global_render_resource._color_grading_resource, grading);
        destroyEnvironmentImages(vk, next, grading);
        m_environment_rhi = rhi;
        return true;
    }

    void RenderResource::uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                        const RenderEntity&  render_entity,
                                                        RenderMeshData       mesh_data,
                                                        RenderMaterialData   material_data)
    {
        uploadMesh(*rhi, render_entity.m_mesh_asset_id, mesh_data);
        getOrCreateVulkanMaterial(*rhi, render_entity, material_data);
    }

    void RenderResource::uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                        const RenderEntity&  render_entity,
                                                        RenderMeshData       mesh_data)
    {
        uploadMesh(*rhi, render_entity.m_mesh_asset_id, mesh_data);
    }

    void RenderResource::uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                        const RenderEntity&  render_entity,
                                                        RenderMaterialData   material_data)
    {
        getOrCreateVulkanMaterial(*rhi, render_entity, material_data);
    }

    void RenderResource::updatePerFrameBuffer(std::shared_ptr<RenderScene>  render_scene,
        std::shared_ptr<RenderCamera> camera)
    {
        Matrix4x4 view_matrix = camera->getViewMatrix();
        Matrix4x4 proj_matrix = camera->getPersProjMatrix();
        Vector3   camera_position = camera->position();
        Matrix4x4 proj_view_matrix = proj_matrix * view_matrix;

        // ambient light
        Vector3  ambient_light = render_scene->m_ambient_light.m_irradiance;
        // set ubo data
        m_particle_collision_perframe_storage_buffer_object.view_matrix      = view_matrix;
        m_particle_collision_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;
        m_particle_collision_perframe_storage_buffer_object.proj_inv_matrix  = proj_matrix.inverse();

        m_mesh_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;
        m_mesh_perframe_storage_buffer_object.camera_position = camera_position;
        m_mesh_perframe_storage_buffer_object.ambient_light = ambient_light;
        const auto& sources = render_scene->m_point_light_list;
        m_point_light_stats = preparePointLights(
            sources.m_lights, proj_view_matrix, camera_position, m_point_lights, sources.m_shadows_enabled);
        auto& header = m_mesh_perframe_storage_buffer_object;
        const size_t bytes = sizeof(header) + m_point_lights.size() * sizeof(VulkanScenePointLight);
        const size_t range = m_global_render_resource._storage_buffer.cameraRange();
        if (bytes > range)
            throw std::runtime_error("visible point lights exceed camera storage buffer range");

        // An index table is optional. If it would overflow, the shaders evaluate
        // the full visible list so a dense cluster never silently drops lights.
        m_light_clusters.build(m_point_lights, proj_view_matrix, camera->m_znear, camera->m_zfar,
                               (range - bytes) / 16 * 4);
        m_point_light_stats.clustered = !m_light_clusters.indices.empty();
        header.point_light_num     = static_cast<uint32_t>(m_point_lights.size());
        header.cluster_columns     = m_light_clusters.indices.empty() ? 0 : LightClusters::columns;
        header.cluster_rows        = LightClusters::rows;
        header.cluster_slices      = LightClusters::slices;
        header.cluster_depth_scale = m_light_clusters.depth_scale;
        header.cluster_depth_bias  = m_light_clusters.depth_bias;

        // directional light
        m_mesh_perframe_storage_buffer_object.scene_directional_light.direction =
            render_scene->m_directional_light.m_direction.normalisedCopy();
        m_mesh_perframe_storage_buffer_object.scene_directional_light.color = render_scene->m_directional_light.m_color;

        // pick pass view projection matrix
        m_mesh_inefficient_pick_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;

        m_particlebillboard_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;
        m_particlebillboard_perframe_storage_buffer_object.right_direction  = camera->right();
        m_particlebillboard_perframe_storage_buffer_object.foward_direction = camera->forward();
        m_particlebillboard_perframe_storage_buffer_object.up_direction     = camera->up();
    }

    void RenderResource::createIBLSamplers(std::shared_ptr<RHI> rhi)
    {
        RHIPhysicalDeviceProperties physical_device_properties{};
        rhi->getPhysicalDeviceProperties(&physical_device_properties);

        RHISamplerCreateInfo samplerInfo{};
        samplerInfo.sType = RHI_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        samplerInfo.magFilter = RHI_FILTER_LINEAR;
        samplerInfo.minFilter = RHI_FILTER_LINEAR;
        samplerInfo.addressModeU = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeV = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.addressModeW = RHI_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        samplerInfo.anisotropyEnable = RHI_TRUE;                                                // close:false
        samplerInfo.maxAnisotropy = physical_device_properties.limits.maxSamplerAnisotropy; // close :1.0f
        samplerInfo.borderColor = RHI_BORDER_COLOR_INT_OPAQUE_BLACK;
        samplerInfo.unnormalizedCoordinates = RHI_FALSE;
        samplerInfo.compareEnable = RHI_FALSE;
        samplerInfo.compareOp = RHI_COMPARE_OP_ALWAYS;
        samplerInfo.mipmapMode = RHI_SAMPLER_MIPMAP_MODE_LINEAR;
        samplerInfo.maxLod = 0.0f;

        if (rhi->createSampler(&samplerInfo, m_global_render_resource._ibl_resource._brdfLUT_texture_sampler) != RHI_SUCCESS)
        {
            throw std::runtime_error("vk create sampler");
        }

        samplerInfo.minLod = 0.0f;
        samplerInfo.maxLod = 8.0f; // TODO: irradiance_texture_miplevels
        samplerInfo.mipLodBias = 0.0f;

        if (rhi->createSampler(&samplerInfo, m_global_render_resource._ibl_resource._irradiance_texture_sampler) != RHI_SUCCESS)
        {
            throw std::runtime_error("vk create sampler");
        }

        if (rhi->createSampler(&samplerInfo, m_global_render_resource._ibl_resource._specular_texture_sampler) != RHI_SUCCESS)
        {
            throw std::runtime_error("vk create sampler");
        }
    }

    void RenderResource::uploadMesh(RHI& rhi, size_t asset_id, const RenderMeshData& data)
    {
        using Position       = MeshVertex::VulkanMeshVertexPostition;
        using NormalTangent  = MeshVertex::VulkanMeshVertexVaryingEnableBlending;
        using UV             = MeshVertex::VulkanMeshVertexVarying;
        const auto& vertices = data.m_static_mesh_data.m_vertex_buffer;
        const auto& indices  = data.m_static_mesh_data.m_index_buffer;
        const auto& bindings = data.m_skeleton_binding_buffer;
        if (!vertices || !vertices->isValid() || !vertices->m_size ||
            vertices->m_size % sizeof(MeshVertexDataDefinition) || !indices || !indices->isValid() ||
            !indices->m_size || indices->m_size % sizeof(uint16_t))
            throw std::runtime_error("Invalid mesh vertex or index buffer");
        const size_t count       = vertices->m_size / sizeof(MeshVertexDataDefinition);
        const size_t joint_bytes = bindings ? bindings->m_size : 0;
        const auto&  storage     = m_global_render_resource._storage_buffer;
        if (count > UINT32_MAX || indices->m_size / sizeof(uint16_t) > UINT32_MAX ||
            (bindings && (!bindings->isValid() || joint_bytes != count * sizeof(MeshVertexBindingDataDefinition) ||
                          joint_bytes > storage._max_storage_buffer_range)))
            throw std::runtime_error("Unsupported mesh size or invalid joint bindings");

        auto [it, inserted] = m_vulkan_meshes.try_emplace(asset_id);
        if (!inserted)
            return;
        auto& mesh                  = it->second;
        mesh.mesh_vertex_count      = static_cast<uint32_t>(count);
        mesh.mesh_index_count       = static_cast<uint32_t>(indices->m_size / sizeof(uint16_t));
        mesh.enable_vertex_blending = bindings != nullptr;

        // Pack all streams into one mapped allocation and submit all copies together.
        // The 16-bit index stream comes last to keep every source offset word aligned.
        auto&         vk             = static_cast<VulkanRHI&>(rhi);
        RHIBuffer*    staging        = nullptr;
        VmaAllocation staging_memory = nullptr;
        try
        {
            struct Stream
            {
                RHIBuffer*&         buffer;
                VmaAllocation&      memory;
                RHIBufferUsageFlags usage;
                RHIDeviceSize       bytes;
            };
            const Stream            streams[] {{mesh.mesh_vertex_position_buffer,
                                                mesh.mesh_vertex_position_buffer_allocation,
                                                RHI_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                                count * sizeof(Position)},
                                               {mesh.mesh_vertex_varying_enable_blending_buffer,
                                                mesh.mesh_vertex_varying_enable_blending_buffer_allocation,
                                                RHI_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                                count * sizeof(NormalTangent)},
                                               {mesh.mesh_vertex_varying_buffer,
                                                mesh.mesh_vertex_varying_buffer_allocation,
                                                RHI_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                                count * sizeof(UV)},
                                               {mesh.mesh_vertex_joint_binding_buffer,
                                                mesh.mesh_vertex_joint_binding_buffer_allocation,
                                                RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                                joint_bytes},
                                               {mesh.mesh_index_buffer,
                                                mesh.mesh_index_buffer_allocation,
                                                RHI_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                                indices->m_size}};
            RHIBufferCreateInfo     info {RHI_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
            VmaAllocationCreateInfo alloc {};
            alloc.usage         = VMA_MEMORY_USAGE_GPU_ONLY;
            RHIDeviceSize total = 0;
            for (const auto& stream : streams)
            {
                if (!stream.bytes)
                    continue;
                info.size  = stream.bytes;
                info.usage = stream.usage | RHI_BUFFER_USAGE_TRANSFER_DST_BIT;
                if (!rhi.createBufferVMA(vk.m_assets_allocator, &info, &alloc, stream.buffer, &stream.memory, nullptr))
                    throw std::runtime_error("Allocate mesh stream");
                total += stream.bytes;
            }
            info.size   = total;
            info.usage  = RHI_BUFFER_USAGE_TRANSFER_SRC_BIT;
            alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
            alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
            VmaAllocationInfo mapped {};
            if (!rhi.createBufferVMA(vk.m_assets_allocator, &info, &alloc, staging, &staging_memory, &mapped) ||
                !mapped.pMappedData)
                throw std::runtime_error("Map mesh staging buffer");

            auto*       positions = static_cast<Position*>(mapped.pMappedData);
            auto*       normals   = reinterpret_cast<NormalTangent*>(positions + count);
            auto*       uvs       = reinterpret_cast<UV*>(normals + count);
            auto*       joints    = reinterpret_cast<uint8_t*>(uvs + count);
            const auto* source    = static_cast<const MeshVertexDataDefinition*>(vertices->m_data);
            for (size_t i = 0; i < count; ++i)
            {
                const auto& v         = source[i];
                positions[i].position = {v.x, v.y, v.z};
                normals[i].normal     = {v.nx, v.ny, v.nz};
                normals[i].tangent    = {v.tx, v.ty, v.tz};
                uvs[i].texcoord       = {v.u, v.v};
            }
            if (bindings)
                std::memcpy(joints, bindings->m_data, joint_bytes);
            std::memcpy(joints + joint_bytes, indices->m_data, indices->m_size);
            if (vmaFlushAllocation(vk.m_assets_allocator, staging_memory, 0, total) != VK_SUCCESS)
                throw std::runtime_error("Flush mesh staging buffer");

            auto*         commands = rhi.beginSingleTimeCommands();
            RHIDeviceSize offset   = 0;
            for (const auto& stream : streams)
            {
                if (!stream.bytes)
                    continue;
                RHIBufferCopy copy {offset, 0, stream.bytes};
                rhi.cmdCopyBuffer(commands, staging, stream.buffer, 1, &copy);
                offset += stream.bytes;
            }
            const RHIMemoryBarrier ready {RHI_STRUCTURE_TYPE_MEMORY_BARRIER,
                                          nullptr,
                                          RHI_ACCESS_TRANSFER_WRITE_BIT,
                                          RHI_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | RHI_ACCESS_INDEX_READ_BIT |
                                              RHI_ACCESS_SHADER_READ_BIT};
            rhi.cmdPipelineBarrier(commands,
                                   RHI_PIPELINE_STAGE_TRANSFER_BIT,
                                   RHI_PIPELINE_STAGE_VERTEX_INPUT_BIT | RHI_PIPELINE_STAGE_VERTEX_SHADER_BIT,
                                   0,
                                   1,
                                   &ready,
                                   0,
                                   nullptr,
                                   0,
                                   nullptr);
            rhi.endSingleTimeCommands(commands);

            mesh.mesh_vertex_blending_descriptor_set = acquireSet(vk, m_mesh_descriptor_set_layout, m_free_mesh_sets);
            RHIDescriptorBufferInfo binding {};
            binding.buffer =
                bindings ? mesh.mesh_vertex_joint_binding_buffer : storage._global_null_descriptor_storage_buffer;
            binding.range = bindings ? joint_bytes : 1;
            RHIWriteDescriptorSet write {RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet          = mesh.mesh_vertex_blending_descriptor_set;
            write.descriptorCount = 1;
            write.descriptorType  = RHI_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            write.pBufferInfo     = &binding;
            rhi.updateDescriptorSets(1, &write, 0, nullptr);
        }
        catch (...)
        {
            destroyAssetBuffer(vk, staging, staging_memory);
            destroyMesh(vk, mesh);
            m_vulkan_meshes.erase(it);
            throw;
        }
        destroyAssetBuffer(vk, staging, staging_memory);
    }

    VulkanPBRMaterial& RenderResource::getOrCreateVulkanMaterial(RHI& rhi,
                                                                  const RenderEntity& entity,
                                                                  const RenderMaterialData& material_data)
    {
        auto& vk = static_cast<VulkanRHI&>(rhi);

        auto [it, inserted] = m_vulkan_pbr_materials.try_emplace(entity.m_material_asset_id);
        if (!inserted)
        {
            return it->second;
        }
        try
        {
            VulkanPBRMaterial& now_material = it->second;
            const bool packed = material_data.m_occlusion_texture &&
                                material_data.m_occlusion_texture == material_data.m_metallic_roughness_texture;

            // A small, immutable uniform can be initialized directly in mapped memory.
            MeshPerMaterialUniformBufferObject uniform {};
            uniform.is_blend          = entity.m_blend;
            uniform.is_double_sided   = entity.m_double_sided;
            uniform.baseColorFactor   = entity.m_base_color_factor;
            uniform.metallicFactor    = entity.m_metallic_factor;
            uniform.roughnessFactor   = entity.m_roughness_factor;
            uniform.normalScale       = entity.m_normal_scale;
            uniform.occlusionStrength = entity.m_occlusion_strength;
            uniform.packedORM         = packed;
            uniform.emissiveFactor    = material_data.m_emissive_texture ? entity.m_emissive_factor : Vector3::ZERO;

            RHIBufferCreateInfo info {RHI_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
            info.size  = sizeof(uniform);
            info.usage = RHI_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
            VmaAllocationCreateInfo alloc {};
            alloc.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
            alloc.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
            VmaAllocationInfo mapped {};
            if (!rhi.createBufferWithAlignmentVMA(
                    vk.m_assets_allocator,
                    &info,
                    &alloc,
                    m_global_render_resource._storage_buffer._min_uniform_buffer_offset_alignment,
                    now_material.material_uniform_buffer,
                    &now_material.material_uniform_buffer_allocation,
                    &mapped) ||
                !mapped.pMappedData)
                throw std::runtime_error("Allocate material uniform");
            std::memcpy(mapped.pMappedData, &uniform, sizeof(uniform));
            if (vmaFlushAllocation(vk.m_assets_allocator,
                                   now_material.material_uniform_buffer_allocation,
                                   0,
                                   sizeof(uniform)) != VK_SUCCESS)
                throw std::runtime_error("Flush material uniform");

            const auto upload = [&](const std::shared_ptr<TextureData>& texture, std::array<uint8_t, 4> neutral,
                                    RHIImage*& image, RHIImageView*& view, VmaAllocation& allocation) {
                const auto width  = texture ? texture->m_width : 1u;
                const auto height = texture ? texture->m_height : 1u;
                rhi.createGlobalImage(image, view, allocation, width, height,
                                      texture ? texture->m_pixels : neutral.data(),
                                      texture ? texture->m_format : RHI_FORMAT_R8G8B8A8_UNORM);
                RHIDescriptorImageInfo binding {};
                binding.imageLayout = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                binding.imageView   = view;
                binding.sampler     = rhi.getOrCreateMipmapSampler(width, height);
                return binding;
            };
            auto& m = now_material;
            const auto base = upload(material_data.m_base_color_texture, {255, 255, 255, 255},
                                     m.base_color_texture_image, m.base_color_image_view, m.base_color_image_allocation);
            const auto mr = upload(material_data.m_metallic_roughness_texture, {255, 255, 0, 255},
                                   m.metallic_roughness_texture_image, m.metallic_roughness_image_view,
                                   m.metallic_roughness_image_allocation);
            const auto normal = upload(material_data.m_normal_texture, {128, 128, 255, 255},
                                       m.normal_texture_image, m.normal_image_view, m.normal_image_allocation);
            // The second descriptor borrows the same view. Only the MR slot owns and releases it.
            const auto ao = packed ? mr : upload(material_data.m_occlusion_texture, {255, 255, 255, 255},
                                                 m.occlusion_texture_image, m.occlusion_image_view,
                                                 m.occlusion_image_allocation);
            const auto emission = upload(material_data.m_emissive_texture, {0, 0, 0, 255},
                                         m.emissive_texture_image, m.emissive_image_view, m.emissive_image_allocation);
            m.material_descriptor_set = acquireSet(vk, m_material_descriptor_set_layout, m_free_material_sets);
            RHIDescriptorBufferInfo buffer {};
            buffer.buffer = m.material_uniform_buffer;
            buffer.range = sizeof(uniform);
            RHIDescriptorImageInfo images[] = {base, mr, normal, ao, emission};
            RHIWriteDescriptorSet writes[6] {};
            for (uint32_t i = 0; i < 6; ++i)
            {
                auto& write = writes[i];
                write.sType = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                write.dstSet = m.material_descriptor_set;
                write.dstBinding = i;
                write.descriptorCount = 1;
                write.descriptorType = i ? RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                if (i)
                    write.pImageInfo = &images[i - 1];
                else
                    write.pBufferInfo = &buffer;
            }
            rhi.updateDescriptorSets(6, writes, 0, nullptr);

            return now_material;
        }
        catch (...)
        {
            destroyMaterial(vk, it->second);
            m_vulkan_pbr_materials.erase(it);
            throw;
        }
    }

    VulkanMesh& RenderResource::getEntityMesh(const RenderEntity& entity)
    {
        size_t assetid = entity.m_mesh_asset_id;

        auto it = m_vulkan_meshes.find(assetid);
        if (it != m_vulkan_meshes.end())
        {
            return it->second;
        }
        else
        {
            throw std::runtime_error("failed to get entity mesh");
        }
    }

    VulkanPBRMaterial& RenderResource::getEntityMaterial(const RenderEntity& entity)
    {
        size_t assetid = entity.m_material_asset_id;

        auto it = m_vulkan_pbr_materials.find(assetid);
        if (it != m_vulkan_pbr_materials.end())
        {
            return it->second;
        }
        else
        {
            throw std::runtime_error("failed to get entity material");
        }
    }

    void RenderResource::resetRingBufferOffset(uint8_t current_frame_index)
    {
        m_global_render_resource._storage_buffer._global_upload_ringbuffers_end[current_frame_index] =
            m_global_render_resource._storage_buffer._global_upload_ringbuffers_begin[current_frame_index];
    }

    void RenderResource::createAndMapStorageBuffer(std::shared_ptr<RHI> rhi)
    {
        VulkanRHI* raw_rhi = static_cast<VulkanRHI*>(rhi.get());
        StorageBuffer& _storage_buffer = m_global_render_resource._storage_buffer;
        uint32_t       frames_in_flight = raw_rhi->k_max_frames_in_flight;

        RHIPhysicalDeviceProperties properties;
        rhi->getPhysicalDeviceProperties(&properties);

        _storage_buffer._min_uniform_buffer_offset_alignment =
            static_cast<uint32_t>(properties.limits.minUniformBufferOffsetAlignment);
        _storage_buffer._min_storage_buffer_offset_alignment =
            static_cast<uint32_t>(properties.limits.minStorageBufferOffsetAlignment);
        _storage_buffer._max_storage_buffer_range = properties.limits.maxStorageBufferRange;
        _storage_buffer._non_coherent_atom_size = properties.limits.nonCoherentAtomSize;

        // In Vulkan, the storage buffer should be pre-allocated.
        // The size is 128MB in NVIDIA D3D11
        // driver(https://developer.nvidia.com/content/constant-buffers-without-constant-pain-0).
        uint32_t global_storage_buffer_size = 1024 * 1024 * 128;
        rhi->createBuffer(global_storage_buffer_size,
                          RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                          RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          _storage_buffer._global_upload_ringbuffer,
                          _storage_buffer._global_upload_ringbuffer_memory);

        _storage_buffer._global_upload_ringbuffers_begin.resize(frames_in_flight);
        _storage_buffer._global_upload_ringbuffers_end.resize(frames_in_flight);
        _storage_buffer._global_upload_ringbuffers_size.resize(frames_in_flight);
        for (uint32_t i = 0; i < frames_in_flight; ++i)
        {
            _storage_buffer._global_upload_ringbuffers_begin[i] = (global_storage_buffer_size * i) / frames_in_flight;
            _storage_buffer._global_upload_ringbuffers_size[i] =
                (global_storage_buffer_size * (i + 1)) / frames_in_flight -
                (global_storage_buffer_size * i) / frames_in_flight;
        }

        // null descriptor
        rhi->createBuffer(64,
                          RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                          0,
                          _storage_buffer._global_null_descriptor_storage_buffer,
                          _storage_buffer._global_null_descriptor_storage_buffer_memory);

        if (!rhi->mapMemory(_storage_buffer._global_upload_ringbuffer_memory,
                            0,
                            RHI_WHOLE_SIZE,
                            0,
                            &_storage_buffer._global_upload_ringbuffer_memory_pointer))
            throw std::runtime_error("Map frame storage");
    }
} // namespace Piccolo
