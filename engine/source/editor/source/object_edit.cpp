#include "editor/include/object_edit.h"

#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"

#include <algorithm>

namespace Piccolo
{
    std::optional<ObjectEdit> ObjectEdit::capture(Level& level, GObjectID id, bool created, std::string& error)
    {
        const auto object = level.getGObjectByID(id).lock();
        if (!object)
        {
            error = "Object no longer exists";
            return std::nullopt;
        }

        const auto& ids = level.getObjectIDs();
        ObjectEdit  edit(std::find(ids.begin(), ids.end(), id) - ids.begin(), created);
        try
        {
            // Use the same override validation as level save before allowing a destructive edit.
            object->save(edit.m_instance);
        }
        catch (const SerializationError& e)
        {
            error = e.what();
            return std::nullopt;
        }
        return edit;
    }

    bool ObjectEdit::apply(Level& level, GObjectID& id, bool redo, std::string& error) const
    {
        if (redo == m_created)
        {
            if (id != k_invalid_gobject_id)
            {
                error = "Object already exists: " + m_instance.m_name;
                return false;
            }
            const auto restored = level.insertObject(m_instance, m_index);
            if (restored == k_invalid_gobject_id)
            {
                error = "Cannot restore " + m_instance.m_name + " from " + m_instance.m_definition;
                return false;
            }
            id = restored;
        }
        else
        {
            if (!level.deleteGObjectByID(id))
            {
                error = "Cannot delete object: " + m_instance.m_name;
                return false;
            }
            id = k_invalid_gobject_id;
        }
        return true;
    }
} // namespace Piccolo
