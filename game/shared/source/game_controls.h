#pragma once
#include "game_text.h"
#include <algorithm>
#include <filesystem>
#include <functional>

namespace Narusaka::Controls
{
    // All item grids use a 68 px pitch at full size, including the HUD.
    inline float inventoryScale(float w,float h) { return std::min({1.f,w/960.f,h/620.f}); }
    inline constexpr float slotPitch=68.f;
    inline constexpr float inventoryZoom=slotPitch/80.f;
    enum class Mode { Title, World, Home, Quick, Map, Story, Journal, Room, Plan, Decor, Placement, Building, Sizing, Catalog, Inventory };
    enum class Action
    {
        None, Interact, Confirm, Cancel, Menu, More, UseHeld, PreviousSlot, NextSlot, CycleTarget,
        Inventory, Journal, Map, Guide, Materials, Furniture, Plan, Sprint, Up, Down, Local,
        Save, Load, Resume, Restart, ToggleHelp, Talk, Left, Right, Trade, FurnitureActions
    };
    void update(Mode mode, bool captured=false);
    void setMode(Mode mode);
    bool usingPad();
    struct Axes { float deadzone=.25f, turnSpeed=2.2f; };
    const Axes& analog();
    void drawShortcuts(Mode context,bool& open,float x,float y,float width,float height,const std::function<bool(Action,int)>& available);
    // Trade / FurnitureActions have no binding: context actions offered by the runtime.
    // Local keys are interpreted only by the active workspace (e.g. a grid or a journal).
    struct Request { Action action=Action::None; int key=-1; };
    Request keyboard(Mode context,int key);
    // button: GLFW_MOUSE_BUTTON_LEFT / _RIGHT. wheel: positive = scroll up.
    Request mouse(Mode context,int button);
    Request wheel(Mode context,double delta);
    Request gamepad(Mode context);
    // Invalid configuration leaves the previous bindings intact.
    bool loadBindings(const std::filesystem::path& assetFolder);
    // [E] is a keycap, {E} an inline label. Leave unrelated script text intact.
    std::string hints(std::string_view text, Text::Args args={});
}
