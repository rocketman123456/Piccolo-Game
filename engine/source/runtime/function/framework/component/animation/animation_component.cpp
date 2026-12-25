#include "runtime/function/framework/component/animation/animation_component.h"

#include "runtime/core/base/macro.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/object/object.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string_view>

namespace Piccolo
{
    bool AnimationMachine::validate(int layers, std::string& error) const
    {
        error.clear();
        const auto valid = [&](int id) { return id >= 0 && size_t(id) < states.size(); };
        if (states.empty() ? entry != 0 || !transitions.empty() : !valid(entry))
            error = "The animation state machine needs a valid entry state";
        std::set<std::string_view> names;
        for (const auto& state : states)
        {
            if (state.name.empty() || !names.insert(state.name).second)
                error = "Animation state names must be nonempty and unique";
            if (state.layer < 0 || state.layer >= layers)
                error = "Invalid layer for state: " + state.name;
        }
        for (const auto& edge : transitions)
        {
            const auto& op = edge.comparison;
            if (!valid(edge.from) || !valid(edge.to) || edge.from == edge.to || edge.parameter.empty() ||
                (op != "<" && op != ">" && op != "<=" && op != ">=" && op != "==" && op != "!=") ||
                !std::isfinite(edge.threshold) || !std::isfinite(edge.blend_seconds) || edge.blend_seconds < 0.f)
                error = "Invalid animation transition: check endpoints, condition and blend duration";
        }
        return error.empty();
    }

    bool AnimationComponent::setMachine(AnimationMachine machine, std::string& error)
    {
        if (!machine.validate(m_animation_res.blend_state.clip_count, error)) return false;
        m_animation_res.state_machine = std::move(machine);
        m_solo = -1;
        resetMachine();
        samplePose();
        return true;
    }

    // Puts the machine at its entry state with no transition in flight. Parameters
    // are seeded from the transition conditions: "gait", "grounded" and "time" are
    // driven by the motor/state clock, so only user parameters get a map slot.
    void AnimationComponent::resetMachine()
    {
        const auto& machine = m_animation_res.state_machine;
        m_current = machineEnabled() ? machine.entry : -1;
        m_previous = -1;
        m_progress = 1.f;
        m_state_time = 0.f;
        m_grounded = true;
        m_parameters.clear();
        for (const auto& edge : machine.transitions)
            if (edge.parameter != "gait" && edge.parameter != "grounded" && edge.parameter != "time")
                m_parameters.emplace(edge.parameter, 0.f);
    }

    bool AnimationComponent::setParameter(const std::string& name, float value)
    {
        const auto it = m_parameters.find(name);
        if (it == m_parameters.end() || !std::isfinite(value)) return false;
        it->second = value;
        return true;
    }

    float AnimationComponent::parameter(const std::string& name) const
    {
        if (name == "gait") return m_gait;
        if (name == "grounded") return m_grounded ? 1.f : 0.f;
        if (name == "time") return m_state_time;
        const auto it = m_parameters.find(name);
        return it == m_parameters.end() ? 0.f : it->second;
    }

    // Drives the state machine: at most one transition fires per tick and the active
    // transition must finish (m_progress reaching 1) before the destination state's
    // outgoing edges are re-examined.
    void AnimationComponent::advanceMachine(float dt, const MotorComponent* motor)
    {
        const auto& machine = m_animation_res.state_machine;
        m_grounded = !motor || motor->isGrounded();
        m_state_time += dt;
        // Finish an in-flight transition before checking the destination's edges. One edge per tick
        // bounds work even when two instantaneous transitions have overlapping conditions.
        if (m_previous < 0)
            for (const auto& edge : machine.transitions)
            {
                if (edge.from != m_current) continue;
                const float x = parameter(edge.parameter), y = edge.threshold;
                const auto& op = edge.comparison;
                if (!(op == "<" ? x < y : op == ">" ? x > y : op == "<=" ? x <= y : op == ">=" ? x >= y :
                      op == "==" ? x == y : x != y)) continue;
                m_previous = m_current;
                m_current = edge.to;
                m_state_time = 0;
                m_duration = edge.blend_seconds;
                m_progress = 0;
                const int layer = machine.states[m_current].layer;
                // Keep the walk/run stride synchronized and never restart a layer shared by both states.
                if (layer != machine.states[m_previous].layer && (!locomotionEnabled() || layer == 0))
                {
                    const float start = m_animation_res.frame_position + m_animation_res.blend_state.blend_ratio[layer];
                    m_layers[layer].phase = start > 1.f ? start - 1.f : start;
                }
                break;
            }
        if (m_previous >= 0)
        {
            m_progress = m_duration > 0.f ? std::min(1.f, m_progress + dt / m_duration) : 1.f;
            if (m_progress == 1.f) m_previous = -1;
        }
    }

    bool AnimationComponent::validateResource() const
    {
        const auto& res = m_animation_res;
        std::string error;
        if (!std::isfinite(res.frame_position) || res.frame_position < 0.f || res.frame_position > 1.f)
            error = "Invalid animation start position";
        else if (res.state_machine.validate(res.blend_state.clip_count, error) &&
                 AnimationManager::loadBlendLayers(res.blend_state, res.skeleton_file_path, res.locomotion, error))
            return true;
        LOG_ERROR("{}", error);
        return false;
    }

    void AnimationComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;
        const auto& res = m_animation_res;
        std::string error;
        if (!res.state_machine.validate(res.blend_state.clip_count, error) ||
            !AnimationManager::loadBlendLayers(res.blend_state, res.skeleton_file_path, res.locomotion, error, &m_layers))
        {
            LOG_ERROR("{}", error);
            m_layers.clear();
            m_skeleton.buildSkeleton({});
        }
        else
            m_skeleton.buildSkeleton(*AnimationManager::tryLoadSkeleton(res.skeleton_file_path));
        resetPlayback();
    }

    // Replacement is validated before commit. When only clip assets changed (same
    // layer count, locomotion flag and start offsets) the live phases carry over so
    // playback does not visibly restart; anything else restarts from frame_position.
    bool AnimationComponent::setBlend(BlendState state, bool locomotion, std::string& error)
    {
        std::vector<AnimationLayer> layers;
        if (!m_animation_res.state_machine.validate(state.clip_count, error) ||
            !AnimationManager::loadBlendLayers(state, m_animation_res.skeleton_file_path, locomotion, error, &layers))
            return false;
        const bool same_timing = layers.size() == m_layers.size() && locomotion == m_animation_res.locomotion &&
                                 state.blend_ratio == m_animation_res.blend_state.blend_ratio;
        if (same_timing)
            for (size_t i = 0; i < layers.size(); ++i)
                layers[i].phase = m_layers[i].phase;
        m_layers = std::move(layers);
        m_animation_res.blend_state = std::move(state);
        m_animation_res.locomotion = locomotion;
        if (!same_timing)
        {
            m_solo = -1;
            resetPhases();
        }
        samplePose();
        return true;
    }

    bool AnimationComponent::setLayerTiming(int index, float duration, float weight, float start)
    {
        if (index < 0 || index >= static_cast<int>(m_layers.size()) || !std::isfinite(duration) || duration <= 0.f ||
            !std::isfinite(weight) || weight < 0.f || !std::isfinite(start) || start < 0.f || start > 1.f)
            return false;
        auto& state = m_animation_res.blend_state;
        state.blend_clip_file_length[index] = duration;
        state.blend_weight[index] = weight;
        if (state.blend_ratio[index] != start)
        {
            state.blend_ratio[index] = start;
            resetPhases();
        }
        samplePose();
        return true;
    }

    void AnimationComponent::setStartPosition(float phase)
    {
        if (!std::isfinite(phase))
            return;
        m_animation_res.frame_position = std::clamp(phase, 0.f, 1.f);
        resetPhases();
        samplePose();
    }

    // Phase = frame_position (shared offset) + per-layer blend_ratio, wrapped into
    // [0,1). The run layer mirrors the walk layer: one shared stride, and the two
    // clips never drift apart because their phases are re-pinned here.
    void AnimationComponent::resetPhases()
    {
        for (size_t i = 0; i < m_layers.size(); ++i)
        {
            float start = m_animation_res.frame_position + m_animation_res.blend_state.blend_ratio[i];
            m_layers[i].phase = start > 1.f ? start - 1.f : start;
        }
        if (locomotionEnabled())
            m_layers[2].phase = m_layers[1].phase;
    }

    void AnimationComponent::resetPlayback()
    {
        m_external_gait = m_gait = 0.f;
        m_manual_gait = m_paused = false;
        m_solo = -1;
        m_speed = 1.f;
        resetMachine();
        resetPhases();
        samplePose();
    }

    void AnimationComponent::setLocomotionRatio(float ratio)
    {
        if (std::isfinite(ratio))
            m_external_gait = std::clamp(ratio, 0.f, 2.f);
    }

    void AnimationComponent::setPlaybackSpeed(float speed)
    {
        if (std::isfinite(speed))
            m_speed = speed;
    }

    void AnimationComponent::seek(float phase)
    {
        if (!std::isfinite(phase))
            return;
        for (auto& layer : m_layers)
            layer.phase = std::clamp(phase, 0.f, 1.f);
        samplePose();
    }

    void AnimationComponent::soloLayer(int index)
    {
        if (index < -1 || index >= static_cast<int>(m_layers.size()) || index == m_solo)
            return;
        m_solo = index;
        samplePose();
    }

    void AnimationComponent::previewGait(float gait)
    {
        if ((!m_animation_res.locomotion && !machineEnabled()) || !std::isfinite(gait))
            return;
        m_solo = -1;
        m_manual_gait = true;
        m_gait = std::clamp(gait, 0.f, 2.f);
        samplePose();
    }

    // Order per tick: gait easing -> state machine step -> phase advance -> sample
    // -> footstep events. The locomotion branch keeps walk and run on one shared
    // stride (layer 1 drives layer 2) and snaps the phase on landing.
    void AnimationComponent::tick(float delta_time)
    {
        if (m_layers.empty() || m_paused || m_speed == 0.f || !(delta_time > 0.f) || !std::isfinite(delta_time))
            return;

        const auto& lengths = m_animation_res.blend_state.blend_clip_file_length;
        const double elapsed = static_cast<double>(delta_time) * m_speed;
        auto advance = [elapsed](float& phase, double frequency) {
            const double cycles = elapsed * frequency;
            const double value = phase + cycles;
            phase = static_cast<float>(value - std::floor(value));
            if (phase == 1.f) // Rounding just below a loop boundary must not delay the contact by a frame.
                phase = 0.f;
            return cycles;
        };
        const auto parent = locomotionEnabled() || machineEnabled() ? m_parent_object.lock() : nullptr;
        const auto* motor = parent ? parent->tryGetComponentConst(MotorComponent) : nullptr;
        const float target = motor ? (motor->getIsMoving() ? motor->getSpeedRatio() : 0.f) : m_external_gait;
        if (!m_manual_gait && (locomotionEnabled() || machineEnabled()))
        {
            const float difference = std::clamp(target, 0.f, 2.f) - m_gait;
            m_gait += std::abs(difference) < .0001f ? difference : difference * (1.f - std::exp(-18.f * delta_time));
        }
        if (machineEnabled() && m_solo < 0 && elapsed > 0) advanceMachine(float(elapsed), motor);
        if (!locomotionEnabled())
        {
            for (size_t i = 0; i < m_layers.size(); ++i)
                advance(m_layers[i].phase, 1.0 / lengths[i]);
            samplePose();
            return;
        }
        advance(m_layers[0].phase, 1.0 / lengths[0]);
        // The two clips share one stride. Contact is at 0 (left) and 0.5 (right).
        const float run = m_solo == 2 ? 1.f : m_solo == 1 ? 0.f : std::max(0.f, m_gait - 1.f);
        auto& phase = m_layers[1].phase;
        const float previous = phase == 1.f ? 0.f : phase;
        const double stride = advance(phase, (1.0 - run) / lengths[1] + run / double(lengths[2]));
        const bool landed = motor && motor->justLanded();
        if (landed)
            phase = phase >= .25f && phase < .75f ? .5f : 0.f;
        m_layers[2].phase = phase;
        samplePose();

        if (!parent || g_is_editor_mode || m_manual_gait || m_solo >= 0 || elapsed <= 0.0 ||
            (motor && !motor->isGrounded()))
            return;
        // Compare half-cycles, not frame equality. Coalesce skipped contacts to the latest after a hitch.
        if (!landed && (target <= 0.f || (m_layers[1].gain == 0.f && m_layers[2].gain == 0.f) ||
                        (stride < .5 && (previous < .5f) == (phase < .5f))))
            return;
        if (auto* script = parent->tryGetComponent(LuaComponent))
            script->footstep(phase < .5f ? "left" : "right", m_gait, landed);
    }

    // One-shot additive preview: swaps the front layer's clip for a single sample
    // with solo forced to layer 0, then restores the live layer state. Leaves the
    // component paused so the held pose survives until resetPlayback().
    void AnimationComponent::poseGesture(const std::shared_ptr<const AnimationClip>& clip, float phase)
    {
        if (m_layers.empty() || clip->node_channels.size() != m_layers.front().map->convert.size())
            return;
        auto original   = m_layers.front();
        m_layers.front().clip = clip;
        m_layers.front().phase = phase;
        const int solo = m_solo;
        m_solo = 0;
        samplePose();
        m_solo = solo;
        m_layers.front() = std::move(original);
        m_paused = true;
    }

    // Single place that turns mode into per-layer gain, then samples the skeleton.
    // Gain precedence: solo preview > state machine crossfade (previous fades out at
    // (1 - progress) while the current fades in) > locomotion triangle around gait >
    // raw authored weights. m_pose_revision tells MeshComponent the palette changed.
    void AnimationComponent::samplePose()
    {
        for (int i = 0; i < static_cast<int>(m_layers.size()); ++i)
        {
            float gain = m_animation_res.blend_state.blend_weight[i];
            if (m_solo >= 0)
                gain = i == m_solo ? 1.f : 0.f;
            else if (m_current >= 0)
            {
                const auto& states = m_animation_res.state_machine.states;
                gain = states[m_current].layer == i ? m_progress : 0.f;
                if (m_previous >= 0 && states[m_previous].layer == i) gain += 1.f - m_progress;
            }
            else if (locomotionEnabled())
                gain *= std::max(0.f, 1.f - std::abs(m_gait - i));
            m_layers[i].gain = gain;
        }
        m_skeleton.applyAnimation(m_layers);
        m_skeleton.outputAnimationResult(m_result);
        ++m_pose_revision;
    }
} // namespace Piccolo
