#pragma once

#include "runtime/resource/res_type/data/animation_clip.h"
#include "runtime/resource/res_type/data/animation_skeleton_node_map.h"
#include "runtime/resource/res_type/data/blend_state.h"
#include "runtime/resource/res_type/data/skeleton_data.h"
#include "runtime/resource/res_type/data/skeleton_mask.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Piccolo
{
    // One playable layer after validation: clip + its channel map + bone mask are
    // loaded and checked against the skeleton by AnimationManager::loadBlendLayers.
    // phase is the normalized playhead [0,1); gain is recomputed by
    // AnimationComponent::samplePose() on every sample (never persisted meaningfully).
    struct AnimationLayer
    {
        std::shared_ptr<const AnimationClip> clip;
        std::shared_ptr<const AnimSkelMap>   map;
        std::shared_ptr<const BoneBlendMask> mask;
        float                               phase {0.f};
        float                               gain {1.f};
    };

    class AnimationManager
    {
    private:
        static std::map<std::string, std::shared_ptr<SkeletonData>>  m_skeleton_definition_cache;
        static std::map<std::string, std::shared_ptr<AnimationClip>> m_animation_data_cache;
        static std::map<std::string, std::shared_ptr<AnimSkelMap>>   m_animation_skeleton_map_cache;
        static std::map<std::string, std::shared_ptr<BoneBlendMask>> m_skeleton_mask_cache;

    public:
        static void                           clearCache();
        static void                           invalidateLayerAsset(const std::string& path);
        static std::shared_ptr<SkeletonData>  tryLoadSkeleton(const std::string& file_path);
        static std::shared_ptr<AnimationClip> tryLoadAnimation(const std::string& file_path);
        static std::shared_ptr<AnimSkelMap>   tryLoadAnimationSkeletonMap(const std::string& file_path);
        static std::shared_ptr<BoneBlendMask> tryLoadSkeletonMask(const std::string& file_path);
        static bool loadBlendLayers(const BlendState& state, const std::string& skeleton_path, bool locomotion,
                                    std::string& error, std::vector<AnimationLayer>* layers = nullptr);
    };

} // namespace Piccolo