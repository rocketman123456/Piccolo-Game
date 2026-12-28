#pragma once

#include "runtime/function/framework/component/component.h"
#include "runtime/function/framework/object/object_id_allocator.h"
#include "runtime/resource/res_type/common/object.h"

#ifndef __REFLECTION_PARSER__
#include <entt/entity/registry.hpp>

namespace Piccolo
{
    struct ComponentMeta;
    struct LevelMaterials;
    class AnimationComponentRes;

    // An entity handle for scripts, the inspector and serialized object metadata.
    // Component data belongs exclusively to the level's registry.
    class GObject : public std::enable_shared_from_this<GObject>
    {
    public:
        GObject(const std::shared_ptr<entt::registry>& registry, entt::entity entity) :
            m_registry(registry), m_entity(entity)
        {}

        entt::entity       entity() const { return m_entity; }
        GObjectID          getID() const { return entt::to_integral(m_entity); }
        const std::string& getName() const { return m_name; }
        const std::string& getDefinition() const { return m_definition_url; }
        void refreshInheritedAnimation(const AnimationComponentRes& resource);

        void       save(ObjectInstanceRes& output) const;
        // Instance entry, or null for unmodified inheritance / absence.
        Json componentOverride(const std::string& type) const;
        bool definitionHas(const std::string& type) const;
        Component* findComponent(const std::string& type) const;
        bool       hasComponent(const std::string& type) const { return findComponent(type) != nullptr; }
        std::vector<Reflection::ReflectionPtr<Component>> getComponents() const;

        template<typename T>
        T* tryGetComponent()
        {
            auto registry = m_registry.lock();
            return registry && registry->valid(m_entity) ? registry->try_get<T>(m_entity) : nullptr;
        }

        template<typename T>
        const T* tryGetComponentConst() const
        {
            auto registry = m_registry.lock();
            return registry && registry->valid(m_entity) ? registry->try_get<T>(m_entity) : nullptr;
        }

#define tryGetComponent(COMPONENT_TYPE) tryGetComponent<COMPONENT_TYPE>()
#define tryGetComponentConst(COMPONENT_TYPE) tryGetComponentConst<COMPONENT_TYPE>()

    private:
        friend class Level;
        friend class LuaComponent;
        template<typename T>
        void setScriptField(T& field, T value);
        static void restoreScriptEdits(entt::registry& registry);
        bool prepareComponents(const ObjectInstanceRes& instance, const Json& definition);
        void bindComponent(const ComponentMeta& meta, const Json& context, bool inherited);
        void activateComponents(LevelMaterials* materials = nullptr);

        struct Binding
        {
            const ComponentMeta* meta;
            bool                 inherited;
            Json                 initial;
            Json                 source; // Definition context, including for suppressed or wholly replaced components.
        };
        Json overrideOf(const Binding& binding, entt::registry& registry) const;
        std::weak_ptr<entt::registry> m_registry;
        entt::entity                  m_entity;
        std::string                   m_name;
        std::string                   m_definition_url;
        std::vector<Binding>          m_bindings; // Source order, independent of iteration order in component pools.
    };
} // namespace Piccolo
#endif
