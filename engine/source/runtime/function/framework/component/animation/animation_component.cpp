#include "runtime/function/framework/component/animation/animation_component.h"

#include "runtime/function/animation/animation_system.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    void AnimationComponent::postLoadResource(std::weak_ptr<GObject> parent_object)
    {
        m_parent_object = parent_object;

        auto skeleton_res = AnimationManager::tryLoadSkeleton(m_animation_res.skeleton_file_path);

        m_skeleton.buildSkeleton(*skeleton_res);
        const auto& state = m_animation_res.blend_state;
        const auto count = state.clip_count;
        if (count <= 0 || state.blend_clip_file_path.size() < count || state.blend_mask_file_path.size() < count ||
            state.blend_anim_skel_map_path.size() < count || state.blend_weight.size() < count ||
            state.blend_ratio.size() < count || state.blend_clip_file_length.size() < count)
            return;
        m_clips = AnimationManager::getBlendStateWithClipData(state);
        m_base_weights = m_clips.blend_weight;
    }

    void AnimationComponent::tick(float delta_time)
    {
        const auto& lengths = m_animation_res.blend_state.blend_clip_file_length;
        auto& phase = m_clips.blend_ratio;
        if (phase.empty() || lengths.empty())
            return;

        auto advance = [delta_time](float& value, float frequency) {
            value += delta_time * frequency;
            value -= std::floor(value);
        };
        advance(phase[0], 1.f / std::max(lengths[0], 0.001f));
        if (m_animation_res.locomotion && m_clips.clip_count == 3 && lengths.size() >= 3 && phase.size() >= 3)
        {
            auto parent = m_parent_object.lock();
            const auto* motor = parent ? parent->tryGetComponentConst(MotorComponent) : nullptr;
            float target = motor && motor->getIsMoving() ? motor->getSpeedRatio() : 0.f;
            m_gait += (std::clamp(target, 0.f, 2.f) - m_gait) * (1.f - std::exp(-18.f * delta_time));
            // Keep left and right foot contacts aligned through speed changes.
            float run = std::max(0.f, m_gait - 1.f);
            advance(phase[1], (1.f - run) / std::max(lengths[1], 0.001f) + run / std::max(lengths[2], 0.001f));
            phase[2] = phase[1];
            for (int i = 0; i < 3; ++i)
            {
                auto& weights = m_clips.blend_weight[i].blend_weight;
                const float weight = std::max(0.f, 1.f - std::abs(m_gait - i));
                for (size_t bone = 0; bone < weights.size(); ++bone)
                    weights[bone] = m_base_weights[i].blend_weight[bone] * weight;
            }
        }
        m_skeleton.applyAnimation(m_clips);
        m_animation_res.animation_result = m_skeleton.outputAnimationResult();
    }

    const AnimationResult& AnimationComponent::getResult() const { return m_animation_res.animation_result; }

    const Skeleton& AnimationComponent::getSkeleton() const { return m_skeleton; }
} // namespace Piccolo
