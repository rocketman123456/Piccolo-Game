#import <GameController/GameController.h>
#define GLFW_INCLUDE_NONE
#include "glfw/include/GLFW/glfw3.h"

// macOS can expose a mapped HID device whose values stay at rest while
// GameController owns the live input. Keep ImGui's GLFW dead zones and bindings.
int Piccolo_ReadMacGamepad(GLFWgamepadstate* state)
{
    @autoreleasepool
    {
        if (@available(macOS 11.0, *))
        {
            GCExtendedGamepad* pad = GCController.current.extendedGamepad;
            if (!pad)
            {
                for (GCController* controller in GCController.controllers)
                {
                    pad = controller.extendedGamepad;
                    if (pad) break;
                }
            }
            if (!pad) return GLFW_FALSE;

            *state = (GLFWgamepadstate){0};
            unsigned char* buttons = state->buttons;
            buttons[GLFW_GAMEPAD_BUTTON_A] = pad.buttonA.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_B] = pad.buttonB.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_X] = pad.buttonX.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_Y] = pad.buttonY.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_START] = pad.buttonMenu.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_BACK] = pad.buttonOptions.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] = pad.leftShoulder.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = pad.rightShoulder.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_LEFT_THUMB] = pad.leftThumbstickButton.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_RIGHT_THUMB] = pad.rightThumbstickButton.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_DPAD_UP] = pad.dpad.up.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] = pad.dpad.down.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] = pad.dpad.left.pressed;
            buttons[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] = pad.dpad.right.pressed;

            state->axes[GLFW_GAMEPAD_AXIS_LEFT_X] = pad.leftThumbstick.xAxis.value;
            state->axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = -pad.leftThumbstick.yAxis.value;
            state->axes[GLFW_GAMEPAD_AXIS_RIGHT_X] = pad.rightThumbstick.xAxis.value;
            state->axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -pad.rightThumbstick.yAxis.value;
            state->axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = 2.f * pad.leftTrigger.value - 1.f;
            state->axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = 2.f * pad.rightTrigger.value - 1.f;
            return GLFW_TRUE;
        }
        return GLFW_FALSE;
    }
}
