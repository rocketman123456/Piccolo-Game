#include "editor/include/component_edit.h"
#include "editor/include/scene_history.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/core/meta/json_format.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <algorithm>

namespace Piccolo
{
    bool saveObjectDefinition(const GObject& object, const std::string& name, std::string& message)
    {
        namespace fs = std::filesystem;
        const auto& config = *g_runtime_global_context.m_config_manager;
        if (name.empty() || name == "." || name == ".." || name.find_first_of("/\\:") != name.npos ||
            name.find('\0') != name.npos || config.getAssetFolder().empty())
        {
            message = "Enter a file name without a directory";
            return false;
        }
        const auto destination = config.getAssetFolder() / (name + ".object.json");
        std::error_code ec;
        if (fs::symlink_status(destination, ec).type() != fs::file_type::not_found ||
            fs::symlink_status(destination.string() + ".saving", ec).type() != fs::file_type::not_found)
        {
            message = "Choose an unused prefab name";
            return false;
        }
        Json::array components;
        for (const auto& entry : object.getComponents())
        {
            const auto* component = entry.getPtr();
            if (!component->validateResource())
            {
                message = entry.getTypeName() + ": " + component->resourceConstraint();
                return false;
            }
            auto context = Reflection::TypeMeta::writeByName(entry.getTypeName(), dynamic_cast<void*>(entry.getPtr()));
            components.emplace_back(Json::object {{"$typeName", entry.getTypeName()}, {"$context", std::move(context)}});
        }
        std::string contents;
        formatJson(Json::object {{"components", std::move(components)}}, contents);
        if (!AssetManager::writeJson(destination, contents))
        {
            message = "Cannot save " + destination.generic_string();
            return false;
        }
        message = "Created in runtime Assets: " + destination.filename().generic_string();
        return true;
    }

    bool ComponentEdit::apply(Level& level, GObjectID& id, bool redo, std::string& error) const
    {
        return level.setComponentOverride(id, component, redo ? after : before, error);
    }

    bool ComponentEdit::execute(Level& level, GObject& object, SceneHistory& history, const std::string& type,
                                Action action, std::string& message, const Json& path, const Json& context)
    {
        auto id = object.getID();
        if (level.getGObjectByID(id).lock().get() != &object) { message = "Object no longer exists"; return false; }
        ComponentEdit edit;
        edit.component = type;
        try { edit.before = object.componentOverride(type); }
        catch (const SerializationError& e) { message = e.what(); return false; }
        const bool has = object.hasComponent(type), inherited = object.definitionHas(type);
        const char* label;
        switch (action)
        {
            case Action::Add:
                if (has) { message = "Already present: " + type; return false; }
                if (!inherited) edit.after = Json::object {{"$typeName", type}, {"$context", context}};
                label = inherited ? "Restore " : "Add ";
                break;
            case Action::Remove:
                if (!has) { message = "Missing component: " + type; return false; }
                if (inherited) edit.after = Json::object {{"$typeName", type}, {"$remove", true}};
                label = "Remove ";
                break;
            case Action::Revert:
                if (!inherited) { message = "No definition component: " + type; return false; }
                if (!path.is_null())
                {
                    auto fields = edit.before["$edit"].array_items();
                    const auto it = std::find_if(fields.begin(), fields.end(), [&](const auto& field) { return field["path"] == path; });
                    if (it == fields.end()) { message = "No override for this field"; return false; }
                    fields.erase(it);
                    if (!fields.empty()) edit.after = Json::object {{"$typeName", type}, {"$edit", std::move(fields)}};
                }
                label = "Revert ";
                break;
        }
        if (edit.empty()) { message = "Already inherited: " + type; return false; }
        if (!edit.apply(level, id, true, message)) return false;
        message = std::string(label) + type;
        history.record(history.target(id), message, 0, std::move(edit));
        return true;
    }
}
