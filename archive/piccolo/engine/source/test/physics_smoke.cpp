#include "runtime/core/base/macro.h"
#include "runtime/function/physics/physics_manager.h"
#include "runtime/function/physics/collision_debug_shape.h"
#include "runtime/function/render/debugdraw/debug_draw_group.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/resource/res_type/components/rigid_body.h"

#include <cmath>
#include <stdexcept>

using namespace Piccolo;

static void check(bool success, const char* message)
{
    if (!success)
        throw std::runtime_error(message);
}

int main()
{
    g_runtime_global_context.m_logger_system = std::make_shared<LogSystem>();
    PhysicsManager manager;
    manager.initialize();
    {
        auto scene = manager.createPhysicsScene(Vector3::ZERO).lock();
        auto other = manager.createPhysicsScene(Vector3::ZERO);
        manager.deletePhysicsScene(other);
        check(other.expired(), "Second scene was not destroyed");

        RigidBodyComponentRes body {};
        body.m_shapes.reserve(2);
        body.m_shapes.emplace_back();
        auto& shape = body.m_shapes.front();
        shape.m_geometry = PICCOLO_REFLECTION_NEW(Box);
        const auto id = scene->createRigidBody(Transform {}, body);
        check(id != s_invalid_rigidbody_id, "Body creation failed");
        scene->tick(1.f / 60.f);

        Transform start;
        start.m_position = {0.f, 0.f, 3.f};
        const Vector3 down {0.f, 0.f, -1.f};
        std::vector<PhysicsHitInfo> hits;
        check(scene->raycast(start.m_position, down, 5.f, hits) && hits.size() == 1 &&
              hits[0].body_id == id && std::abs(hits[0].hit_distance - 2.5f) < 0.001f, "Ray hit mismatch");
        check(scene->sweep(shape, start.getMatrix(), down, 5.f, hits) && hits.size() == 1 &&
              hits[0].body_id == id && std::abs(hits[0].hit_distance - 2.f) < 0.01f, "Sweep mismatch");
        check(scene->isOverlap(shape, Transform {}.getMatrix()), "Expected overlap");
        check(!scene->isOverlap(shape, start.getMatrix()), "Unexpected overlap");
        check(!scene->sweep(shape, start.getMatrix(), -down, 5.f, hits) && hits.empty(),
              "Missed sweep retained a previous contact");

        Transform lower;
        lower.m_position = {0.f, 0.f, -2.f};
        const auto second = scene->createRigidBody(lower, body);
        scene->tick(1.f / 60.f);
        check(scene->sweep(shape, start.getMatrix(), down, 6.f, hits) && hits.size() == 2 &&
              hits[0].body_id == id && hits[1].body_id == second && hits[0].hit_distance < hits[1].hit_distance,
              "Sweep contacts were not returned nearest first");
        check(scene->raycast(start.m_position, down, 6.f, hits) && hits.size() == 2 &&
              hits[0].body_id == id && hits[1].body_id == second && hits[0].hit_distance < hits[1].hit_distance,
              "Ray contacts were not returned nearest first");
        scene->removeRigidBody(id);
        scene->removeRigidBody(second);
        scene->tick(1.f / 60.f);
        check(!scene->raycast(start.m_position, down, 5.f, hits) && hits.empty(), "Removed bodies remained in ray hits");

        body.m_shapes.emplace_back();
        auto& offset = body.m_shapes.back();
        offset.m_geometry = PICCOLO_REFLECTION_NEW(Box);
        offset.m_local_transform.m_position.x = 3.f;
        const auto compound = scene->createRigidBody(lower, body);
        check(compound != s_invalid_rigidbody_id, "Compound body creation failed");
        std::vector<AxisAlignedBox> boxes;
        scene->getShapeBoundingBoxes(compound, boxes);
        check(boxes.size() == 2 && std::abs(boxes[0].getCenter().x - boxes[1].getCenter().x) == 3.f &&
              boxes[0].getCenter().z == -2.f && boxes[1].getCenter().z == -2.f,
              "Compound body bounds lost a local or global offset");
        scene->removeRigidBody(compound);
        scene->tick(1.f / 60.f);

        // Exercise the same shape collection and vertex expansion as the GPU overlay.
        RigidBodyComponentRes mixed {};
        mixed.m_shapes.resize(3);
        auto& box = mixed.m_shapes[0];
        box.m_geometry = PICCOLO_REFLECTION_NEW(Box);
        static_cast<Box*>(box.m_geometry.getPtr())->m_half_extents = {1, .5f, .25f};
        box.m_local_transform.m_rotation = Quaternion(Radian(Degree(45)), Vector3::UNIT_Z);
        mixed.m_shapes[1].m_geometry = PICCOLO_REFLECTION_NEW(Sphere);
        mixed.m_shapes[1].m_local_transform.m_position.x = 3.f;
        mixed.m_shapes[2].m_geometry = PICCOLO_REFLECTION_NEW(Capsule);
        mixed.m_shapes[2].m_local_transform.m_position.y = 4.f;
        mixed.m_shapes[2].m_local_transform.m_rotation = Quaternion(Radian(Degree(90)), Vector3::UNIT_X);
        const auto shapes_id = scene->createRigidBody(Transform {}, mixed);
        scene->updateRigidBodyGlobalTransform(shapes_id, lower);
        std::vector<CollisionDebugShape> shapes;
        scene->collectDebugShapes(shapes);
        check(shapes.size() == 3, "Lost compound leaves or retained removed shapes");
        DebugDrawGroup group;
        std::vector<DebugDrawVertex> vertices;
        for (const auto& leaf : shapes)
        {
            using Type = CollisionDebugShape::Type;
            for (bool solid : {false, true})
            {
                group.addCollisionShape(leaf, {1, .4f, .5f, .2f}, solid);
                group.removeDeadPrimitives(.016f);
                group.writeCollisionData(vertices, solid);
                check(!vertices.empty() && vertices.size() % (solid ? 3 : 2) == 0, "Missing collision primitives");
                AxisAlignedBox bounds;
                for (const auto& vertex : vertices)
                {
                    check(std::isfinite(vertex.pos.squaredLength()) && vertex.color.w > 0 && vertex.color.w < 1,
                          "Invalid or opaque overlay vertex");
                    bounds.merge(vertex.pos);
                    if (leaf.type == Type::Box)
                    {
                        const auto p = box.m_local_transform.m_rotation.conjugate() * (vertex.pos - lower.m_position);
                        check(std::abs(std::abs(p.x) - 1.f) < .001f && std::abs(std::abs(p.y) - .5f) < .001f,
                              "Rotated collider replaced by broad-phase bounds");
                    }
                }
                if (leaf.type == Type::Capsule)
                    check((bounds.getCenter() - Vector3(0, 4, -2)).length() < .001f &&
                          (bounds.getHalfExtent() - Vector3(.3f, .3f, 1)).length() < .001f, "Wrong capsule axis or caps");
                if (leaf.type == Type::Sphere)
                    check((bounds.getCenter() - Vector3(3, 0, -2)).length() < .001f &&
                          (bounds.getHalfExtent() - Vector3(.5f, .5f, .5f)).length() < .001f, "Wrong sphere geometry");
                group.removeDeadPrimitives(.016f);
                group.writeCollisionData(vertices, solid);
                check(vertices.empty(), "Stale collision geometry");
            }
        }
        scene->removeRigidBody(shapes_id);
        scene->tick(.016f);
    }
    manager.clear();
    g_runtime_global_context.m_logger_system.reset();
}
