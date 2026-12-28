#pragma once

#include "runtime/core/meta/json.h"

#include <imgui.h>
#include <string>

namespace Piccolo::StoryWidgets
{
    using String = std::string;
    using Object = Json::object;
    using Array = Json::array;

    struct Scope
    {
        explicit Scope(const char* id) { ImGui::PushID(id); }
        explicit Scope(int index) { ImGui::PushID(index); }
        ~Scope() { ImGui::PopID(); }
    };

    bool has(const Json& node, const String& key);
    void put(Json& node, const String& key, Json value);
    bool input(const char* label, String& text, int lines = 1);
    bool multiline(const char* label, String& text, ImVec2 size);
    void field(Json& node, const char* key, const char* label, int lines = 1, const char* fallback = "");
    bool enabledButton(const char* text, bool enabled);
    bool unused(const String& id, const Object& group);
    const String& description(const Json& value);
    const char* statusName(const String& value);
    bool listed(const String& id, const Json& value, bool selected);
    void summary(const String& id, const Json& value);
} // namespace Piccolo::StoryWidgets
