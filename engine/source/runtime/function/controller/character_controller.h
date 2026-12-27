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

    // A movement strategy: turning a desired displacement into a collided final position.
    class Controller
    {
    public:
        virtual ~Controller() = default;

        virtual Vector3 move(const Vector3& current_position, const Vector3& displacement) = 0;
    };

    // Collision resolution for a character mover.
    //
    // Coordinate contract: positions are the actor's foot point (the capsule's bottom
    // hemisphere base), and +Z is up. The capsule shape is authored lying along Z and
    // stored rotated to Y in m_local_transform so JPH's default capsule axis matches.
    class CharacterController : public Controller
    {
    public:
        explicit CharacterController(const Capsule& capsule, float ground_clearance = 0.f);
        explicit CharacterController(const AxisAlignedBox& bounds);
        void orientBox(const Quaternion& rotation);
        // Grounded movers (clearance > 0) snap to physical floors; others use the legacy Z=0 plane.
        bool followsGround() const { return m_ground_clearance > 0.f; }
        static constexpr float maxGrade = .65f;
        const RigidBodyShape& collisionShape() const { return m_rigidbody_shape; }
        // Pulls position down onto a walkable floor within `descent`; true when grounded.
        bool snapToGround(class PhysicsScene& scene, Vector3& position, float descent) const;
        // True when a straight sweep from `from` to `to` stays collision-free.
        bool canTraverse(class PhysicsScene& scene, Vector3 from, Vector3 to) const;
        ~CharacterController() = default;

        // Iteratively sweeps the shape, consuming displacement until blocked or spent.
        Vector3 move(const Vector3& current_position, const Vector3& displacement) override;

    private:
        // Distance kept between the resolved foot and the floor while grounded.
        float          m_ground_clearance;
        // The mover's collision shape; scale is UNIT_SCALE, so identity query scaling applies.
        RigidBodyShape m_rigidbody_shape;
    };
} // namespace Piccolo
