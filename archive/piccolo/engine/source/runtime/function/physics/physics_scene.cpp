#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/physics/collision_debug_shape.h"

#include "core/base/macro.h"

#include "runtime/resource/res_type/components/rigid_body.h"

#include "runtime/function/physics/jolt/utils.h"
#include "runtime/function/physics/physics_config.h"

#include "Jolt/Jolt.h"

#include "Jolt/Core/JobSystem.h"
#include "Jolt/Core/JobSystemThreadPool.h"
#include "Jolt/Core/TempAllocator.h"

#include "Jolt/Physics/Body/BodyCreationSettings.h"
#include "Jolt/Physics/Collision/CastResult.h"
#include "Jolt/Physics/Collision/CollideShape.h"
#include "Jolt/Physics/Collision/CollisionCollectorImpl.h"
#include "Jolt/Physics/Collision/NarrowPhaseQuery.h"
#include "Jolt/Physics/Collision/RayCast.h"
#include "Jolt/Physics/Collision/Shape/BoxShape.h"
#include "Jolt/Physics/Collision/Shape/CapsuleShape.h"
#include "Jolt/Physics/Collision/Shape/CompoundShapeVisitors.h"
#include "Jolt/Physics/Collision/Shape/SphereShape.h"
#include "Jolt/Physics/Collision/Shape/StaticCompoundShape.h"
#include "Jolt/Physics/Collision/ShapeCast.h"
#include "Jolt/Physics/PhysicsSystem.h"

namespace Piccolo
{
    namespace
    {
        // Scene-query layer policy: resident bodies are invisible to every cast unless a
        // caller explicitly opts in via SweepFilter::WorldAndResidents (character movement).
        class QueryLayers final : public JPH::ObjectLayerFilter
        {
        public:
            explicit QueryLayers(PhysicsScene::SweepFilter filter = PhysicsScene::SweepFilter::World) : m_filter(filter) {}
            bool ShouldCollide(JPH::ObjectLayer layer) const override
            {
                return layer != Layers::RESIDENT || m_filter == PhysicsScene::SweepFilter::WorldAndResidents;
            }
        private:
            PhysicsScene::SweepFilter m_filter;
        };
    }

    PhysicsScene::PhysicsScene(const Vector3& gravity)
    {
        // The engine treats a raw BodyID sequence number as the body handle; both must agree on the invalid encoding.
        static_assert(s_invalid_rigidbody_id == JPH::BodyID::cInvalidBodyID);

        // PhysicsSystem retains references to these stateless filters, so they must outlive every scene.
        static const ObjectPairFilter object_filter;
        static const BroadPhaseFilter broad_phase_filter;

        m_physics.m_jolt_physics_system              = new JPH::PhysicsSystem();
        m_physics.m_jolt_broad_phase_layer_interface = new BPLayerInterfaceImpl();

        m_physics.m_jolt_job_system =
            new JPH::JobSystemThreadPool(m_config.m_max_job_count,
                                         m_config.m_max_barrier_count,
                                         static_cast<int>(m_config.m_max_concurrent_job_count));

        // 16 MiB scratch arena reused by every collision step; sized for worst-frame contact data.
        m_physics.m_temp_allocator = new JPH::TempAllocatorImpl(16 * 1024 * 1024);

        m_physics.m_jolt_physics_system->Init(m_config.m_max_body_count,
                                              m_config.m_body_mutex_count,
                                              m_config.m_max_body_pairs,
                                              m_config.m_max_contact_constraints,
                                              *(m_physics.m_jolt_broad_phase_layer_interface),
                                              broad_phase_filter,
                                              object_filter);
        // PhysicsSettings defaults are tuned for typical simulations; do not override per scene.
        m_physics.m_jolt_physics_system->SetPhysicsSettings(JPH::PhysicsSettings());

        m_physics.m_jolt_physics_system->SetGravity(toVec3(gravity));
        m_config.m_gravity = gravity;
    }

    PhysicsScene::~PhysicsScene()
    {
        delete m_physics.m_jolt_physics_system;
        delete m_physics.m_jolt_job_system;
        delete m_physics.m_temp_allocator;
        delete m_physics.m_jolt_broad_phase_layer_interface;
    }
    void PhysicsScene::tick(float delta_time)
    {
        // Deferred removals land before the simulation step so no cast ever sees a destroyed handle.
        for (uint32_t body_id : m_pending_remove_bodies)
            removeRigidBodyNow(body_id);
        m_pending_remove_bodies.clear();
        // delta_time is advisory: Jolt runs a fixed step at m_update_frequency for determinism.
        const float time_step = 1.f / m_config.m_update_frequency;
        m_physics.m_jolt_physics_system->Update(time_step,
                                                m_physics.m_collision_steps,
                                                m_physics.m_temp_allocator,
                                                m_physics.m_jolt_job_system);
    }

    uint32_t PhysicsScene::createRigidBody(const Transform&             global_transform,
                                           const RigidBodyComponentRes& rigidbody_actor_res)
    {
        JPH::BodyInterface& body_interface = m_physics.m_jolt_physics_system->GetBodyInterface();

        // Bake the object scale into each leaf shape and keep the compound unscaled: Jolt
        // decomposes rotation only, so per-shape scale must be extracted here, not inherited.
        JPH::Ref<JPH::StaticCompoundShapeSettings> compound = new JPH::StaticCompoundShapeSettings;
        compound->mSubShapes.reserve(rigidbody_actor_res.m_shapes.size());
        const auto model = global_transform.getMatrix();
        for (const auto& shape : rigidbody_actor_res.m_shapes)
        {
            const auto& local = shape.m_local_transform;
            const auto transform = model.concatenateAffine(local.getMatrix());
            Vector3 position, scale;
            Quaternion rotation;
            transform.decomposition(position, scale, rotation);
            JPH::Ref<JPH::Shape> child = toShape(shape, scale);
            if (child)
                compound->AddShape(toVec3(local.m_position * scale), toQuat(local.m_rotation), child);
        }
        if (compound->mSubShapes.empty())
        {
            LOG_ERROR("Create JPH Shapes Failed");
            return JPH::BodyID::cInvalidBodyID;
        }

        // World bodies are static, immovable collision geometry placed at authoring time.
        JPH::Body* jph_body = body_interface.CreateBody(JPH::BodyCreationSettings(compound,
                                                                                  toVec3(global_transform.m_position),
                                                                                  toQuat(global_transform.m_rotation),
                                                                                  JPH::EMotionType::Static,
                                                                                  Layers::NON_MOVING));

        if (jph_body == nullptr)
        {
            LOG_ERROR("Create JPH Body Failed");
            return JPH::BodyID::cInvalidBodyID;
        }

        body_interface.AddBody(jph_body->GetID(), JPH::EActivation::Activate);
        // Static bodies never move again; the revision only signals broadphase caches to rebuild.
        ++m_geometry_revision;
        LOG_INFO("Add Body: {}", jph_body->GetID().GetIndexAndSequenceNumber());

        return jph_body->GetID().GetIndexAndSequenceNumber();
    }

    uint32_t PhysicsScene::acquireResident(size_t actor, const RigidBodyShape& shape, const Vector3& foot)
    {
        // Reference-counted per actor: the first caller creates the body, later ones share it.
        if (auto it = m_residents.find(actor); it != m_residents.end())
        {
            ++it->second.owners;
            return it->second.id;
        }
        const auto& local = shape.m_local_transform;
        JPH::Ref<JPH::Shape> capsule = toShape(shape, local.m_scale);
        // Kinematic so the simulation never integrates it; position is driven only by moveResident.
        const JPH::BodyCreationSettings settings(capsule, toVec3(foot + local.m_position), toQuat(local.m_rotation),
                                                  JPH::EMotionType::Kinematic, Layers::RESIDENT);
        auto& bodies = m_physics.m_jolt_physics_system->GetBodyInterface();
        const auto id = bodies.CreateAndAddBody(settings, JPH::EActivation::DontActivate).GetIndexAndSequenceNumber();
        if (id != s_invalid_rigidbody_id)
            m_residents.emplace(actor, ResidentBody {id, 1});
        return id;
    }

    void PhysicsScene::moveResident(uint32_t body_id, const RigidBodyShape& shape, const Vector3& foot)
    {
        // WhenChanged skips the broadphase write when the actor did not actually move.
        const auto& local = shape.m_local_transform;
        m_physics.m_jolt_physics_system->GetBodyInterface().SetPositionAndRotationWhenChanged(
            JPH::BodyID(body_id), toVec3(foot + local.m_position), toQuat(local.m_rotation), JPH::EActivation::DontActivate);
    }

    void PhysicsScene::releaseResident(size_t actor)
    {
        // Only the last owner destroys the body; removeRigidBodyNow makes it vanish before this frame's casts.
        const auto it = m_residents.find(actor);
        if (--it->second.owners == 0)
        {
            removeRigidBodyNow(it->second.id);
            m_residents.erase(it);
        }
    }

    // Deferred variant for destruction paths: the body stays queryable until the next tick.
    void PhysicsScene::removeRigidBody(uint32_t body_id) { m_pending_remove_bodies.push_back(body_id); }

    void PhysicsScene::updateRigidBodyGlobalTransform(uint32_t body_id, const Transform& global_transform)
    {
        JPH::BodyInterface& body_interface = m_physics.m_jolt_physics_system->GetBodyInterface();

        // Broadphase must rebuild before the next query reads the moved bounds.
        ++m_geometry_revision;
        body_interface.SetPositionAndRotation(JPH::BodyID(body_id),
                                              toVec3(global_transform.m_position),
                                              toQuat(global_transform.m_rotation),
                                              JPH::EActivation::Activate);
    }

    // Immediate removal for edit paths: scale or layer changes must be visible to this frame's casts.
    void PhysicsScene::removeRigidBodyNow(uint32_t body_id)
    {
        JPH::BodyInterface& body_interface = m_physics.m_jolt_physics_system->GetBodyInterface();
        LOG_INFO("Remove Body {}", body_id)
        // Remove before Destroy: Jolt requires the body to leave the broadphase first.
        body_interface.RemoveBody(JPH::BodyID(body_id));
        ++m_geometry_revision;
        body_interface.DestroyBody(JPH::BodyID(body_id));
    }

    bool PhysicsScene::obstructed(const Vector3& origin, const Vector3& delta, uint32_t source, uint32_t target) const
    {
        struct ExcludeEndpoints final : JPH::BodyFilter
        {
            uint32_t a, b;
            ExcludeEndpoints(uint32_t a, uint32_t b) : a(a), b(b) {}
            bool ShouldCollide(const JPH::BodyID& body) const override
            {
                const auto id = body.GetIndexAndSequenceNumber();
                return id != a && id != b;
            }
        };
        JPH::RayCastResult hit;
        const auto& query = m_physics.m_jolt_physics_system->GetNarrowPhaseQuery();
        return query.CastRay({toVec3(origin), toVec3(delta)}, hit, {}, {}, ExcludeEndpoints(source, target));
    }

    bool PhysicsScene::raycast(Vector3                      ray_origin,
                               Vector3                      ray_directory,
                               float                        ray_length,
                               std::vector<PhysicsHitInfo>& out_hits)
    {
        const JPH::NarrowPhaseQuery& scene_query = m_physics.m_jolt_physics_system->GetNarrowPhaseQuery();

        JPH::RRayCast ray;
        ray.mOrigin    = toVec3(ray_origin);
        ray.mDirection = toVec3(ray_directory.normalisedCopy() * ray_length);

        JPH::RayCastSettings raycast_setting;

        JPH::AllHitCollisionCollector<JPH::CastRayCollector> collector;

        scene_query.CastRay(ray, raycast_setting, collector, {}, QueryLayers {});
        out_hits.resize(collector.mHits.size());
        if (out_hits.empty())
            return false;
        // Sort first, then fill: the collector's own ordering is unspecified before Sort().
        if (out_hits.size() > 1)
            collector.Sort();

        for (size_t index = 0; index < out_hits.size(); ++index)
        {
            const auto& cast_result = collector.mHits[index];

            PhysicsHitInfo& hit = out_hits[index];
            hit.hit_position    = toVec3(ray.mOrigin + cast_result.mFraction * ray.mDirection);
            // mDirection already carries ray_length, so the fraction rescales to caller units.
            hit.hit_distance    = cast_result.mFraction * ray_length;
            hit.body_id         = cast_result.mBodyID.GetIndexAndSequenceNumber();

            // Surface normals need the body lock; the hit record itself does not.
            JPH::BodyLockRead body_lock(m_physics.m_jolt_physics_system->GetBodyLockInterface(), cast_result.mBodyID);
            const JPH::Body&  hit_body = body_lock.GetBody();

            hit.hit_normal =
                toVec3(hit_body.GetWorldSpaceSurfaceNormal(cast_result.mSubShapeID2, toVec3(hit.hit_position)));
        }

        return true;
    }

    bool PhysicsScene::sweep(const RigidBodyShape&        shape,
                             const Matrix4x4&             shape_transform,
                             Vector3                      sweep_direction,
                             float                        sweep_length,
                             std::vector<PhysicsHitInfo>& out_hits,
                             SweepFilter                  filter)
    {
        const JPH::NarrowPhaseQuery& scene_query = m_physics.m_jolt_physics_system->GetNarrowPhaseQuery();

        // Full local-to-world of the leaf: caller's body transform times the shape's local offset.
        const Matrix4x4 shape_global_transform = shape_transform * shape.m_local_transform.getMatrix();

        Vector3    global_position, global_scale;
        Quaternion global_rotation;

        // Global position/rotation seed the cast pose; the scale must feed toShape instead, since
        // Jolt's CastShape applies mScale in the shape's local space around its center of mass.
        shape_global_transform.decomposition(global_position, global_scale, global_rotation);

        JPH::Ref<JPH::Shape> jph_shape = toShape(shape, global_scale);

        if (jph_shape == nullptr)
        {
            out_hits.clear();
            return false;
        }

        // The scale is already baked into jph_shape's extents, so the cast scale is exactly 1.
        // sFromWorldTransform shifts the world pose to a center-of-mass pose, as Jolt requires.
        JPH::RShapeCast shape_cast =
            JPH::RShapeCast::sFromWorldTransform(jph_shape,
                                                JPH::Vec3::sReplicate(1.f),
                                                toMat44(shape_global_transform),
                                                toVec3(sweep_direction.normalisedCopy() * sweep_length));

        JPH::AllHitCollisionCollector<JPH::CastShapeCollector> collector;
        JPH::ShapeCastSettings settings;
        settings.mReturnDeepestPoint = true;
        scene_query.CastShape(shape_cast, settings, JPH::RVec3::sZero(), collector, {}, QueryLayers(filter));
        out_hits.resize(collector.mHits.size());
        if (out_hits.empty())
            return false;
        if (out_hits.size() > 1)
            collector.Sort();

        for (size_t index = 0; index < out_hits.size(); ++index)
        {
            const auto& sweep_result = collector.mHits[index];

            PhysicsHitInfo& hit = out_hits[index];
            hit.hit_position    = toVec3(sweep_result.mContactPointOn2);
            // Jolt reports the axis pointing into the obstacle. Match raycast's outward normal.
            hit.hit_normal      = toVec3(-sweep_result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero()));
            hit.hit_distance    = sweep_result.mFraction * sweep_length;
            hit.body_id         = sweep_result.mBodyID2.GetIndexAndSequenceNumber();
        }

        return true;
    }

    bool PhysicsScene::isOverlap(const RigidBodyShape& shape, const Matrix4x4& global_transform)
    {
        const JPH::NarrowPhaseQuery& scene_query = m_physics.m_jolt_physics_system->GetNarrowPhaseQuery();

        // Same decomposition contract as sweep(): scale is baked into the leaf shape, not the query.
        const Matrix4x4 shape_global_transform = global_transform * shape.m_local_transform.getMatrix();

        Vector3    global_position, global_scale;
        Quaternion global_rotation;

        shape_global_transform.decomposition(global_position, global_scale, global_rotation);

        JPH::Ref<JPH::Shape> jph_shape = toShape(shape, global_scale);

        if (jph_shape == nullptr)
        {
            return false;
        }

        // Any-hit suffices: overlap is a binary question, no hit data is consumed.
        JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> collector;
        scene_query.CollideShape(jph_shape,
                                 JPH::Vec3::sReplicate(1.0f),
                                 toMat44(shape_global_transform),
                                 JPH::CollideShapeSettings(),
                                 JPH::RVec3::sZero(),
                                 collector, {}, QueryLayers {});

        return collector.HadHit();
    }

    void PhysicsScene::collectDebugShapes(std::vector<CollisionDebugShape>& shapes) const
    {
        struct Collector final : JPH::TransformedShapeCollector
        {
            explicit Collector(std::vector<CollisionDebugShape>& shapes) : output(shapes) {}
            void OnBody(const JPH::Body& body) override { resident = body.GetObjectLayer() == Layers::RESIDENT; }
            void AddHit(const ResultType& shape) override
            {
                using Type = CollisionDebugShape::Type;
                const auto scale = shape.GetShapeScale().Abs();
                const auto append = [&](Type type, Vector3 dimensions) {
                    output.push_back({type, toVec3(shape.mShapePositionCOM), toQuat(shape.mShapeRotation),
                                      dimensions, resident});
                };
                switch (shape.mShape->GetSubType())
                {
                    case JPH::EShapeSubType::Box:
                    {
                        const auto& box = static_cast<const JPH::BoxShape&>(*shape.mShape);
                        append(Type::Box, toVec3(box.GetHalfExtent() * scale));
                        break;
                    }
                    case JPH::EShapeSubType::Sphere:
                    {
                        const auto& sphere = static_cast<const JPH::SphereShape&>(*shape.mShape);
                        append(Type::Sphere, {sphere.GetRadius() * scale.GetX(), 0, 0});
                        break;
                    }
                    case JPH::EShapeSubType::Capsule:
                    {
                        const auto& capsule = static_cast<const JPH::CapsuleShape&>(*shape.mShape);
                        append(Type::Capsule, {capsule.GetRadius() * scale.GetX(),
                                               capsule.GetHalfHeightOfCylinder() * scale.GetY(), 0});
                        break;
                    }
                    default: break;
                }
            }
            std::vector<CollisionDebugShape>& output;
            bool resident {false};
        } collector(shapes);

        shapes.clear();
        // Query all active layers, including sleeping bodies and the residents excluded from navigation.
        m_physics.m_jolt_physics_system->GetNarrowPhaseQuery().CollectTransformedShapes(JPH::AABox::sBiggest(), collector);
    }

    void PhysicsScene::getShapeBoundingBoxes(uint32_t body_id, std::vector<AxisAlignedBox>& out_bounding_boxes) const
    {
        JPH::BodyLockRead body_lock(m_physics.m_jolt_physics_system->GetBodyLockInterface(), JPH::BodyID(body_id));
        const JPH::Body&  body = body_lock.GetBody();

        JPH::TransformedShape body_transformed_shape = body.GetTransformedShape();

        // Collects convex leaves only; compound bodies report one axis-aligned box per leaf.
        struct Collector : JPH::TransformedShapeCollector
        {
            explicit Collector(std::vector<AxisAlignedBox>& boxes) : output(boxes) {}
            void AddHit(const ResultType& shape) override
            {
                assert(shape.mShape->GetType() == JPH::EShapeType::Convex);
                const auto bounds = shape.GetWorldSpaceBounds();
                output.emplace_back(toVec3(bounds.GetCenter()), toVec3(bounds.GetExtent()));
            }
            std::vector<AxisAlignedBox>& output;
        };

        Collector collector(out_bounding_boxes);
        body_transformed_shape.CollectTransformedShapes(body_transformed_shape.GetWorldSpaceBounds(), collector);
    }

#ifdef ENABLE_PHYSICS_DEBUG_RENDERER
    void PhysicsScene::drawPhysicsScene(JPH::DebugRenderer* debug_renderer)
    {
#ifdef JPH_DEBUG_RENDERER
        m_physics.m_jolt_physics_system->DrawBodies(JPH::BodyManager::DrawSettings(), debug_renderer);

#endif
    }
#endif

} // namespace Piccolo
