#pragma once

#include "runtime/core/math/matrix4.h"
#include "runtime/core/math/transform.h"

#include "runtime/function/framework/component/component.h"
#include "runtime/function/framework/object/object.h"

#include <cstdint>

namespace Piccolo
{
    REFLECTION_TYPE(TransformComponent)
    CLASS(TransformComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(TransformComponent)

    public:
        static constexpr ComponentPhase phase = ComponentPhase::Transform;
        TransformComponent() = default;

        void postLoadResource(std::weak_ptr<GObject> parent_object) override;

        Vector3    getPosition() const { return m_transform_buffer[m_current_index].m_position; }
        Vector3    getScale() const { return m_transform_buffer[m_current_index].m_scale; }
        Quaternion getRotation() const { return m_transform_buffer[m_current_index].m_rotation; }

        void setPosition(const Vector3& new_translation);

        void setScale(const Vector3& new_scale);

        void setRotation(const Quaternion& new_rotation);

        uint64_t revision() const { return m_revision; }
        const Transform& getAuthoredTransform() const { return m_transform; }
        const Transform& getTransformConst() const { return m_transform_buffer[m_current_index]; }
        Transform&       getTransform()
        {
            markPending();
            return m_transform_buffer[m_next_index];
        }

        Matrix4x4 getMatrix() const { return m_transform_buffer[m_current_index].getMatrix(); }

        void restoreAuthoredPose();
        void tick(float delta_time) override;

        void tryUpdateRigidBodyComponent();

    protected:
        META(Enable)
        Transform m_transform;

        Transform m_transform_buffer[2];
        // Writers may run after the Transform phase. Keep their pending pose
        // independent of the committed pose observed by this frame's readers.
        bool      m_pending {true};
        bool      m_restored {false};
        uint64_t  m_revision {0};
        size_t    m_current_index {0};
        size_t    m_next_index {1};

    private:
        void markPending();
#ifndef __REFLECTION_PARSER__
        friend struct ComponentMeta;
        void bindSchedule(entt::registry& registry, entt::entity entity);
        static void tickScheduled(entt::registry& registry, float dt);
        entt::registry* m_registry {nullptr};
        entt::entity m_entity {entt::null};
#endif
    };
} // namespace Piccolo
