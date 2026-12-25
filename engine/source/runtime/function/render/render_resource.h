#pragma once

#include "runtime/function/render/render_resource_base.h"
#include "runtime/function/render/render_type.h"
#include "runtime/function/render/interface/rhi.h"

#include "runtime/function/render/render_common.h"
#include "runtime/function/render/light_clusters.h"

#include <vk_mem_alloc.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <vector>
#include <cmath>

namespace Piccolo
{
    class RHI;
    class RenderPassBase;
    class RenderCamera;

    struct IBLResource
    {
        RHIImage* _brdfLUT_texture_image;
        RHIImageView* _brdfLUT_texture_image_view;
        RHISampler* _brdfLUT_texture_sampler;
        VmaAllocation _brdfLUT_texture_image_allocation;

        RHIImage* _irradiance_texture_image;
        RHIImageView* _irradiance_texture_image_view;
        RHISampler* _irradiance_texture_sampler;
        VmaAllocation _irradiance_texture_image_allocation;

        RHIImage* _specular_texture_image;
        RHIImageView* _specular_texture_image_view;
        RHISampler* _specular_texture_sampler;
        VmaAllocation _specular_texture_image_allocation;

        RHIImage*     secondary_irradiance {};
        RHIImageView* secondary_irradiance_view {};
        VmaAllocation secondary_irradiance_allocation {};
        RHIImage*     secondary_specular {};
        RHIImageView* secondary_specular_view {};
        VmaAllocation secondary_specular_allocation {};
    };

    struct ColorGradingResource
    {
        RHIImage*     _color_grading_LUT_texture_image;
        RHIImageView* _color_grading_LUT_texture_image_view;
        VmaAllocation _color_grading_LUT_texture_image_allocation;
    };

    struct MeshBatchOffsets
    {
        uint32_t instances;
        uint32_t joints; // Zero for rigid batches.
    };

    struct StorageBuffer
    {
        // limits
        uint32_t _min_uniform_buffer_offset_alignment {256};
        uint32_t _min_storage_buffer_offset_alignment {256};
        uint32_t _max_storage_buffer_range {1 << 27};
        uint32_t _non_coherent_atom_size {256};

        // Keep most of the frame slice available for mesh instances and skinning.
        // This is a descriptor range. Only the live lights and indices consume space.
        uint32_t cameraRange() const
        {
            if (_global_upload_ringbuffers_size.empty())
                return _max_storage_buffer_range;
            return std::min(_max_storage_buffer_range, _global_upload_ringbuffers_size.front() / 4);
        }

        // Validate the full Vulkan descriptor range, advance only by the
        // bytes addressed by this draw. Offsets are relative to the ring.
        uint32_t         reserveFrameBytes(uint32_t frame, size_t bytes, size_t descriptor_range);
        MeshBatchOffsets uploadMeshBatch(uint32_t frame, const RenderMeshNode* const* nodes, uint32_t count);

        RHIBuffer*            _global_upload_ringbuffer;
        RHIDeviceMemory*      _global_upload_ringbuffer_memory;
        void*                 _global_upload_ringbuffer_memory_pointer;
        std::vector<uint32_t> _global_upload_ringbuffers_begin;
        std::vector<uint32_t> _global_upload_ringbuffers_end;
        std::vector<uint32_t> _global_upload_ringbuffers_size;

        RHIBuffer*       _global_null_descriptor_storage_buffer;
        RHIDeviceMemory* _global_null_descriptor_storage_buffer_memory;
    };

    struct GlobalRenderResource
    {
        IBLResource          _ibl_resource;
        ColorGradingResource _color_grading_resource;
        StorageBuffer        _storage_buffer;
    };

    class RenderResource : public RenderResourceBase
    {
    public:
        using RenderResourceBase::RenderResourceBase;

        void clear() override final;
        void clearLevelAssets(const std::array<size_t, 3>& axis_mesh_ids);
        void replaceMesh(RHI& rhi, size_t id, const RenderMeshData& data);
        void refreshTexture(RHI& rhi, const std::string& path, const GuidAllocator<MaterialSourceDesc>& materials);

        virtual void uploadGlobalRenderResource(std::shared_ptr<RHI> rhi,
                                                LevelResourceDesc    level_resource_desc) override final;

        // Between frames only. Refresh the scene and LUT descriptors on success.
        bool replaceEnvironment(std::shared_ptr<RHI> rhi, const LevelResourceDesc& desc);


        virtual void uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                    const RenderEntity&  render_entity,
                                                    RenderMeshData       mesh_data) override final;

        void uploadMaterial(RHI& rhi, const RenderEntity& entity, const MaterialSourceDesc& source);

        void updatePerFrameBuffer(const RenderScene& scene, RenderCamera& camera) override final;

        VulkanMesh& getEntityMesh(const RenderEntity& entity);

        VulkanPBRMaterial& getEntityMaterial(const RenderEntity& entity);

        void resetRingBufferOffset(uint8_t current_frame_index);

        // global rendering resource, include IBL data, global storage buffer
        GlobalRenderResource m_global_render_resource {};

        // storage buffer objects
        MeshPerframeStorageBufferObject                 m_mesh_perframe_storage_buffer_object {};
        std::vector<VulkanScenePointLight>              m_point_lights;
        LightClusters                                  m_light_clusters;
        PointLightStats                                m_point_light_stats;
        MeshInefficientPickPerframeStorageBufferObject m_mesh_inefficient_pick_perframe_storage_buffer_object;
        ParticleBillboardPerframeStorageBufferObject   m_particlebillboard_perframe_storage_buffer_object;
        ParticleCollisionPerframeStorageBufferObject   m_particle_collision_perframe_storage_buffer_object;

        // cached mesh and material
        std::map<size_t, VulkanMesh>        m_vulkan_meshes;
        std::map<size_t, VulkanPBRMaterial> m_vulkan_pbr_materials;

        // descriptor set layout in main camera pass will be used when uploading resource
        RHIDescriptorSetLayout* m_mesh_descriptor_set_layout {nullptr};
        RHIDescriptorSetLayout* m_material_descriptor_set_layout {nullptr};

    private:
        std::shared_ptr<RHI> m_environment_rhi;

        // The shared Vulkan pool cannot free individual sets. Reuse by layout across levels.
        std::vector<RHIDescriptorSet*> m_free_mesh_sets;
        std::vector<RHIDescriptorSet*> m_free_material_sets;

        void clearCachedAssets();
        void createAndMapStorageBuffer(RHI& rhi, const RHIPhysicalDeviceLimits& limits);
        void createIBLSamplers(RHI& rhi, const RHIPhysicalDeviceLimits& limits);
        bool uploadEnvironment(RHI& rhi, const LevelResourceDesc& desc, const RHIPhysicalDeviceLimits& limits);

        void uploadMesh(RHI& rhi, size_t asset_id, const RenderMeshData& mesh_data);
        struct MaterialTexture
        {
            RHIImage* image {};
            VmaAllocation allocation {};
            RHIDescriptorImageInfo binding {};
        };
        // File identity includes color space. Neutral pixels have no file and are shared by RGBA.
        std::array<std::map<std::string, MaterialTexture>, 2> m_textures;
        std::map<std::array<uint8_t, 4>, MaterialTexture> m_neutral_textures;
        const MaterialTexture* materialTexture(RHI& rhi, const std::string& path, bool srgb = false);
        RHIDescriptorImageInfo neutralTexture(RHI& rhi, std::array<uint8_t, 4> pixel);
        void clearMaterialTextures();
    };
} // namespace Piccolo
