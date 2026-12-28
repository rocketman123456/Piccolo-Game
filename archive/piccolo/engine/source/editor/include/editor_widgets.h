#pragma once

#include <imgui.h>
#include <string>

namespace Piccolo::EditorWidgets
{
    constexpr ImU32 accent = IM_COL32(91, 220, 193, 255);
    constexpr ImU32 warm   = IM_COL32(247, 188, 102, 255);
    constexpr ImU32 blue   = IM_COL32(126, 175, 243, 255);
    constexpr ImU32 muted  = IM_COL32(149, 162, 182, 255);

    enum class Icon
    {
        Cube,
        Folder,
        Document,
        Person,
        Door,
        Search,
        Move,
        Rotate,
        Scale,
        Focus,
        Play,
        Stop,
        Save,
        Refresh
    };
    void        icon(Icon kind, ImVec2 center, float radius, ImU32 color);
    bool        tool(Icon kind, const char* label, const char* tooltip, bool active = false, bool compact = false);
    bool        search(const char* hint, char* buffer, size_t size, float width);
    void        caption(const char* text);
    void        theme();
    std::string levelName(const std::string& url);
    bool        matches(const std::string& value, const char* filter);
} // namespace Piccolo::EditorWidgets
