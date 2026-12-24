#include "runtime/function/framework/component/mesh/mesh_component.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/res_type/data/material.h"

#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"

#include "runtime/function/render/render_resource_base.h"
#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_system.h"

#include <filesystem>

namespace Piccolo
{
    bool MeshComponent::validateResource() const
    {
        const auto& assets = g_runtime_global_context.m_asset_manager;
        const auto& render = g_runtime_global_context.m_render_system;
        for (const auto& part : m_mesh_res.m_sub_meshes)
        {
            if (!assets)
                return false;
            std::error_code error;
            const auto file = assets->getFullPath(part.m_obj_file_ref);
            if (!std::filesystem::is_regular_file(file, error) ||
                std::filesystem::file_size(file, error) == 0 || error)
            {
                LOG_ERROR("Missing or unsupported mesh {}", part.m_obj_file_ref);
                return false;
            }
            try
            {
                const MeshSourceDesc source {file.generic_string()};
                if (render)
                    render->prepareMesh(source);
                else if (m_parent_object.expired())
                {
                    AxisAlignedBox bounds;
                    RenderResourceBase::loadMeshData(source, bounds);
                }
            }
            catch (const std::runtime_error& e)
            {
                LOG_ERROR("Cannot prepare {}: {}", part.m_obj_file_ref, e.what());
                return false;
            }
            if (!part.m_material.empty() && !std::filesystem::is_regular_file(assets->getFullPath(part.m_material), error))
            {
                LOG_ERROR("Missing material {}", part.m_material);
                return false;
            }
        }
        return true;
    }

    void MeshComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;

        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        m_raw_meshes.resize(m_mesh_res.m_sub_meshes.size());

        size_t raw_mesh_count = 0;
        for (const SubMeshRes& sub_mesh : m_mesh_res.m_sub_meshes)
        {
            GameObjectPartDesc& meshComponent = m_raw_meshes[raw_mesh_count];
            meshComponent.m_mesh_desc.m_mesh_file =
                asset_manager->getFullPath(sub_mesh.m_obj_file_ref).generic_string();

            meshComponent.m_material_desc.m_with_texture = sub_mesh.m_material.empty() == false;

            if (meshComponent.m_material_desc.m_with_texture)
            {
                MaterialRes material_res;
                asset_manager->loadAsset(sub_mesh.m_material, material_res);

                meshComponent.m_material_desc.m_base_color_texture_file =
                    asset_manager->getFullPath(material_res.m_base_colour_texture_file).generic_string();
                meshComponent.m_material_desc.m_metallic_roughness_texture_file =
                    asset_manager->getFullPath(material_res.m_metallic_roughness_texture_file).generic_string();
                meshComponent.m_material_desc.m_normal_texture_file =
                    asset_manager->getFullPath(material_res.m_normal_texture_file).generic_string();
                meshComponent.m_material_desc.m_occlusion_texture_file =
                    asset_manager->getFullPath(material_res.m_occlusion_texture_file).generic_string();
                if (material_res.m_self_lit && !material_res.m_emissive_texture_file.empty())
                    meshComponent.m_material_desc.m_emissive_texture_file =
                        asset_manager->getFullPath(material_res.m_emissive_texture_file).generic_string();
            }

            auto object_space_transform = sub_mesh.m_transform.getMatrix();

            meshComponent.m_transform_desc.m_transform_matrix = object_space_transform;

            ++raw_mesh_count;
        }
    }

    void MeshComponent::tick(float delta_time)
    {
        auto object = m_parent_object.lock();
        if (!object || !g_runtime_global_context.m_render_system)
            return;
        if (!m_visible)
        {
            if (m_submitted)
            {
                g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData().addDeleteGameObject(
                    GameObjectDesc {object->getID(), {}});
                m_submitted = false;
            }
            return;
        }

        const auto* transform = object->tryGetComponent(TransformComponent);
        const auto* animation = object->tryGetComponent(AnimationComponent);
        const auto revision = animation ? animation->poseRevision() : 0;
        if (m_submitted && !transform->isDirty() && m_pose_revision == revision)
            return;
        m_pose_revision = revision;

        const auto model = transform->getMatrix();
        // Keep the local mesh descriptions immutable. Only the outgoing
        // snapshot owns the per-frame transforms and optional joint arrays.
        auto parts = m_raw_meshes;
        for (auto& part : parts)
        {
            auto& matrix = part.m_transform_desc.m_transform_matrix;
            matrix       = model * matrix;
            if (animation)
            {
                const auto& bones  = animation->getResult().node;
                auto&       joints = part.m_skeleton_animation_result.m_transforms;
                joints.reserve(bones.size() + 1);
                joints.push_back({Matrix4x4::IDENTITY});
                for (const auto& bone : bones)
                    joints.push_back({Matrix4x4(bone.transform)});
                part.m_with_animation                                = true;
                part.m_skeleton_binding_desc.m_skeleton_binding_file = part.m_mesh_desc.m_mesh_file;
            }
        }
        auto& queue = g_runtime_global_context.m_render_system->getSwapContext().getLogicSwapData();
        queue.addDirtyGameObject(GameObjectDesc {object->getID(), std::move(parts)});
        m_submitted = true;
    }
} // namespace Piccolo
