#include "runtime/function/animation/animation_system.h"

#include "runtime/function/animation/animation_loader.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <cmath>
#include <filesystem>

namespace Piccolo
{
    std::map<std::string, std::shared_ptr<SkeletonData>>  AnimationManager::m_skeleton_definition_cache;
    std::map<std::string, std::shared_ptr<AnimationClip>> AnimationManager::m_animation_data_cache;
    std::map<std::string, std::shared_ptr<AnimSkelMap>>   AnimationManager::m_animation_skeleton_map_cache;
    std::map<std::string, std::shared_ptr<BoneBlendMask>> AnimationManager::m_skeleton_mask_cache;

    namespace
    {
        template<typename T>
        std::shared_ptr<T> loadCached(std::map<std::string, std::shared_ptr<T>>& cache,
                                      const std::string& path,
                                      std::shared_ptr<T> (*load)(const std::string&))
        {
            const auto found = cache.find(path);
            if (found != cache.end())
                return found->second;
            auto data = load(path);
            if (data)
                cache.emplace(path, data);
            return data;
        }
    } // namespace

    void AnimationManager::clearCache()
    {
        m_skeleton_definition_cache.clear();
        m_animation_data_cache.clear();
        m_animation_skeleton_map_cache.clear();
        m_skeleton_mask_cache.clear();
    }

    // Hot-reload entry point. Layer assets only: the skeleton cache is untouched so
    // live Skeleton instances stay valid while editors reload a clip or mask.
    void AnimationManager::invalidateLayerAsset(const std::string& path)
    {
        // Existing players keep shared ownership until a validated replacement is ready.
        m_animation_data_cache.erase(path);
        m_animation_skeleton_map_cache.erase(path);
        m_skeleton_mask_cache.erase(path);
    }

    std::shared_ptr<SkeletonData> AnimationManager::tryLoadSkeleton(const std::string& path)
    {
        return loadCached(m_skeleton_definition_cache, path, &AnimationLoader::loadSkeletonData);
    }

    std::shared_ptr<AnimationClip> AnimationManager::tryLoadAnimation(const std::string& path)
    {
        return loadCached(m_animation_data_cache, path, &AnimationLoader::loadAnimationClipData);
    }

    std::shared_ptr<AnimSkelMap> AnimationManager::tryLoadAnimationSkeletonMap(const std::string& path)
    {
        return loadCached(m_animation_skeleton_map_cache, path, &AnimationLoader::loadAnimSkelMap);
    }

    std::shared_ptr<BoneBlendMask> AnimationManager::tryLoadSkeletonMask(const std::string& path)
    {
        return loadCached(m_skeleton_mask_cache, path, &AnimationLoader::loadSkeletonMask);
    }

    // Validates every blend layer against the skeleton before anything is applied.
    // All-or-nothing: with a non-null `layers` output either every layer resolves or
    // the caller receives an empty vector, so a half-updated layer array can never
    // be sampled.
    bool AnimationManager::loadBlendLayers(const BlendState& state, const std::string& skeleton_path, bool locomotion,
                                           std::string& error, std::vector<AnimationLayer>* layers)
    {
        error.clear();
        const int count = state.clip_count;
        auto reject = [&](std::string message) {
            error = std::move(message);
            return false;
        };
        if (count <= 0 || state.blend_clip_file_path.size() < count || state.blend_mask_file_path.size() < count ||
            state.blend_anim_skel_map_path.size() < count || state.blend_weight.size() < count ||
            state.blend_ratio.size() < count || state.blend_clip_file_length.size() < count)
            return reject("Incomplete animation layers");
        if (locomotion && count != 3)
            return reject("Locomotion requires idle, walk and run layers");
        const auto skeleton = tryLoadSkeleton(skeleton_path);
        if (!skeleton)
            return reject("Cannot load skeleton: " + skeleton_path);

        std::vector<AnimationLayer> resolved;
        if (layers)
            resolved.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            const auto& path = state.blend_clip_file_path[i];
            if (!std::isfinite(state.blend_clip_file_length[i]) || state.blend_clip_file_length[i] <= 0.f ||
                !std::isfinite(state.blend_weight[i]) || state.blend_weight[i] < 0.f ||
                !std::isfinite(state.blend_ratio[i]) || state.blend_ratio[i] < 0.f || state.blend_ratio[i] > 1.f)
                return reject("Invalid duration, weight or start phase: " + path);
            AnimationLayer layer;
            layer.clip = tryLoadAnimation(path);
            layer.map  = tryLoadAnimationSkeletonMap(state.blend_anim_skel_map_path[i]);
            layer.mask = tryLoadSkeletonMask(state.blend_mask_file_path[i]);
            if (!layer.clip || !layer.map || !layer.mask)
                return reject("Cannot load clip, map or mask: " + path);
            if (layer.mask->skeleton_file_path != skeleton_path)
            {
                const auto& assets = *g_runtime_global_context.m_asset_manager;
                const auto owner = assets.getFullPath(layer.mask->skeleton_file_path);
                if (owner.empty() || owner.lexically_normal() != assets.getFullPath(skeleton_path).lexically_normal())
                    return reject("Mask belongs to a different skeleton: " + state.blend_mask_file_path[i]);
            }
            if (layer.mask->enabled.size() < skeleton->bones_map.size())
                return reject("Incomplete bone mask: " + state.blend_mask_file_path[i]);
            if (layer.clip->node_channels.size() != layer.map->convert.size())
                return reject("Clip does not match the channel map: " + path);
            for (int bone : layer.map->convert)
                if (bone >= 0 && static_cast<size_t>(bone) >= skeleton->bones_map.size())
                    return reject("Channel map references an unknown bone: " + state.blend_anim_skel_map_path[i]);
            if (layers)
                resolved.emplace_back(std::move(layer));
        }
        if (layers)
            *layers = std::move(resolved);
        return true;
    }
} // namespace Piccolo
