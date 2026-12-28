#pragma once

#include "runtime/core/meta/json.h"
#include <functional>
#include <map>

namespace Piccolo
{
    class GObject;
    class Level;

    struct BehaviorEvent
    {
        std::string name, id, target;
        bool matches(const Json& selector) const;
    };

    // Pure built-in conditions can be evaluated without invoking game callbacks in the editor.
    bool matchesFlag(const Json& condition, const Json::object& flags);
    bool matchesLayer(const Json& condition, bool alternate);

    struct BehaviorContext
    {
        Level& level;
        GObject& self;
        const BehaviorEvent& event;
    };

    // Register on the logic thread before loading content. Callbacks must not unload the world or destroy the owner.
    class BehaviorRegistry
    {
    public:
        using Validator = std::function<std::string(const Json&)>;
        using Action = std::function<bool(const Json&, const BehaviorContext&, Json::object&)>;
        using Condition = std::function<bool(const Json&, const BehaviorContext&, const Json::object&)>;
        template<class Fn> struct Entry { Fn run; Validator validate; Json::object defaults; };

        static BehaviorRegistry& instance();
        bool registerAction(std::string type, Action run, Validator validate = {}, Json::object defaults = {});
        bool registerCondition(std::string type, Condition run, Validator validate = {}, Json::object defaults = {});
        Json presets() const;
        const Entry<Action>* action(const std::string& type) const;
        const Entry<Condition>* condition(const std::string& type) const;
        std::string validate(const Json& rules) const;

    private:
        BehaviorRegistry();
        std::map<std::string, Entry<Action>> m_actions;
        std::map<std::string, Entry<Condition>> m_conditions;
    };
}
