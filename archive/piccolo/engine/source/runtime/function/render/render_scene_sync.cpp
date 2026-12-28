#include "runtime/function/render/render_system.h"

#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_pipeline.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_scene.h"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace Piccolo
{
    // Stage CPU meshes separately: a failed level switch must leave the active cache usable.
    void RenderSystem::beginMeshPreparation() { m_candidate_meshes.emplace(); }

    void RenderSystem::finishMeshPreparation(bool loaded)
    {
        if (loaded)
            m_meshes.swap(*m_candidate_meshes);
        m_candidate_meshes.reset();
    }

    const AxisAlignedBox& RenderSystem::prepareMesh(const MeshSourceDesc& source)
    {
        auto& cache = m_candidate_meshes ? *m_candidate_meshes : m_meshes;
        const auto found = cache.find(source);
        if (found != cache.end())
            return found->second.bounds;

        PreparedMesh mesh;
        mesh.data = RenderResourceBase::loadMeshData(*m_assets, source, mesh.bounds);
        mesh.inspectBindings();
        return cache.emplace(source, std::move(mesh)).first->second.bounds;
    }

    void RenderSystem::PreparedMesh::inspectBindings()
    {
        const auto& buffer = data.m_skeleton_binding_buffer;
        if (!buffer)
            return;
        max_joint = 0;
        const auto* bind = static_cast<const MeshVertexBindingDataDefinition*>(buffer->m_data);
        for (size_t i = 0; i < buffer->m_size / sizeof(*bind); ++i)
        {
            const auto& b = bind[i];
            if (b.m_weight0) *max_joint = std::max(*max_joint, size_t(b.m_index0));
            if (b.m_weight1) *max_joint = std::max(*max_joint, size_t(b.m_index1));
            if (b.m_weight2) *max_joint = std::max(*max_joint, size_t(b.m_index2));
            if (b.m_weight3) *max_joint = std::max(*max_joint, size_t(b.m_index3));
        }
    }

    bool RenderSystem::matchesPalette(const MeshSourceDesc& source, size_t bones) const
    {
        const auto& cache = m_candidate_meshes ? *m_candidate_meshes : m_meshes;
        const auto& joint = cache.at(source).max_joint;
        return bones ? joint && *joint <= bones : !joint;
    }

    void RenderSystem::refreshSkinnedMesh(const MeshSourceDesc& source, size_t joints)
    {
        PreparedMesh next;
        next.data = RenderResourceBase::loadMeshData(*m_assets, source, next.bounds);
        next.inspectBindings();
        if (!next.max_joint || *next.max_joint > joints)
            throw std::runtime_error("Mesh does not match skeleton: " + source.m_mesh_file);
        publishMesh(source, std::move(next));
    }

    void RenderSystem::refreshStaticMesh(const MeshSourceDesc& source)
    {
        PreparedMesh next;
        next.data = RenderResourceBase::loadMeshData(*m_assets, source, next.bounds);
        if (next.data.m_skeleton_binding_buffer)
            throw std::runtime_error("Expected a static mesh: " + source.m_mesh_file);
        publishMesh(source, std::move(next));
    }

    void RenderSystem::publishMesh(const MeshSourceDesc& source, PreparedMesh next)
    {
        size_t id;
        if (m_render_scene && m_render_scene->getMeshAssetIdAllocator().getElementGuid(source,id))
        {
            m_render_resource->replaceMesh(*m_rhi,id,next.data);
            next.data = {};
            for (auto& entity : m_render_scene->m_render_entities)
                if (entity.m_mesh_asset_id == id) entity.setGeometry(entity.modelMatrix(),next.bounds);
        }
        m_meshes.insert_or_assign(source,std::move(next));
    }

    void RenderSystem::refreshTexture(const std::string& path)
    {
        if (m_render_scene)
            m_render_resource->refreshTexture(*m_rhi, path, m_render_scene->getMaterialAssetdAllocator());
    }

    void RenderSystem::clearForLevelReloading()
    {
        if (m_render_scene)
        {
            m_render_scene->clearForLevelReloading();
            m_render_resource->clearLevelAssets(m_render_scene->m_axis_mesh_ids);
            m_render_scene->m_point_light_list.m_lights.clear();
        }

        // Preserve emitters queued by the incoming level, discarding only the previous frame.
        m_swap_context.getRenderSwapData() = {};
        if (m_render_pipeline)
        {
            const auto& pending = m_swap_context.getLogicSwapData().m_particle_submit_request;
            m_render_pipeline->clearForLevelReloading(pending ? pending->m_emitter_descs.size() : 0);
        }
    }

    void RenderSystem::processSwapData()
    {
        auto& frame = m_swap_context.getRenderSwapData();
        // Exchange complete snapshots, then recycle the previous scene's storage for the next producer.
        m_render_scene->m_point_light_list.m_lights.swap(frame.m_point_lights);
        frame.m_point_lights.clear();

        if (frame.m_level_resource_desc)
        {
            if (m_render_resource->replaceEnvironment(m_rhi, *frame.m_level_resource_desc))
            {
                m_render_pipeline->refreshEnvironment();
                m_rendering_profile.clear();
            }
            frame.m_level_resource_desc.reset();
        }

        syncObjects(frame);
        syncCamera(frame.m_camera_swap_data);

        m_render_pipeline->processEmitters(frame);
        frame.m_particle_submit_request.reset();
        frame.m_emitter_tick_request.reset();
        frame.m_emitter_transform_request.reset();
    }

    void RenderSystem::syncObjects(RenderSwapData& frame)
    {
        if (auto& dirty = frame.m_game_object_resource_desc)
        {
            while (!dirty->isEmpty())
            {
                const auto& object = dirty->getNextProcessObject();
                // Part indices are contiguous. A live ID just past the new end means the old
                // object had more parts; rebuild its range rather than leaving stale draws.
                if (m_render_scene->getInstanceIdAllocator().hasElement({object.getId(), object.parts()->size()}))
                    m_render_scene->deleteEntityByGObjectID(object.getId());
                for (size_t i = 0; i < object.parts()->size(); ++i)
                    syncObjectPart(object, i);
                dirty->pop();
            }
            dirty.reset();
        }

        // A pending deletion is the last operation for that object in this frame.
        if (auto& deleted = frame.m_game_object_to_delete)
        {
            std::unordered_set<GObjectID> removed;
            removed.reserve(deleted->m_game_object_descs.size());
            for (const auto& object : deleted->m_game_object_descs)
                removed.insert(object.getId());
            m_render_scene->deleteEntities(removed);
            deleted.reset();
        }
    }

    void RenderSystem::syncObjectPart(const GameObjectDesc& object, size_t index)
    {
        auto& entity = m_render_scene->getOrCreateEntity({object.getId(), index});
        const auto model = object.partTransform(index);
        entity.m_joint_matrices = object.joints();
        entity.m_enable_vertex_blending = entity.m_joint_matrices && entity.m_joint_matrices->size() > 1;

        // Each load creates a fresh immutable parts list, even if the object ID is reused.
        if (entity.m_parts == object.parts())
        {
            entity.setModelMatrix(model);
            return;
        }
        const auto& part = (*object.parts())[index];
        const MeshSourceDesc mesh_source {part.m_mesh_desc.m_mesh_file};
        auto&                mesh_ids    = m_render_scene->getMeshAssetIdAllocator();
        const bool           upload_mesh = !mesh_ids.getElementGuid(mesh_source, entity.m_mesh_asset_id);
        auto&                mesh        = m_meshes.at(mesh_source);
        entity.setGeometry(model, mesh.bounds);
        if (upload_mesh)
            entity.m_mesh_asset_id = mesh_ids.allocGuid(mesh_source);

        const auto& material = part.m_material_desc;
        MaterialSourceDesc textures {material.m_base_color_texture_file, material.m_metallic_roughness_texture_file,
                                     material.m_normal_texture_file, material.m_occlusion_texture_file,
                                     material.m_emissive_texture_file, material, material.m_unlit_blend};
        const auto& source          = material.m_with_texture ? textures : m_default_material;
        entity.m_self_lit           = !source.m_emissive_file.empty();
        entity.m_blend              = material.m_unlit_blend;
        auto&       material_ids    = m_render_scene->getMaterialAssetdAllocator();
        const bool  upload_material = !material_ids.getElementGuid(source, entity.m_material_asset_id);
        if (upload_material)
            entity.m_material_asset_id = material_ids.allocGuid(source);

        // Instances share GPU assets by ID. Only the first upload consumes the CPU vertex data;
        // later instances still need the cached bounds for visibility testing.
        if (upload_mesh)
            m_render_resource->uploadGameObjectRenderResource(m_rhi, entity, std::move(mesh.data));
        if (upload_material)
            m_render_resource->uploadMaterial(*m_rhi, entity, source);
        entity.m_parts = object.parts();
    }

    void RenderSystem::syncCamera(std::optional<CameraSwapData>& camera)
    {
        // Returning to the editor without a camera request must clear the previous mask.
        m_render_scene->m_occlusion = camera ? std::move(camera->m_occlusion) : CameraOcclusion {};
        if (!camera)
            return;
        if (camera->m_fov_x)
            m_render_camera->setFOVx(*camera->m_fov_x);
        if (camera->m_view_matrix)
            m_render_camera->setMainViewMatrix(*camera->m_view_matrix);
        if (camera->m_camera_type)
            m_render_camera->setCurrentCameraType(*camera->m_camera_type);
        camera.reset();
    }
} // namespace Piccolo
