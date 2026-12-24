#include "runtime/function/framework/object/object.h"

#include "runtime/core/base/macro.h"
#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Piccolo
{
    namespace
    {
        // Script paths can only reach scalar fields, never container elements. Component
        // storage is in-place and the undo list dies with its entity, even on deletion.
        template<typename T>
        struct ScriptEdits
        {
            std::vector<std::pair<T*, T>> originals;
        };

        template<typename T>
        void restoreFields(entt::registry& registry)
        {
            registry.view<ScriptEdits<T>>().each([](ScriptEdits<T>& edits) {
                for (auto [field, original] : edits.originals)
                    *field = original;
            });
            registry.clear<ScriptEdits<T>>();
        }

        bool finiteNumbers(const Json& value)
        {
            if (value.is_number())
                return std::isfinite(value.number_value());
            if (value.is_array())
                return std::all_of(value.array_items().begin(), value.array_items().end(), finiteNumbers);
            for (const auto& [key, child] : value.object_items())
                if (!finiteNumbers(child))
                    return false;
            return true;
        }
    } // namespace

    template<typename T>
    void GObject::setScriptField(T& field, T value)
    {
        if (field == value)
            return;
        if (!g_is_editor_mode)
        {
            auto& edits = m_registry.lock()->get_or_emplace<ScriptEdits<T>>(m_entity).originals;
            if (std::none_of(edits.begin(), edits.end(), [&](const auto& entry) { return entry.first == &field; }))
                edits.emplace_back(&field, field);
        }
        field = value;
    }

    template void GObject::setScriptField(float&, float);
    template void GObject::setScriptField(bool&, bool);

    void GObject::restoreScriptEdits(entt::registry& registry)
    {
        restoreFields<float>(registry);
        restoreFields<bool>(registry);
    }

    Component* GObject::findComponent(const std::string& type) const
    {
        auto        registry = m_registry.lock();
        const auto* meta     = ComponentMeta::find(type);
        return meta && registry && registry->valid(m_entity) ? meta->get(*registry, m_entity) : nullptr;
    }

    std::vector<Reflection::ReflectionPtr<Component>> GObject::getComponents() const
    {
        std::vector<Reflection::ReflectionPtr<Component>> result;
        auto                                              registry = m_registry.lock();
        if (registry && registry->valid(m_entity))
        {
            result.reserve(m_bindings.size());
            for (const auto& binding : m_bindings)
                if (auto* component = binding.meta->get(*registry, m_entity))
                    result.emplace_back(binding.meta->name, component);
        }
        return result;
    }

    void GObject::bindComponent(const ComponentMeta& meta, const Json& context, bool inherited)
    {
        auto registry = m_registry.lock();
        meta.emplace(*registry, m_entity, context);
        m_bindings.push_back({&meta, inherited, {}});
    }

    bool GObject::prepareComponents(const ObjectInstanceRes& instance, const Json& definition)
    {
        const auto& components = definition["components"];
        if (!components.is_array())
            return false;
        m_name           = instance.m_name;
        m_definition_url = instance.m_definition;
        m_bindings.reserve(std::max(instance.m_instanced_components.size(), components.array_items().size()));

        auto registry = m_registry.lock();
        auto import   = [&](const Json::array& entries, bool inherited) {
            std::unordered_set<entt::id_type> seen;
            for (const auto& entry : entries)
            {
                const auto& name = entry["$typeName"].string_value();
                const auto* meta = ComponentMeta::find(name);
                if (!meta || !entry["$context"].is_object() || !seen.insert(meta->type).second)
                {
                    LOG_ERROR("Invalid or duplicate component '{}' in {}", name, m_name);
                    return false;
                }
                // Instance overrides take precedence. Never construct shadowed components.
                if (inherited && meta->get(*registry, m_entity))
                    continue;
                bindComponent(*meta, entry["$context"], inherited);
            }
            return true;
        };
        if (!import(instance.m_instanced_components, false) || !import(components.array_items(), true))
            return false;

        if (!registry->all_of<TransformComponent>(m_entity))
        {
            for (const auto& binding : m_bindings)
                if (binding.meta->requires_transform)
                {
                    LOG_ERROR("{} requires a TransformComponent in {}", binding.meta->name, m_name);
                    return false;
                }
        }
        return true;
    }

    void GObject::activateComponents(LevelMaterials* materials)
    {
        auto  registry  = m_registry.lock();
        auto* transform = registry->try_get<TransformComponent>(m_entity);
        if (transform)
            transform->postLoadResource(weak_from_this());

        for (auto& binding : m_bindings)
        {
            auto* component = binding.meta->get(*registry, m_entity);
            if (materials && binding.meta->type == entt::type_hash<MeshComponent>::value())
                static_cast<MeshComponent*>(component)->bindMeshes(weak_from_this(), materials);
            else if (component != transform)
                component->postLoadResource(weak_from_this());
            if (binding.inherited)
                binding.initial = Reflection::TypeMeta::writeByName(binding.meta->name, component);
        }
    }

    void GObject::save(ObjectInstanceRes& output) const
    {
        output.m_name       = m_name;
        output.m_definition = m_definition_url;
        output.m_instanced_components.clear();
        auto registry = m_registry.lock();
        if (!registry || !registry->valid(m_entity))
            return;
        for (const auto& binding : m_bindings)
        {
            auto* component = binding.meta->get(*registry, m_entity);
            if (!component)
                continue;
            const auto context = Reflection::TypeMeta::writeByName(binding.meta->name, component);
            if (binding.inherited && binding.initial == context)
                continue;
            const char* error = !component->validateResource() ? component->resourceConstraint() :
                                !finiteNumbers(context) ? "Non-finite number" : nullptr;
            if (error)
                throw SerializationError(m_name + " / " + binding.meta->name + ": " + error);
            output.m_instanced_components.emplace_back(
                Json::object {{"$typeName", binding.meta->name}, {"$context", context}});
        }
    }
} // namespace Piccolo
