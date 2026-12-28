#include "editor/include/asset_reload.h"

#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace Piccolo
{
    std::string reloadSceneAssets(Level& level, const std::vector<std::string>& paths)
    {
        const auto& ctx = g_runtime_global_context;
        const auto& registry = ctx.m_asset_manager->registry();
        std::unordered_set<std::string> changed;
        std::vector<const std::string*> pending;
        for (const auto& path : paths)
            if (changed.insert(path).second) pending.push_back(&path);
        // Traverse only inheritance links. A texture change must rebind its materials,
        // not recreate every object referencing one of them. Never revisit a cycle.
        while (!pending.empty())
        {
            const auto& path = *pending.back();
            pending.pop_back();
            const auto* asset = registry.find(path);
            if (asset) changed.insert(asset->reference);
            const bool definition = (asset ? asset->type : AssetRegistry::fileType(path)) == "object";
            for (const auto& owner : registry.users(path))
                if (const auto* user = registry.find(owner); user && user->type == (definition ? "object" : "material") &&
                    changed.insert(user->path).second)
                    pending.push_back(&user->path);
        }
        std::string errors;
        const auto report = [&](const std::string& message) {
            if (!errors.empty())
                errors += '\n';
            errors += message;
        };
        // Refresh before traversing views: the definition may change the set of components.
        std::unordered_map<std::string, Json> definitions;
        for (const auto id : level.getObjectIDs())
        {
            const auto object = level.getGObjectByID(id).lock();
            const auto& path = object->getDefinition();
            if (!changed.count(path))
                continue;
            auto [it, first] = definitions.try_emplace(path);
            std::string error;
            if (first && !loadPrefab(*ctx.m_asset_manager, path, it->second, error))
                report(path + ": " + error);
            if (!it->second.is_object())
                continue;
            if (!level.refreshObjectDefinition(id, it->second, error))
                report(object->getName() + ": " + error);
        }
        // A mesh can be shared. Validate against the smallest active palette before replacing it once.
        std::unordered_map<std::string, size_t> meshes;
        std::vector<MeshComponent*> bindings;
        level.view<MeshComponent>().each([&](entt::entity entity, MeshComponent& mesh) {
            bool material = false;
            for (const auto& part : mesh.resource().m_sub_meshes)
            {
                material |= changed.count(part.m_material) != 0;
                if (!changed.count(part.m_obj_file_ref))
                    continue;
                // A stable reference may now resolve to a different render-cache key.
                material |= part.m_obj_file_ref.compare(0, 8, "asset://") == 0;
                const auto* animation = level.registry().try_get<AnimationComponent>(entity);
                const size_t bones = animation ? animation->getSkeleton().getBonesCount() : 0;
                const auto file = ctx.m_asset_manager->getFullPath(part.m_obj_file_ref).generic_string();
                auto entry = meshes.emplace(file, bones).first;
                entry->second = std::min(entry->second, bones);
            }
            if (material)
                bindings.push_back(&mesh);
        });
        std::unordered_set<std::string> rejected;
        if (ctx.m_render_system)
            for (const auto& [path, bones] : meshes)
            {
                const MeshSourceDesc source {path};
                try
                {
                    if (bones)
                        ctx.m_render_system->refreshSkinnedMesh(source, bones);
                    else
                        ctx.m_render_system->refreshStaticMesh(source);
                }
                catch (const std::runtime_error& e)
                {
                    rejected.insert(path);
                    report(e.what());
                }
            }
        for (auto* mesh : bindings)
        {
            const auto& parts = mesh->resource().m_sub_meshes;
            if (!rejected.empty() && std::any_of(parts.begin(), parts.end(), [&](const auto& part) {
                    return rejected.count(ctx.m_asset_manager->getFullPath(part.m_obj_file_ref).generic_string());
                }))
                continue;
            std::string error;
            if (!mesh->refreshMaterials(error))
                report(error);
        }
        for (const auto& path : changed)
            AnimationManager::invalidateLayerAsset(path);
        for (const auto& path : paths)
        {
            if (ctx.m_render_system)
            {
                try
                {
                    ctx.m_render_system->refreshTexture(ctx.m_asset_manager->getFullPath(path).generic_string());
                }
                catch (const std::runtime_error& e)
                {
                    report(e.what());
                }
            }
        }
        const auto affected = [&](const auto& list) {
            return std::any_of(list.begin(), list.end(), [&](const auto& item) { return changed.count(item); });
        };
        level.view<AnimationComponent>().each([&](AnimationComponent& player) {
            const auto& resource = player.resource();
            const auto& layers = resource.blend_state;
            if (!affected(layers.blend_clip_file_path) && !affected(layers.blend_anim_skel_map_path) &&
                !affected(layers.blend_mask_file_path))
                return;
            std::string error;
            if (!player.setBlend(layers, resource.locomotion, error))
                report(error);
        });
        return errors;
    }
} // namespace Piccolo
