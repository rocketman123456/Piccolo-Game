#pragma once

#include "runtime/resource/res_type/components/motor.h"

#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/component.h"

namespace Piccolo
{
    enum class MotorState : unsigned char
    {
        moving,
        jumping
    };

    // Vertical motion state. `idle` doubles as the grounded signal: a grounded mover
    // may snap to floors, a rising/falling one is ballistic.
    enum class JumpState : unsigned char
    {
        idle,
        rising,
        falling
    };

    REFLECTION_TYPE(MotorComponent)
    CLASS(MotorComponent : public Component, WhiteListFields,WhiteListMethods)
    {
        REFLECTION_BODY(MotorComponent)
    public:
        static constexpr bool requires_transform = true;
        static constexpr ComponentPhase phase = ComponentPhase::Movement;
        MotorComponent() = default;

        void postLoadResource(std::weak_ptr<GObject> parent_object) override;

        bool applyResourceEdit(const Reflection::FieldDescriptor&, std::string& error) override;

        // ComponentPhase::Movement: ticks after Transform commits this frame's start pose
        // and before Gameplay/Animation read the moved one.
        void tick(float delta_time) override;
        // Full movement pipeline for the level's active character only; other objects idle.
        void tickPlayerMotor(float delta_time);
        // Clears all motion state to a teleport stop at `position`.
        void resetMotion(const Vector3& position);

        const Vector3& getTargetPosition() const { return m_target_position; }
        const RigidBodyShape* collisionShape() const { return m_controller ? &m_controller->collisionShape() : nullptr; }

        float getSpeedRatio() const { return m_move_speed_ratio; }
        bool  getIsMoving() const { return m_is_moving; }
        bool  isGrounded() const { return m_jump_state == JumpState::idle; }
        bool  justLanded() const { return m_just_landed; }

        META(Enable)
        void getOffStuckDead();

    private:
        // The pipeline runs strictly in this order each tick; each stage feeds the next.
        void calculatedDesiredHorizontalMoveSpeed(unsigned int command, float delta_time);
        void calculatedDesiredVerticalMoveSpeed(unsigned int command, float delta_time);
        void calculatedDesiredMoveDirection(unsigned int command, const Quaternion& object_rotation);
        void calculateDesiredDisplacement(float delta_time);
        void calculateTargetPosition(const Vector3&& current_position);

        META(Enable)
        MotorComponentRes m_motor_res;

        // Current horizontal speed as a ratio of m_move_speed; clamped to walk/sprint bounds.
        float m_move_speed_ratio {0.f};
        // Vertical speed; positive while rising, driven by gravity while airborne.
        float m_vertical_move_speed {0.f};
        // Horizontal ratio latched at jump start: air control keeps the takeoff speed.
        float m_jump_horizontal_speed_ratio {0.f};

        Vector3 m_desired_displacement;
        Vector3 m_desired_horizontal_move_direction;
        // Collided final pose for this tick; committed to the transform at pipeline end.
        Vector3 m_target_position;

        JumpState  m_jump_state {JumpState::idle};
        // One-frame pulse set on landing; animation blends from it.
        bool       m_just_landed {false};

        ControllerType m_controller_type {ControllerType::none};
        std::unique_ptr<CharacterController> m_controller;

        META(Enable)
        bool m_is_moving {false};
    };
} // namespace Piccolo
