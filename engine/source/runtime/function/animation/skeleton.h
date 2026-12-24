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
        struct Pose
        {
            Vector3    position {Vector3::ZERO};
            Vector3    scale {Vector3::UNIT_SCALE};
            Quaternion rotation {Quaternion::IDENTITY};
            float      weight {0.f};
            size_t     parent {};
            bool       animated {false};
            bool       updated {false};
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
