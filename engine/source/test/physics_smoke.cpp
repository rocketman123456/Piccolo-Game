#include "runtime/core/base/macro.h"
#include "runtime/function/physics/physics_manager.h"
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
        scene->removeRigidBody(id);
        scene->tick(1.f / 60.f);
        check(!scene->raycast(start.m_position, down, 5.f, hits), "Removed body was hit");
    }
    manager.clear();
    g_runtime_global_context.m_logger_system.reset();
}
