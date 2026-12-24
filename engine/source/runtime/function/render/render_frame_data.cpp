#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/point_shadow_atlas.h"

#include <cstring>
#include <stdexcept>

namespace Piccolo
{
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

    void RenderResource::updatePerFrameBuffer(const RenderScene& scene, RenderCamera& camera)
    {
        const auto view_matrix = camera.getViewMatrix();
        const auto proj_matrix = camera.getPersProjMatrix();
        const auto proj_view_matrix = proj_matrix * view_matrix;
        auto& collision = m_particle_collision_perframe_storage_buffer_object;
        collision.view_matrix      = view_matrix;
        collision.proj_view_matrix = proj_view_matrix;
        collision.proj_inv_matrix  = proj_matrix.inverse();

        auto& header = m_mesh_perframe_storage_buffer_object;
        header.proj_view_matrix = proj_view_matrix;
        header.inverse_proj_view_matrix = proj_view_matrix.inverse();
        header.camera_position = camera.position();
        header.ambient_light = scene.m_ambient_light.m_irradiance;
        const auto& env = scene.m_environment;
        header.ssao_params = env.ssao;
        header.wind_params = env.wind;
        header.fog_params = env.fog;
        header.fog_color = env.fog_color;
        header.environment_params = env.lighting;
        header.sky_tint = env.sky_tint;
        const auto& sources = scene.m_point_light_list;
        if (env.lighting.y > 0.f)
        {
            m_point_light_stats = preparePointLights(
                sources.m_lights, proj_view_matrix, header.camera_position, m_point_lights, sources.m_shadows_enabled);
            // Keep culling radii stable during fades so the shadow atlas remains reusable.
            if (env.lighting.y != 1.f)
                for (auto& light : m_point_lights)
                    light.intensity *= env.lighting.y;
        }
        else
        {
            m_point_lights.clear();
            m_point_light_stats = {};
        }
        const size_t bytes = sizeof(header) + m_point_lights.size() * sizeof(VulkanScenePointLight);
        const size_t range = m_global_render_resource._storage_buffer.cameraRange();
        if (bytes > range)
            throw std::runtime_error("visible point lights exceed camera storage buffer range");

        // An index table is optional. If it would overflow, the shaders evaluate
        // the full visible list so a dense cluster never silently drops lights.
        m_light_clusters.build(m_point_lights, proj_view_matrix, camera.m_znear, camera.m_zfar,
                               (range - bytes) / 16 * 4);
        m_point_light_stats.clustered = !m_light_clusters.indices.empty();
        header.point_light_num     = static_cast<uint32_t>(m_point_lights.size());
        header.cluster_columns     = m_light_clusters.indices.empty() ? 0 : LightClusters::columns;
        header.cluster_rows        = LightClusters::rows;
        header.cluster_slices      = LightClusters::slices;
        header.cluster_depth_scale = m_light_clusters.depth_scale;
        header.cluster_depth_bias  = m_light_clusters.depth_bias;

        // directional light
        header.scene_directional_light.direction =
            scene.m_directional_light.m_direction.normalisedCopy();
        header.scene_directional_light.color = scene.m_directional_light.m_color;

        // pick pass view projection matrix
        m_mesh_inefficient_pick_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;
        m_mesh_inefficient_pick_perframe_storage_buffer_object.wind_params = header.wind_params;

        m_particlebillboard_perframe_storage_buffer_object.proj_view_matrix = proj_view_matrix;
        m_particlebillboard_perframe_storage_buffer_object.right_direction  = camera.right();
        m_particlebillboard_perframe_storage_buffer_object.foward_direction = camera.forward();
        m_particlebillboard_perframe_storage_buffer_object.up_direction     = camera.up();
    }

    void RenderResource::resetRingBufferOffset(uint8_t current_frame_index)
    {
        m_global_render_resource._storage_buffer._global_upload_ringbuffers_end[current_frame_index] =
            m_global_render_resource._storage_buffer._global_upload_ringbuffers_begin[current_frame_index];
    }

    void RenderResource::createAndMapStorageBuffer(RHI& rhi, const RHIPhysicalDeviceLimits& limits)
    {
        auto& storage = m_global_render_resource._storage_buffer;
        const uint32_t frames_in_flight = rhi.getMaxFramesInFlight();
        storage._min_uniform_buffer_offset_alignment =
            static_cast<uint32_t>(limits.minUniformBufferOffsetAlignment);
        storage._min_storage_buffer_offset_alignment =
            static_cast<uint32_t>(limits.minStorageBufferOffsetAlignment);
        storage._max_storage_buffer_range = limits.maxStorageBufferRange;
        storage._non_coherent_atom_size = limits.nonCoherentAtomSize;

        constexpr uint32_t global_storage_buffer_size = 128 * 1024 * 1024;
        rhi.createBuffer(global_storage_buffer_size,
                          RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                          RHI_MEMORY_PROPERTY_HOST_VISIBLE_BIT | RHI_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          storage._global_upload_ringbuffer,
                          storage._global_upload_ringbuffer_memory);

        storage._global_upload_ringbuffers_begin.resize(frames_in_flight);
        storage._global_upload_ringbuffers_end.resize(frames_in_flight);
        storage._global_upload_ringbuffers_size.resize(frames_in_flight);
        for (uint32_t i = 0; i < frames_in_flight; ++i)
        {
            const auto begin = uint64_t(global_storage_buffer_size) * i / frames_in_flight;
            const auto end   = uint64_t(global_storage_buffer_size) * (i + 1) / frames_in_flight;
            storage._global_upload_ringbuffers_begin[i] = static_cast<uint32_t>(begin);
            storage._global_upload_ringbuffers_size[i] = static_cast<uint32_t>(end - begin);
        }

        // Rigid meshes still require a bound joint descriptor.
        rhi.createBuffer(64,
                          RHI_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                          0,
                          storage._global_null_descriptor_storage_buffer,
                          storage._global_null_descriptor_storage_buffer_memory);

        if (!rhi.mapMemory(storage._global_upload_ringbuffer_memory,
                            0,
                            RHI_WHOLE_SIZE,
                            0,
                            &storage._global_upload_ringbuffer_memory_pointer))
            throw std::runtime_error("Map frame storage");
    }
} // namespace Piccolo
