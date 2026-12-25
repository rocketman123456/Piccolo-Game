#pragma once
#include "runtime/core/meta/reflection/reflection.h"

namespace Piccolo
{
    class GObject;
    enum class ComponentPhase
    {
        Transform,
        Movement,
        Gameplay,
        Animation,
        Render
    };

    REFLECTION_TYPE(Component)
    CLASS(Component, WhiteListFields)
    {
        REFLECTION_BODY(Component)
    protected:
        std::weak_ptr<GObject> m_parent_object;
        bool                   m_is_dirty {false};
        bool                   m_is_scale_dirty {false};

    public:
        // Resource-owning components and borrowed reflection references cannot move on swap-and-pop.
        static constexpr bool           in_place_delete    = true;
        static constexpr bool           requires_transform = false;
        static constexpr ComponentPhase phase              = ComponentPhase::Gameplay;

        Component()                            = default;
        Component(const Component&)            = delete;
        Component& operator=(const Component&) = delete;
        virtual ~Component()                   = default;

        // The same constraints apply to decoded resources and edited instance overrides.
        virtual bool validateResource() const { return true; }
        virtual const char* resourceConstraint() const { return "Invalid resource"; }
        virtual void postLoadResource(std::weak_ptr<GObject> parent_object) { m_parent_object = parent_object; }

        // Called on the candidate value. A rejected edit must leave live resources untouched.
        virtual bool applyResourceEdit(const Reflection::FieldDescriptor&, std::string& error)
        {
            if (validateResource())
                return true;
            error += resourceConstraint();
            return false;
        }

        virtual void tick(float) {}

        bool isDirty() const { return m_is_dirty; }

        void setDirtyFlag(bool is_dirty) { m_is_dirty = is_dirty; }
    };

} // namespace Piccolo
