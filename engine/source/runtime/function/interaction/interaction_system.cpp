#include "runtime/function/interaction/interaction_system.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include <algorithm>
#include <limits>

namespace Piccolo
{
    void InteractionSystem::add(const ProximityRes& config, std::shared_ptr<GObject> target)
    {
        const size_t index = m_triggers.size();
        m_triggers.push_back({config, target});
        if (!target)
            return;
        auto* door      = target->tryGetComponent(DoorComponent);
        auto* transform = target->tryGetComponent(TransformComponent);
        if (!door || !transform)
            return;
        for (auto& binding : m_doors)
        {
            if (m_triggers[binding.driver].target.lock() == target)
            {
                binding.triggers.push_back(index);
                return;
            }
        }
        m_doors.push_back({{index}, index});
        door->bind(transform->getPosition());
    }

    bool InteractionSystem::references(const std::shared_ptr<GObject>& object) const
    {
        return std::any_of(m_triggers.begin(), m_triggers.end(), [&](const Trigger& trigger) {
            return trigger.target.lock() == object;
        });
    }

    void InteractionSystem::resetDoors()
    {
        for (auto& binding : m_doors)
        {
            binding.driver = binding.triggers.front();
            if (auto target = m_triggers[binding.driver].target.lock())
            {
                auto* door      = target->tryGetComponent(DoorComponent);
                auto* transform = target->tryGetComponent(TransformComponent);
                if (door && transform)
                    door->bind(transform->getTransform().m_position);
            }
        }
    }

    void InteractionSystem::save(LevelRes& res) const
    {
        for (const auto& trigger : m_triggers)
            res.m_triggers.push_back(trigger.config);
    }

    bool InteractionSystem::Trigger::active(bool alternate, const std::shared_ptr<GObject>& object) const
    {
        if (config.m_alternate_only && !alternate)
            return false;
        if (config.m_target.empty())
            return true;
        if (!object)
            return false;
        const auto* layer = object->tryGetComponent(WorldLayerComponent);
        if (layer && layer->m_alternate != alternate)
            return false;
        if (object->tryGetComponent(DoorComponent))
            return true;
        const auto* script = object->tryGetComponent(LuaComponent);
        return script && script->hasInteraction();
    }

    bool InteractionSystem::isActive(size_t index, bool alternate) const
    {
        const auto& trigger = m_triggers.at(index);
        return trigger.active(alternate, trigger.target.lock());
    }

    void InteractionSystem::tick(const Vector3& player, bool pressed, float dt, bool alternate)
    {
        Trigger* nearest = nullptr;
        float    best    = std::numeric_limits<float>::max();
        for (auto& trigger : m_triggers)
        {
            const auto& config   = trigger.config;
            const float distance = (player - config.m_center).squaredLength();
            if (distance < best && distance <= config.m_radius * config.m_radius &&
                trigger.active(alternate, trigger.target.lock()))
            {
                nearest = &trigger;
                best    = distance;
            }
        }
        const auto prompt = [alternate](const ProximityRes& config) -> const std::string& {
            return alternate && !config.m_alternate_prompt.empty() ? config.m_alternate_prompt : config.m_prompt;
        };
        if (nearest)
        {
            const auto& config = nearest->config;
            if (config.m_target.empty())
            {
                m_prompt = prompt(config);
                if (pressed)
                    m_events.push_back({InteractionEvent::Kind::Inspect, m_prompt, config.m_id});
            }
            else if (auto target = nearest->target.lock(); target && !target->tryGetComponent(DoorComponent))
            {
                m_prompt = "[E]  " + prompt(config);
                if (auto* script = target->tryGetComponent(LuaComponent); pressed && script)
                {
                    script->interact(config.m_id, false);
                    m_events.push_back({InteractionEvent::Kind::Inspect, config.m_target, config.m_id});
                }
            }
        }

        for (auto& binding : m_doors)
        {
            const auto target = m_triggers[binding.driver].target.lock();
            if (!target)
                continue;
            // All active sides guard the doorway. Keep the opening side's travel
            // and timing even when the player closes the door from the other side.
            bool   occupied = false;
            size_t focus    = m_triggers.size();
            bool   active   = false;
            for (size_t index : binding.triggers)
            {
                const auto& trigger = m_triggers[index];
                if (!trigger.active(alternate, target))
                    continue;
                active = true;
                if (&trigger == nearest)
                    focus = index;
                occupied = occupied || DoorComponent::occupied(trigger.config, player);
            }
            if (!active)
                continue;
            auto* door      = target->tryGetComponent(DoorComponent);
            auto* transform = target->tryGetComponent(TransformComponent);
            if (!door || !transform)
                continue;
            const bool focused = focus != m_triggers.size();
            bool activate = pressed && focused;
            if (activate)
            {
                if (auto* script = target->tryGetComponent(LuaComponent); script && script->hasInteraction())
                    activate = script->interact(nearest->config.m_id, door->open()) != door->open();
                if (activate && !door->open())
                    binding.driver = focus;
            }
            const auto& motion = m_triggers[binding.driver].config;
            if (door->update(motion, *transform, occupied, activate, dt))
            {
                const auto& source = activate ? nearest->config : motion;
                m_events.push_back({door->open() ? InteractionEvent::Kind::Opening : InteractionEvent::Kind::Closing,
                                    source.m_target,
                                    source.m_id});
            }
            if (focused)
            {
                const auto& config = nearest->config;
                m_prompt = door->blocked() ? config.m_blocked_prompt :
                                             "[E]  " + (door->open() ? config.m_reverse_prompt : prompt(config));
            }
        }
    }
} // namespace Piccolo
