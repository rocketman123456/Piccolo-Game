#pragma once

#include "runtime/core/meta/reflection/reflection.h"
#include "runtime/resource/res_type/data/blend_state.h"

#include <string>
#include <vector>

namespace Piccolo
{

    REFLECTION_TYPE(AnimationResultElement)
    CLASS(AnimationResultElement, WhiteListFields)
    {
        REFLECTION_BODY(AnimationResultElement);

    public:
        int        index;
        Matrix4x4_ transform;
    };

    REFLECTION_TYPE(AnimationResult)
    CLASS(AnimationResult, Fields)
    {
        REFLECTION_BODY(AnimationResult);

    public:
        std::vector<AnimationResultElement> node;
    };

    REFLECTION_TYPE(AnimationState)
    STRUCT(AnimationState, Fields)
    {
        REFLECTION_BODY(AnimationState);
        std::string name;
        int layer {0};
        bool operator==(const AnimationState& other) const { return name == other.name && layer == other.layer; }
    };

    REFLECTION_TYPE(AnimationTransition)
    STRUCT(AnimationTransition, Fields)
    {
        REFLECTION_BODY(AnimationTransition);
        int from {0};
        int to {0};
        std::string parameter {"gait"};
        std::string comparison {">="};
        float threshold {.5f};
        float blend_seconds {.15f};
        bool operator==(const AnimationTransition& other) const
        {
            return from == other.from && to == other.to && parameter == other.parameter && comparison == other.comparison &&
                   threshold == other.threshold && blend_seconds == other.blend_seconds;
        }
    };

    REFLECTION_TYPE(AnimationMachine)
    STRUCT(AnimationMachine, Fields)
    {
        REFLECTION_BODY(AnimationMachine);
        int entry {0};
        std::vector<AnimationState> states;
        std::vector<AnimationTransition> transitions;
        bool operator==(const AnimationMachine& other) const
        {
            return entry == other.entry && states == other.states && transitions == other.transitions;
        }
        bool validate(int layers, std::string& error) const;
    };

    REFLECTION_TYPE(AnimationComponentRes)
    CLASS(AnimationComponentRes, Fields)
    {
        REFLECTION_BODY(AnimationComponentRes);

    public:
        std::string skeleton_file_path;
        BlendState  blend_state;
        // Optional idle, walk and run slots in that order.
        bool locomotion {false};
        float frame_position {0.f}; // Normalized start offset shared by all layers.
        AnimationMachine state_machine; // No states: legacy weighted/locomotion blend.
    };

} // namespace Piccolo