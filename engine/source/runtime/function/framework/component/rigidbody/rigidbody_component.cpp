#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"

#include "runtime/engine.h"

#include "runtime/core/base/macro.h"

#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/physics/physics_scene.h"

namespace Piccolo
{
    void RigidBodyComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;

        const TransformComponent* parent_transform = m_parent_object.lock()->tryGetComponentConst(TransformComponent);
        if (parent_transform == nullptr)
        {
            LOG_ERROR("No transform component in the object");
            return;
        }

        m_physics_scene = g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene();
        createRigidBody(parent_transform->getTransformConst());
    }

    RigidBodyComponent::~RigidBodyComponent()
    {
        if (auto scene = m_physics_scene.lock(); scene && m_rigidbody_id != s_invalid_rigidbody_id)
            scene->removeRigidBody(m_rigidbody_id);
    }

    void RigidBodyComponent::createRigidBody(const Transform& global_transform)
    {
        if (auto scene = m_physics_scene.lock())
            m_rigidbody_id = scene->createRigidBody(global_transform, m_rigidbody_res);
    }

    void RigidBodyComponent::removeRigidBody()
    {
        // Unlike destruction, layer and scale changes must be visible to this frame's casts.
        if (auto scene = m_physics_scene.lock(); scene && m_rigidbody_id != s_invalid_rigidbody_id)
            scene->removeRigidBodyNow(m_rigidbody_id);
        m_rigidbody_id = s_invalid_rigidbody_id;
    }

    void RigidBodyComponent::setEnabled(bool enabled, const Transform& pose)
    {
        if (enabled == m_enabled)
            return;
        m_enabled = enabled;
        if (enabled)
            createRigidBody(pose);
        else
            removeRigidBody();
    }

    void RigidBodyComponent::updateGlobalTransform(const Transform& transform, bool is_scale_dirty)
    {
        if (!m_enabled)
            return;
        if (is_scale_dirty)
        {
            removeRigidBody();
            createRigidBody(transform);
        }
        else if (auto scene = m_physics_scene.lock(); scene && m_rigidbody_id != s_invalid_rigidbody_id)
        {
            scene->updateRigidBodyGlobalTransform(m_rigidbody_id, transform);
        }
    }

    void RigidBodyComponent::getShapeBoundingBoxes(std::vector<AxisAlignedBox>& out_bounding_boxes) const
    {
        if (auto scene = m_physics_scene.lock(); scene && m_rigidbody_id != s_invalid_rigidbody_id)
            scene->getShapeBoundingBoxes(m_rigidbody_id, out_bounding_boxes);
    }

} // namespace Piccolo
