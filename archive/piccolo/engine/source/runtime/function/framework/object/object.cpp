#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/object/prefab_patch.h"

#include "runtime/core/base/macro.h"
#include "runtime/core/meta/serializer/serializer.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/component_meta.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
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
        m_bindings.push_back({&meta, inherited, {}, inherited ? context : Json()});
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
        // Without overrides, bind directly in definition order. Otherwise defer binding until
        // the instance has had a chance to replace, patch or suppress each type.
        std::unordered_map<const ComponentMeta*, const Json*> sources;
        for (const auto& entry : components.array_items())
        {
            const auto* meta = ComponentMeta::find(entry["$typeName"].string_value());
            if (!meta || !entry["$context"].is_object())
                throw SerializationError("Invalid definition component in " + m_name);
            if (instance.m_instanced_components.empty())
            {
                if (meta->get(*registry, m_entity)) throw SerializationError("Duplicate definition component in " + m_name);
                bindComponent(*meta, entry["$context"], true);
            }
            else if (!sources.emplace(meta, &entry["$context"]).second)
                throw SerializationError("Duplicate definition component in " + m_name);
        }
        std::unordered_set<const ComponentMeta*> seen;
        for (const auto& entry : instance.m_instanced_components)
        {
            const auto& name = entry["$typeName"].string_value();
            const auto* meta = ComponentMeta::find(name);
            if (!meta || !seen.insert(meta).second)
                throw SerializationError("Unknown or duplicate instance component: " + name);
            const auto source = sources.find(meta);
            const Json base = source != sources.end() ? *source->second : Json();
            PrefabPatch::validateEntry(entry, name, !base.is_null());
            // A suppressed component needs a binding for save and undo, but no EnTT instance.
            if (PrefabPatch::removed(entry))
                m_bindings.push_back({meta, true, {}, base});
            else if (entry["$edit"].is_array())
            {
                const auto initial = meta->normalize(base, false);
                meta->emplace(*registry, m_entity, PrefabPatch::apply(initial, entry["$edit"]));
                m_bindings.push_back({meta, true, initial, base});
            }
            else
            {
                bindComponent(*meta, entry["$context"], false);
                m_bindings.back().source = base;
            }
        }
        if (!sources.empty())
            for (const auto& entry : components.array_items())
            {
                const auto* meta = ComponentMeta::find(entry["$typeName"].string_value());
                if (!seen.count(meta)) bindComponent(*meta, entry["$context"], true);
            }

        if (!registry->all_of<TransformComponent>(m_entity))
        {
            for (const auto& binding : m_bindings)
                if (binding.meta->requires_transform && binding.meta->get(*registry, m_entity))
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
            if (!component) continue; // Suppressed definition component.
            if (materials && binding.meta->type == entt::type_hash<MeshComponent>::value())
                static_cast<MeshComponent*>(component)->bindMeshes(weak_from_this(), materials);
            else if (component != transform)
                component->postLoadResource(weak_from_this());
            // An explicit patch already has its unmodified baseline. For plain inheritance,
            // capture post-load defaults so initialization alone never produces an edit.
            if (binding.inherited && binding.initial.is_null())
                binding.initial = Reflection::TypeMeta::writeByName(binding.meta->name, dynamic_cast<void*>(component));
        }
    }

    void GObject::refreshInheritedAnimation(const AnimationComponentRes& resource)
    {
        for (auto& binding : m_bindings)
        {
            if (!binding.inherited || binding.meta->type!=entt::type_hash<AnimationComponent>::value()) continue;
            auto* component=tryGetComponent(AnimationComponent);
            if (!component || binding.initial!=Reflection::TypeMeta::writeByName(binding.meta->name,component)) return;
            std::string error;
            if (!resource.state_machine.validate(resource.blend_state.clip_count, error)) return;
            if (component->setBlend(resource.blend_state, resource.locomotion, error))
            {
                if (!(component->resource().state_machine == resource.state_machine))
                    component->setMachine(resource.state_machine, error);
                component->setStartPosition(resource.frame_position);
                binding.source = binding.initial = Reflection::TypeMeta::writeByName(binding.meta->name, component);
            }
            return;
        }
    }

    void GObject::save(ObjectInstanceRes& output) const
    {
        output.m_name       = m_name;
        output.m_definition = m_definition_url;
        output.m_instanced_components.clear();
        const auto registry = m_registry.lock();
        if (!registry || !registry->valid(m_entity)) return;
        for (const auto& binding : m_bindings)
        {
            auto entry = overrideOf(binding, *registry);
            if (!entry.is_null()) output.m_instanced_components.push_back(std::move(entry));
        }
    }

    Json GObject::overrideOf(const Binding& binding, entt::registry& registry) const
    {
        auto* component = binding.meta->get(registry, m_entity);
        if (!component)
            return Json::object {{"$typeName", binding.meta->name}, {"$remove", true}};
        auto context = Reflection::TypeMeta::writeByName(binding.meta->name, dynamic_cast<void*>(component));
        if (binding.inherited && binding.initial == context) return {};
        const char* error = !component->validateResource() ? component->resourceConstraint() :
                            !finiteNumbers(context) ? "Non-finite number" : nullptr;
        if (error) throw SerializationError(m_name + " / " + binding.meta->name + ": " + error);
        if (!binding.inherited)
            return Json::object {{"$typeName", binding.meta->name}, {"$context", std::move(context)}};
        Json::array path, edits;
        PrefabPatch::differences(binding.initial, context, path, edits);
        return Json::object {{"$typeName", binding.meta->name}, {"$edit", std::move(edits)}};
    }

    bool GObject::definitionHas(const std::string& type) const
    {
        for (const auto& binding : m_bindings)
            if (type == binding.meta->name) return !binding.source.is_null();
        return false;
    }

    Json GObject::componentOverride(const std::string& type) const
    {
        auto registry = m_registry.lock();
        if (registry && registry->valid(m_entity))
            for (const auto& binding : m_bindings)
                if (type == binding.meta->name) return overrideOf(binding, *registry);
        return {};
    }
} // namespace Piccolo
