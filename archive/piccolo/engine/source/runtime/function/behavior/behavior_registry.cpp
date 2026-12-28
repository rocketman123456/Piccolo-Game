#include "runtime/function/behavior/behavior_registry.h"

#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include <cmath>
#include <utility>

namespace Piccolo
{
    namespace
    {
        bool named(const Json& value) { return value.is_string() && !value.string_value().empty(); }
        bool has(const Json& node, const char* key) { return node.object_items().count(key) != 0; }
    }

    bool BehaviorEvent::matches(const Json& selector) const
    {
        return selector["event"].string_value() == name &&
               (!selector["id"].is_string() || selector["id"].string_value() == id) &&
               (!selector["target"].is_string() || selector["target"].string_value() == target);
    }

    bool matchesFlag(const Json& condition, const Json::object& flags)
    {
        const auto it = flags.find(condition["name"].string_value());
        return (it == flags.end() ? Json(false) : it->second) == condition["equals"];
    }

    bool matchesLayer(const Json& condition, bool alternate)
    {
        return alternate == condition["alternate"].bool_value();
    }

    Json BehaviorRegistry::presets() const
    {
        const auto options = [](const auto& registry) {
            Json::object result;
            for (const auto& [name, entry] : registry)
            {
                auto item = entry.defaults;
                item["type"] = name;
                result.emplace(name, std::move(item));
            }
            return result;
        };
        auto actions = options(m_actions);
        actions["wait"] = Json::object {{"type", "wait"}, {"seconds", .5}};
        return Json::object {{"when", options(m_conditions)}, {"actions", std::move(actions)}};
    }

    BehaviorRegistry::BehaviorRegistry()
    {
        registerCondition("flag", [](const Json& p, const BehaviorContext&, const Json::object& flags) {
            return matchesFlag(p, flags);
        }, [](const Json& p) { return named(p["name"]) && has(p, "equals") ? "" : "expected name and equals"; },
           {{"name", "enabled"}, {"equals", true}});
        registerCondition("layer", [](const Json& p, const BehaviorContext& c, const Json::object&) {
            return matchesLayer(p, c.level.isAlternateLayer());
        }, [](const Json& p) { return p["alternate"].is_bool() ? "" : "expected boolean alternate"; }, {{"alternate", false}});
        registerAction("set_flag", [](const Json& p, const BehaviorContext&, Json::object& flags) {
            flags.insert_or_assign(p["name"].string_value(), p["value"]);
            return true;
        }, [](const Json& p) { return named(p["name"]) && has(p, "value") ? "" : "expected name and value"; },
           {{"name", "enabled"}, {"value", true}});
        registerAction("set_layer", [](const Json& p, const BehaviorContext& c, Json::object&) {
            c.level.setAlternateLayer(p["alternate"].bool_value());
            return true;
        }, [](const Json& p) { return p["alternate"].is_bool() ? "" : "expected boolean alternate"; }, {{"alternate", true}});
        registerAction("set_animation_parameter", [](const Json& p, const BehaviorContext& c, Json::object&) {
            auto* player = c.self.tryGetComponent(AnimationComponent);
            return player && player->setParameter(p["name"].string_value(), float(p["value"].number_value()));
        }, [](const Json& p) {
            return named(p["name"]) && p["value"].is_number() && std::isfinite(float(p["value"].number_value())) ?
                       "" : "expected parameter name and finite numeric value";
        }, {{"name", "active"}, {"value", 1}});
        registerAction("play_clip", [](const Json& p, const BehaviorContext& c, Json::object&) {
            auto* source = c.self.tryGetComponent(AudioSourceComponent);
            return source && source->playClip(p["clip"].string_value());
        }, [](const Json& p) { return named(p["clip"]) ? "" : "expected clip URL"; }, {{"clip", ""}});
    }

    BehaviorRegistry& BehaviorRegistry::instance()
    {
        static BehaviorRegistry registry;
        return registry;
    }

    bool BehaviorRegistry::registerAction(std::string type, Action run, Validator validate, Json::object defaults)
    {
        return !type.empty() && type != "wait" && run &&
               m_actions.emplace(std::move(type), Entry<Action>{std::move(run), std::move(validate), std::move(defaults)}).second;
    }

    bool BehaviorRegistry::registerCondition(std::string type, Condition run, Validator validate, Json::object defaults)
    {
        return !type.empty() && run &&
               m_conditions.emplace(std::move(type), Entry<Condition>{std::move(run), std::move(validate), std::move(defaults)}).second;
    }

    const BehaviorRegistry::Entry<BehaviorRegistry::Action>* BehaviorRegistry::action(const std::string& type) const
    {
        const auto found = m_actions.find(type);
        return found == m_actions.end() ? nullptr : &found->second;
    }

    const BehaviorRegistry::Entry<BehaviorRegistry::Condition>* BehaviorRegistry::condition(const std::string& type) const
    {
        const auto found = m_conditions.find(type);
        return found == m_conditions.end() ? nullptr : &found->second;
    }

    std::string BehaviorRegistry::validate(const Json& rules) const
    {
        if (!rules.is_array())
            return "rules: expected an array";
        for (size_t i = 0; i < rules.array_items().size(); ++i)
        {
            const auto& rule = rules[i];
            const auto path = "rules[" + std::to_string(i) + "]";
            const auto& on = rule["on"];
            if (!rule.is_object() || !on.is_object() || !named(on["event"]) ||
                (has(on, "id") && !on["id"].is_string()) || (has(on, "target") && !on["target"].is_string()))
                return path + ".on: expected event name and optional string id and target";
            if (has(rule, "when") && !rule["when"].is_array())
                return path + ".when: expected an array";
            if (!rule["actions"].is_array() || rule["actions"].array_items().empty())
                return path + ".actions: expected a nonempty array";
            for (bool actions : {false, true})
            {
                const char* key = actions ? "actions" : "when";
                size_t index = 0;
                for (const auto& step : rule[key].array_items())
                {
                    const auto& type = step["type"].string_value();
                    std::string error;
                    if (actions && type == "wait")
                    {
                        const auto& seconds = step["seconds"];
                        if (!seconds.is_number() || !std::isfinite(seconds.number_value()) || seconds.number_value() < 0)
                            error = "expected finite nonnegative seconds";
                    }
                    else if (actions)
                    {
                        const auto* entry = action(type);
                        if (!entry) error = "unknown action '" + type + "'";
                        else if (entry->validate) error = entry->validate(step);
                    }
                    else
                    {
                        const auto* entry = condition(type);
                        if (!entry) error = "unknown condition '" + type + "'";
                        else if (entry->validate) error = entry->validate(step);
                    }
                    if (!error.empty())
                        return path + "." + key + "[" + std::to_string(index) + "]: " + error;
                    ++index;
                }
            }
        }
        return {};
    }
}
