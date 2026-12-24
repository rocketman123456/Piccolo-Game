#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"

#include "runtime/function/render/light.h"
#include "runtime/function/render/environment.h"
#include "runtime/function/render/render_common.h"
#include "runtime/function/render/render_entity.h"
#include "runtime/function/render/render_guid_allocator.h"
#include "runtime/function/render/render_object.h"
#include "runtime/function/render/render_type.h"

#include <array>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Piccolo
{
    class RenderResource;
    class RenderCamera;

    class RenderScene
    {
    public:
        // light
        AmbientLight      m_ambient_light;
        PDirectionalLight m_directional_light;
        PointLightList    m_point_light_list;
        EnvironmentState  m_environment;

        // render entities
        std::vector<RenderEntity> m_render_entities;
        CameraOcclusion           m_occlusion;

        // axis, for editor
        std::optional<RenderEntity> m_render_axis;
        std::array<size_t, 3>       m_axis_mesh_ids {};

        // visible objects (updated per frame)
        std::vector<RenderMeshNode> m_directional_light_visible_mesh_nodes;
        std::vector<RenderMeshNode> m_point_lights_visible_mesh_nodes;
        std::vector<RenderMeshNode> m_main_camera_visible_mesh_nodes;
        RenderAxisNode              m_axis_node;

        // clear
        void clear();

        // update visible objects in each frame
        void updateVisibleObjects(std::shared_ptr<RenderResource> render_resource,
                                  std::shared_ptr<RenderCamera>   camera);

        // set visible nodes ptr in render pass
        void setVisibleNodesReference();

        GuidAllocator<GameObjectPartId>&   getInstanceIdAllocator();
        GuidAllocator<MeshSourceDesc>&     getMeshAssetIdAllocator();
        GuidAllocator<MaterialSourceDesc>& getMaterialAssetdAllocator();

        RenderEntity& getOrCreateEntity(GameObjectPartId part);
        GObjectID getGObjectIDByMeshID(uint32_t mesh_id) const;
        std::optional<AxisAlignedBox> getObjectWorldBounds(GObjectID go_id) const;
        void deleteEntities(const std::unordered_set<GObjectID>& ids);
        void deleteEntityByGObjectID(GObjectID id) { deleteEntities({id}); }

        void clearForLevelReloading();

    private:
        GuidAllocator<GameObjectPartId>   m_instance_id_allocator;
        GuidAllocator<MeshSourceDesc>     m_mesh_asset_id_allocator;
        GuidAllocator<MaterialSourceDesc> m_material_asset_id_allocator;

        struct Instance
        {
            GObjectID owner;
            size_t    index;
            uint32_t  next_part;
        };
        std::unordered_map<uint32_t, Instance> m_instances;
        std::unordered_map<GObjectID, uint32_t> m_first_part;

        // Index lights rather than meshes: moving a mesh requires no index maintenance.
        struct ShadowRegion
        {
            BoundingBox bounds;
            size_t begin, end, next;
        };
        std::vector<BoundingSphere> m_shadow_lights;
        std::vector<ShadowRegion> m_shadow_regions;
        void buildShadowRegion(size_t begin, size_t end);
        bool intersectsShadowLight(const BoundingBox& bounds) const;

        void updateVisibleObjectsAxis(RenderResource& resource);
    };
} // namespace Piccolo
