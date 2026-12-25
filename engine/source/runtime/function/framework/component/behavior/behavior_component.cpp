#include "runtime/function/framework/component/behavior/behavior_component.h"

#include "runtime/core/base/macro.h"
#include "runtime/engine.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/world/world_manager.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace Piccolo
{
    bool BehaviourComponent::validateResource() const
    {
        m_error = BehaviorRegistry::instance().validate(m_rules);
        return m_error.empty();
    }

    void BehaviourComponent::enqueue(BehaviorEvent event) { m_pending.push_back(std::move(event)); }

    bool BehaviourComponent::advance(Run& run, Level& level, GObject& owner, double dt)
    {
        const auto& actions = m_active_rules[run.rule]["actions"].array_items();
        for (;;)
        {
            if (run.wait > dt)
            {
                run.wait -= dt;
                return true;
            }
            dt -= run.wait;
            run.wait = 0;
            if (run.next == actions.size())
                return false;
            const auto& step = actions[run.next++];
            const auto& type = step["type"].string_value();
            if (type == "wait")
                run.wait = step["seconds"].number_value();
            else if (!BehaviorRegistry::instance().action(type)->run(step, {level, owner, run.event}, m_flags))
            {
                LOG_WARN("Behavior action '{}' failed on '{}'", type, owner.getName());
                return false;
            }
        }
    }

    void BehaviourComponent::dispatch(const BehaviorEvent& event, Level& level, GObject& owner)
    {
        const auto& rules = m_active_rules.array_items();
        const auto& registry = BehaviorRegistry::instance();
        for (size_t i = 0; i < rules.size(); ++i)
        {
            const auto& rule = rules[i];
            if (!event.matches(rule["on"]) ||
                std::any_of(m_runs.begin(), m_runs.end(), [i](const Run& run) { return run.rule == i; }))
                continue;
            const auto& when = rule["when"].array_items();
            if (!std::all_of(when.begin(), when.end(), [&](const Json& step) {
                return registry.condition(step["type"].string_value())->run(step, {level, owner, event}, m_flags);
            }))
                continue;
            Run run {i, 0, event};
            if (advance(run, level, owner, 0))
                m_runs.push_back(std::move(run));
        }
    }

    void BehaviourComponent::tick(float dt)
    {
        if (g_is_editor_mode)
            return;
        const auto& world = g_runtime_global_context.m_world_manager;
        const auto level = world ? world->getCurrentActiveLevel().lock() : nullptr;
        const auto owner = m_parent_object.lock();
        if (!level || !owner || level->getGObjectByID(owner->getID()).lock() != owner)
            return;
        const auto session = level->interactions().session();
        if (m_session != session)
        {
            if (m_session != 0)
                m_pending.clear();
            m_session = session;
            m_flags.clear();
            m_runs.clear();
        }
        if (m_active_rules != m_rules)
        {
            m_runs.clear();
            m_flags.clear();
            if (!validateResource())
                return;
            m_active_rules = m_rules;
        }
        if (m_active_rules.array_items().empty())
        {
            m_pending.clear();
            return;
        }
        // Extensions may enqueue more events while executing; save those for the next tick.
        auto pending = std::exchange(m_pending, {});
        const double elapsed = std::isfinite(dt) && dt > 0 ? dt : 0;
        m_runs.erase(std::remove_if(m_runs.begin(), m_runs.end(), [&](Run& run) {
            return !advance(run, *level, *owner, elapsed);
        }), m_runs.end());
        for (const auto& event : level->getInteractionEvents())
        {
            using Kind = InteractionEvent::Kind;
            dispatch({event.kind == Kind::Opening ? "opening" : event.kind == Kind::Closing ? "closing" : "inspect",
                      event.id, event.target}, *level, *owner);
        }
        for (const auto& event : pending)
            dispatch(event, *level, *owner);
    }
}
