#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/render_pass.h"
#include "runtime/function/render/render_resource.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    void RenderScene::clear()
    {
        clearForLevelReloading();
        m_point_light_list.m_lights.clear();
        m_render_axis.reset();
        m_axis_mesh_ids = {};
        m_axis_node = {};
        m_instance_id_allocator.clear();
        m_mesh_asset_id_allocator.clear();
    }

    void RenderScene::updateVisibleObjects(std::shared_ptr<RenderResource> render_resource,
                                           std::shared_ptr<RenderCamera>   camera)
    {
        m_directional_light_visible_mesh_nodes.clear();
        m_point_lights_visible_mesh_nodes.clear();
        m_main_camera_visible_mesh_nodes.clear();
        updateVisibleObjectsAxis(*render_resource);

        auto&      frame                  = render_resource->m_mesh_perframe_storage_buffer_object;
        const bool sun                    = m_directional_light.m_cast_shadows && !m_render_entities.empty();
        frame.directional_light_proj_view = sun ? CalculateDirectionalLightCamera(*this, *camera) : Matrix4x4::IDENTITY;
        if (m_render_entities.empty())
            return;

        const auto  view          = CreateClusterFrustumFromMatrix(frame.proj_view_matrix, -1, 1, -1, 1, 0, 1);
        const auto& lights        = render_resource->m_point_lights;
        const bool  point_shadows = render_resource->m_point_light_stats.allocated != 0;
        for (const auto& entity : m_render_entities)
        {
            const auto& lo = entity.m_bounding_box.getMinCorner();
            const auto& hi = entity.m_bounding_box.getMaxCorner();
            if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z)
                continue;
            const auto world = BoundingBoxTransform({lo, hi}, entity.m_model_matrix);
            if (!std::isfinite(world.min_bound.squaredLength()) || !std::isfinite(world.max_bound.squaredLength()))
                continue;

            const bool visible = TiledFrustumIntersectBox(view, world);
            const bool point =
                point_shadows && std::any_of(lights.begin(), lights.end(), [&](const auto& light) {
                    return light.shadow_tile && BoxIntersectsWithSphere(world, {light.position, light.radius});
                });
            // The sun's projection already encloses the entire level, including
            // off-screen casters. Do not cull those against the main camera.
            if (!sun && !point && !visible)
                continue;

            RenderMeshNode node {};
            node.node_id      = entity.m_instance_id;
            node.model_matrix = &entity.m_model_matrix;
            node.ref_mesh     = &render_resource->getEntityMesh(entity);
            node.world_min    = world.min_bound;
            node.world_max    = world.max_bound;
            if (entity.m_enable_vertex_blending && node.ref_mesh->enable_vertex_blending &&
                !entity.m_joint_matrices.empty())
            {
                node.enable_vertex_blending = true;
                node.joint_count            = static_cast<uint32_t>(entity.m_joint_matrices.size());
                node.joint_matrices         = entity.m_joint_matrices.data();
            }
            if (sun)
                m_directional_light_visible_mesh_nodes.push_back(node);
            if (point)
                m_point_lights_visible_mesh_nodes.push_back(node);
            if (visible)
            {
                node.ref_material = &render_resource->getEntityMaterial(entity);
                if (!m_occlusion.objects.empty() && m_occlusion.objects.count(getGObjectIDByMeshID(node.node_id)))
                {
                    node.occlusion_distance = m_occlusion.distance;
                    node.occlusion_radius   = m_occlusion.radius;
                }
                m_main_camera_visible_mesh_nodes.push_back(node);
            }
        }
    }

    void RenderScene::setVisibleNodesReference()
    {
        RenderPass::m_visiable_nodes.p_directional_light_visible_mesh_nodes = &m_directional_light_visible_mesh_nodes;
        RenderPass::m_visiable_nodes.p_point_lights_visible_mesh_nodes      = &m_point_lights_visible_mesh_nodes;
        RenderPass::m_visiable_nodes.p_main_camera_visible_mesh_nodes       = &m_main_camera_visible_mesh_nodes;
        RenderPass::m_visiable_nodes.p_axis_node                            = &m_axis_node;
    }

    GuidAllocator<GameObjectPartId>& RenderScene::getInstanceIdAllocator() { return m_instance_id_allocator; }

    GuidAllocator<MeshSourceDesc>& RenderScene::getMeshAssetIdAllocator() { return m_mesh_asset_id_allocator; }

    GuidAllocator<MaterialSourceDesc>& RenderScene::getMaterialAssetdAllocator()
    {
        return m_material_asset_id_allocator;
    }

    RenderEntity& RenderScene::getOrCreateEntity(GameObjectPartId part)
    {
        const auto id             = static_cast<uint32_t>(m_instance_id_allocator.allocGuid(part));
        const auto [it, inserted] = m_instances.try_emplace(id, Instance {part.m_go_id, m_render_entities.size()});
        if (inserted)
            m_render_entities.emplace_back().m_instance_id = id;
        return m_render_entities[it->second.index];
    }

    GObjectID RenderScene::getGObjectIDByMeshID(uint32_t mesh_id) const
    {
        const auto it = m_instances.find(mesh_id);
        return it == m_instances.end() ? k_invalid_gobject_id : it->second.owner;
    }

    std::optional<AxisAlignedBox> RenderScene::getObjectWorldBounds(GObjectID go_id) const
    {
        if (go_id == k_invalid_gobject_id)
            return std::nullopt;

        std::optional<AxisAlignedBox> bounds;
        for (const auto& entity : m_render_entities)
        {
            if (getGObjectIDByMeshID(entity.m_instance_id) != go_id)
                continue;

            const auto& min = entity.m_bounding_box.getMinCorner();
            const auto& max = entity.m_bounding_box.getMaxCorner();
            if (min.x > max.x || min.y > max.y || min.z > max.z)
                continue;

            const auto world = BoundingBoxTransform({min, max}, entity.m_model_matrix);
            if (!std::isfinite(world.min_bound.squaredLength()) || !std::isfinite(world.max_bound.squaredLength()))
                continue;
            if (!bounds)
                bounds.emplace();
            bounds->merge(world.min_bound);
            bounds->merge(world.max_bound);
        }
        return bounds;
    }

    void RenderScene::deleteEntities(const std::unordered_set<GObjectID>& ids)
    {
        // A layer change may remove many objects together. Compact once and
        // preserve draw order while repairing indices of the surviving parts.
        size_t kept = 0;
        for (size_t i = 0; i < m_render_entities.size(); ++i)
        {
            auto&      entity = m_render_entities[i];
            const auto it     = m_instances.find(entity.m_instance_id);
            if (it != m_instances.end())
            {
                if (ids.count(it->second.owner))
                {
                    m_instance_id_allocator.freeGuid(entity.m_instance_id);
                    m_instances.erase(it);
                    continue;
                }
                it->second.index = kept;
            }
            if (kept != i)
                m_render_entities[kept] = std::move(entity);
            ++kept;
        }
        m_render_entities.resize(kept);
    }

    void RenderScene::clearForLevelReloading()
    {
        // Editor axes share this allocator but live across level reloads.
        for (const auto& entry : m_instances)
            m_instance_id_allocator.freeGuid(entry.first);
        m_instances.clear();
        if (m_axis_mesh_ids.front() == s_invalid_guid)
            m_mesh_asset_id_allocator.clear();
        else
        {
            for (size_t id : m_mesh_asset_id_allocator.getAllocatedGuids())
                if (std::find(m_axis_mesh_ids.begin(), m_axis_mesh_ids.end(), id) == m_axis_mesh_ids.end())
                    m_mesh_asset_id_allocator.freeGuid(id);
        }
        m_material_asset_id_allocator.clear();
        m_render_entities.clear();
        m_occlusion = {};
        m_directional_light_visible_mesh_nodes.clear();
        m_point_lights_visible_mesh_nodes.clear();
        m_main_camera_visible_mesh_nodes.clear();
    }

    void RenderScene::updateVisibleObjectsAxis(RenderResource& resource)
    {
        if (m_render_axis.has_value())
        {
            RenderEntity& axis = *m_render_axis;

            m_axis_node.model_matrix = axis.m_model_matrix;
            m_axis_node.node_id      = axis.m_instance_id;

            VulkanMesh& mesh_asset             = resource.getEntityMesh(axis);
            m_axis_node.ref_mesh               = &mesh_asset;
            m_axis_node.enable_vertex_blending = axis.m_enable_vertex_blending;
        }
    }
} // namespace Piccolo
