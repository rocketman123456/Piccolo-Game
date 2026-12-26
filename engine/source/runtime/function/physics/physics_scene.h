#pragma once

#include "runtime/core/math/axis_aligned.h"

#include "runtime/function/physics/physics_config.h"
#include <unordered_map>

namespace JPH
{
    class PhysicsSystem;
    class JobSystem;
    class TempAllocator;
    class BroadPhaseLayerInterface;
#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
    class DebugRenderer;
#endif
} // namespace JPH

namespace Piccolo
{
    class Transform;
    class RigidBodyComponentRes;
    class RigidBodyShape;
    struct CollisionDebugShape;

    // The engine-wide handle for a Jolt body: BodyID::GetIndexAndSequenceNumber().
    static constexpr uint32_t s_invalid_rigidbody_id = 0xffffffff;

    // One contact reported by a query. Normals always point out of the hit surface,
    // distances are in caller units, and hits are sorted nearest-first.
    struct PhysicsHitInfo
    {
        Vector3  hit_position;
        Vector3  hit_normal;
        float    hit_distance {0.f};
        uint32_t body_id {s_invalid_rigidbody_id};
    };

    class PhysicsScene
    {
        struct JoltPhysics
        {
            JPH::PhysicsSystem*            m_jolt_physics_system {nullptr};
            JPH::JobSystem*                m_jolt_job_system {nullptr};
            JPH::TempAllocator*            m_temp_allocator {nullptr};
            JPH::BroadPhaseLayerInterface* m_jolt_broad_phase_layer_interface {nullptr};

            int m_collision_steps {1};
        };

    public:
        PhysicsScene(const Vector3& gravity);
        virtual ~PhysicsScene();

        const Vector3& getGravity() const { return m_config.m_gravity; }
        // Monotonic counter bumped on every body add/remove/move; cached consumers
        // (e.g. the navigation overlay) rebuild when it changes.
        size_t geometryRevision() const { return m_geometry_revision; }

        // Creates a static compound body in the NON_MOVING layer; returns s_invalid_rigidbody_id on failure.
        uint32_t createRigidBody(const Transform& global_transform, const RigidBodyComponentRes& rigidbody_actor_res);
        // Deferred removal: the body remains queryable until the next tick() drains it.
        void     removeRigidBody(uint32_t body_id);

        // Teleports a static body, rebuilding the broadphase immediately.
        void updateRigidBodyGlobalTransform(uint32_t body_id, const Transform& global_transform);

        // Concurrent sessions on one level share one kinematic body per actor.
        // acquire/move/release are refcounted on the actor key; foot is the actor's ground contact point.
        uint32_t acquireResident(size_t actor, const RigidBodyShape& shape, const Vector3& foot);
        void     moveResident(uint32_t body_id, const RigidBodyShape& shape, const Vector3& foot);
        void     releaseResident(size_t actor);

        // Layer policy for sweep(): World skips resident bodies, WorldAndResidents collides with them.
        enum class SweepFilter { World, WorldAndResidents };

        // Runs deferred removals, then one fixed-step simulation update.
        // delta_time is ignored: the step size is 1 / m_config.m_update_frequency.
        void tick(float delta_time);

        // Includes residents, except the two endpoints of the interaction.
        bool obstructed(const Vector3& origin, const Vector3& delta, uint32_t source, uint32_t target) const;

        /// cast a ray and find the hits
        /// @ray_origin: origin of ray
        /// @ray_direction: ray direction
        /// @ray_length: ray length, anything beyond this length will not be reported as a hit
        /// @out_hits: the found hits, sorted by distance
        /// @return: true if any hits found, else false
        bool
        raycast(Vector3 ray_origin, Vector3 ray_direction, float ray_length, std::vector<PhysicsHitInfo>& out_hits);

        /// cast a shape and find the hits
        /// @shape: the casted rigidbody shape
        /// @shape_transform: the initial global transform of the casted shape
        /// @sweep_direction: sweep direction
        /// @sweep_length: sweep length, anything beyond this length will not be reported as a hit
        /// @out_hits: the found hits, sorted by distance
        /// @return: true if any hits found, else false
        bool sweep(const RigidBodyShape&        shape,
                   const Matrix4x4&             shape_transform,
                   Vector3                      sweep_direction,
                   float                        sweep_length,
                   std::vector<PhysicsHitInfo>& out_hits,
                   SweepFilter                  filter = SweepFilter::World);

        /// overlap test
        /// @shape: rigidbody shape
        /// @return: true if overlapped with any rigidbodies
        bool isOverlap(const RigidBodyShape& shape, const Matrix4x4& global_transform);

        void getShapeBoundingBoxes(uint32_t body_id, std::vector<AxisAlignedBox>& out_bounding_boxes) const;
        void collectDebugShapes(std::vector<CollisionDebugShape>& shapes) const;

#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
        void drawPhysicsScene(JPH::DebugRenderer* debug_renderer);
#endif

    private:
        struct ResidentBody
        {
            uint32_t id;
            size_t   owners;
        };
        std::unordered_map<size_t, ResidentBody> m_residents;
        size_t m_geometry_revision {};

        friend class RigidBodyComponent;
        // Immediate removal used by edit paths and the resident release; callers must
        // never hold a body_id across this call.
        void removeRigidBodyNow(uint32_t body_id);

    protected:
        // One Jolt PhysicsSystem per scene; the raw pointers are released in ~PhysicsScene.
        JoltPhysics m_physics;

        PhysicsConfig m_config;

        // Bodies queued by removeRigidBody(); drained at the head of tick().
        std::vector<uint32_t> m_pending_remove_bodies;
    };
} // namespace Piccolo
