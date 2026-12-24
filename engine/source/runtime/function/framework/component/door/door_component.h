#pragma once

#include "runtime/function/framework/component/component.h"
#include "runtime/core/math/vector3.h"

namespace Piccolo
{
    class ProximityRes;
    class TransformComponent;

    REFLECTION_TYPE(DoorComponent)
    CLASS(DoorComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(DoorComponent)
    public:
        // Driven by InteractionSystem before TransformComponent commits its buffer.
        void bind(const Vector3& origin)
        {
            m_origin = origin;
            m_progress = m_idle_seconds = 0.f;
            m_open = m_blocked = false;
        }
        static bool occupied(const ProximityRes&, const Vector3& player);
        bool update(const ProximityRes&, TransformComponent&, bool occupied, bool pressed, float dt);
        bool open() const { return m_open; }
        bool blocked() const { return m_blocked; }

    private:
        friend class InteractionSystem;
        Vector3 m_origin;
        float m_idle_seconds {0.f};
        float m_progress {0.f};
        bool m_open {false};
        bool m_blocked {false};
    };
}
