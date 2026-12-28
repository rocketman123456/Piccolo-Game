#include "runtime/function/framework/component/mesh/mesh_component.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/asset_manager/material_asset.h"

#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"

#include "runtime/function/render/render_resource_base.h"
#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_system.h"

#include <filesystem>
#include <string_view>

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
                    RenderResourceBase::loadMeshData(*assets, source, bounds);
                }
            }
            catch (const std::runtime_error& e)
            {
                LOG_ERROR("Cannot prepare {}: {}", part.m_obj_file_ref, e.what());
                return false;
            }
            if (!part.m_material.empty())
            {
                MaterialRes resolved;
                std::string issue;
                if (!resolveMaterial(*assets, part.m_material, nullptr, resolved, issue))
                {
                    LOG_ERROR("{}", issue);
                    return false;
                }
            }
        }
        return true;
    }

    void MeshComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        bindMeshes(parent_object, nullptr);
    }

    void MeshComponent::bindMeshes(std::weak_ptr<GObject> parent_object, LevelMaterials* materials)
    {
        m_parent_object = parent_object;

        const auto object = parent_object.lock();
        m_transform = object ? object->tryGetComponent(TransformComponent) : nullptr;
        m_animation = object ? object->tryGetComponent(AnimationComponent) : nullptr;
        buildParts(materials, nullptr);
    }

    bool MeshComponent::applyResourceEdit(const Reflection::FieldDescriptor& spec, std::string& error)
    {
        if (m_parent_object.expired())
            return true; // Detached, not yet activated; bindMeshes will see the edited data.
        if (std::string_view(spec.apply) == "Immediate")
            return true;
        if (*spec.assetType && !validateResource())
        {
            error += "Invalid mesh or material reference";
            return false;
        }
        const auto& ctx = g_runtime_global_context;
        if (std::string_view(spec.assetType) == "Mesh" && ctx.m_render_system)
        {
            const size_t bones = m_animation ? m_animation->getSkeleton().getBonesCount() : 0;
            for (const auto& part : m_mesh_res.m_sub_meshes)
            {
                const MeshSourceDesc source {ctx.m_asset_manager->getFullPath(part.m_obj_file_ref).generic_string()};
                if (!ctx.m_render_system->matchesPalette(source, bones))
                {
                    error += "Mesh does not match the object's animation skeleton";
                    return false;
                }
            }
        }
        return refreshMaterials(error);
    }

    bool MeshComponent::refreshMaterials(std::string& error)
    {
        return buildParts(nullptr, &error);
    }

    bool MeshComponent::buildParts(LevelMaterials* materials, std::string* error)
    {
        const auto& asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        auto parts = std::make_shared<MeshParts>(m_mesh_res.m_sub_meshes.size());

        size_t raw_mesh_count = 0;
        for (const SubMeshRes& sub_mesh : m_mesh_res.m_sub_meshes)
        {
            GameObjectPartDesc& meshComponent = (*parts)[raw_mesh_count];
            meshComponent.m_mesh_desc.m_mesh_file =
                asset_manager->getFullPath(sub_mesh.m_obj_file_ref).generic_string();

            meshComponent.m_transform_desc.m_transform_matrix = sub_mesh.m_transform.getMatrix();
            ++raw_mesh_count;
            if (!sub_mesh.m_material.empty())
            {
                if (materials)
                {
                    const auto found = materials->resolved.find(sub_mesh.m_material);
                    if (found != materials->resolved.end())
                    {
                        meshComponent.m_material_desc = found->second;
                        continue;
                    }
                }
                meshComponent.m_material_desc.m_with_texture = true;
                MaterialRes material_res;
                std::string issue;
                if (!resolveMaterial(*asset_manager, sub_mesh.m_material, nullptr, material_res, issue))
                {
                    if (error) *error += issue;
                    else LOG_ERROR("{}", issue);
                    return false;
                }
                auto& desc = meshComponent.m_material_desc;
                static_cast<MaterialFactors&>(desc) = material_res;
                desc.m_unlit_blend = material_res.m_unlit_blend;
                const auto texture = [&](const std::string& url) {
                    return url.empty() ? std::string() : asset_manager->getFullPath(url).generic_string();
                };
                desc.m_base_color_texture_file = texture(material_res.m_base_colour_texture_file);
                desc.m_metallic_roughness_texture_file = texture(material_res.m_metallic_roughness_texture_file);
                desc.m_normal_texture_file = texture(material_res.m_normal_texture_file);
                desc.m_occlusion_texture_file = texture(material_res.m_occlusion_texture_file);
                if (material_res.m_self_lit) desc.m_emissive_texture_file = texture(material_res.m_emissive_texture_file);
                if (materials)
                    materials->resolved.emplace(sub_mesh.m_material, meshComponent.m_material_desc);
            }
        }
        m_parts = std::move(parts);
        m_joints.reset();
        m_submitted = false;
        return true;
    }

    float MeshComponent::skinHeightScale() const
    {
        if (!m_parts || m_parts->empty()) return 1.f;
        const auto& m=m_parts->front().m_transform_desc.m_transform_matrix;
        return Vector3(m[0][2],m[1][2],m[2][2]).length();
    }

    // Runtime presentation only. Do not turn a shared appearance into a serialized scene override.
    void MeshComponent::setSkin(const SubMeshRes& skin)
    {
        if (!m_parts || m_parts->empty()) return;
        auto parts = std::make_shared<MeshParts>(*m_parts);
        auto& part = parts->front();
        part.m_mesh_desc.m_mesh_file = g_runtime_global_context.m_asset_manager->getFullPath(skin.m_obj_file_ref).generic_string();
        if (auto& render = g_runtime_global_context.m_render_system)
            render->prepareMesh({part.m_mesh_desc.m_mesh_file});
        part.m_transform_desc.m_transform_matrix = skin.m_transform.getMatrix();
        m_parts = std::move(parts);
        if (m_visible) m_submitted = false;
    }

    void MeshComponent::setPartRotations(size_t first,const Quaternion* rotations,size_t count)
    {
        // The render thread can still be reading the previous snapshot.
        auto parts=std::make_shared<MeshParts>(*m_parts);
        for (size_t i=0;i<count;++i)
        {
            auto pose=m_mesh_res.m_sub_meshes.at(first+i).m_transform;
            pose.m_rotation=pose.m_rotation*rotations[i];
            parts->at(first+i).m_transform_desc.m_transform_matrix=pose.getMatrix();
        }
        m_parts=std::move(parts);
        if (m_visible) m_submitted=false;
    }

    void MeshComponent::setPartTransforms(size_t first,const Transform* transforms,size_t count)
    {
        auto parts=std::make_shared<MeshParts>(*m_parts);
        for (size_t i=0;i<count;++i)
            parts->at(first+i).m_transform_desc.m_transform_matrix=transforms[i].getMatrix();
        m_parts=std::move(parts);
        if (m_visible) m_submitted=false;
    }

    void MeshComponent::tick(float delta_time)
    {
        const auto& render = g_runtime_global_context.m_render_system;
        if (!render || !m_parts || (!m_visible && !m_submitted) || !m_transform)
            return;
        if (m_visible && m_submitted && m_transform_revision == m_transform->revision() &&
            (!m_animation || m_pose_revision == m_animation->poseRevision()))
            return;

        const auto object = m_parent_object.lock();
        if (!object)
            return;
        auto& queue = render->getSwapContext().getLogicSwapData();
        if (!m_visible)
        {
            queue.addDeleteGameObject(GameObjectDesc {object->getID()});
            m_submitted = false;
            return;
        }

        if (m_animation && (!m_submitted || m_pose_revision != m_animation->poseRevision()))
        {
            const auto& bones = m_animation->getResult().node;
            auto joints = std::make_shared<JointPalette>();
            joints->reserve(bones.size() + 1);
            joints->push_back(Matrix4x4::IDENTITY);
            for (const auto& bone : bones)
                joints->emplace_back(bone.transform);
            m_joints = std::move(joints);
        }
        queue.addDirtyGameObject(GameObjectDesc {object->getID(), m_parts, m_transform->getMatrix(), m_joints});
        m_transform_revision = m_transform->revision();
        m_pose_revision = m_animation ? m_animation->poseRevision() : 0;
        m_submitted = true;
    }
} // namespace Piccolo
