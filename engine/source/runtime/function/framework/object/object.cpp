#include "runtime/function/framework/object/object.h"

#include "runtime/engine.h"

#include "runtime/core/meta/reflection/reflection.h"

#include "runtime/resource/asset_manager/asset_manager.h"

#include "runtime/function/framework/component/component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/global/global_context.h"

#include <cassert>
#include <algorithm>
#include <unordered_set>

#include "_generated/serializer/all_serializer.h"

namespace Piccolo
{
    bool shouldComponentTick(std::string component_type_name)
    {
        if (g_is_editor_mode)
        {
            return g_editor_tick_component_types.find(component_type_name) != g_editor_tick_component_types.end();
        }
        else
        {
            return true;
        }
    }

    GObject::~GObject()
    {
        for (auto& component : m_components)
        {
            PICCOLO_REFLECTION_DELETE(component);
        }
        m_components.clear();
    }

    void GObject::tick(float delta_time)
    {
        for (auto i : m_tick_order)
        {
            auto& component = m_components[i];
            if (shouldComponentTick(component.getTypeName()))
            {
                component->tick(delta_time);
            }
        }
    }

    bool GObject::hasComponent(const std::string& compenent_type_name) const
    {
        for (const auto& component : m_components)
        {
            if (component.getTypeName() == compenent_type_name)
                return true;
        }

        return false;
    }

    bool GObject::load(const ObjectInstanceRes& object_instance_res)
    {
        // clear old components
        m_components.clear();

        setName(object_instance_res.m_name);

        // load object instanced components
        m_components = object_instance_res.m_instanced_components;
        for (auto component : m_components)
        {
            if (component)
            {
                component->postLoadResource(weak_from_this());
            }
        }

        // load object definition components
        m_definition_url = object_instance_res.m_definition;

        ObjectDefinitionRes definition_res;

        const bool is_loaded_success = g_runtime_global_context.m_asset_manager->loadAsset(m_definition_url, definition_res);
        if (!is_loaded_success)
            return false;

        for (auto loaded_component : definition_res.m_components)
        {
            const std::string type_name = loaded_component.getTypeName();
            // don't create component if it has been instanced
            if (hasComponent(type_name))
                continue;

            loaded_component->postLoadResource(weak_from_this());

            m_components.push_back(loaded_component);
        }

        // Keep definition references live when saving unchanged inherited components.
        m_inherited_defaults.clear();
        if (g_is_editor_mode)
        {
            m_inherited_defaults.resize(m_components.size());
            for (size_t i = object_instance_res.m_instanced_components.size(); i < m_components.size(); ++i)
                m_inherited_defaults[i] = Serializer::write(m_components[i]).dump();
        }

        // Commit transforms, resolve locomotion, sample the pose, then submit meshes.
        // Keep the original vector order for serialization and editor inspection.
        m_tick_order.clear();
        for (size_t i = 0; i < m_components.size(); ++i)
            m_tick_order.push_back(i);
        auto phase = [this](size_t i) {
            const auto& type = m_components[i].getTypeName();
            if (type == "TransformComponent") return 0;
            if (type == "MotorComponent") return 1;
            if (type == "AnimationComponent") return 3;
            if (type == "MeshComponent") return 4;
            return 2;
        };
        std::stable_sort(m_tick_order.begin(), m_tick_order.end(), [&](auto a, auto b) { return phase(a) < phase(b); });
        return true;
    }

    void GObject::save(ObjectInstanceRes& out_object_instance_res)
    {
        out_object_instance_res.m_name       = m_name;
        out_object_instance_res.m_definition = m_definition_url;

        auto& overrides = out_object_instance_res.m_instanced_components;
        overrides.clear();
        for (size_t i = 0; i < m_components.size(); ++i)
        {
            if (i < m_inherited_defaults.size() && !m_inherited_defaults[i].empty() &&
                Serializer::write(m_components[i]).dump() == m_inherited_defaults[i])
                continue;
            overrides.push_back(m_components[i]);
        }
    }

} // namespace Piccolo