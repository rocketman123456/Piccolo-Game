#include "editor/include/property_edit.h"

#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"

namespace Piccolo
{
    namespace
    {
        bool descend(const PropertyEdit::Step& step, std::string& type, void*& value)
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

            const auto field = meta.getFieldByName(step.field.c_str());
            if (!field.isValid())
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
            if (!field.isArrayType())
                return step.index == -1;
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
        void* value = object ? object->findComponent(component) : nullptr;
        if (!value)
        {
            error = "Cannot find the object or its " + component;
            return false;
        }
        auto type = component;
        for (const auto& step : path)
            if (!descend(step, type, value))
            {
                error = "Cannot resolve property in " + component + ": " + (step.field.empty() ? step.concrete : step.field);
                return false;
            }

        if (before.index() == after.index() && visit(type, value, [&](auto& field) {
                const auto* source = std::get_if<std::decay_t<decltype(field)>>(&(redo ? after : before));
                if (!source)
                    return false;
                field = *source;
                return true;
            }))
            return true;
        error = "Property type changed in " + component;
        return false;
    }
} // namespace Piccolo
