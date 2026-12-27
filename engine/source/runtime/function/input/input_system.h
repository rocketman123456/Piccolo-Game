#pragma once

#include "runtime/core/math/math.h"

#include <chrono>
#include <functional>
#include <map>
#include <vector>

namespace Piccolo
{
    enum class GameCommand : unsigned int
    {
        forward  = 1 << 0,                 // W
        backward = 1 << 1,                 // S
        left     = 1 << 2,                 // A
        right    = 1 << 3,                 // D
        jump     = 1 << 4,                 // SPACE
        squat    = 1 << 5,                 // not implemented yet
        sprint   = 1 << 6,                 // LEFT SHIFT
        fire     = 1 << 7,                 // not implemented yet
        free_carema = 1 << 8,              // F
        invalid  = (unsigned int)(1 << 31) // lost focus
    };

    extern unsigned int k_complement_control_command;

    // Input event stages delivered to registerOnKeyEvent listeners.
    enum class KeyPhase : unsigned char { Press, Repeat, Hold, Release };

    struct KeyEvent
    {
        int key;            // GLFW key code
        KeyPhase phase;     // stage of this event
        float heldSeconds;  // time since Press (0 for Press, >0 otherwise)
    };

    class InputSystem
    {

    public:
        void onKey(int key, int scancode, int action, int mods);
        void onCursorPos(double current_cursor_x, double current_cursor_y);

        void initialize();
        void tick();
        void clear();

        // Repeat fires after repeatDelay seconds and then every repeatInterval seconds while a key is held.
        // Hold fires every tick for every held key.
        void registerOnKeyEvent(std::function<void(const KeyEvent&)> func) { m_on_key_event.push_back(std::move(func)); }
        void setRepeat(float delaySeconds, float intervalSeconds)
        {
            m_repeat_delay = delaySeconds;
            m_repeat_interval = intervalSeconds;
        }

        double m_cursor_delta_x {0};
        double m_cursor_delta_y {0};

        Radian m_cursor_delta_yaw {0};
        Radian m_cursor_delta_pitch {0};

        void setGameplayBlocked(bool active) { m_gameplay_blocked = active; }
        void requestInteraction() { m_interaction_pressed = !(m_game_command & unsigned(GameCommand::invalid)); }
        void setPadMotion(unsigned int movement, float yaw, float pitch)
        {
            m_pad_command = movement;
            m_pad_yaw = yaw;
            m_pad_pitch = pitch;
        }
        void resetGameCommand() { setPadMotion(0,0,0); m_game_command = 0; m_interaction_pressed = false; }
        bool consumeInteraction()
        {
            const bool pressed = m_interaction_pressed;
            const bool allowed = !m_gameplay_blocked;
            m_interaction_pressed = false;
            return pressed && allowed;
        }
        unsigned int getGameCommand() const { return m_gameplay_blocked ? 0 : (m_game_command | m_pad_command); }

        bool isKeyDown(int key) const { return m_held.count(key) != 0; }
        float heldSeconds(int key) const;

    private:
        void onKeyInGameMode(int key, int scancode, int action, int mods);

        void calculateCursorDeltaAngles();
        void emit(const KeyEvent& event);
        double m_last_cursor_x=0, m_last_cursor_y=0;
        bool m_have_cursor_position=false;
        bool m_gameplay_blocked {false};
        bool m_interaction_pressed {false};
        unsigned int m_game_command {0}, m_pad_command {0};
        float m_pad_yaw {0}, m_pad_pitch {0};
        float m_repeat_delay {0.4f}, m_repeat_interval {0.1f};

        std::vector<std::function<void(const KeyEvent&)>> m_on_key_event;
        struct Held
        {
            std::chrono::steady_clock::time_point pressed;
            std::chrono::steady_clock::time_point lastRepeat;
        };
        std::map<int, Held> m_held;
    };
} // namespace Piccolo
