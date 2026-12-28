#include "appearance_watch.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/prefab_definition.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>

namespace Narusaka
{
    using namespace Piccolo;
    namespace fs = std::filesystem;
    namespace
    {
        const std::string folder = "asset/objects/narusaka/";
        auto stamp(const std::string& id)
        {
            const auto base = g_runtime_global_context.m_asset_manager->getFullPath(folder+id).string();
            std::error_code ec;
            const auto object = fs::last_write_time(base+".object.json",ec);
            return std::make_pair(object,fs::last_write_time(base+".mesh_bind.json",ec));
        }
    }

    void AppearanceWatch::bind(const Level& level)
    {
        m_actors.clear();
        m_stamps.clear();
        m_population=level.getAllGObjects().size();
        for (const auto& [_, object] : level.getAllGObjects())
        {
            if (!object->tryGetComponent(AnimationComponent) || !object->tryGetComponent(MeshComponent)) continue;
            const auto& ref = object->getDefinition();
            const auto* record = g_runtime_global_context.m_asset_manager->registry().resolve(ref);
            const auto& url = record ? record->path : ref;
            const auto id=fs::path(url).stem().stem().string();
            if (url!=folder+id+".object.json") continue;
            if (!m_stamps.count(id)) m_stamps.emplace(id,stamp(id));
            m_actors.push_back({object,id,id});
        }
        m_delay=0;
    }

    void AppearanceWatch::update(const Level& level,const Json& profiles,float dt)
    {
        m_delay-=dt;
        if (m_delay>0) return;
        if (m_population!=level.getAllGObjects().size() ||
            std::any_of(m_actors.begin(),m_actors.end(),[](const Actor& actor){return actor.object.expired();})) bind(level);
        m_delay=.75f;
        std::map<std::string,std::vector<Actor*>> groups;
        for (auto& actor : m_actors)
        {
            const auto object=actor.object.lock();
            const auto& look=profiles[object->getName()]["appearance"].string_value();
            groups[look.empty() ? actor.original : look].push_back(&actor);
        }
        for (auto& [id, group] : groups)
        {
            const auto now=stamp(id);
            auto [file, fresh]=m_stamps.try_emplace(id,now);
            const bool published=!fresh && file->second!=now;
            const auto& appearance=id;
            if (!published && std::all_of(group.begin(),group.end(),[&](const Actor* a){return a->current==appearance;})) continue;
            file->second=now;
            try
            {
                Json data;
                const auto& ctx=g_runtime_global_context;
                std::string error;
                if (!loadPrefab(*ctx.m_asset_manager, folder + id + ".object.json", data, error))
                    throw std::runtime_error(error);
                AnimationComponentRes animation {};
                MeshComponentRes mesh;
                for (const auto& c : data["components"].array_items())
                {
                    if (c["$typeName"]=="MeshComponent") Serializer::read(c["$context"]["mesh_res"],mesh);
                    if (c["$typeName"]=="AnimationComponent") Serializer::read(c["$context"]["animation_res"],animation);
                }
                if (mesh.m_sub_meshes.empty() || ctx.m_asset_manager->getFullPath(mesh.m_sub_meshes.front().m_obj_file_ref) !=
                    ctx.m_asset_manager->getFullPath(folder + id + ".mesh_bind.json") ||
                    !AnimationManager::loadBlendLayers(animation.blend_state,animation.skeleton_file_path,animation.locomotion,error))
                    throw std::runtime_error("Invalid character resources: "+error);
                const auto& skin=mesh.m_sub_meshes.front();
                const MeshSourceDesc source {ctx.m_asset_manager->getFullPath(skin.m_obj_file_ref).generic_string()};
                const auto bones=AnimationManager::tryLoadSkeleton(animation.skeleton_file_path)->bones_map.size();
                ctx.m_render_system->refreshSkinnedMesh(source,bones);
                for (auto* actor : group)
                {
                    auto object=actor->object.lock();
                    auto* anim=object->tryGetComponent(AnimationComponent);
                    if (anim->resource().skeleton_file_path!=animation.skeleton_file_path) continue;
                    if (published && actor->original==id)
                        object->refreshInheritedAnimation(animation);
                    object->tryGetComponent(MeshComponent)->setSkin(skin);
                    actor->current=id;
                }
            }
            catch (const std::runtime_error& e)
            {
                LOG_ERROR("Cannot update appearance {}: {}",id,e.what());
            }
        }
    }
}
