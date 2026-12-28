#include "runtime/function/framework/component/component_meta.h"
#include "runtime/engine.h"

#include <entt/core/hashed_string.hpp>
#include <entt/meta/factory.hpp>
#include <entt/meta/resolve.hpp>

#include <algorithm>
#include <string_view>

namespace Piccolo
{
    namespace
    {
        std::vector<const ComponentMeta*> tick_order;
    }

    const ComponentMeta* ComponentMeta::find(const std::string& name)
    {
        const auto type = entt::resolve(entt::hashed_string::value(name.data(), name.size()));
        if (!type)
            return nullptr;
        const ComponentMeta* meta = type.custom();
        return meta && name == meta->name ? meta : nullptr;
    }

    const std::vector<const ComponentMeta*>& ComponentMeta::registered() { return tick_order; }

    void ComponentMeta::schedule(const ComponentMeta* meta)
    {
        // The generator's traversal order may vary across platforms.
        auto before = [](const ComponentMeta* a, const ComponentMeta* b) {
            if (a->phase != b->phase)
                return a->phase < b->phase;
            return std::string_view(a->name) < b->name;
        };
        tick_order.insert(std::lower_bound(tick_order.begin(), tick_order.end(), meta, before), meta);
    }

    void ComponentMeta::tickAll(entt::registry& registry, float delta_time, bool editor)
    {
        for (const auto* meta : tick_order)
            if (!editor || g_editor_tick_component_types.count(meta->name))
                meta->tick(registry, delta_time);
    }

    void ComponentMeta::unregisterAll()
    {
        // Leave any unrelated EnTT registrations owned by the game intact.
        for (const auto* meta : tick_order)
            entt::meta_reset(entt::hashed_string::value(meta->name));
        tick_order.clear();
    }
} // namespace Piccolo
