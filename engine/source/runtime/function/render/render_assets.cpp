#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_asset_image.h"
#include "runtime/function/render/render_mesh.h"
#include "runtime/function/render/render_guid_allocator.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <stdexcept>

namespace Piccolo
{
    namespace
    {
        void destroyAssetBuffer(VulkanRHI& rhi, RHIBuffer* buffer, VmaAllocation allocation)
        {
            if (!buffer)
                return;
            auto* vk = static_cast<VulkanBuffer*>(buffer);
            vmaDestroyBuffer(rhi.m_assets_allocator, vk->getResource(), allocation);
            delete vk;
        }

        RHIDescriptorSet* acquireSet(VulkanRHI& rhi, RHIDescriptorSetLayout* layout,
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
            info.pSetLayouts        = &layout;
            RHIDescriptorSet* set = nullptr;
            if (!rhi.allocateDescriptorSets(&info, set))
                throw std::runtime_error("Cannot allocate asset descriptor set");
            return set;
        }

        // Transfer the wrapper to the free list for its layout before destroying the asset.
        // The descriptor pool still owns the Vulkan set; acquireSet reuses it on the next upload.
        void recycleSet(RHIDescriptorSet*& set, std::vector<RHIDescriptorSet*>& free_sets)
        {
            free_sets.push_back(set);
            set = nullptr;
        }

        // Binding zero holds the uniform. Both initial upload and hot reload use the same texture order.
        RHIWriteDescriptorSet materialImageWrite(RHIDescriptorSet* set, uint32_t index, RHIDescriptorImageInfo& image)
        {
            RHIWriteDescriptorSet write {RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = set;
            write.dstBinding = index + 1;
            write.descriptorCount = 1;
            write.descriptorType = RHI_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            return write;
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

        void destroyMaterial(VulkanRHI& rhi, VulkanPBRMaterial& material)
        {
            destroyAssetBuffer(rhi, material.material_uniform_buffer, material.material_uniform_buffer_allocation);
            delete static_cast<VulkanDescriptorSet*>(material.material_descriptor_set);
        }
    } // namespace

    void RenderResource::clearLevelAssets(const std::array<size_t, 3>& axes)
    {
        if (m_vulkan_meshes.empty() && m_vulkan_pbr_materials.empty() && m_textures[0].empty() &&
            m_textures[1].empty() && m_neutral_textures.empty())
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
            recycleSet(mesh.mesh_vertex_blending_descriptor_set, m_free_mesh_sets);
            destroyMesh(rhi, mesh);
            it = m_vulkan_meshes.erase(it);
        }
        for (auto& [id, material] : m_vulkan_pbr_materials)
        {
            recycleSet(material.material_descriptor_set, m_free_material_sets);
            destroyMaterial(rhi, material);
        }
        m_vulkan_pbr_materials.clear();
        clearMaterialTextures();
    }

    void RenderResource::clearCachedAssets()
    {
        auto& rhi = static_cast<VulkanRHI&>(*m_environment_rhi);
        for (auto& entry : m_vulkan_meshes)
            destroyMesh(rhi, entry.second);
        m_vulkan_meshes.clear();
        for (auto& entry : m_vulkan_pbr_materials)
            destroyMaterial(rhi, entry.second);
        m_vulkan_pbr_materials.clear();
        clearMaterialTextures();
        for (auto* sets : {&m_free_mesh_sets, &m_free_material_sets})
        {
            for (auto* set : *sets)
                delete static_cast<VulkanDescriptorSet*>(set);
            sets->clear();
        }
    }


    void RenderResource::uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                        const RenderEntity&  render_entity,
                                                        RenderMeshData       mesh_data)
    {
        uploadMesh(*rhi, render_entity.m_mesh_asset_id, mesh_data);
    }


    void RenderResource::replaceMesh(RHI& rhi, size_t id, const RenderMeshData& data)
    {
        // ID zero is never allocated to a scene object. Stage first: uploadMesh waits for
        // the graphics queue and cleans up its own failed upload, leaving the old mesh live.
        auto& mesh = m_vulkan_meshes.at(id);
        uploadMesh(rhi, s_invalid_guid, data);
        auto incoming = m_vulkan_meshes.extract(s_invalid_guid);
        recycleSet(mesh.mesh_vertex_blending_descriptor_set, m_free_mesh_sets);
        destroyMesh(static_cast<VulkanRHI&>(rhi), mesh);
        mesh = incoming.mapped();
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
            mesh.has_wind = false;
            for (size_t i = 0; i < count; ++i)
            {
                const auto& v         = source[i];
                positions[i].position = {v.x, v.y, v.z};
                positions[i].wind     = v.wind;
                mesh.has_wind |= v.wind != 0.f;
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

    const RenderResource::MaterialTexture* RenderResource::materialTexture(RHI& rhi, const std::string& path, bool srgb)
    {
        if (path.empty())
            return nullptr;
        auto& cache = m_textures[srgb];
        if (auto found = cache.find(path); found != cache.end())
            return &found->second;
        auto pixels = loadTexture(path, srgb);
        if (!pixels)
            return nullptr;
        auto it = cache.try_emplace(path).first;
        auto& texture = it->second;
        try
        {
            texture.binding.imageLayout = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            texture.binding.sampler = rhi.getOrCreateMipmapSampler(pixels->m_width, pixels->m_height);
            rhi.createGlobalImage(texture.image, texture.binding.imageView, texture.allocation,
                                  pixels->m_width, pixels->m_height, pixels->m_pixels, pixels->m_format);
        }
        catch (...)
        {
            cache.erase(it);
            throw;
        }
        return &texture;
    }

    void RenderResource::refreshTexture(RHI& rhi, const std::string& path,
                                        const GuidAllocator<MaterialSourceDesc>& materials)
    {
        // Only touch resident textures. Both color spaces may be used by the same material.
        auto& vk = static_cast<VulkanRHI&>(rhi);
        for (const bool srgb : {false, true})
        {
            auto& cache = m_textures[srgb];
            // Force a cache miss but keep the old image alive until every matching binding is updated.
            // A failed upload restores only this color space's entry.
            auto previous = cache.extract(path);
            if (previous.empty())
                continue;
            const MaterialTexture* replacement = nullptr;
            try
            {
                replacement = materialTexture(rhi, path, srgb);
                if (!replacement)
                    throw std::runtime_error("Cannot reload texture: " + path);
            }
            catch (...)
            {
                cache.insert(std::move(previous));
                throw;
            }
            // Image upload has completed on the graphics queue. Include cached, currently hidden materials.
            auto binding = replacement->binding;
            MaterialSourceDesc source;
            for (const auto& [id, material] : m_vulkan_pbr_materials)
            {
                if (!materials.getGuidRelatedElement(id, source))
                    continue;
                const auto [base, mr, normal, ao, emissive] = resolveMaterialTextures(
                    source, [&](const std::string& file, bool color) { return file == path && color == srgb; });
                const bool matches[] = {base, mr, normal, ao, emissive};
                for (uint32_t i = 0; i < std::size(matches); ++i)
                {
                    if (!matches[i])
                        continue;
                    auto write = materialImageWrite(material.material_descriptor_set, i, binding);
                    rhi.updateDescriptorSets(1, &write, 0, nullptr);
                }
            }
            auto& old = previous.mapped();
            destroyAssetImage(vk, old.image, old.binding.imageView, old.allocation);
        }
    }

    RHIDescriptorImageInfo RenderResource::neutralTexture(RHI& rhi, std::array<uint8_t, 4> pixel)
    {
        auto [it, inserted] = m_neutral_textures.try_emplace(pixel);
        auto& texture = it->second;
        if (inserted)
        {
            try
            {
                texture.binding.imageLayout = RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                texture.binding.sampler = rhi.getOrCreateMipmapSampler(1, 1);
                rhi.createGlobalImage(texture.image, texture.binding.imageView, texture.allocation,
                                      1, 1, pixel.data(), RHI_FORMAT_R8G8B8A8_UNORM);
            }
            catch (...)
            {
                m_neutral_textures.erase(it);
                throw;
            }
        }
        return texture.binding;
    }

    void RenderResource::clearMaterialTextures()
    {
        auto& vk = static_cast<VulkanRHI&>(*m_environment_rhi);
        const auto release = [&](auto& cache) {
            for (auto& [key, texture] : cache)
                destroyAssetImage(vk, texture.image, texture.binding.imageView, texture.allocation);
            cache.clear();
        };
        for (auto& cache : m_textures)
            release(cache);
        release(m_neutral_textures);
    }

    void RenderResource::uploadMaterial(RHI& rhi, const RenderEntity& entity, const MaterialSourceDesc& source)
    {
        auto& vk = static_cast<VulkanRHI&>(rhi);
        auto [it, inserted] = m_vulkan_pbr_materials.try_emplace(entity.m_material_asset_id);
        if (!inserted)
            return;
        try
        {
            auto& now_material = it->second;
            const auto [base, mr, normal, ao, emission] = resolveMaterialTextures(
                source, [&](const std::string& path, bool srgb) { return materialTexture(rhi, path, srgb); });
            const bool packed = mr && mr == ao;

            // A small, immutable uniform can be initialized directly in mapped memory.
            MeshPerMaterialUniformBufferObject uniform {};
            uniform.is_blend          = entity.m_blend;
            uniform.is_double_sided   = entity.m_double_sided;
            uniform.baseColorFactor   = source.m_factors.m_base_color_factor;
            uniform.metallicFactor    = source.m_factors.m_metallic_factor;
            uniform.roughnessFactor   = source.m_factors.m_roughness_factor;
            uniform.normalScale       = source.m_factors.m_normal_scale;
            uniform.occlusionStrength = source.m_factors.m_occlusion_strength;
            uniform.packedORM         = packed;
            uniform.emissiveFactor    = emission ? source.m_factors.m_emissive_factor : Vector3::ZERO;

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

            auto& m = now_material;
            m.material_descriptor_set = acquireSet(vk, m_material_descriptor_set_layout, m_free_material_sets);
            RHIDescriptorBufferInfo buffer {};
            buffer.buffer = m.material_uniform_buffer;
            buffer.range = sizeof(uniform);
            RHIDescriptorImageInfo images[] = {
                base ? base->binding : neutralTexture(rhi, {255, 255, 255, 255}),
                mr ? mr->binding : neutralTexture(rhi, {255, 255, 255, 255}),
                normal ? normal->binding : neutralTexture(rhi, {128, 128, 255, 255}),
                ao ? ao->binding : neutralTexture(rhi, {255, 255, 255, 255}),
                emission ? emission->binding : neutralTexture(rhi, {0, 0, 0, 255})};
            RHIWriteDescriptorSet writes[1 + std::size(images)] {};
            writes[0].sType = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[0].dstSet = m.material_descriptor_set;
            writes[0].descriptorCount = 1;
            writes[0].descriptorType = RHI_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            writes[0].pBufferInfo = &buffer;
            for (uint32_t i = 0; i < std::size(images); ++i)
                writes[i + 1] = materialImageWrite(m.material_descriptor_set, i, images[i]);
            rhi.updateDescriptorSets(std::size(writes), writes, 0, nullptr);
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
        const auto it = m_vulkan_meshes.find(entity.m_mesh_asset_id);
        if (it == m_vulkan_meshes.end())
            throw std::runtime_error("failed to get entity mesh");
        return it->second;
    }

    VulkanPBRMaterial& RenderResource::getEntityMaterial(const RenderEntity& entity)
    {
        const auto it = m_vulkan_pbr_materials.find(entity.m_material_asset_id);
        if (it == m_vulkan_pbr_materials.end())
            throw std::runtime_error("failed to get entity material");
        return it->second;
    }
} // namespace Piccolo
