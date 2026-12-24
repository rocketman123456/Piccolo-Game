#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/resource/res_type/common/level.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    bool DoorComponent::occupied(const ProximityRes& config, const Vector3& player)
    {
        const Vector3 d = player - config.m_center;
        const Vector3& half = config.m_clearance;
        return std::abs(d.x) < half.x && std::abs(d.y) < half.y && std::abs(d.z) < half.z;
    }

    bool DoorComponent::update(const ProximityRes& config, TransformComponent& transform,
                               bool occupied, bool pressed, float dt)
    {
        const bool previous = m_open;
        if (occupied && m_progress > 0.f)
            m_open = true;
        if (pressed && !(occupied && m_open))
            m_open = !m_open;
        // Only count uninterrupted time fully open with the sweep area clear.
        if (m_open && !occupied && m_progress == 1.f && !pressed)
        {
            m_idle_seconds += std::max(0.f, dt);
            if (m_idle_seconds >= config.m_auto_close_delay)
                m_open = false;
        }
        else
            m_idle_seconds = 0.f;
        m_blocked = occupied && m_open;

        const float step = std::max(0.f, dt) / std::max(0.001f, config.m_duration);
        const float t = std::clamp(m_progress + (m_open ? step : -step), 0.f, 1.f);
        if (t != m_progress)
        {
            m_progress = t;
            transform.setPosition(m_origin + config.m_offset * (t * t * (3.f - 2.f * t)));
        }
        return previous != m_open;
    }
}
