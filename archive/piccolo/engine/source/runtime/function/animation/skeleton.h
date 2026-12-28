#pragma once

#include "runtime/resource/res_type/components/animation.h"

#include "runtime/function/animation/node.h"

namespace Piccolo
{
    class SkeletonData;
    struct AnimationLayer;

    class Skeleton
    {
    private:
        // Per-bone blend accumulator. weight/animated/updated are scratch state that
        // is valid only between the start of applyAnimation() and the end of
        // applyPose(); skinning (the output) persists so outputAnimationResult()
        // works between frames. resetSkeleton()/buildSkeleton() clear it.
        struct Pose
        {
            Vector3    position {Vector3::ZERO};
            Vector3    scale {Vector3::UNIT_SCALE};
            Quaternion rotation {Quaternion::IDENTITY};
            // Accumulated blend weight; 0 means the bone is untouched this frame.
            float      weight {0.f};
            size_t     parent {};
            // True when the bone carried animation in the previous sample.
            bool       animated {false};
            // True when the bone must be re-derived this sample (see applyPose()).
            bool       updated {false};
            // Skin matrix snapshot; the only member read outside a sample.
            Matrix4x4_ skinning;
        };

        std::vector<Bone> m_bones;
        std::vector<Pose> m_poses;

        template<typename Weight>
        void blendClip(const AnimationClip& clip, const AnimSkelMap& map, const std::vector<Weight>& weights,
                       float phase, float gain);
        void applyPose();

    public:
        Skeleton() = default;
        Skeleton(const Skeleton&) = delete;
        Skeleton& operator=(const Skeleton&) = delete;

        void            buildSkeleton(const SkeletonData& skeleton_definition);
        void            applyAnimation(const BlendStateWithClipData& blend_state);
        void            applyAnimation(const std::vector<AnimationLayer>& layers);
        void            outputAnimationResult(AnimationResult& result) const;
        AnimationResult outputAnimationResult() const;
        void            resetSkeleton();
        const Bone*     getBones() const;
        int32_t         getBonesCount() const;
    };
} // namespace Piccolo
