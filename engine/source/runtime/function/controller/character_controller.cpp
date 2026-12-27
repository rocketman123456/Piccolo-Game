#include "runtime/function/controller/character_controller.h"

#include "runtime/core/base/macro.h"

#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/physics/physics_scene.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    static const float walkable_normal_z = 1.f / std::sqrt(1.f + CharacterController::maxGrade * CharacterController::maxGrade) - .0001f;

    CharacterController::CharacterController(const Capsule& capsule, float ground_clearance) :
        m_ground_clearance(ground_clearance)
    {
        m_rigidbody_shape                                    = RigidBodyShape();
        m_rigidbody_shape.m_geometry                         = PICCOLO_REFLECTION_NEW(Capsule);
        *static_cast<Capsule*>(m_rigidbody_shape.m_geometry) = capsule;

        m_rigidbody_shape.m_type = RigidBodyShapeType::capsule;

        // The engine authors capsules along Z, Jolt expects Y; rotate a quarter turn about X.
        // The local offset lifts the capsule's center to `half_height + radius` above the foot.
        Quaternion orientation;
        orientation.fromAngleAxis(Radian(Degree(90.f)), Vector3::UNIT_X);

        m_rigidbody_shape.m_local_transform =
            Transform(Vector3(0, 0, capsule.m_half_height + capsule.m_radius), orientation, Vector3::UNIT_SCALE);
    }

    CharacterController::CharacterController(const AxisAlignedBox& bounds) : m_ground_clearance(0.f)
    {
        m_rigidbody_shape.m_type = RigidBodyShapeType::box;
        m_rigidbody_shape.m_geometry = PICCOLO_REFLECTION_NEW(Box);
        static_cast<Box*>(m_rigidbody_shape.m_geometry.getPtr())->m_half_extents = bounds.getHalfExtent();
        m_rigidbody_shape.m_bounding_box = bounds;
        orientBox(Quaternion::IDENTITY);
    }

    void CharacterController::orientBox(const Quaternion& rotation)
    {
        // The rig pivot is at the feet, not necessarily under the center of the mesh.
        auto& local = m_rigidbody_shape.m_local_transform;
        local.m_rotation = rotation;
        local.m_position = rotation * m_rigidbody_shape.m_bounding_box.getCenter();
    }

    // Navigation reachability test: world geometry only, residents intentionally ignored.
    bool CharacterController::canTraverse(PhysicsScene& scene, Vector3 from, Vector3 to) const
    {
        const Transform pose(from, Quaternion::IDENTITY, Vector3::UNIT_SCALE);
        const Vector3 delta = to - from;
        // A degenerate move is an overlap test: the start pose itself must be free.
        if (delta.squaredLength() < 1e-10f)
            return !scene.isOverlap(m_rigidbody_shape, pose.getMatrix());
        std::vector<PhysicsHitInfo> hits;
        return !scene.sweep(m_rigidbody_shape, pose.getMatrix(), delta.normalisedCopy(), delta.length(), hits);
    }

    bool CharacterController::snapToGround(PhysicsScene& scene, Vector3& position, float descent) const
    {
        // Probe from slightly above the resolved foot, never from above a low wall.
        const float lift = m_ground_clearance + .01f;
        const float radius = m_rigidbody_shape.m_type == RigidBodyShapeType::capsule ?
                                 static_cast<const Capsule*>(m_rigidbody_shape.m_geometry.getPtr())->m_radius : 0.f;
        const auto support = [&](float normal_z) {
            return std::max(m_ground_clearance, (radius + .002f) / normal_z - radius);
        };
        std::vector<PhysicsHitInfo> hits;
        if (!scene.raycast(position + Vector3::UNIT_Z * lift, -Vector3::UNIT_Z,
                           lift + support(walkable_normal_z) + descent + .002f, hits))
            return false;
        // At a shared edge Jolt can report the side of one box before the top of its neighbour.
        // Consider only coincident hits, never ground underneath a blocking surface.
        // Take the first walkable surface among the coincident nearest hits, in list order;
        // raycast already sorted by distance, so the break guards the epsilon window.
        for (const auto& hit : hits)
        {
            if (hit.hit_distance > hits.front().hit_distance + 1e-5f)
                break;
            if (hit.hit_normal.z >= walkable_normal_z)
            {
                // A vertical foot ray alone sinks the lower hemisphere into steep ramps.
                // Keep its centre at least one radius from the plane, including at the crest.
                const float foot = hit.hit_position.z + support(hit.hit_normal.z);
                if (descent == 0.f && position.z > foot + .002f) return false;
                position.z = foot;
                return true;
            }
        }
        return false;
    }

    Vector3 CharacterController::move(const Vector3& current_position, const Vector3& displacement)
    {
        std::shared_ptr<PhysicsScene> physics_scene =
            g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene().lock();
        ASSERT(physics_scene);

        // Contact skin: sweeps are cast `skin` beyond the target so the mover rests a hair
        // off the surface instead of touching it, which keeps later sweeps from starting
        // in penetration. Passes are capped so corner and seam contact chains always terminate.
        constexpr float skin = 0.002f;
        Vector3 position = current_position;
        Vector3 remaining = displacement;
        std::vector<PhysicsHitInfo> hits;
        for (int pass = 0; pass < 4; ++pass)
        {
            const float length = remaining.length();
            if (length < 1e-6f)
                break;
            const Vector3 direction = remaining / length;
            const Transform pose(position, Quaternion::IDENTITY, Vector3::UNIT_SCALE);
            // Character casts see residents: other actors block this mover.
            if (!physics_scene->sweep(m_rigidbody_shape, pose.getMatrix(), direction, length + skin, hits,
                                      PhysicsScene::SweepFilter::WorldAndResidents))
                return position + remaining;

            const auto hit = std::find_if(hits.begin(), hits.end(), [&](const PhysicsHitInfo& contact) {
                // Ignore tangential contacts and allow moving out of an initial overlap.
                return direction.dotProduct(contact.hit_normal) < -1e-4f;
            });
            if (hit == hits.end())
                return position + remaining;

            const float travel = std::clamp(hit->hit_distance - skin, 0.f, length);
            position += direction * travel;
            remaining -= direction * travel;
            Vector3 normal = hit->hit_normal;
            // Preserve the uphill tangent on a walkable incline, not on walls or low lips.
            if (displacement.z == 0.f && (!followsGround() || normal.z < walkable_normal_z))
            {
                normal.z = 0.f;
                normal.normalise();
            }
            remaining -= normal * remaining.dotProduct(normal);
        }
        return position;
    }
} // namespace Piccolo
