#pragma once

#include "runtime/core/math/matrix4.h"
#include "runtime/function/framework/object/object_id_allocator.h"
#include "runtime/resource/res_type/data/material.h"

#include <memory>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Piccolo
{
    // Main-camera visibility only. Collision, shadow and picking passes keep the full mesh.
    struct CameraOcclusion
    {
        std::unordered_set<GObjectID> objects;
        float distance {0.f};
        float radius {0.f};
    };

    REFLECTION_TYPE(GameObjectMeshDesc)
    STRUCT(GameObjectMeshDesc, Fields)
    {
        REFLECTION_BODY(GameObjectMeshDesc)
        std::string m_mesh_file;
    };

    REFLECTION_TYPE(SkeletonBindingDesc)
    STRUCT(SkeletonBindingDesc, Fields)
    {
        REFLECTION_BODY(SkeletonBindingDesc)
        std::string m_skeleton_binding_file;
    };

    REFLECTION_TYPE(SkeletonAnimationResultTransform)
    STRUCT(SkeletonAnimationResultTransform, WhiteListFields)
    {
        REFLECTION_BODY(SkeletonAnimationResultTransform)
        Matrix4x4 m_matrix;
    };

    REFLECTION_TYPE(SkeletonAnimationResult)
    STRUCT(SkeletonAnimationResult, Fields)
    {
        REFLECTION_BODY(SkeletonAnimationResult)
        std::vector<SkeletonAnimationResultTransform> m_transforms;
    };

    REFLECTION_TYPE(GameObjectMaterialDesc)
    STRUCT(GameObjectMaterialDesc : public MaterialFactors, Fields)
    {
        REFLECTION_BODY(GameObjectMaterialDesc)
        std::string m_base_color_texture_file;
        std::string m_metallic_roughness_texture_file;
        std::string m_normal_texture_file;
        std::string m_occlusion_texture_file;
        std::string m_emissive_texture_file;
        bool        m_with_texture {false};
        bool        m_unlit_blend {false};
    };

    REFLECTION_TYPE(GameObjectTransformDesc)
    STRUCT(GameObjectTransformDesc, WhiteListFields)
    {
        REFLECTION_BODY(GameObjectTransformDesc)
        Matrix4x4 m_transform_matrix {Matrix4x4::IDENTITY};
    };

    REFLECTION_TYPE(GameObjectPartDesc)
    STRUCT(GameObjectPartDesc, Fields)
    {
        REFLECTION_BODY(GameObjectPartDesc)
        GameObjectMeshDesc      m_mesh_desc;
        GameObjectMaterialDesc  m_material_desc;
        GameObjectTransformDesc m_transform_desc;
        bool                    m_with_animation {false};
        SkeletonBindingDesc     m_skeleton_binding_desc;
        SkeletonAnimationResult m_skeleton_animation_result;
    };

    constexpr size_t k_invalid_part_id = std::numeric_limits<size_t>::max();

    struct GameObjectPartId
    {
        GObjectID m_go_id {k_invalid_gobject_id};
        size_t    m_part_id {k_invalid_part_id};

        bool   operator==(const GameObjectPartId& rhs) const { return m_go_id == rhs.m_go_id && m_part_id == rhs.m_part_id; }
        size_t getHashValue() const { return m_go_id ^ (m_part_id << 1); }
        bool   isValid() const { return m_go_id != k_invalid_gobject_id && m_part_id != k_invalid_part_id; }
    };

    // Queued frames can outlive the originating component. Never borrow its mutable data.
    using MeshParts = std::vector<GameObjectPartDesc>;
    using JointPalette = std::vector<Matrix4x4>;

    class GameObjectDesc
    {
    public:
        explicit GameObjectDesc(GObjectID id) : m_go_id(id) {}
        GameObjectDesc(GObjectID id, std::shared_ptr<const MeshParts> parts, const Matrix4x4& model,
                       std::shared_ptr<const JointPalette> joints) :
            m_go_id(id), m_parts(std::move(parts)), m_model(model), m_joints(std::move(joints))
        {}

        GObjectID getId() const { return m_go_id; }
        const auto& parts() const { return m_parts; }
        const auto& joints() const { return m_joints; }
        Matrix4x4 partTransform(size_t i) const { return m_model * (*m_parts)[i].m_transform_desc.m_transform_matrix; }

    private:
        GObjectID m_go_id;
        std::shared_ptr<const MeshParts> m_parts;
        Matrix4x4 m_model;
        std::shared_ptr<const JointPalette> m_joints;
    };
} // namespace Piccolo

template<>
struct std::hash<Piccolo::GameObjectPartId>
{
    size_t operator()(const Piccolo::GameObjectPartId& rhs) const noexcept { return rhs.getHashValue(); }
};
