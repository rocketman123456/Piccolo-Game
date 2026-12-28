#include "test_world.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include <cmath>

using namespace Piccolo;

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    Narusaka::Tests::TestWorld world(argv[1]);
    const auto& scene = world.scene;
    const auto& player = world.player;
    // Exercise a thin wall in an empty part of the loaded physics scene.
    {
        CharacterController controller(Capsule {});
        RigidBodyComponentRes wall {};
        wall.m_shapes.emplace_back();
        auto& box = wall.m_shapes.back();
        box.m_geometry = PICCOLO_REFLECTION_NEW(Box);
        static_cast<Box*>(box.m_geometry)->m_half_extents = {5.f, 0.05f, 2.f};
        const Vector3 origin(-200.f, -200.f, 0.f);
        const auto id = scene->createRigidBody(Transform(origin, Quaternion::IDENTITY, Vector3::UNIT_SCALE), wall);
        const Vector3 start = origin + Vector3(0.f, -0.36f, 0.f);
        Vector3 pos = start;
        for (int i = 0; i < 60; ++i)
            pos = controller.move(pos, Vector3(0.025f, 0.025f, 0.f));
        if (pos.x - start.x < 1.48f || pos.y > origin.y - 0.349f || std::abs(pos.z) > 0.001f)
            throw std::runtime_error("Diagonal motion stuck or crossed wall");
        if (controller.move(start, Vector3(0.f, 2.f, 0.f)).y > origin.y - 0.349f)
            throw std::runtime_error("Tunneled through thin wall");
        const Vector3 inside = origin + Vector3(0, -0.345f, 0);
        if (controller.move(inside, Vector3(0, -0.02f, 0)).y >= inside.y)
            throw std::runtime_error("Cannot leave shallow overlap");
        scene->removeRigidBody(id);

        // A low lip contacts the rounded bottom of the capsule, not its vertical side.
        static_cast<Box*>(box.m_geometry)->m_half_extents = {5.f, 0.5f, 0.1f};
        const Vector3 lip = origin + Vector3(0.f, 10.f, 0.1f);
        const auto step = scene->createRigidBody(Transform(lip, Quaternion::IDENTITY, Vector3::UNIT_SCALE), wall);
        const Vector3 approach = lip + Vector3(0.f, -1.f, -0.1f);
        const auto slide = controller.move(approach, {1.f, 1.f, 0.f});
        if (slide.x < approach.x + 0.99f || slide.y > lip.y - 0.75f || std::abs(slide.z) > 0.001f)
            throw std::runtime_error("Walking into a low edge lifted the player or stopped lateral motion");
        const auto retreat = controller.move(slide, {0.f, -1.f, 0.f});
        if (retreat.y > slide.y - 0.99f || std::abs(retreat.z) > 0.001f)
            throw std::runtime_error("Player stayed suspended after retreating from a low edge");
        const auto jump = controller.move(approach, {0.f, 0.f, 0.5f});
        const auto across = controller.move(jump, {0.f, 1.f, 0.f});
        if (across.y < lip.y - 0.01f || std::abs(across.z - 0.5f) > 0.001f)
            throw std::runtime_error("Jump could not clear the low edge");
        scene->removeRigidBody(step);
    }
    const auto tick = [&](int frames) {
        for (int i = 0; i < frames; ++i)
            world.level->tick(1.f / 60.f);
    };
    tick(2);
    // The camera center ray misses this wall edge, but the near plane overlaps it.
    auto* camera = player->getObject().lock()->tryGetComponent(CameraComponent);
    if (!camera)
        throw std::runtime_error("Missing player camera");
    RigidBodyComponentRes edge {};
    edge.m_shapes.emplace_back();
    auto& shape = edge.m_shapes.front();
    shape.m_geometry = PICCOLO_REFLECTION_NEW(Box);
    static_cast<Box*>(shape.m_geometry)->m_half_extents = {0.05f, 0.5f, 2.f};
    const auto obstruction = scene->createRigidBody(
        Transform(Vector3(-2.f, 0.56f, 1.f), Quaternion::IDENTITY, Vector3::UNIT_SCALE), edge);
    tick(1);
    const float near_x = camera->getPosition().x;
    if (!(near_x > -1.95f && near_x < -1.5f))
        throw std::runtime_error("Camera clipped through wall edge");
    scene->removeRigidBody(obstruction);
    tick(2); // Removal is deferred until the end of the first physics tick.
    const float released_x = camera->getPosition().x;
    if (!(released_x < near_x && released_x > near_x - 0.2f))
        throw std::runtime_error("Camera snapped on obstacle release");
    tick(60);
    if (std::abs(camera->getPosition().x + 4.4f) > 0.01f)
        throw std::runtime_error("Camera failed to recover");
    return 0;
}
