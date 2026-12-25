#include "runtime/function/framework/component/motor/motor_component.h"

#include "runtime/core/base/macro.h"

#include "runtime/function/character/character.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/input/input_system.h"
#include "runtime/function/physics/physics_scene.h"
#include <string_view>

namespace Piccolo
{
    void MotorComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;

        if (m_motor_res.m_controller_config.getTypeName() == "PhysicsControllerConfig")
        {
            m_controller_type = ControllerType::physics;
            PhysicsControllerConfig* controller_config =
                static_cast<PhysicsControllerConfig*>(m_motor_res.m_controller_config);
            m_controller = std::make_unique<CharacterController>(controller_config->m_capsule_shape, controller_config->m_ground_clearance);
        }
        else if (m_motor_res.m_controller_config != nullptr)
        {
            m_controller_type = ControllerType::invalid;
            LOG_ERROR("invalid controller type, not able to move");
        }

        const TransformComponent* transform_component = parent_object.lock()->tryGetComponentConst(TransformComponent);

        resetMotion(transform_component->getPosition());
    }

    void MotorComponent::resetMotion(const Vector3& position)
    {
        m_target_position = position;
        m_move_speed_ratio = m_vertical_move_speed = m_jump_horizontal_speed_ratio = 0.f;
        m_desired_displacement = m_desired_horizontal_move_direction = m_jump_initial_velocity = Vector3::ZERO;
        m_jump_state = JumpState::idle;
        m_just_landed = m_is_moving = false;
    }

    void MotorComponent::getOffStuckDead() { LOG_INFO("Some get off stuck dead logic"); }

    bool MotorComponent::applyResourceEdit(const Reflection::FieldDescriptor& spec, std::string& error)
    {
        if (m_motor_res.m_max_move_speed_ratio < 0 || m_motor_res.m_max_sprint_speed_ratio < m_motor_res.m_max_move_speed_ratio ||
            m_motor_res.m_jump_height < 0)
        {
            error += "Expected a non-negative jump and walk speed no greater than sprint speed";
            return false;
        }
        if (m_controller && std::string_view(spec.apply) == "Rebuild")
        {
            const auto* config = static_cast<const PhysicsControllerConfig*>(m_motor_res.m_controller_config.getPtr());
            const auto& capsule = config->m_capsule_shape;
            if (capsule.m_radius <= 0 || capsule.m_half_height <= 0)
            {
                error += "Capsule dimensions must be positive";
                return false;
            }
            m_controller = std::make_unique<CharacterController>(capsule, config->m_ground_clearance);
        }
        return true;
    }

    void MotorComponent::tick(float delta_time) { tickPlayerMotor(delta_time); }

    void MotorComponent::tickPlayerMotor(float delta_time)
    {
        m_just_landed = false;
        const auto parent = m_parent_object.lock();
        if (!parent)
            return;

        std::shared_ptr<Level> current_level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        std::shared_ptr<Character> current_character = current_level->getCurrentActiveCharacter().lock();
        if (!current_character || current_character->getObjectID() != parent->getID())
            return;

        auto* transform_component = parent->tryGetComponent(TransformComponent);

        unsigned int command = g_runtime_global_context.m_input_system->getGameCommand();

        if (command >= (unsigned int)GameCommand::invalid)
        {
            m_is_moving = false;
            return;
        }

        calculatedDesiredHorizontalMoveSpeed(command, delta_time);
        calculatedDesiredVerticalMoveSpeed(command, delta_time);
        calculatedDesiredMoveDirection(command, transform_component->getRotation());
        calculateDesiredDisplacement(delta_time);
        calculateTargetPosition(transform_component->getPosition());

        transform_component->setPosition(m_target_position);
    }

    void MotorComponent::calculatedDesiredHorizontalMoveSpeed(unsigned int command, float delta_time)
    {
        bool has_move_command = ((unsigned int)GameCommand::forward | (unsigned int)GameCommand::backward |
                                 (unsigned int)GameCommand::left | (unsigned int)GameCommand::right) &
                                command;
        has_move_command &= ((unsigned int)GameCommand::free_carema & command) == 0;
        bool has_sprint_command = (unsigned int)GameCommand::sprint & command;

        bool  is_acceleration    = false;
        float final_acceleration = m_motor_res.m_move_acceleration;
        float min_speed_ratio    = 0.f;
        float max_speed_ratio    = 0.f;
        if (has_move_command)
        {
            is_acceleration = true;
            max_speed_ratio = m_motor_res.m_max_move_speed_ratio;
            if (m_move_speed_ratio >= m_motor_res.m_max_move_speed_ratio)
            {
                final_acceleration = m_motor_res.m_sprint_acceleration;
                is_acceleration    = has_sprint_command;
                min_speed_ratio    = m_motor_res.m_max_move_speed_ratio;
                max_speed_ratio    = m_motor_res.m_max_sprint_speed_ratio;
            }
        }
        else
        {
            is_acceleration = false;
            min_speed_ratio = 0.f;
            max_speed_ratio = m_motor_res.m_max_sprint_speed_ratio;
        }

        m_move_speed_ratio += (is_acceleration ? 1.0f : -1.0f) * final_acceleration * delta_time;
        m_move_speed_ratio = std::clamp(m_move_speed_ratio, min_speed_ratio, max_speed_ratio);
    }

    void MotorComponent::calculatedDesiredVerticalMoveSpeed(unsigned int command, float delta_time)
    {
        std::shared_ptr<PhysicsScene> physics_scene =
            g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene().lock();
        ASSERT(physics_scene);

        if (m_motor_res.m_jump_height == 0.f && m_jump_state == JumpState::idle)
            return;

        const float gravity = physics_scene->getGravity().length();

        if (m_jump_state == JumpState::idle)
        {
            if ((unsigned int)GameCommand::jump & command)
            {
                m_jump_state                  = JumpState::rising;
                m_vertical_move_speed         = Math::sqrt(m_motor_res.m_jump_height * 2 * gravity);
                m_jump_horizontal_speed_ratio = m_move_speed_ratio;
            }
            else
            {
                m_vertical_move_speed = 0.f;
            }
        }
        else if (m_jump_state == JumpState::rising || m_jump_state == JumpState::falling)
        {
            m_vertical_move_speed -= gravity * delta_time;
            if (m_vertical_move_speed <= 0.f)
            {
                m_jump_state = JumpState::falling;
            }
        }
    }

    void MotorComponent::calculatedDesiredMoveDirection(unsigned int command, const Quaternion& object_rotation)
    {
        if (m_jump_state == JumpState::idle)
        {
            Vector3 forward_dir = object_rotation * Vector3::NEGATIVE_UNIT_Y;
            Vector3 left_dir    = object_rotation * Vector3::UNIT_X;

            if (command > 0)
            {
                m_desired_horizontal_move_direction = Vector3::ZERO;
            }

            if ((unsigned int)GameCommand::forward & command)
            {
                m_desired_horizontal_move_direction += forward_dir;
            }

            if ((unsigned int)GameCommand::backward & command)
            {
                m_desired_horizontal_move_direction -= forward_dir;
            }

            if ((unsigned int)GameCommand::left & command)
            {
                m_desired_horizontal_move_direction += left_dir;
            }

            if ((unsigned int)GameCommand::right & command)
            {
                m_desired_horizontal_move_direction -= left_dir;
            }

            m_desired_horizontal_move_direction.z = 0.f;
            m_desired_horizontal_move_direction.normalise();
        }
    }

    void MotorComponent::calculateDesiredDisplacement(float delta_time)
    {
        float horizontal_speed_ratio =
            m_jump_state == JumpState::idle ? m_move_speed_ratio : m_jump_horizontal_speed_ratio;
        m_desired_displacement =
            m_desired_horizontal_move_direction * m_motor_res.m_move_speed * horizontal_speed_ratio * delta_time +
            Vector3::UNIT_Z * m_vertical_move_speed * delta_time;
    }

    void MotorComponent::calculateTargetPosition(const Vector3&& current_position)
    {
        Vector3 final_position;

        switch (m_controller_type)
        {
            case ControllerType::none:
                final_position = current_position + m_desired_displacement;
                break;
            case ControllerType::physics:
                final_position = m_controller->move(current_position, m_desired_displacement);
                break;
            default:
                final_position = current_position;
                break;
        }

        const bool falling = m_jump_state == JumpState::falling;
        if (m_controller && m_controller->followsGround())
        {
            if (falling || (m_jump_state == JumpState::idle && final_position != current_position))
            {
                auto scene = g_runtime_global_context.m_world_manager->getCurrentActivePhysicsScene().lock();
                // A grounded walker may descend one frame's slope. A jump must reach the floor on its own.
                const float descent = falling ? 0.f : std::min(.22f, .5f * m_desired_displacement.length());
                if (m_controller->snapToGround(*scene, final_position, descent))
                {
                    m_jump_state = JumpState::idle;
                    m_just_landed = falling;
                    m_vertical_move_speed = 0.f;
                }
                else if (!falling)
                {
                    m_jump_state = JumpState::falling;
                    m_jump_horizontal_speed_ratio = m_move_speed_ratio;
                }
            }
        }
        else if (falling && final_position.z <= 0.f)
        {
            final_position.z = 0.f;
            m_jump_state = JumpState::idle;
            m_just_landed = true;
        }

        m_is_moving       = (final_position - current_position).squaredLength() > 0.f;
        m_target_position = final_position;
    }

} // namespace Piccolo
