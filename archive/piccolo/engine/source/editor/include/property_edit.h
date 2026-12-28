#pragma once

#include "runtime/core/math/transform.h"
#include "runtime/core/math/vector2.h"
#include "runtime/core/math/vector4.h"
#include "runtime/function/framework/object/object_id_allocator.h"

#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

namespace Piccolo
{
    class Level;

    struct PropertyEdit
    {
        // A missing field name denotes a base-class slot. Record the concrete type
        // for both base slots and reflection pointers, never a borrowed address.
        struct Step
        {
            std::string field;
            int         index {-1};
            std::string concrete;

            bool operator==(const Step& other) const
            {
                return index == other.index && field == other.field && concrete == other.concrete;
            }
        };

        using Value = std::variant<bool, int, float, Vector2, Vector3, Vector4, Quaternion, Transform, std::string, Json>;
        std::string       component;
        std::vector<Step> path;
        Value             before, after;

        bool merge(const PropertyEdit& next);
        bool empty() const;
        bool apply(Level& level, GObjectID& id, bool redo, std::string& error) const;

        // Use the same reflected type dispatch for the inspector and replay.
        template<class Visit>
        static bool visit(std::string_view type, void* value, Visit&& fn)
        {
            if (type == "std::string")
                return fn(*static_cast<std::string*>(value));
            if (type == "bool")
                return fn(*static_cast<bool*>(value));
            if (type == "int")
                return fn(*static_cast<int*>(value));
            if (type == "float")
                return fn(*static_cast<float*>(value));
            if (type == "Vector2")
                return fn(*static_cast<Vector2*>(value));
            if (type == "Vector3")
                return fn(*static_cast<Vector3*>(value));
            if (type == "Vector4")
                return fn(*static_cast<Vector4*>(value));
            if (type == "Quaternion")
                return fn(*static_cast<Quaternion*>(value));
            if (type == "Transform")
                return fn(*static_cast<Transform*>(value));
            return false;
        }
    };
} // namespace Piccolo
