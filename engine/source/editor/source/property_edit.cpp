#include "editor/include/property_edit.h"

#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    namespace
    {
        bool descend(const PropertyEdit::Step& step, std::string& type, void*& value, Reflection::FieldAccessor& field)
        {
            const auto meta = Reflection::TypeMeta::newMetaFromName(type);
            if (step.field.empty())
            {
                Reflection::ReflectionInstance* bases = nullptr;
                const int count = meta.getBaseClassReflectionInstanceList(bases, value);
                std::unique_ptr<Reflection::ReflectionInstance[]> owner(bases);
                if (step.index < 0 || step.index >= count)
                    return false;
                const auto& base = bases[step.index];
                type             = base.m_meta.getTypeName();
                value            = base.m_instance;
                return value && type == step.concrete;
            }

            field = meta.getFieldByName(step.field.c_str());
            if (!field.isValid() || field.descriptor().readOnly)
                return false;
            if (field.isReflectionPtr())
            {
                auto target = field.getPointee(value);
                type        = target.m_meta.getTypeName();
                value       = target.m_instance;
                return step.index == -1 && value && target.m_meta.isValid() && type == step.concrete;
            }

            type  = field.getFieldTypeName();
            value = field.get(value);
            if (!step.concrete.empty() || !value)
                return false;
            if (step.index == -1)
                return true;
            if (!field.isArrayType())
                return false;
            Reflection::ArrayAccessor array;
            if (!Reflection::TypeMeta::newArrayAccessorFromName(type, array))
                return false;
            type  = array.getElementTypeName();
            value = array.get(step.index, value);
            return value != nullptr;
        }
    } // namespace

    bool PropertyEdit::merge(const PropertyEdit& next)
    {
        if (component != next.component || path != next.path || after.index() != next.after.index())
            return false;
        after = next.after;
        return true;
    }

    bool PropertyEdit::empty() const
    {
        return std::visit([&](const auto& start) {
            using T = std::decay_t<decltype(start)>;
            const auto* end = std::get_if<T>(&after);
            if constexpr (std::is_same_v<T, Transform>)
                return end && start.m_position == end->m_position && start.m_rotation == end->m_rotation &&
                       start.m_scale == end->m_scale;
            else
                return end && start == *end;
        }, before);
    }

    bool PropertyEdit::apply(Level& level, GObjectID& id, bool redo, std::string& error) const
    {
        auto object = level.getGObjectByID(id).lock();
        auto* owner = object ? object->findComponent(component) : nullptr;
        void* value = dynamic_cast<void*>(owner);
        if (!value)
        {
            error = "Cannot find the object or its " + component;
            return false;
        }
        auto type = component;
        Reflection::FieldAccessor leaf;
        for (const auto& step : path)
            if (!descend(step, type, value, leaf))
            {
                error = "Cannot resolve property in " + component + ": " + (step.field.empty() ? step.concrete : step.field);
                return false;
            }

        const auto& next = redo ? after : before;
        error = "Property type changed in " + component;
        if (!leaf.isValid() || before.index() != after.index())
            return false;
        const auto& spec = leaf.descriptor();
        if (const auto* list = std::get_if<Json>(&next))
        {
            if (type == "Json" || type == "json11::Json")
            {
                auto& field = *static_cast<Json*>(value);
                auto original = field;
                field = *list;
                error = component + "." + leaf.getFieldName() + ": ";
                if (!owner->applyResourceEdit(spec, error))
                {
                    field = std::move(original);
                    return false;
                }
                error.clear();
                return true;
            }
            Reflection::ArrayAccessor array;
            if (std::string_view(spec.widget) != "List" || !list->is_array() ||
                !Reflection::TypeMeta::newArrayAccessorFromName(type, array) || !array.editable())
                return false;
            error = component + "." + leaf.getFieldName() + ": ";
            try
            {
                if (!array.replace(value, *list, [&] { return owner->applyResourceEdit(spec, error); }))
                    return false;
            }
            catch (const SerializationError& cause)
            {
                error += cause.what();
                return false;
            }
            error.clear();
            return true;
        }
        return visit(type, value, [&](auto& field) {
            using T = std::decay_t<decltype(field)>;
            const auto* source = std::get_if<T>(&next);
            if (!source)
                return false;
            error = component + "." + leaf.getFieldName() + ": ";
            if constexpr (std::is_arithmetic_v<T>)
            {
                if (!std::isfinite(*source) || !spec.accepts(static_cast<float>(*source)))
                {
                    error += "Value outside the allowed range";
                    return false;
                }
            }
            if constexpr (std::is_same_v<T, Vector2> || std::is_same_v<T, Vector3> || std::is_same_v<T, Vector4>)
            {
                constexpr int count = std::is_same_v<T, Vector2> ? 2 : std::is_same_v<T, Vector3> ? 3 : 4;
                for (int i = 0; i < count; ++i)
                    if (!std::isfinite((*source)[i]) || !spec.accepts((*source)[i]))
                    {
                        error += "Vector outside the allowed range";
                        return false;
                    }
            }
            if constexpr (std::is_same_v<T, Transform> || std::is_same_v<T, Quaternion>)
            {
                const auto validRotation = [](const Quaternion& q) {
                    return std::isfinite(q.length()) && q.length() > .0001f;
                };
                bool valid;
                if constexpr (std::is_same_v<T, Transform>)
                {
                    valid = validRotation(source->m_rotation);
                    for (int axis = 0; axis < 3; ++axis)
                        valid &= std::isfinite(source->m_position[axis]) && std::isfinite(source->m_scale[axis]);
                }
                else
                    valid = validRotation(*source);
                if (!valid)
                {
                    error += "Invalid transform or rotation";
                    return false;
                }
            }
            if constexpr (std::is_same_v<T, std::string>)
            {
                if (*spec.assetType && !source->empty())
                {
                    const auto& assets = g_runtime_global_context.m_asset_manager;
                    std::error_code ec;
                    if (!assets || !std::filesystem::is_regular_file(assets->getFullPath(*source), ec))
                    {
                        error += "Missing asset: " + *source;
                        return false;
                    }
                    const auto& index = assets->registry();
                    if (const auto* record = index.resolve(*source))
                    {
                        const auto& allowed = index.assetsOfType(spec.assetType);
                        if (!std::binary_search(allowed.begin(), allowed.end(), record->path))
                        {
                            error += std::string("Expected ") + spec.assetType + ": " + record->path;
                            return false;
                        }
                    }
                }
            }
            // Resource hooks stage replacements before publishing. Undo/redo use this same transaction.
            auto original = std::move(field);
            field = *source;
            if (!owner->applyResourceEdit(spec, error))
            {
                field = std::move(original);
                return false;
            }
            error.clear();
            return true;
        });
    }
} // namespace Piccolo
