#pragma once

#include "runtime/function/behavior/behavior_registry.h"

namespace Piccolo::RuleGraph
{
    enum class Kind { Event, Condition, Action };
    struct Node { int rule = -1; Kind kind = Kind::Event; int index = 0; };

    // Insert the step immediately after this predecessor, preserving the runtime's
    // condition-before-action ordering and the nonempty action list of each rule.
    bool reconnect(Json& rules, Node step, Node predecessor);

    enum class Status { Complete, NoMatch, Blocked, Waiting, External };
    struct Trace { Status status; int visited; };
    Trace trace(const Json& rule, const BehaviorEvent& event, const Json::object& flags, bool alternate);

    // Shared form controls; both views commit through editRules' caller.
    bool editArguments(Json& step);
    bool editSelector(Json& selector);
    bool pickStep(const char* label, const Json& presets, Json& step);
    bool editor(Json& rules, const Json& presets);
}
