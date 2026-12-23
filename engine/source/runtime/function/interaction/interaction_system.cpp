#include "runtime/function/interaction/interaction_system.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include <limits>

namespace Piccolo
{
    void InteractionSystem::add(const ProximityRes& config, std::shared_ptr<GObject> target)
    {
        Trigger trigger {config, target, nullptr};
        if (target)
        {
            auto* door = target->tryGetComponent(DoorComponent);
            if (!door)
            {
                trigger.legacy_door = std::make_unique<DoorComponent>();
                door = trigger.legacy_door.get();
                door->postLoadResource(target);
            }
            door->bind(target->tryGetComponent(TransformComponent)->getPosition());
        }
        m_triggers.push_back(std::move(trigger));
    }

    void InteractionSystem::resetDoors()
    {
        for (auto& trigger : m_triggers)
        {
            if (auto target = trigger.target.lock())
            {
                auto* door = trigger.legacy_door ? trigger.legacy_door.get() : target->tryGetComponent(DoorComponent);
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

    void InteractionSystem::tick(const Vector3& player, bool pressed, float dt)
    {
        Trigger* nearest = nullptr;
        float best = std::numeric_limits<float>::max();
        for (auto& trigger : m_triggers)
        {
            const auto& config = trigger.config;
            if (!config.m_target.empty() && trigger.target.expired())
                continue;
            const float distance = (player - config.m_center).squaredLength();
            if (distance < best && distance <= config.m_radius * config.m_radius)
            {
                nearest = &trigger;
                best = distance;
            }
        }
        for (auto& trigger : m_triggers)
        {
            const auto& config = trigger.config;
            const bool focused = &trigger == nearest;
            if (config.m_target.empty())
            {
                if (focused)
                {
                    m_prompt = config.m_prompt;
                    if (pressed)
                        m_events.push_back({InteractionEvent::Kind::Inspect, config.m_prompt});
                }
                continue;
            }
            auto target = trigger.target.lock();
            if (!target)
                continue;
            auto* door = trigger.legacy_door ? trigger.legacy_door.get() : target->tryGetComponent(DoorComponent);
            auto* transform = target->tryGetComponent(TransformComponent);
            if (!door || !transform)
                continue;
            if (door->update(config, *transform, player, pressed && focused, dt))
                m_events.push_back({door->open() ? InteractionEvent::Kind::Opening : InteractionEvent::Kind::Closing,
                                    config.m_target});
            if (focused)
                m_prompt = door->blocked() ? config.m_blocked_prompt :
                           "[E]  " + (door->open() ? config.m_reverse_prompt : config.m_prompt);
        }
    }
}
