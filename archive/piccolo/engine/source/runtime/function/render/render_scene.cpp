#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/render/render_pass.h"
#include "runtime/function/render/render_resource.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    void RenderEntity::setGeometry(const Matrix4x4& model, const AxisAlignedBox& bounds)
    {
        m_model_matrix = model;
        m_bounding_box = bounds;
        m_world_bounds.reset();
        const auto& lo = bounds.getMinCorner();
        const auto& hi = bounds.getMaxCorner();
        if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z)
            return;
        const auto world = BoundingBoxTransform({lo, hi}, model);
        if (std::isfinite(world.min_bound.squaredLength()) && std::isfinite(world.max_bound.squaredLength()))
            m_world_bounds = world;
    }

    void RenderEntity::setModelMatrix(const Matrix4x4& model)
    {
        if (model != m_model_matrix)
            setGeometry(model, m_bounding_box);
    }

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

    namespace
    {
        constexpr size_t lights_per_leaf = 8;
    }

    void RenderScene::buildShadowRegion(size_t begin, size_t end)
    {
        BoundingBox bounds;
        for (size_t i = begin; i < end; ++i)
        {
            const auto& sphere = m_shadow_lights[i];
            const float r = sphere.m_radius;
            const Vector3 extent {r, r, r};
            bounds.merge(sphere.m_center - extent);
            bounds.merge(sphere.m_center + extent);
        }
        const size_t index = m_shadow_regions.size();
        m_shadow_regions.push_back({bounds, begin, end, 0});
        if (end - begin > lights_per_leaf)
        {
            const auto size = bounds.max_bound - bounds.min_bound;
            size_t axis = size.x > size.y ? 0 : 1;
            if (size.z > size[axis])
                axis = 2;
            const auto middle = begin + (end - begin) / 2;
            auto first = m_shadow_lights.begin();
            std::nth_element(first + begin, first + middle, first + end, [axis](const auto& a, const auto& b) {
                return a.m_center[axis] < b.m_center[axis];
            });
            buildShadowRegion(begin, middle);
            buildShadowRegion(middle, end);
        }
        // Preorder escape index skips an entire rejected subtree without a traversal stack.
        m_shadow_regions[index].next = m_shadow_regions.size();
    }

    bool RenderScene::intersectsShadowLight(const BoundingBox& box) const
    {
        const auto hit = [&](const BoundingSphere& light) { return BoxIntersectsWithSphere(box, light); };
        const auto first = m_shadow_lights.begin();
        if (m_shadow_regions.empty())
            return std::any_of(first, m_shadow_lights.end(), hit);
        for (size_t i = 0; i < m_shadow_regions.size();)
        {
            const auto& region = m_shadow_regions[i];
            const auto& lo = region.bounds.min_bound;
            const auto& hi = region.bounds.max_bound;
            if (box.max_bound.x < lo.x || box.min_bound.x > hi.x || box.max_bound.y < lo.y ||
                box.min_bound.y > hi.y || box.max_bound.z < lo.z || box.min_bound.z > hi.z)
            {
                i = region.next;
                continue;
            }
            ++i;
            if (i == region.next && std::any_of(first + region.begin, first + region.end, hit))
                return true;
        }
        return false;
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
        m_shadow_lights.clear();
        m_shadow_regions.clear();
        if (render_resource->m_point_light_stats.allocated)
        {
            for (const auto& light : render_resource->m_point_lights)
                if (light.shadow_tile)
                    m_shadow_lights.push_back({light.position, light.radius});
            if (m_shadow_lights.size() > lights_per_leaf && m_render_entities.size() >= 64)
                buildShadowRegion(0, m_shadow_lights.size());
        }
        for (const auto& entity : m_render_entities)
        {
            // Emissive overlays fade over the underlying geometry and never block light.
            const bool overlay = entity.m_self_lit && m_environment.lighting.z > 0.f;
            if (overlay && m_environment.lighting.y == 0.f)
                continue;
            if (!entity.worldBounds())
                continue;
            const auto& world = *entity.worldBounds();
            const bool visible = TiledFrustumIntersectBox(view, world);
            const bool casts_shadow = !overlay && !entity.m_blend;
            const bool point = casts_shadow && !m_shadow_lights.empty() && intersectsShadowLight(world);
            // The sun's projection already encloses the entire level, including
            // off-screen casters. Do not cull those against the main camera.
            if ((!sun || !casts_shadow) && !point && !visible)
                continue;

            RenderMeshNode node {};
            node.node_id      = entity.m_instance_id;
            node.model_matrix = &entity.modelMatrix();
            node.ref_mesh     = &render_resource->getEntityMesh(entity);
            node.world_min    = world.min_bound;
            node.world_max    = world.max_bound;
            if (entity.m_enable_vertex_blending && node.ref_mesh->enable_vertex_blending)
            {
                node.enable_vertex_blending = true;
                node.joint_count            = static_cast<uint32_t>(entity.m_joint_matrices->size());
                node.joint_matrices         = entity.m_joint_matrices->data();
            }
            if (sun && casts_shadow)
                m_directional_light_visible_mesh_nodes.push_back(node);
            if (point)
                m_point_lights_visible_mesh_nodes.push_back(node);
            if (visible)
            {
                node.ref_material = &render_resource->getEntityMaterial(entity);
                node.blend = entity.m_blend;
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
        const auto [it, inserted] = m_instances.try_emplace(id, Instance {part.m_go_id, m_render_entities.size(), 0});
        if (inserted)
        {
            auto& head = m_first_part[part.m_go_id];
            it->second.next_part = head;
            head = id;
            m_render_entities.emplace_back().m_instance_id = id;
        }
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

        const auto head = m_first_part.find(go_id);
        if (head == m_first_part.end())
            return std::nullopt;
        std::optional<AxisAlignedBox> bounds;
        for (auto id = head->second; id != s_invalid_guid;)
        {
            const auto& part = m_instances.at(id);
            const auto& entity = m_render_entities[part.index];
            id = part.next_part;

            if (!entity.worldBounds())
                continue;
            const auto& world = *entity.worldBounds();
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
        for (auto id : ids)
            m_first_part.erase(id);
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
        m_first_part.clear();
        m_shadow_lights.clear();
        m_shadow_regions.clear();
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

            m_axis_node.model_matrix = axis.modelMatrix();
            m_axis_node.node_id      = axis.m_instance_id;

            VulkanMesh& mesh_asset             = resource.getEntityMesh(axis);
            m_axis_node.ref_mesh               = &mesh_asset;
            m_axis_node.enable_vertex_blending = axis.m_enable_vertex_blending;
        }
    }
} // namespace Piccolo
