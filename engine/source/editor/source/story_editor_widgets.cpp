#include "story_editor_widgets.h"

#include <algorithm>
#include <utility>

namespace Piccolo::StoryWidgets
{
    using namespace ImGui;

    bool has(const Json& node, const String& key) { return node.object_items().count(key) != 0; }

    // json11 nodes share immutable children. Rebuild only ancestors of the field being edited.
    void put(Json& node, const String& key, Json value)
    {
        Object fields = node.object_items();
        if (value.is_null())
            fields.erase(key);
        else
            fields[key] = std::move(value);
        node = std::move(fields);
    }

    static int resizeText(ImGuiInputTextCallbackData* data)
    {
        auto& text = *static_cast<String*>(data->UserData);
        text.resize(data->BufTextLen);
        data->Buf = text.data();
        return 0;
    }

    bool multiline(const char* label, String& text, ImVec2 size)
    {
        return InputTextMultiline(label, text.data(), text.capacity() + 1, size,
                                  ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_WordWrap, resizeText, &text);
    }

    bool input(const char* label, String& text, int lines)
    {
        if (lines == 1)
            return InputText(label, text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, resizeText, &text);
        TextUnformatted(label);
        Scope scope(label);
        return multiline("##正文", text, {-1, GetTextLineHeightWithSpacing() * lines + GetStyle().FramePadding.y * 2});
    }

    void field(Json& node, const char* key, const char* label, int lines, const char* fallback)
    {
        // ImGui keeps the active edit internally; reuse a scratch string for all visible fields.
        static thread_local String text;
        const auto& value = node[key];
        if (value.is_string()) text = value.string_value();
        else text = fallback;
        if (input(label, text, lines))
            put(node, key, text.empty() ? Json() : Json(text));
    }

    bool enabledButton(const char* text, bool enabled)
    {
        BeginDisabled(!enabled);
        const bool pressed = Button(text);
        EndDisabled();
        return pressed;
    }

    bool unused(const String& id, const Object& group)
    {
        return id.find_first_not_of(" \t\r\n") != String::npos && !group.count(id);
    }

    const String& description(const Json& value)
    {
        if (value.is_string())
            return value.string_value();
        return value[value["label"].is_string() ? "label" : "objective"].string_value();
    }

    const char* statusName(const String& value)
    {
        if (value == "active") return "进行中";
        if (value == "completed") return "已完成";
        if (value == "failed") return "已失败";
        return "未开始";
    }

    // One visual line per clipper item, even for multiline objectives.
    bool listed(const String& id, const Json& value, bool selected)
    {
        const bool clicked = Selectable(id.c_str(), selected);
        const auto& label = description(value);
        if (IsItemHovered() && !label.empty())
            SetTooltip("%s  %s", id.c_str(), label.c_str());
        if (!label.empty())
        {
            SameLine();
            const auto length = label.find_first_of("\r\n");
            TextDisabled("%.*s", int(std::min(length, label.size())), label.c_str());
        }
        return clicked;
    }

    void summary(const String& id, const Json& value)
    {
        const auto& label = description(value);
        if (!label.empty())
        {
            SameLine();
            TextDisabled("%s", label.c_str());
        }
        if (IsItemHovered())
            SetTooltip("%s  %s", id.c_str(), label.c_str());
    }
} // namespace Piccolo::StoryWidgets
