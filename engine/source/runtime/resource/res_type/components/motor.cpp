#include "runtime/resource/res_type/components/motor.h"

namespace Piccolo
{
    MotorComponentRes::MotorComponentRes(const MotorComponentRes& other) { *this = other; }

    MotorComponentRes& MotorComponentRes::operator=(const MotorComponentRes& other)
    {
        if (this == &other)
            return *this;

        // Clone first so an allocation failure leaves the current resource usable.
        const auto& source = other.m_controller_config;
        auto copy = source ? source->clone() : nullptr;
        m_controller_config.setTypeName(source.getTypeName());
        delete m_controller_config.getPtr();
        m_controller_config.getPtrReference() = copy.release();

        m_move_speed = other.m_move_speed;
        m_jump_height = other.m_jump_height;
        m_max_move_speed_ratio = other.m_max_move_speed_ratio;
        m_max_sprint_speed_ratio = other.m_max_sprint_speed_ratio;
        m_move_acceleration = other.m_move_acceleration;
        m_sprint_acceleration = other.m_sprint_acceleration;
        return *this;
    }

    MotorComponentRes::~MotorComponentRes() { delete m_controller_config.getPtr(); }
} // namespace Piccolo
