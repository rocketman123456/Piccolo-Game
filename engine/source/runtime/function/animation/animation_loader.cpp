
#include "runtime/function/animation/animation_loader.h"

#include "runtime/resource/asset_manager/asset_manager.h"

#include <limits>
#include <utility>

namespace Piccolo
{
    namespace
    {
        template<typename T>
        std::shared_ptr<T> loadData(const std::string& path)
        {
            auto data = std::make_shared<T>();
            if (!g_runtime_global_context.m_asset_manager->loadAsset(path, *data))
                return nullptr;
            return data;
        }
    } // namespace

    // A clip is only usable with at least one keyframe and a channel count that
    // matches its declared node_count (0 means the count was never authored).
    std::shared_ptr<AnimationClip> AnimationLoader::loadAnimationClipData(const std::string& path)
    {
        AnimationAsset asset;
        if (!g_runtime_global_context.m_asset_manager->loadAsset(path, asset) || asset.clip_data.total_frame < 1 ||
            asset.clip_data.node_channels.empty() ||
            (asset.clip_data.node_count != 0 && asset.clip_data.node_count != asset.clip_data.node_channels.size()))
            return nullptr;
        return std::make_shared<AnimationClip>(std::move(asset.clip_data));
    }

    // Skeleton::buildSkeleton requires the flat, topologically ordered layout, so the
    // loader is the single gate that rejects every other shape here: array index ==
    // bone.index and parent_index strictly below i (roots use -1 or INT_MAX).
    std::shared_ptr<SkeletonData> AnimationLoader::loadSkeletonData(const std::string& path)
    {
        auto data = loadData<SkeletonData>(path);
        if (!data || !data->is_flat || !data->in_topological_order || data->bones_map.empty())
            return nullptr;
        // Mesh joints address the flat array directly; a forward parent would silently become a root.
        for (size_t i = 0; i < data->bones_map.size(); ++i)
        {
            const auto& bone = data->bones_map[i];
            const int parent = bone.parent_index;
            const bool root = parent == -1 || parent == std::numeric_limits<int>::max() || (i == 0 && parent == 0);
            if (bone.index != i || (!root && (parent < 0 || static_cast<size_t>(parent) >= i)))
                return nullptr;
        }
        return data;
    }

    std::shared_ptr<AnimSkelMap> AnimationLoader::loadAnimSkelMap(const std::string& path)
    {
        auto data = loadData<AnimSkelMap>(path);
        if (!data || data->convert.empty())
            return nullptr;
        return data;
    }

    std::shared_ptr<BoneBlendMask> AnimationLoader::loadSkeletonMask(const std::string& path)
    {
        auto data = loadData<BoneBlendMask>(path);
        if (!data || data->skeleton_file_path.empty())
            return nullptr;
        return data;
    }
} // namespace Piccolo
