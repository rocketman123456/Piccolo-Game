#include "runtime/function/animation/skeleton.h"

#include "runtime/core/math/math.h"

#include "runtime/function/animation/animation_system.h"

#include <algorithm>
#include <cmath>
#include <type_traits>

namespace Piccolo
{
    void Skeleton::resetSkeleton()
    {
        for (size_t i = 0; i < m_bones.size(); ++i)
        {
            auto& bone = m_bones[i];
            bone.resetToInitialPose();
            bone.update();
            m_poses[i].animated = false;
            m_poses[i].skinning = bone.skinningMatrix();
        }
    }

    void Skeleton::buildSkeleton(const SkeletonData& definition)
    {
        m_bones.clear();
        m_poses.clear();
        if (!definition.is_flat || !definition.in_topological_order)
            return;

        // Parent pointers stay stable until the next rebuild.
        m_bones.resize(definition.bones_map.size());
        m_poses.resize(m_bones.size());
        for (size_t i = 0; i < m_bones.size(); ++i)
        {
            const auto& bone = definition.bones_map[i];
            const auto parent = static_cast<size_t>(bone.parent_index);
            m_bones[i].initialize(bone, parent < i ? &m_bones[parent] : nullptr);
            m_poses[i].parent = parent;
            m_poses[i].skinning = m_bones[i].skinningMatrix();
        }
    }

    // Legacy path: pre-expanded clips with per-bone float weights (gain is always 1).
    void Skeleton::applyAnimation(const BlendStateWithClipData& state)
    {
        const auto count = std::min({size_t(std::max(0, int(state.clip_count))), state.blend_clip.size(),
                                     state.blend_anim_skel_map.size(), state.blend_weight.size(), state.blend_ratio.size()});
        for (size_t i = 0; i < count; ++i)
            blendClip(state.blend_clip[i], state.blend_anim_skel_map[i], state.blend_weight[i].blend_weight,
                      state.blend_ratio[i], 1.f);
        applyPose();
    }

    // Runtime path: resolved layers with an on/off integer bone mask per clip.
    void Skeleton::applyAnimation(const std::vector<AnimationLayer>& layers)
    {
        for (const auto& layer : layers)
            if (layer.gain > 0.f)
                blendClip(*layer.clip, *layer.map, layer.mask->enabled, layer.phase, layer.gain);
        applyPose();
    }

    // Accumulates one clip into m_poses by normalized linear blending (running
    // weighted average). Order-independent: every pose starts from weight 0 and
    // each clip folds in with ratio = weight / (weight + accumulated), so layer
    // order and clip order cannot change the resulting pose.
    template<typename Weight>
    void Skeleton::blendClip(const AnimationClip& clip, const AnimSkelMap& map, const std::vector<Weight>& weights,
                             float phase, float gain)
    {
        if (clip.total_frame < 1 || !std::isfinite(phase))
            return;
        // phase is normalized [0,1]; map it onto the last key interval so a clip
        // of N frames samples keys [0, N-1] with clamping at both ends.
        const float frame = std::clamp(phase, 0.f, 1.f) * (clip.total_frame - 1);
        const size_t lo = static_cast<size_t>(std::floor(frame));
        const float t = frame - lo;
        const auto sample = [lo, t](const auto& keys, const Vector3& fallback) {
            if (keys.empty())
                return fallback;
            if (lo >= keys.size() - 1)
                return keys.back();
            return Vector3::lerp(keys[lo], keys[lo + 1], t);
        };
        const size_t channels = std::min(clip.node_channels.size(), map.convert.size());
        for (size_t j = 0; j < channels; ++j)
        {
            const size_t id = map.convert[j];
            if (id >= m_poses.size() || id >= weights.size())
                continue;
            // Integer masks are switches. Float weights belong to the pre-expanded blend format.
            const float weight = gain * (std::is_same_v<Weight, int> ? float(weights[id] != 0) : weights[id]);
            const auto& c = clip.node_channels[j];
            const auto& r = c.rotation_keys;
            if (!(weight > 0.f) || (c.position_keys.empty() && r.empty() && c.scaling_keys.empty()))
                continue;
            const auto rotation = r.empty() ? Quaternion::IDENTITY : lo >= r.size() - 1 ? r.back() :
                                  Quaternion::nLerp(t, r[lo], r[lo + 1], true);
            const auto position = sample(c.position_keys, Vector3::ZERO);
            const auto scale = sample(c.scaling_keys, Vector3::UNIT_SCALE);
            auto& pose = m_poses[id];
            if (pose.weight == 0.f)
            {
                pose.rotation = rotation;
                pose.position = position;
                pose.scale = scale;
                pose.weight = weight;
                continue;
            }
            pose.weight += weight;
            const float ratio = weight / pose.weight;
            pose.rotation = Quaternion::nLerp(ratio, pose.rotation, rotation, true);
            pose.position = Vector3::lerp(pose.position, position, ratio);
            pose.scale = Vector3::lerp(pose.scale, scale, ratio);
        }
    }

    // Bones are stored in topological order, so a single forward pass pushes parent
    // motion into children. update flags are transient (one samplePose scope).
    void Skeleton::applyPose()
    {
        for (size_t i = 0; i < m_bones.size(); ++i)
        {
            auto& bone = m_bones[i];
            auto& pose = m_poses[i];
            // A masked joint can still move with its parent. When its last layer
            // disappears, restore its local bind pose exactly once.
            const bool animated = pose.weight > 0.f;
            pose.updated = animated || pose.animated || bone.isDirty() ||
                           (pose.parent < i && m_poses[pose.parent].updated);
            if (!pose.updated)
                continue;
            if (animated)
            {
                bone.applyPose(pose.rotation, pose.scale, pose.position);
                pose.weight = 0.f;
            }
            else
            {
                if (pose.animated)
                    bone.resetToInitialPose();
                bone.update();
            }
            pose.animated = animated;
            pose.skinning = bone.skinningMatrix();
        }
    }

    // Joint indices are 1-based: the renderer prepends an identity matrix at slot 0
    // for vertices that are bound to no bone at all.
    void Skeleton::outputAnimationResult(AnimationResult& result) const
    {
        result.node.resize(m_bones.size());
        for (size_t i = 0; i < m_bones.size(); ++i)
        {
            const auto& bone = m_bones[i];
            auto& node = result.node[i];
            node.index = bone.getID() + 1;
            node.transform = m_poses[i].skinning;
        }
    }

    AnimationResult Skeleton::outputAnimationResult() const
    {
        AnimationResult result;
        outputAnimationResult(result);
        return result;
    }

    const Bone* Skeleton::getBones() const { return m_bones.empty() ? nullptr : m_bones.data(); }

    int32_t Skeleton::getBonesCount() const { return static_cast<int32_t>(m_bones.size()); }
} // namespace Piccolo