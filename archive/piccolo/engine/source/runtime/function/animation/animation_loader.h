#pragma once

#include "runtime/resource/res_type/data/animation_clip.h"
#include "runtime/resource/res_type/data/animation_skeleton_node_map.h"
#include "runtime/resource/res_type/data/skeleton_data.h"
#include "runtime/resource/res_type/data/skeleton_mask.h"

#include <memory>
#include <string>

namespace Piccolo
{
    class AnimationLoader
    {
    public:
        static std::shared_ptr<AnimationClip> loadAnimationClipData(const std::string& animation_clip_url);
        static std::shared_ptr<SkeletonData>  loadSkeletonData(const std::string& skeleton_data_url);
        static std::shared_ptr<AnimSkelMap>   loadAnimSkelMap(const std::string& anim_skel_map_url);
        static std::shared_ptr<BoneBlendMask> loadSkeletonMask(const std::string& skeleton_mask_file_url);
    };
} // namespace Piccolo