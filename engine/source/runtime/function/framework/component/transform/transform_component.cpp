#include "runtime/function/framework/component/transform/transform_component.h"

#include "runtime/engine.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"

namespace Piccolo
{
    void TransformComponent::postLoadResource(std::weak_ptr<GObject> parent_gobject)
    {
        m_parent_object       = parent_gobject;
        m_transform_buffer[0] = m_transform;
        m_transform_buffer[1] = m_transform;
        m_pending             = true;
    }

    void TransformComponent::setPosition(const Vector3& new_translation)
    {
        m_transform_buffer[m_next_index].m_position = new_translation;
        if (g_is_editor_mode)
            m_transform.m_position = new_translation;
        m_pending = true;
    }

    void TransformComponent::setScale(const Vector3& new_scale)
    {
        m_transform_buffer[m_next_index].m_scale = new_scale;
        if (g_is_editor_mode)
            m_transform.m_scale = new_scale;
        m_pending        = true;
        m_is_scale_dirty = true;
    }

    void TransformComponent::setRotation(const Quaternion& new_rotation)
    {
        m_transform_buffer[m_next_index].m_rotation = new_rotation;
        if (g_is_editor_mode)
            m_transform.m_rotation = new_rotation;
        m_pending = true;
    }

    void TransformComponent::restoreAuthoredPose()
    {
        // Gameplay writes only to buffered poses. The reflected transform remains editable source data.
        m_is_scale_dirty      = getScale() != m_transform.m_scale;
        m_transform_buffer[0] = m_transform_buffer[1] = m_transform;
        m_pending                                     = true;
    }

    void TransformComponent::tick(float)
    {
        m_is_dirty = m_pending;
        if (!m_pending)
            return;
        m_pending = false;
        m_is_scale_dirty |= m_transform_buffer[m_next_index].m_scale != getScale();
        std::swap(m_current_index, m_next_index);
        tryUpdateRigidBodyComponent();
        m_transform_buffer[m_next_index] = m_transform_buffer[m_current_index];
    }

    void TransformComponent::tryUpdateRigidBodyComponent()
    {
        if (const auto parent = m_parent_object.lock())
            if (auto* body = parent->tryGetComponent(RigidBodyComponent))
                body->updateGlobalTransform(getTransformConst(), m_is_scale_dirty);
        m_is_scale_dirty = false;
    }

} // namespace Piccolo
