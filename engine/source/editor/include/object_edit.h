#pragma once

#include "runtime/function/framework/object/object_id_allocator.h"
#include "runtime/resource/res_type/common/object.h"

#include <optional>

namespace Piccolo
{
    class Level;

    class ObjectEdit
    {
    public:
        static std::optional<ObjectEdit> capture(Level& level, GObjectID id, bool created, std::string& error);

        bool merge(const ObjectEdit&) { return false; }
        bool empty() const { return false; }
        bool apply(Level& level, GObjectID& id, bool redo, std::string& error) const;

    private:
        ObjectEdit(std::size_t index, bool created) : m_index(index), m_created(created) {}

        ObjectInstanceRes m_instance;
        std::size_t       m_index;
        bool              m_created;
    };
} // namespace Piccolo
