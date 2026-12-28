#include "runtime/function/framework/level/level_debugger.h"

#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/render/debugdraw/debug_draw_manager.h"
#include "runtime/function/render/render_debug_config.h"

#include <optional>
#include <sstream>
#include <vector>

namespace Piccolo
{
    namespace
    {
        void drawSkeleton(const TransformComponent& pose, const AnimationComponent& animation,
                          DebugDrawGroup* lines, DebugDrawGroup* names)
        {
            const auto matrix = pose.getMatrix();
            const auto& skeleton = animation.getSkeleton();
            const auto* bones = skeleton.getBones();
            const Vector4 red(1.f, 0.f, 0.f, 1.f);
            for (int32_t i = 0; i < skeleton.getBonesCount(); ++i)
            {
                const auto* parent = bones[i].getParent();
                if (!parent || i == 1)
                    continue;

                const Vector3 position = matrix.transformAffine(bones[i]._getDerivedPosition());
                if (lines)
                {
                    lines->addLine(position, matrix.transformAffine(parent->_getDerivedPosition()), red, red, 0.f, true);
                    lines->addSphere(position, 0.015f, Vector4(0.f, 0.f, 1.f, 1.f), 0.f, true);
                }
                if (names)
                    names->addText(bones[i].getName(), red, position, 8, false);
            }
        }

        void drawSkeletons(const Level& level, bool show_bones, bool show_names, std::optional<GObjectID> id = {})
        {
            const auto& debug = g_runtime_global_context.m_debugdraw_manager;
            if (!debug)
                return;
            auto* lines = show_bones ? debug->tryGetOrCreateDebugDrawGroup("bone") : nullptr;
            auto* names = show_names ? debug->tryGetOrCreateDebugDrawGroup("bone name") : nullptr;
            const auto& registry = level.registry();
            const auto view = registry.view<TransformComponent, AnimationComponent>();
            const auto draw = [&](entt::entity entity, const TransformComponent& pose,
                                  const AnimationComponent& animation) {
                const auto* layer = registry.try_get<WorldLayerComponent>(entity);
                if (!layer || level.isAlternateLayer() == layer->m_alternate)
                    drawSkeleton(pose, animation, lines, names);
            };
            if (!id)
                view.each(draw);
            else if (auto object = level.getGObjectByID(*id).lock(); object && view.contains(object->entity()))
            {
                const auto [pose, animation] = view.get(object->entity());
                draw(object->entity(), pose, animation);
            }
        }

        void drawBoundingBox(const RigidBodyComponent& body, DebugDrawGroup& group, std::vector<AxisAlignedBox>& boxes)
        {
            boxes.clear();
            body.getShapeBoundingBoxes(boxes);
            for (const auto& box : boxes)
                group.addBox(box.getCenter(), box.getHalfExtent(),
                             Vector4(1.f, 0.f, 0.f, 0.f), Vector4(0.f, 1.f, 0.f, 1.f));
        }
    } // namespace

    void LevelDebugger::drawCollisions(const Level& level, DebugDrawGroup& group, RenderDebugConfig::Collisions mode)
    {
        group.clear();
        const auto scene = level.getPhysicsScene().lock();
        if (!scene) return;
        scene->collectDebugShapes(m_shapes);
        using Mode = RenderDebugConfig::Collisions;
        const bool solid = mode != Mode::Wireframe;
        const Vector4 world(.12f, .86f, 1.f, mode == Mode::Solid ? .32f : solid ? 1.f : .65f);
        const Vector4 npc(1.f, .52f, .08f, mode == Mode::Solid ? .56f : 1.f);
        for (const auto& shape : m_shapes)
            group.addCollisionShape(shape, shape.resident ? npc : world, solid);

        // The player's controller sweeps a virtual capsule, not a persistent Jolt body.
        const auto player = level.getCurrentActiveCharacter().lock();
        const auto object = player ? player->getObject().lock() : nullptr;
        const auto* motor = object ? object->tryGetComponentConst(MotorComponent) : nullptr;
        const auto* shape = motor ? motor->collisionShape() : nullptr;
        if (!shape) return;
        const auto& capsule = *static_cast<const Capsule*>(shape->m_geometry.getPtr());
        const auto& local = shape->m_local_transform;
        const auto foot = object->tryGetComponentConst(TransformComponent)->getPosition();
        group.addCollisionShape({CollisionDebugShape::Type::Capsule, foot + local.m_position, local.m_rotation,
                                 {capsule.m_radius, capsule.m_half_height, 0}},
                                {.28f, 1.f, .24f, mode == Mode::Solid ? .56f : 1.f}, solid);
    }

    void LevelDebugger::tick(const std::shared_ptr<Level>& level)
    {
        const auto& config = g_runtime_global_context.m_render_debug_config;
        const auto& debug = g_runtime_global_context.m_debugdraw_manager;
        if (!config || !debug) return;
        debug->setPhysicsOnly(config->collisions == RenderDebugConfig::Collisions::PhysicsOnly);
        if (config->collisions != RenderDebugConfig::Collisions::Off)
            drawCollisions(*level, *debug->tryGetOrCreateDebugDrawGroup("collisions"), config->collisions);
        if (g_is_editor_mode || debug->physicsOnly()) return;

        // Labels and lines share a single iteration over animated entities and bones.
        if (config->animation.show_skeleton || config->animation.show_bone_name)
            drawSkeletons(*level, config->animation.show_skeleton, config->animation.show_bone_name);
        if (config->gameObject.show_bounding_box)
            showAllBoundingBox(level);
        if (config->camera.show_runtime_info)
            showCameraInfo(level);
    }

    void LevelDebugger::showAllBones(std::shared_ptr<Level> level) const
    {
        drawSkeletons(*level, true, false);
    }

    void LevelDebugger::showBones(std::shared_ptr<Level> level, GObjectID go_id) const
    {
        drawSkeletons(*level, true, false, go_id);
    }

    void LevelDebugger::showAllBonesName(std::shared_ptr<Level> level) const
    {
        drawSkeletons(*level, false, true);
    }

    void LevelDebugger::showBonesName(std::shared_ptr<Level> level, GObjectID go_id) const
    {
        drawSkeletons(*level, false, true, go_id);
    }

    void LevelDebugger::showAllBoundingBox(std::shared_ptr<Level> level) const
    {
        const auto& debug = g_runtime_global_context.m_debugdraw_manager;
        if (!debug)
            return;
        auto* group = debug->tryGetOrCreateDebugDrawGroup("bounding box");
        std::vector<AxisAlignedBox> boxes;
        level->registry().view<RigidBodyComponent>().each(
            [&](const RigidBodyComponent& body) { drawBoundingBox(body, *group, boxes); });
    }

    void LevelDebugger::showBoundingBox(std::shared_ptr<Level> level, GObjectID go_id) const
    {
        const auto& debug = g_runtime_global_context.m_debugdraw_manager;
        if (!debug)
            return;
        auto object = level->getGObjectByID(go_id).lock();
        if (const auto* body = object ? object->tryGetComponentConst(RigidBodyComponent) : nullptr)
        {
            auto* group = debug->tryGetOrCreateDebugDrawGroup("bounding box");
            std::vector<AxisAlignedBox> boxes;
            drawBoundingBox(*body, *group, boxes);
        }
    }

    void LevelDebugger::showCameraInfo(std::shared_ptr<Level> level) const
    {
        auto character = level->getCurrentActiveCharacter().lock();
        auto object = character ? character->getObject().lock() : nullptr;
        const auto* camera = object ? object->tryGetComponentConst(CameraComponent) : nullptr;
        if (!camera || !g_runtime_global_context.m_debugdraw_manager)
            return;

        const char* mode = "invalid";
        switch (camera->getCameraMode())
        {
            case CameraMode::first_person: mode = "first person"; break;
            case CameraMode::third_person: mode = "third person"; break;
            case CameraMode::free: mode = "free"; break;
            case CameraMode::invalid: break;
        }
        const Vector3 position = camera->getPosition();
        const Vector3 direction = camera->getForward().normalisedCopy();
        std::ostringstream buffer;
        buffer << "Camera mode  " << mode << "\nPosition  (" << position.x << ", " << position.y << ", "
               << position.z << ")\nDirection  (" << direction.x << ", " << direction.y << ", " << direction.z << ")";
        auto* group = g_runtime_global_context.m_debugdraw_manager->tryGetOrCreateDebugDrawGroup("show camera info");
        group->addText(buffer.str(), Vector4(1.f, 0.f, 0.f, 1.f), Vector3(-1.f, -0.2f, 0.f), 10, true);
    }
} // namespace Piccolo
