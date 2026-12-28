#include "runtime/function/input/input_system.h"

#include "core/base/macro.h"

#include "runtime/engine.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"

#include <GLFW/glfw3.h>

namespace Piccolo
{
    unsigned int k_complement_control_command = 0xFFFFFFFF;

    namespace
    {
        using Clock = std::chrono::steady_clock;
        float seconds(Clock::time_point from, Clock::time_point to)
        {
            return std::chrono::duration<float>(to - from).count();
        }
    }

    void InputSystem::emit(const KeyEvent& event)
    {
        for (const auto& listener : m_on_key_event) listener(event);
    }

    void InputSystem::onKey(int key, int scancode, int action, int mods)
    {
        if (!g_is_editor_mode)
        {
            onKeyInGameMode(key, scancode, action, mods);
            const auto now = Clock::now();
            if (action == GLFW_PRESS)
            {
                m_held[key] = {now, now};
                emit({key, KeyPhase::Press, 0.f});
            }
            else if (action == GLFW_RELEASE)
            {
                const float duration=heldSeconds(key);
                if (m_held.erase(key)) emit({key, KeyPhase::Release, duration});
            }
            // GLFW_REPEAT is replaced by the timed Repeat/Hold stages in tick().
        }
    }

    float InputSystem::heldSeconds(int key) const
    {
        const auto it = m_held.find(key);
        return it == m_held.end() ? 0.f : seconds(it->second.pressed, Clock::now());
    }


    void InputSystem::onKeyInGameMode(int key, int scancode, int action, int mods)
    {
        m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::jump);

        if (action == GLFW_PRESS)
        {
            switch (key)
            {
                case GLFW_KEY_E:
                    requestInteraction();
                    break;
                case GLFW_KEY_A:
                    m_game_command |= (unsigned int)GameCommand::left;
                    break;
                case GLFW_KEY_S:
                    m_game_command |= (unsigned int)GameCommand::backward;
                    break;
                case GLFW_KEY_W:
                    m_game_command |= (unsigned int)GameCommand::forward;
                    break;
                case GLFW_KEY_D:
                    m_game_command |= (unsigned int)GameCommand::right;
                    break;
                case GLFW_KEY_SPACE:
                    m_game_command |= (unsigned int)GameCommand::jump;
                    break;
                case GLFW_KEY_LEFT_CONTROL:
                    m_game_command |= (unsigned int)GameCommand::squat;
                    break;
                case GLFW_KEY_LEFT_ALT: {
                    std::shared_ptr<WindowSystem> window_system = g_runtime_global_context.m_window_system;
                    window_system->setFocusMode(!window_system->getFocusMode());
                }
                break;
                case GLFW_KEY_LEFT_SHIFT:
                    m_game_command |= (unsigned int)GameCommand::sprint;
                    break;
                default:
                    break;
            }
        }
        else if (action == GLFW_RELEASE)
        {
            switch (key)
            {
                case GLFW_KEY_W:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::forward);
                    break;
                case GLFW_KEY_S:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::backward);
                    break;
                case GLFW_KEY_A:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::left);
                    break;
                case GLFW_KEY_D:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::right);
                    break;
                case GLFW_KEY_LEFT_CONTROL:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::squat);
                    break;
                case GLFW_KEY_LEFT_SHIFT:
                    m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::sprint);
                    break;
                default:
                    break;
            }
        }
    }

    void InputSystem::onCursorPos(double current_cursor_x, double current_cursor_y)
    {
        if (!g_runtime_global_context.m_window_system->getFocusMode())
            return;
        // The first sample after capture establishes the new GLFW virtual origin.
        if (m_have_cursor_position)
        {
            m_cursor_delta_x += m_last_cursor_x - current_cursor_x;
            m_cursor_delta_y += m_last_cursor_y - current_cursor_y;
        }
        m_have_cursor_position = true;
        m_last_cursor_x = current_cursor_x;
        m_last_cursor_y = current_cursor_y;
    }

    void InputSystem::clear()
    {
        m_cursor_delta_x = 0;
        m_cursor_delta_y = 0;
    }

    void InputSystem::calculateCursorDeltaAngles()
    {
        std::array<int, 2> window_size = g_runtime_global_context.m_window_system->getWindowSize();

        if (window_size[0] < 1 || window_size[1] < 1)
        {
            m_cursor_delta_yaw = m_cursor_delta_pitch = Radian(0.f);
            return;
        }

        std::shared_ptr<RenderCamera> render_camera = g_runtime_global_context.m_render_system->getRenderCamera();
        const Vector2&                fov           = render_camera->getFOV();

        Radian cursor_delta_x(Math::degreesToRadians(m_cursor_delta_x));
        Radian cursor_delta_y(Math::degreesToRadians(m_cursor_delta_y));

        m_cursor_delta_yaw   = (cursor_delta_x / (float)window_size[0]) * fov.x;
        m_cursor_delta_pitch = -(cursor_delta_y / (float)window_size[1]) * fov.y;
    }

    void InputSystem::initialize()
    {
        std::shared_ptr<WindowSystem> window_system = g_runtime_global_context.m_window_system;
        ASSERT(window_system);

        window_system->registerOnKeyFunc(std::bind(&InputSystem::onKey,
                                                   this,
                                                   std::placeholders::_1,
                                                   std::placeholders::_2,
                                                   std::placeholders::_3,
                                                   std::placeholders::_4));
        window_system->registerOnResetFunc([this] {
            clear();
            m_have_cursor_position = false;
            m_held.clear();
        });
        window_system->registerOnCursorPosFunc(
            std::bind(&InputSystem::onCursorPos, this, std::placeholders::_1, std::placeholders::_2));
    }

    void InputSystem::tick()
    {
        // Stages for held keys: Repeat after the delay at the interval, Hold on every tick.
        const auto now = Clock::now();
        if (g_is_editor_mode) m_held.clear();
        for (auto it=m_held.begin(); it!=m_held.end(); )
        {
            const int key=it->first;
            auto& held=it->second;
            const float elapsed = seconds(held.pressed, now);
            if (elapsed >= m_repeat_delay && seconds(held.lastRepeat, now) >= m_repeat_interval)
            {
                held.lastRepeat = now;
                emit({key, KeyPhase::Repeat, elapsed});
            }
            if (isKeyDown(key)) emit({key, KeyPhase::Hold, elapsed});
            it=m_held.upper_bound(key); // A listener can change capture, resetting all held keys.
        }
        calculateCursorDeltaAngles();
        m_cursor_delta_yaw += Radian(m_pad_yaw);
        m_cursor_delta_pitch += Radian(m_pad_pitch);
        clear();

        std::shared_ptr<WindowSystem> window_system = g_runtime_global_context.m_window_system;
        if (window_system->getFocusMode())
        {
            m_game_command &= (k_complement_control_command ^ (unsigned int)GameCommand::invalid);
        }
        else
        {
            resetGameCommand();
            m_game_command |= (unsigned int)GameCommand::invalid;
        }
    }
} // namespace Piccolo
