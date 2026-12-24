#include "editor/include/editor_widgets.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <cmath>
#include <filesystem>

namespace Piccolo::EditorWidgets
{
    namespace
    {
        ImVec4 rgb(unsigned hex)
        {
            return {float(hex >> 16) / 255.f, float(hex >> 8 & 255) / 255.f, float(hex & 255) / 255.f, 1.f};
        }
    } // namespace

    void theme()
    {
        ImGui::StyleColorsDark();
        auto& style                = ImGui::GetStyle();
        style.WindowPadding        = {12, 11};
        style.FramePadding         = {8, 5};
        style.ItemSpacing          = {7, 6};
        style.ItemInnerSpacing     = {6, 5};
        style.CellPadding          = {6, 4};
        style.IndentSpacing        = 15;
        style.FrameRounding        = 4;
        style.PopupRounding        = 5;
        style.TabRounding          = 3;
        style.TabBarBorderSize     = 1;
        style.WindowBorderSize     = 1;
        style.ScrollbarSize        = 10;
        style.GrabMinSize          = 10;
        style.GrabRounding         = 3;
        style.DockingSeparatorSize = 3;
        style.DisabledAlpha        = 0.55f;
        auto* c                    = style.Colors;
        c[ImGuiCol_Text]           = rgb(0xE1E7EF);
        c[ImGuiCol_TextDisabled]   = rgb(0x98A6B8);
        c[ImGuiCol_WindowBg]       = rgb(0x1C212A);
        c[ImGuiCol_Border] = c[ImGuiCol_Separator] = rgb(0x303844);
        c[ImGuiCol_MenuBarBg] = c[ImGuiCol_TableHeaderBg] = rgb(0x191E26);
        c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBgCollapsed] = rgb(0x13171E);
        c[ImGuiCol_PopupBg]                                                            = rgb(0x252D38);
        c[ImGuiCol_FrameBg] = c[ImGuiCol_ScrollbarBg] = rgb(0x11161D);
        c[ImGuiCol_FrameBgHovered]                    = rgb(0x293542);
        c[ImGuiCol_FrameBgActive]                     = rgb(0x2C424B);
        c[ImGuiCol_ScrollbarGrab]                     = rgb(0x404B5D);
        c[ImGuiCol_ScrollbarGrabHovered]              = rgb(0x596779);
        c[ImGuiCol_ScrollbarGrabActive]               = rgb(0x778596);
        c[ImGuiCol_Button]                            = rgb(0x2B3441);
        c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = rgb(0x354455);
        c[ImGuiCol_Header]                                    = rgb(0x28323F);
        c[ImGuiCol_HeaderActive] = c[ImGuiCol_ButtonActive] = rgb(0x24514F);
        c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = c[ImGuiCol_TabSelectedOverline] = c[ImGuiCol_SeparatorActive] =
            c[ImGuiCol_NavCursor]    = ImGui::ColorConvertU32ToFloat4(accent);
        c[ImGuiCol_SliderGrabActive] = rgb(0xA3F6E7);
        c[ImGuiCol_SeparatorHovered] = rgb(0x498F89);
        c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = rgb(0x151A22);
        c[ImGuiCol_TabSelected] = c[ImGuiCol_TabDimmedSelected] = rgb(0x232B36);
        c[ImGuiCol_TabDimmedSelectedOverline]                   = rgb(0x405060);
        c[ImGuiCol_TabHovered]                                  = rgb(0x344355);
        c[ImGuiCol_DockingPreview] = c[ImGuiCol_TextSelectedBg] = {0.25f, 0.83f, 0.71f, 0.35f};
        c[ImGuiCol_DockingEmptyBg]                              = rgb(0x101319);
        c[ImGuiCol_ModalWindowDimBg]                            = {0.02f, 0.04f, 0.06f, 0.65f};
    }

    void icon(Icon kind, ImVec2 center, float radius, ImU32 color)
    {
        auto* draw  = ImGui::GetWindowDrawList();
        auto  point = [&](float x, float y) { return ImVec2(center.x + x * radius, center.y + y * radius); };
        auto  line = [&](float x, float y, float a, float b) { draw->AddLine(point(x, y), point(a, b), color, 1.45f); };
        switch (kind)
        {
            case Icon::Cube:
                for (float sign : {-1.f, 1.f})
                {
                    line(0, -1, sign * .88f, -.5f);
                    line(sign * .88f, -.5f, sign * .88f, .5f);
                    line(sign * .88f, .5f, 0, 1);
                    line(0, 0, sign * .88f, -.5f);
                }
                line(0, 0, 0, 1);
                break;
            case Icon::Folder:
                draw->AddRectFilled(point(-1, -.72f), point(-.08f, .2f), color, radius * .14f);
                draw->AddRectFilled(point(-1, -.48f), point(1, .74f), color, radius * .14f);
                draw->AddLine(point(-.9f, -.25f), point(.9f, -.25f), IM_COL32(255, 255, 255, 90), 1.5f);
                break;
            case Icon::Person:
                draw->AddCircle(point(0, -.5f), radius * .42f, color, 16, 1.5f);
                draw->PathArcTo(point(0, .95f), radius * .78f, 3.14f, 6.28f, 16);
                draw->PathStroke(color, 1.5f);
                break;
            case Icon::Door:
                draw->AddRect(point(-.68f, -1), point(.68f, 1), color, 1, 1.5f);
                line(-1, 1, 1, 1);
                draw->AddCircleFilled(point(.32f, .08f), 1.2f, color);
                break;
            case Icon::Document:
                draw->AddRect(point(-.73f, -1), point(.73f, 1), color, 1, 1.5f);
                line(-.4f, -.35f, .4f, -.35f);
                line(-.4f, .15f, .25f, .15f);
                break;
            case Icon::Search:
                draw->AddCircle(point(-.23f, -.23f), radius * .66f, color, 16, 1.5f);
                line(.26f, .26f, .94f, .94f);
                break;
            case Icon::Move:
                line(-1, 0, 1, 0);
                line(0, -1, 0, 1);
                for (float s : {-1.f, 1.f})
                {
                    line(s, 0, .64f * s, .32f);
                    line(s, 0, .64f * s, -.32f);
                    line(0, s, .32f, .64f * s);
                    line(0, s, -.32f, .64f * s);
                }
                break;
            case Icon::Refresh:
            case Icon::Rotate:
                draw->PathArcTo(center, radius * .83f, -.38f, 4.82f, 24);
                draw->PathStroke(color, 1.5f);
                line(.78f, -.36f, .86f, -1);
                line(.78f, -.36f, .15f, -.52f);
                break;
            case Icon::Scale:
                draw->AddRect(point(-.85f, 0), point(0, .85f), color, 0, 1.4f);
                line(0, 0, .88f, -.88f);
                line(.88f, -.88f, .1f, -.88f);
                line(.88f, -.88f, .88f, -.1f);
                break;
            case Icon::Focus:
                for (float x : {-1.f, 1.f})
                    for (float y : {-1.f, 1.f})
                    {
                        line(x, y, x * .42f, y);
                        line(x, y, x, y * .42f);
                    }
                draw->AddCircleFilled(center, radius * .3f, color);
                break;
            case Icon::Play:
                draw->AddTriangleFilled(point(-.6f, -.86f), point(1, 0), point(-.6f, .86f), color);
                break;
            case Icon::Stop:
                draw->AddRectFilled(point(-.76f, -.76f), point(.76f, .76f), color, 1.2f);
                break;
            case Icon::Save:
                draw->AddRect(point(-.9f, -.9f), point(.9f, .9f), color, 1.5f, 1.5f);
                draw->AddRect(point(-.5f, .1f), point(.5f, .9f), color, 0, 1.3f);
                line(-.52f, -.5f, .28f, -.5f);
                break;
        }
    }

    bool tool(Icon kind, const char* label, const char* tooltip, bool active, bool compact)
    {
        const bool  play  = kind == Icon::Play || kind == Icon::Stop;
        const float width = compact ? 28.f : (play ? 84.f : ImGui::CalcTextSize(label).x + 37.f);
        const auto  pos   = ImGui::GetCursorScreenPos();
        const float h     = ImGui::GetFrameHeight();
        ImGui::PushID(label);
        const bool  clicked = ImGui::InvisibleButton("##tool", {width, h});
        const bool  hovered = ImGui::IsItemHovered();
        const ImU32 fill    = play   ? (kind == Icon::Play ? accent : warm) :
                              active ? IM_COL32(35, 81, 80, 255) :
                                       ImGui::GetColorU32(ImGuiCol_ButtonHovered);
        const ImU32 ink     = play ? IM_COL32(16, 35, 37, 255) : active ? accent : ImGui::GetColorU32(ImGuiCol_Text);
        auto*       draw    = ImGui::GetWindowDrawList();
        if (hovered || active || play)
            draw->AddRectFilled(pos, {pos.x + width, pos.y + h}, fill, 4);
        if (hovered && (play || active))
            draw->AddRectFilled(pos, {pos.x + width, pos.y + h}, IM_COL32(255, 255, 255, 38), 4);
        const float mid = pos.y + h * .5f;
        const float x   = pos.x + (play ? 22.f : 14.f);
        icon(kind, {x, mid}, 6.5f, ink);
        if (!compact)
            draw->AddText({x + 13.f, mid - ImGui::GetFontSize() * .5f}, ink, label);
        ImGui::SetItemTooltip("%s", tooltip);
        ImGui::PopID();
        return clicked;
    }

    bool search(const char* hint, char* buffer, size_t size, float width)
    {
        ImGui::PushID(hint);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool show_clear = buffer[0] != 0;
        ImGui::SetNextItemWidth(std::max(40.f, width - (show_clear ? 29.f : 0.f)));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {25, 5});
        const bool entered = ImGui::InputTextWithHint("##filter", hint, buffer, size,
            ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::PopStyleVar();
        icon(Icon::Search, {p.x + 13, p.y + ImGui::GetFrameHeight() * .5f}, 6, muted);
        if (show_clear)
        {
            ImGui::SameLine(0, 3);
            if (ImGui::Button("x", {26, 0}))
                buffer[0] = 0;
            ImGui::SetItemTooltip("Clear search");
        }
        ImGui::PopID();
        return entered;
    }

    void caption(const char* text)
    {
        ImGui::Spacing();
        ImGui::TextDisabled("%s", text);
    }

    std::string levelName(const std::string& url) { return std::filesystem::path(url).stem().stem().string(); }

    bool matches(const std::string& value, const char* filter)
    {
        return !*filter || std::search(value.begin(),
                                       value.end(),
                                       filter,
                                       filter + std::strlen(filter),
                                       [](unsigned char a, unsigned char b) {
                                           return std::tolower(a) == std::tolower(b);
                                       }) != value.end();
    }
} // namespace Piccolo::EditorWidgets
