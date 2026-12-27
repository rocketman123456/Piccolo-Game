#pragma once

#include "runtime/core/math/math.h"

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

    class InputSystem
    {

    public:
        void onKey(int key, int scancode, int action, int mods);
        void onCursorPos(double current_cursor_x, double current_cursor_y);

        void initialize();
        void tick();
        void clear();

        double m_cursor_delta_x {0};
        double m_cursor_delta_y {0};

        Radian m_cursor_delta_yaw {0};
        Radian m_cursor_delta_pitch {0};

        void setDialogueActive(bool active) { m_dialogue_active = active; }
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
            m_interaction_pressed = false;
            return pressed && !m_dialogue_active;
        }
        unsigned int getGameCommand() const { return m_dialogue_active ? 0 : (m_game_command | m_pad_command); }

    private:
        void onKeyInGameMode(int key, int scancode, int action, int mods);

        void calculateCursorDeltaAngles();

        bool m_dialogue_active {false};
        bool m_interaction_pressed {false};
        unsigned int m_game_command {0}, m_pad_command {0};
        float m_pad_yaw {0}, m_pad_pitch {0};

        bool   m_have_cursor_position {false};
        double m_last_cursor_x {0};
        double m_last_cursor_y {0};
    };
} // namespace Piccolo
