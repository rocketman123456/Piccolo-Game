#pragma once

#include "runtime/resource/res_type/components/rigid_body.h"

#include "runtime/function/framework/component/component.h"

namespace Piccolo
{
    class PhysicsScene;

    REFLECTION_TYPE(RigidBodyComponent)
    CLASS(RigidBodyComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(RigidBodyComponent)
    public:
        // postLoadResource bails out without a TransformComponent, so the loader must provide one.
        static constexpr bool requires_transform = true;
        RigidBodyComponent() = default;
        ~RigidBodyComponent() override;

        bool validateResource() const override;
        const char* resourceConstraint() const override { return "Provide a collision shape with positive dimensions"; }
        void postLoadResource(std::weak_ptr<GObject> parent_object) override;
        bool applyResourceEdit(const Reflection::FieldDescriptor&, std::string& error) override;

        void setEnabled(bool enabled, const Transform& pose);
        uint32_t getBodyID() const { return m_rigidbody_id; }
        void updateGlobalTransform(const Transform& transform, bool is_scale_dirty);
        void getShapeBoundingBoxes(std::vector<AxisAlignedBox> & out_boudning_boxes) const;

    protected:
        void createRigidBody(const Transform& global_transform);
        void removeRigidBody();

        META(Enable)
        RigidBodyComponentRes m_rigidbody_res;

        // Scene-local IDs can be reused immediately when a level is replaced.
        std::weak_ptr<PhysicsScene> m_physics_scene;
        bool m_enabled {true};
        uint32_t m_rigidbody_id {0xffffffff};
    };
} // namespace Piccolo
