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

        // Physics requires a committed transform; without one the component is inert, not fatal.
        const TransformComponent* parent_transform = m_parent_object.lock()->tryGetComponentConst(TransformComponent);
        if (parent_transform == nullptr)
        {
            LOG_ERROR("No transform component in the object");
            return;
        }

        // Bind to the scene active at load time; a later scene swap drops the body via the expired weak ref.
        m_physics_scene = g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene();
        createRigidBody(parent_transform->getTransformConst());
    }

    bool RigidBodyComponent::validateResource() const
    {
        const auto positive = [](const Vector3& v) { return v.x > 0 && v.y > 0 && v.z > 0; };
        for (const auto& shape : m_rigidbody_res.m_shapes)
        {
            const auto* geometry = shape.m_geometry.getPtr();
            const auto* box = dynamic_cast<const Box*>(geometry);
            const auto* sphere = dynamic_cast<const Sphere*>(geometry);
            const auto* capsule = dynamic_cast<const Capsule*>(geometry);
            if (!positive(shape.m_local_transform.m_scale) ||
                !((box && positive(box->m_half_extents)) || (sphere && sphere->m_radius > 0) ||
                  (capsule && capsule->m_radius > 0 && capsule->m_half_height > 0)))
                return false;
        }
        return !m_rigidbody_res.m_shapes.empty();
    }

    bool RigidBodyComponent::applyResourceEdit(const Reflection::FieldDescriptor& spec, std::string& error)
    {
        if (!Component::applyResourceEdit(spec, error))
            return false;
        auto scene = m_physics_scene.lock();
        auto object = m_parent_object.lock();
        if (!scene || !object || !m_enabled)
            return true;
        const auto& pose = object->tryGetComponent(TransformComponent)->getTransformConst();
        const auto next = scene->createRigidBody(pose, m_rigidbody_res);
        if (next == s_invalid_rigidbody_id)
        {
            error += "Cannot rebuild collision body";
            return false;
        }
        removeRigidBody();
        m_rigidbody_id = next;
        return true;
    }

    RigidBodyComponent::~RigidBodyComponent()
    {
        // Destruction defers removal: the body stays queryable until the scene's next tick.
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
        // No-op on redundant toggles so callers may call it every frame.
        if (enabled == m_enabled)
            return;
        m_enabled = enabled;
        if (enabled)
            createRigidBody(pose);
        else
            removeRigidBody();
    }

    // Called by TransformComponent after a committed pose change. Static bodies can teleport,
    // but a scale change must rebuild the body because leaf shapes bake scale at creation.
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
