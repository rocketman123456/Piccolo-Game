#pragma once

#include "runtime/core/math/axis_aligned.h"
#include "runtime/core/math/matrix4.h"

#include "runtime/function/render/render_object.h"
#include "runtime/function/render/render_helper.h"

#include <cstdint>
#include <optional>

namespace Piccolo
{
    class RenderEntity
    {
    public:
        uint32_t  m_instance_id {0};
        const Matrix4x4& modelMatrix() const { return m_model_matrix; }
        const AxisAlignedBox& localBounds() const { return m_bounding_box; }
        const std::optional<BoundingBox>& worldBounds() const { return m_world_bounds; }
        void setGeometry(const Matrix4x4& model, const AxisAlignedBox& bounds);
        void setModelMatrix(const Matrix4x4& model);

        // mesh
        size_t                 m_mesh_asset_id {0};
        bool                   m_enable_vertex_blending {false};
        std::shared_ptr<const JointPalette> m_joint_matrices;
        std::shared_ptr<const MeshParts> m_parts;

        // material
        size_t  m_material_asset_id {0};
        bool    m_blend {false};
        bool    m_double_sided {false};
        bool    m_self_lit {false};
        Vector4 m_base_color_factor {1.0f, 1.0f, 1.0f, 1.0f};
        float   m_metallic_factor {1.0f};
        float   m_roughness_factor {1.0f};
        float   m_normal_scale {1.0f};
        float   m_occlusion_strength {1.0f};
        Vector3 m_emissive_factor {1.0f, 1.0f, 1.0f};

    private:
        Matrix4x4 m_model_matrix {Matrix4x4::IDENTITY};
        AxisAlignedBox m_bounding_box;
        std::optional<BoundingBox> m_world_bounds;
    };
} // namespace Piccolo
