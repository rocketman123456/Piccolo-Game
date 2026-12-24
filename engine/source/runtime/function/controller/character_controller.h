#pragma once

#include "runtime/core/math/vector3.h"
#include "runtime/resource/res_type/components/rigid_body.h"
#include "runtime/resource/res_type/data/basic_shape.h"

namespace Piccolo
{
    enum SweepPass
    {
        SWEEP_PASS_UP,
        SWEEP_PASS_SIDE,
        SWEEP_PASS_DOWN,
        SWEEP_PASS_SENSOR
    };

    class Controller
    {
    public:
        virtual ~Controller() = default;

        virtual Vector3 move(const Vector3& current_position, const Vector3& displacement) = 0;
    };

    class CharacterController : public Controller
    {
    public:
        explicit CharacterController(const Capsule& capsule, float ground_clearance = 0.f);
        bool followsGround() const { return m_ground_clearance > 0.f; }
        const RigidBodyShape& collisionShape() const { return m_rigidbody_shape; }
        bool snapToGround(class PhysicsScene& scene, Vector3& position, float descent) const;
        bool canTraverse(class PhysicsScene& scene, Vector3 from, Vector3 to) const;
        ~CharacterController() = default;

        Vector3 move(const Vector3& current_position, const Vector3& displacement) override;

    private:
        float          m_ground_clearance;
        RigidBodyShape m_rigidbody_shape;
    };
} // namespace Piccolo
