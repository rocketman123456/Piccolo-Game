#pragma once

#include "runtime/core/math/vector3.h"
#include "runtime/core/meta/reflection/reflection.h"
#include "runtime/resource/res_type/data/basic_shape.h"

#include <memory>

namespace Piccolo
{
    enum class ControllerType : unsigned char
    {
        none,
        physics,
        invalid
    };

    REFLECTION_TYPE(ControllerConfig)
    CLASS(ControllerConfig, Fields)
    {
        REFLECTION_BODY(ControllerConfig);

    public:
        virtual ~ControllerConfig() = default;
        virtual std::unique_ptr<ControllerConfig> clone() const { return std::make_unique<ControllerConfig>(*this); }
    };

    REFLECTION_TYPE(PhysicsControllerConfig)
    CLASS(PhysicsControllerConfig : public ControllerConfig, Fields)
    {
        REFLECTION_BODY(PhysicsControllerConfig);

    public:
        std::unique_ptr<ControllerConfig> clone() const override
        {
            return std::make_unique<PhysicsControllerConfig>(*this);
        }

        Capsule m_capsule_shape;
        // Positive: follow physical floors at this foot clearance instead of the legacy Z=0 plane.
        META(Apply="Rebuild", Unit="m")
        float m_ground_clearance {0.f};
    };

    REFLECTION_TYPE(MotorComponentRes)
    CLASS(MotorComponentRes, Fields)
    {
        REFLECTION_BODY(MotorComponentRes);

    public:
        MotorComponentRes() = default;
        MotorComponentRes(const MotorComponentRes& other);
        MotorComponentRes& operator=(const MotorComponentRes& other);
        ~MotorComponentRes();

        float m_move_speed { 0.f};
        float m_jump_height {0.f};
        float m_max_move_speed_ratio { 0.f};
        float m_max_sprint_speed_ratio { 0.f};
        float m_move_acceleration {0.f};
        float m_sprint_acceleration { 0.f};

        // The serializer transfers ownership to this resource. ReflectionPtr alone is non-owning.
        Reflection::ReflectionPtr<ControllerConfig> m_controller_config;
    };
} // namespace Piccolo
