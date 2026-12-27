#pragma once
#include "game_ui.h"
#include "game_controls.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    class PlayerUI final : public GameUI
    {
    public:
        const char* title {};

        void preRender() override
        {
            if (!title) return GameUI::preRender();
            Controls::update(Controls::Mode::Title);
            const auto& io = ImGui::GetIO();
            const auto size = io.DisplaySize;
            const float scale = std::min(size.x / 1280.f, size.y / 720.f);
            if (scale <= 0) return;
            auto point = [&](float x, float y) {
                return ImVec2(size.x * .5f + (x - 640) * scale, size.y * .5f + (y - 360) * scale);
            };
            auto& draw = *ImGui::GetForegroundDrawList();
            auto rect = [&](float x, float y, float w, float h, ImU32 color) {
                draw.AddRectFilled(point(x,y), point(x+w,y+h), color);
            };
            auto text = [&](float x, float y, float height, ImU32 color, const char* label) {
                draw.AddText(nullptr, height * scale, point(x,y), color, label);
            };
            constexpr auto ink = IM_COL32(13,24,37,255), gold = IM_COL32(255,207,135,255);
            constexpr auto sky = IM_COL32(22,39,67,255), dusk = IM_COL32(239,147,105,255);
            const float time = float(ImGui::GetTime());
            draw.AddRectFilledMultiColor({}, size, sky, sky, dusk, dusk);
            draw.AddCircleFilled(point(960,265), 121*scale, IM_COL32(255,208,141,22), 96);
            draw.AddCircleFilled(point(960,265), 98*scale, IM_COL32(255,225,170,255), 96);
            // Overlapping ridges extend to the edges of wide displays.
            const float width = size.x / scale;
            for (int layer = 0; layer < 3; ++layer)
            {
                const ImU32 colors[] = {IM_COL32(102,83,101,255), IM_COL32(56,57,78,255), ink};
                auto ridge = [&](float x) {
                    return 355 + layer*90 + 50*std::sin(x*.006f + layer) + 13*std::sin(x*.029f) + 5*std::sin(x*.085f);
                };
                for (float x = 640-width/2; x < 640+width/2; x += 10)
                    draw.AddQuadFilled(point(x,ridge(x)), point(x+10,ridge(x+10)),
                                       {point(x+10,0).x,size.y}, {point(x,0).x,size.y}, colors[layer]);
            }
            // Shrine gate and the widening stone approach.
            for (int i = 0; i < 14; ++i)
            {
                const float half = 80 + i*10;
                rect(950-half, 486+i*(10+i*.65f), half*2, 6+i, IM_COL32(70,69,83,255));
            }
            for (float x : {830.f, 1046.f})
            {
                rect(x, 231, 24, 254, ink);
                rect(x+3, 246, 8, 203, IM_COL32(139,61,49,255));
                rect(x-5, 447, 34, 39, ink);
            }
            rect(778, 285, 344, 15, ink);
            rect(939, 237, 22, 55, ink);
            rect(768, 223, 364, 20, ink);
            rect(770, 237, 360, 5, IM_COL32(169,74,53,255));
            draw.AddQuadFilled(point(741,204),point(1159,204),point(1134,226),point(766,226),ink);
            for (int i = 0; i < 38; ++i)
            {
                const auto p = point(598 + i*173%680 + 6*std::sin(time+i), 365 + i*97%326 + 8*std::cos(time*.6f+i));
                draw.AddCircleFilled(p, 2*scale, IM_COL32(255,215,144,int(130+100*std::sin(time*1.4f+i))));
            }
            constexpr auto shade = IM_COL32(9,19,34,224);
            draw.AddRectFilledMultiColor({}, {point(780,0).x,size.y}, shade, 0, 0, shade);
            text(148,158,20,gold,Text::lookup("title.brand").data());
            text(140,194,86,IM_COL32(255,243,219,255),Text::lookup(title).data());
            rect(148,310,49,3,gold);
            text(148,612,17,IM_COL32(210,210,204,255),Text::get("title.keys").c_str());
            const auto button = [&](float y, const char* label, bool primary) {
                // Foreground buttons are outside the implicit ImGui window's clip rectangle.
                const bool hover = ImGui::IsMouseHoveringRect(point(148,y), point(406,y+54), false);
                rect(148,y,258,54, hover ? IM_COL32(255,231,185,255) : primary ? gold : IM_COL32(255,255,255,22));
                text(174,y+14,25,primary || hover ? ink : gold,label);
                return hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
            };
            auto action=Controls::gamepad(Controls::Mode::Title).action;
            for (int key=ImGuiKey_NamedKey_BEGIN;key<ImGuiKey_GamepadStart;++key)
                if (ImGui::IsKeyPressed(ImGuiKey(key),false))
                {
                    int code=key==ImGuiKey_Escape?GLFW_KEY_ESCAPE:key==ImGuiKey_Enter || key==ImGuiKey_KeypadEnter?GLFW_KEY_ENTER:
                             key>=ImGuiKey_A && key<=ImGuiKey_Z?GLFW_KEY_A+key-ImGuiKey_A:GLFW_KEY_UNKNOWN;
                    auto candidate=Controls::keyboard(Controls::Mode::Title,code).action;
                    if (candidate!=Controls::Action::None) action=candidate;
                }
            if (button(388,Text::lookup("title.start").data(),true) || action==Controls::Action::Confirm)
                title = nullptr;
            if (button(456,Text::lookup("title.quit").data(),false) || action==Controls::Action::Cancel)
                glfwSetWindowShouldClose(g_runtime_global_context.m_window_system->getWindow(), GLFW_TRUE);
        }
    };
}
