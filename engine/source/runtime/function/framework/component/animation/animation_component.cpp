#include "runtime/function/framework/component/animation/animation_component.h"

#include "runtime/core/base/macro.h"
#include "runtime/engine.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/object/object.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    bool AnimationComponent::validateResource() const
    {
        const auto& res = m_animation_res;
        std::string error;
        if (!std::isfinite(res.frame_position) || res.frame_position < 0.f || res.frame_position > 1.f)
            error = "Invalid animation start position";
        else if (AnimationManager::loadBlendLayers(res.blend_state, res.skeleton_file_path, res.locomotion, error))
            return true;
        LOG_ERROR("{}", error);
        return false;
    }

    void AnimationComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;
        const auto& res = m_animation_res;
        std::string error;
        if (!AnimationManager::loadBlendLayers(res.blend_state, res.skeleton_file_path, res.locomotion, error, &m_layers))
        {
            LOG_ERROR("{}", error);
            m_layers.clear();
            m_skeleton.buildSkeleton({});
        }
        else
            m_skeleton.buildSkeleton(*AnimationManager::tryLoadSkeleton(res.skeleton_file_path));
        resetPlayback();
    }

    bool AnimationComponent::setBlend(BlendState state, bool locomotion, std::string& error)
    {
        std::vector<AnimationLayer> layers;
        if (!AnimationManager::loadBlendLayers(state, m_animation_res.skeleton_file_path, locomotion, error, &layers))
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
        if (!m_animation_res.locomotion || !std::isfinite(gait))
            return;
        m_solo = -1;
        m_manual_gait = true;
        m_gait = std::clamp(gait, 0.f, 2.f);
        samplePose();
    }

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
        if (!locomotionEnabled())
        {
            for (size_t i = 0; i < m_layers.size(); ++i)
                advance(m_layers[i].phase, 1.0 / lengths[i]);
            samplePose();
            return;
        }

        const auto parent = m_parent_object.lock();
        const auto* motor = parent ? parent->tryGetComponentConst(MotorComponent) : nullptr;
        const float target = motor ? (motor->getIsMoving() ? motor->getSpeedRatio() : 0.f) : m_external_gait;
        if (!m_manual_gait)
        {
            const float difference = std::clamp(target, 0.f, 2.f) - m_gait;
            m_gait += std::abs(difference) < .0001f ? difference : difference * (1.f - std::exp(-18.f * delta_time));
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

    void AnimationComponent::samplePose()
    {
        for (int i = 0; i < static_cast<int>(m_layers.size()); ++i)
        {
            float gain = m_animation_res.blend_state.blend_weight[i];
            if (m_solo >= 0)
                gain = i == m_solo ? 1.f : 0.f;
            else if (locomotionEnabled())
                gain *= std::max(0.f, 1.f - std::abs(m_gait - i));
            m_layers[i].gain = gain;
        }
        m_skeleton.applyAnimation(m_layers);
        m_skeleton.outputAnimationResult(m_result);
        ++m_pose_revision;
    }
} // namespace Piccolo
