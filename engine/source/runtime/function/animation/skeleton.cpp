#include "runtime/function/animation/skeleton.h"

#include "runtime/core/math/math.h"

#include "runtime/function/animation/utilities.h"

namespace Piccolo
{
    Skeleton::~Skeleton() { delete[] m_bones; }

    void Skeleton::resetSkeleton()
    {
        for (size_t i = 0; i < m_bone_count; i++)
            m_bones[i].resetToInitialPose();
    }

    void Skeleton::buildSkeleton(const SkeletonData& skeleton_definition)
    {
        m_is_flat = skeleton_definition.is_flat;
        if (m_bones != nullptr)
        {
            delete[] m_bones;
        }
        if (!m_is_flat || !skeleton_definition.in_topological_order)
        {
            // LOG_ERROR
            return;
        }
        m_bone_count = skeleton_definition.bones_map.size();
        m_bones      = new Bone[m_bone_count];
        for (size_t i = 0; i < m_bone_count; i++)
        {
            const RawBone bone_definition = skeleton_definition.bones_map[i];
            Bone*         parent_bone     = find_by_index(m_bones, bone_definition.parent_index, i, m_is_flat);
            m_bones[i].initialize(std::make_shared<RawBone>(bone_definition), parent_bone);
        }
    }

    void Skeleton::applyAnimation(const BlendStateWithClipData& blend_state)
    {
        if (!m_bones)
        {
            return;
        }
        resetSkeleton();
        struct Pose
        {
            Vector3 position {Vector3::ZERO};
            Vector3 scale {Vector3::UNIT_SCALE};
            Quaternion rotation {Quaternion::IDENTITY};
            float weight {0.f};
        };
        std::vector<Pose> poses(m_bone_count);
        for (int i = 0; i < blend_state.clip_count && i < blend_state.blend_clip.size() &&
                        i < blend_state.blend_anim_skel_map.size() && i < blend_state.blend_weight.size() &&
                        i < blend_state.blend_ratio.size(); ++i)
        {
            const auto& clip = blend_state.blend_clip[i];
            const auto& map = blend_state.blend_anim_skel_map[i].convert;
            if (clip.total_frame < 1)
                continue;
            float frame = blend_state.blend_ratio[i] * (clip.total_frame - 1);
            size_t lo = static_cast<size_t>(floor(frame));
            float t = frame - lo;
            for (size_t j = 0; j < clip.node_channels.size() && j < map.size(); ++j)
            {
                size_t id = map[j];
                if (id >= poses.size() || id >= blend_state.blend_weight[i].blend_weight.size())
                    continue;
                float weight = blend_state.blend_weight[i].blend_weight[id];
                const auto& c = clip.node_channels[j];
                if (!(weight > 0.f) || c.position_keys.empty() || c.rotation_keys.empty() || c.scaling_keys.empty())
                    continue;
                auto sample = [lo, t](const auto& keys) {
                    return Vector3::lerp(keys[std::min(lo, keys.size()-1)], keys[std::min(lo+1, keys.size()-1)], t);
                };
                const auto& r = c.rotation_keys;
                auto rotation = Quaternion::nLerp(t, r[std::min(lo, r.size()-1)], r[std::min(lo+1, r.size()-1)], true);
                auto& pose = poses[id];
                pose.weight += weight;
                float ratio = weight / pose.weight;
                pose.rotation = Quaternion::nLerp(ratio, pose.rotation, rotation, true);
                pose.position = Vector3::lerp(pose.position, sample(c.position_keys), ratio);
                pose.scale = Vector3::lerp(pose.scale, sample(c.scaling_keys), ratio);
            }
        }
        for (int i = 0; i < m_bone_count; ++i)
        {
            const auto& pose = poses[i];
            m_bones[i].rotate(pose.rotation);
            m_bones[i].scale(pose.scale);
            m_bones[i].translate(pose.position);
            m_bones[i].update();
        }
    }

    AnimationResult Skeleton::outputAnimationResult()
    {
        AnimationResult animation_result;
        for (size_t i = 0; i < m_bone_count; i++)
        {
            std::shared_ptr<AnimationResultElement> animation_result_element =
                std::make_shared<AnimationResultElement>();
            Bone* bone                      = &m_bones[i];
            animation_result_element->index = bone->getID() + 1;
            Vector3 temp_translation        = bone->_getDerivedPosition();

            // TODO: the unit of the joint matrices is wrong
            Vector3 temp_scale = bone->_getDerivedScale();

            Quaternion temp_rotation = bone->_getDerivedOrientation();

            // auto scale = bone->_getDerivedTScale();
            // scale.x = 1.f / scale.x;
            // scale.y = 1.f / scale.y;
            // scale.z = 1.f / scale.z;

            // auto revTmat = getMatrix(
            //	-bone->_getDerivedTPosition(),
            //	scale,
            //	conjugate( bone->_getDerivedTOrientation())
            //);
            auto objMat =
                Transform(bone->_getDerivedPosition(), bone->_getDerivedOrientation(), bone->_getDerivedScale())
                    .getMatrix();

            auto resMat = objMat * bone->_getInverseTpose();

            animation_result_element->transform = resMat.toMatrix4x4_();

            animation_result.node.push_back(*animation_result_element);
        }
        return animation_result;
    }

    const Bone* Skeleton::getBones() const
    {
        return m_bones;
    }

    int32_t Skeleton::getBonesCount() const
    {
        return m_bone_count;
    }
} // namespace Piccolo