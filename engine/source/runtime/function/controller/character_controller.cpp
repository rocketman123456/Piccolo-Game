#include "runtime/function/controller/character_controller.h"

#include "runtime/core/base/macro.h"

#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/physics/physics_scene.h"
#include <algorithm>

namespace Piccolo
{
    static constexpr float walkable_normal_z = .9f;

    CharacterController::CharacterController(const Capsule& capsule, float ground_clearance) :
        m_ground_clearance(ground_clearance)
    {
        m_rigidbody_shape                                    = RigidBodyShape();
        m_rigidbody_shape.m_geometry                         = PICCOLO_REFLECTION_NEW(Capsule);
        *static_cast<Capsule*>(m_rigidbody_shape.m_geometry) = capsule;

        m_rigidbody_shape.m_type = RigidBodyShapeType::capsule;

        Quaternion orientation;
        orientation.fromAngleAxis(Radian(Degree(90.f)), Vector3::UNIT_X);

        m_rigidbody_shape.m_local_transform =
            Transform(Vector3(0, 0, capsule.m_half_height + capsule.m_radius), orientation, Vector3::UNIT_SCALE);
    }

    bool CharacterController::canTraverse(PhysicsScene& scene, Vector3 from, Vector3 to) const
    {
        const Transform pose(from, Quaternion::IDENTITY, Vector3::UNIT_SCALE);
        const Vector3 delta = to - from;
        if (delta.squaredLength() < 1e-10f)
            return !scene.isOverlap(m_rigidbody_shape, pose.getMatrix());
        std::vector<PhysicsHitInfo> hits;
        return !scene.sweep(m_rigidbody_shape, pose.getMatrix(), delta.normalisedCopy(), delta.length(), hits);
    }

    bool CharacterController::snapToGround(PhysicsScene& scene, Vector3& position, float descent) const
    {
        // Probe from slightly above the resolved foot, never from above a low wall.
        const float lift = m_ground_clearance + .01f;
        std::vector<PhysicsHitInfo> hits;
        if (!scene.raycast(position + Vector3::UNIT_Z * lift, -Vector3::UNIT_Z,
                           lift + m_ground_clearance + descent + .002f, hits))
            return false;
        const auto& floor = hits.front();
        if (floor.hit_normal.z < walkable_normal_z)
            return false;
        position.z = floor.hit_position.z + m_ground_clearance;
        return true;
    }

    Vector3 CharacterController::move(const Vector3& current_position, const Vector3& displacement)
    {
        std::shared_ptr<PhysicsScene> physics_scene =
            g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene().lock();
        ASSERT(physics_scene);

        constexpr float skin = 0.002f;
        Vector3 position = current_position;
        Vector3 remaining = displacement;
        std::vector<PhysicsHitInfo> hits;
        // Stop just before contact, retaining the unspent tangent for the next cast.
        // Bound the number of contacts at corners and compound shape seams.
        for (int pass = 0; pass < 4; ++pass)
        {
            const float length = remaining.length();
            if (length < 1e-6f)
                break;
            const Vector3 direction = remaining / length;
            const Transform pose(position, Quaternion::IDENTITY, Vector3::UNIT_SCALE);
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
