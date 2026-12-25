#pragma once

#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/function/framework/component/component_meta.h"

#include <entt/core/hashed_string.hpp>
#include <entt/entity/registry.hpp>
#include <entt/meta/factory.hpp>
#include <entt/meta/resolve.hpp>

namespace Piccolo
{
    class TransformComponent;
    // Called by the generated reflection wrappers, including wrappers for non-component resources.
    template<typename T>
    void ComponentMeta::registerType(const char* name)
    {
        if constexpr (std::is_base_of_v<Component, T> && !std::is_same_v<Component, T>)
        {
            ComponentMeta meta {
                name,
                entt::type_hash<T>::value(),
                T::phase,
                T::requires_transform,
                [](entt::registry& registry, entt::entity entity, const Json& context) -> Component& {
                    auto& component = registry.emplace<T>(entity);
                    try
                    {
                        Serializer::read(context, component);
                        if (!component.validateResource())
                            throw SerializationError(component.resourceConstraint());
                        if constexpr (std::is_same_v<T, TransformComponent>)
                            component.bindSchedule(registry, entity);
                    }
                    catch (...)
                    {
                        registry.remove<T>(entity);
                        throw;
                    }
                    return component;
                },
                [](entt::registry& registry, entt::entity entity) -> Component* { return registry.try_get<T>(entity); },
                [](entt::registry& registry, float dt) {
                    // Transforms have a separate work list. Types inheriting the base no-op tick
                    // need no registry traversal at all.
                    if constexpr (std::is_same_v<T, TransformComponent>)
                        T::tickScheduled(registry, dt);
                    else if constexpr (!std::is_same_v<decltype(&T::tick), decltype(&Component::tick)>)
                        registry.view<T>().each([dt](T& component) { component.tick(dt); });
                },
                [](const Json& context, bool validate) -> Json {
                    T candidate {};
                    Serializer::read(context, candidate);
                    if (validate && !candidate.validateResource()) throw SerializationError(candidate.resourceConstraint());
                    return Serializer::write(candidate);
                },
                [](entt::registry& registry, entt::entity entity) { registry.remove<T>(entity); }};
            entt::meta_factory<T>()
                .type(entt::hashed_string::value(name))
                .template base<Component>()
                .template custom<ComponentMeta>(meta);
            schedule(entt::resolve<T>().custom());
        }
    }
} // namespace Piccolo
