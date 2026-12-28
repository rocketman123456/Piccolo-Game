#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/framework/object/object_id_allocator.h"
#include <string>

namespace Piccolo
{
    class GObject;
    class Level;
    class SceneHistory;

    struct ComponentEdit
    {
        enum class Action { Add, Remove, Revert };
        std::string component;
        Json before, after;
        bool empty() const { return before == after; }
        bool merge(const ComponentEdit&) { return false; }
        bool apply(Level& level, GObjectID& id, bool redo, std::string& error) const;

        // Revert one serialized field path, or the entire override when path is null.
        static bool execute(Level& level, GObject& object, SceneHistory& history, const std::string& type,
                            Action action, std::string& message, const Json& path = {},
                            const Json& context = Json::object {});
    };

    bool saveObjectDefinition(const GObject& object, const std::string& name, std::string& message);
    void drawComponentEdits(GObject& object, Level& level, SceneHistory& history, std::string& message,
                            const Json& presets = {});
}
