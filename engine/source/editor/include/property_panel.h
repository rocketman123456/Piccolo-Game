#pragma once

#include "editor/include/property_edit.h"

#include <map>
#include <string>

namespace Piccolo
{
    class EditorFileService;
    class GObject;
    class Level;
    class SceneHistory;

    // Project widgets edit a copy and pass through the same validation, refresh and history as built-ins.
    class PropertyWidgets
    {
    public:
        using Draw = bool (*)(const char* label, PropertyEdit::Value& value, const Reflection::FieldDescriptor& spec);
        bool add(std::string name, Draw draw)
        {
            return draw && !name.empty() && m_widgets.emplace(std::move(name), draw).second;
        }
        Draw find(const char* name) const
        {
            const auto it = m_widgets.find(name);
            return it == m_widgets.end() ? nullptr : it->second;
        }
    private:
        std::map<std::string, Draw, std::less<>> m_widgets;
    };

    std::string propertyDisplayName(std::string name);
    bool editTransform(Transform& pose);
    bool drawComponentFields(GObject& object, const std::string& component, Level& level, SceneHistory& history,
                             const EditorFileService& files, std::string& error, const PropertyWidgets* widgets = nullptr);
} // namespace Piccolo
