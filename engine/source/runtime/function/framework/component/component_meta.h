#pragma once

#ifndef __REFLECTION_PARSER__
#include "runtime/function/framework/component/component.h"

#include <entt/entity/fwd.hpp>

namespace Piccolo
{
    // Owned by the EnTT meta type for the lifetime of the reflection registration.
    struct ComponentMeta
    {
        const char*    name;
        entt::id_type  type;
        ComponentPhase phase;
        bool           requires_transform;

        Component& (*emplace)(entt::registry&, entt::entity, const Json&);
        Component* (*get)(entt::registry&, entt::entity);
        void (*tick)(entt::registry&, float);
        Json (*normalize)(const Json&, bool validate); // Decode into fresh typed storage; never activate it.
        void (*remove)(entt::registry&, entt::entity);
        static const std::vector<const ComponentMeta*>& registered();

        static const ComponentMeta* find(const std::string& name);
        static void                 tickAll(entt::registry& registry, float delta_time, bool editor);

        template<typename T>
        static void registerType(const char* name);
        static void unregisterAll();

    private:
        static void schedule(const ComponentMeta* meta);
    };
} // namespace Piccolo
#endif
