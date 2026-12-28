#pragma once

#include "runtime/function/behavior/behavior_registry.h"
#include "runtime/function/framework/component/component.h"
#include <cstdint>

namespace Piccolo
{
    REFLECTION_TYPE(BehaviourComponent)
    CLASS(BehaviourComponent : public Component, WhiteListFields)
    {
        REFLECTION_BODY(BehaviourComponent)
    public:
        bool validateResource() const override;
        const char* resourceConstraint() const override { return m_error.c_str(); }
        void tick(float dt) override;
        // Queue a custom event for this component on the logic thread; delivered on its next play tick.
        void enqueue(BehaviorEvent event);

    private:
        struct Run
        {
            size_t rule, next {0};
            BehaviorEvent event;
            double wait {0};
        };
        bool advance(Run& run, Level& level, GObject& owner, double dt);
        void dispatch(const BehaviorEvent& event, Level& level, GObject& owner);

        META(Enable, Widget=Rules, Label="Event rules")
        Json m_rules = Json::array {};
        Json m_active_rules;
        mutable std::string m_error;
        Json::object m_flags;
        std::vector<Run> m_runs;
        std::vector<BehaviorEvent> m_pending;
        std::uint64_t m_session {0};
    };
}
