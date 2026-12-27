#pragma once

#include "runtime/function/framework/component/component.h"

#include "runtime/resource/res_type/components/mesh.h"

#include "runtime/function/render/render_object.h"

#include <unordered_map>
#include <vector>

namespace Piccolo
{
    struct LevelMaterials
    {
        std::unordered_map<std::string, GameObjectMaterialDesc> resolved;
    };

    class AnimationComponent;
    class TransformComponent;

    REFLECTION_TYPE(MeshComponent)
    CLASS(MeshComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(MeshComponent)
    public:
        static constexpr bool requires_transform = true;
        static constexpr ComponentPhase phase = ComponentPhase::Render;
        MeshComponent() {};

        bool validateResource() const override;
        bool applyResourceEdit(const Reflection::FieldDescriptor&, std::string& error) override;
        const MeshComponentRes& resource() const { return m_mesh_res; }
        bool refreshMaterials(std::string& error);
        void postLoadResource(std::weak_ptr<GObject> parent_object) override;
        void bindMeshes(std::weak_ptr<GObject> parent_object, LevelMaterials* materials);

        void tick(float delta_time) override;
        void setVisible(bool visible) { m_visible = visible; }
        bool isVisible() const { return m_visible; }
        void setSkin(const SubMeshRes& skin);
        float skinHeightScale() const;
        bool fadesWhenObstructing() const { return m_fade_when_obstructing; }

    private:
        bool buildParts(LevelMaterials* materials, std::string* error);
        bool m_visible {true};
        bool m_submitted {false};
        uint64_t m_pose_revision {0};
        uint64_t m_transform_revision {0};
        // Sibling components are in-place and share this mesh's entity lifetime.
        const TransformComponent* m_transform {nullptr};
        const AnimationComponent* m_animation {nullptr};

        META(Enable, Apply="Immediate")
        bool m_fade_when_obstructing {false};

        META(Enable)
        MeshComponentRes m_mesh_res;

        std::shared_ptr<const MeshParts> m_parts;
        std::shared_ptr<const JointPalette> m_joints;
    };
} // namespace Piccolo
