#include "runtime/function/framework/component/transform/transform_component.h"

#include "runtime/engine.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"

namespace Piccolo
{
    namespace
    {
        struct ScheduledTransform {};
    }

    void TransformComponent::bindSchedule(entt::registry& registry, entt::entity entity)
    {
        m_registry = &registry;
        m_entity = entity;
        registry.get_or_emplace<ScheduledTransform>(entity);
    }

    void TransformComponent::markPending()
    {
        if (!m_pending && m_registry)
            m_registry->get_or_emplace<ScheduledTransform>(m_entity);
        m_pending = true;
    }

    void TransformComponent::tickScheduled(entt::registry& registry, float dt)
    {
        // Keep the tag for one extra phase to clear the dirty pulse read by particles.
        // A late writer can reuse that tag without changing the active iteration.
        auto& poses = registry.storage<TransformComponent>();
        auto& scheduled = registry.storage<ScheduledTransform>();
        for (auto entity : scheduled)
        {
            if (!poses.contains(entity))
            {
                scheduled.erase(entity);
                continue;
            }
            auto& pose = poses.get(entity);
            pose.tick(dt);
            if (!pose.m_is_dirty && !pose.m_pending)
                scheduled.erase(entity);
        }
    }

    static bool samePose(const Transform& a, const Transform& b)
    {
        return a.m_position == b.m_position && a.m_rotation == b.m_rotation && a.m_scale == b.m_scale;
    }

    void TransformComponent::postLoadResource(std::weak_ptr<GObject> parent_gobject)
    {
        m_parent_object       = parent_gobject;
        m_transform_buffer[0] = m_transform;
        m_transform_buffer[1] = m_transform;
        markPending();
    }

    void TransformComponent::setPosition(const Vector3& new_translation)
    {
        m_transform_buffer[m_next_index].m_position = new_translation;
        if (g_is_editor_mode)
            m_transform.m_position = new_translation;
        markPending();
    }

    void TransformComponent::setScale(const Vector3& new_scale)
    {
        m_transform_buffer[m_next_index].m_scale = new_scale;
        if (g_is_editor_mode)
            m_transform.m_scale = new_scale;
        markPending();
    }

    void TransformComponent::setRotation(const Quaternion& new_rotation)
    {
        m_transform_buffer[m_next_index].m_rotation = new_rotation;
        if (g_is_editor_mode)
            m_transform.m_rotation = new_rotation;
        markPending();
    }

    void TransformComponent::restoreAuthoredPose()
    {
        // Gameplay writes only to buffered poses. The reflected transform remains editable source data.
        m_is_scale_dirty |= getScale() != m_transform.m_scale;
        if (!samePose(getTransformConst(), m_transform))
        {
            ++m_revision;
            m_restored = true;
        }
        m_transform_buffer[0] = m_transform_buffer[1] = m_transform;
        markPending();
    }

    void TransformComponent::tick(float)
    {
        m_is_dirty = m_pending;
        if (!m_pending)
            return;
        m_pending = false;
        // Story restores may explicitly republish a pose after Render. Keep the dirty
        // notification, but only move the body and advance the mesh revision on change.
        const auto& next = m_transform_buffer[m_next_index];
        if (!samePose(getTransformConst(), next))
        {
            m_is_scale_dirty |= next.m_scale != getScale();
            std::swap(m_current_index, m_next_index);
            m_transform_buffer[m_next_index] = getTransformConst();
            ++m_revision;
        }
        else if (!m_restored)
            return;
        m_restored = false;
        tryUpdateRigidBodyComponent();
    }

    void TransformComponent::tryUpdateRigidBodyComponent()
    {
        if (const auto parent = m_parent_object.lock())
            if (auto* body = parent->tryGetComponent(RigidBodyComponent))
                body->updateGlobalTransform(getTransformConst(), m_is_scale_dirty);
        m_is_scale_dirty = false;
    }

} // namespace Piccolo
