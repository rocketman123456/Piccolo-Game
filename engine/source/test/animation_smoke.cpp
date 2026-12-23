#include "runtime/function/animation/skeleton.h"
#include "runtime/resource/res_type/data/skeleton_data.h"

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace Piccolo;

int main()
{
    SkeletonData rig {};
    rig.is_flat = rig.in_topological_order = true;
    rig.bones_map.resize(1);
    rig.bones_map[0].index = 0;
    rig.bones_map[0].parent_index = std::numeric_limits<int>::max();
    Skeleton first, second;
    first.buildSkeleton(rig);
    second.buildSkeleton(rig);

    BlendStateWithClipData state {};
    state.clip_count = 3;
    for (int i = 0; i < 3; ++i)
    {
        auto& clip = state.blend_clip.emplace_back();
        clip.total_frame = 2;
        clip.node_count = 1;
        auto& channel = clip.node_channels.emplace_back();
        channel.position_keys = {Vector3::ZERO, Vector3::UNIT_X * (2.f * i)};
        channel.rotation_keys = {Quaternion::IDENTITY};
        channel.scaling_keys = {Vector3::UNIT_SCALE};
        state.blend_anim_skel_map.emplace_back().convert = {0};
        state.blend_ratio.push_back(0.5f);
        state.blend_weight.emplace_back().blend_weight = {i == 0 ? 0.f : 0.5f};
    }
    first.applyAnimation(state);
    state.blend_weight[1].blend_weight[0] = 0.f;
    second.applyAnimation(state);
    if (std::abs(first.getBones()[0]._getDerivedPosition().x - 1.5f) > 0.001f ||
        std::abs(second.getBones()[0]._getDerivedPosition().x - 2.f) > 0.001f)
        throw std::runtime_error("Independent poses or interpolation failed");
}
