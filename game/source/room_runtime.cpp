#include "room_runtime.h"
#include "street_demo.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/light/point_light_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Narusaka
{
    using namespace Piccolo;
    namespace fs=std::filesystem;
    namespace
    {
        std::shared_ptr<GObject> originalShell(Level& level,const Room& r)
        {
            const auto name=r.scene=="street" ? r.source : r.building.substr(0,r.building.size()-8);
            for (const auto& [_,object] : level.getAllGObjects()) if (object->getName()==name) return object;
            return {};
        }
        void visibility(GObject& object,bool visible,bool enabled)
        {
            if (auto* mesh=object.tryGetComponent(MeshComponent)) mesh->setVisible(visible);
            if (auto* body=object.tryGetComponent(RigidBodyComponent))
                body->setEnabled(enabled,object.tryGetComponent(TransformComponent)->getTransformConst());
        }
        void removeFurniture(Level& level,GObjectID id)
        {
            // Destruction alone leaves stale colliders in ray queries until the next physics tick.
            if (auto object=level.getGObjectByID(id).lock()) visibility(*object,false,false);
            level.deleteGObjectByID(id);
        }
        Json transform(RoomPose p,float w=1,float d=1,float h=1)
        {
            const float a=p.angle*.00872664626f;
            Json pose=Json::object{{"position",Json::object{{"x",p.x},{"y",p.y},{"z",p.z}}},
                {"rotation",Json::object{{"x",0},{"y",0},{"z",std::sin(a)},{"w",std::cos(a)}}},
                {"scale",Json::object{{"x",w},{"y",d},{"z",h}}}};
            return Json::object{{"$typeName","TransformComponent"},{"$context",Json::object{{"transform",pose}}}};
        }
        RoomPose local(const Room& r,const Vector3& v) {return roomLocal(r,{v.x,v.y,v.z,0});}
    }
    bool RoomRuntime::build(Level& level,const RoomState& state,Objects& ids)
    {
        for (const auto& p : state.layout.pieces)
        {
            const auto& f=catalog.furniture.at(p.type);
            ObjectInstanceRes item;
            item.m_name=state.room.id+":"+p.id;
            item.m_definition=f.model;
            auto pos=worldPose(state.room,localPose(catalog,state.room,state.layout,p));
            item.m_instanced_components.push_back(transform(pos));
            const auto id=level.createObject(item);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
        }
        for (const auto& p : state.layout.pieces)
        {
            const auto& f=catalog.furniture.at(p.type);
            if (!p.on || f.action!="switch") continue;
            auto pos=worldPose(state.room,localPose(catalog,state.room,state.layout,p));
            pos.z+=f.h*.8f;
            ObjectInstanceRes light;
            light.m_name=state.room.id+":"+p.id+":light";
            light.m_definition="asset/objects/narusaka/Lamp.object.json";
            light.m_instanced_components={transform(pos),Json::object{{"$typeName","PointLightComponent"},
                {"$context",Json::object{{"flux",Json::object{{"x",380},{"y",275},{"z",180}}},{"cast_shadows",false}}}}};
            const auto id=level.createObject(light);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
        }
        return true;
    }
    bool RoomRuntime::buildShell(Level& level,const Room& next,Objects& ids)
    {
        if (!shells.count(next.building) && !originalShell(level,next)) return false;
        auto spawn=[&](const std::string& model,Json pose) {
            ObjectInstanceRes item;
            item.m_name=next.building+":shell:"+std::to_string(ids.size());
            item.m_definition="asset/objects/narusaka/"+model+".object.json";
            item.m_instanced_components.push_back(std::move(pose));
            const auto id=level.createObject(item);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
            return true;
        };
        // Street meshes use district coordinates. Market shops share local geometry across four poses.
        const auto pose=transform(next.scene=="street" ? RoomPose{} : RoomPose{next.x,next.y,0,next.yaw});
        if (!spawn(next.source+"Base",pose)) return false;
        for (const auto& state : rooms)
        {
            if (state.room.building!=next.building) continue;
            const auto& r=state.room.id==next.id ? next : state.room;
            if (!r.custom)
            {
                if (r.courses.find_first_not_of('.')==std::string::npos && !r.courses.empty()) continue;
                if (!spawn(r.source+"Shell"+std::to_string(r.floor),pose)) return false;
                continue;
            }
            for (const auto& b : r.blocks)
            {
                const bool glassRoof=b.material=='G' && b.z>=r.height;
                const bool turn=b.material=='G' && !glassRoof && b.d>b.w && b.h;
                const auto center=worldPose(r,{b.x,b.y,b.h?b.z:.002f,turn?90.f:0.f});
                if (!spawn(glassRoof?"RoofG":std::string(b.h?"Block":"Finish")+b.material,
                           transform(center,turn?b.d:b.w,turn?b.w:b.d,b.h?b.h:.004f))) return false;
                if (b.h && b.z+b.h/2==3 && r.height>3 &&
                    !spawn("BlockB",transform(worldPose(r,{b.x,b.y,(r.height+3)/2,0}),b.w,b.d,r.height-3))) return false;
            }
        }
        return true;
    }
    void RoomRuntime::installShell(Level& level,const Room& r,Objects batch)
    {
        auto& previous=shells[r.building];
        if (previous.empty())
        {
            auto object=originalShell(level,r);
            auto* mesh=object->tryGetComponent(MeshComponent);
            auto* body=object->tryGetComponent(RigidBodyComponent);
            hidden.push_back({object,mesh && mesh->isVisible(),body && body->getBodyID()!=UINT32_MAX});
            visibility(*object,false,false);
        }
        for (auto id : previous) removeFurniture(level,id);
        previous=std::move(batch);
    }
    bool RoomRuntime::bind(const std::shared_ptr<Level>& level,const fs::path& directory,const RoomState* preview)
    {
        detach();
        if (!catalog.load(g_runtime_global_context.m_asset_manager->getFullPath("asset"))) return false;
        if (!prompt.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/ui/prompt.ui.json"))) return false;
        world=level;
        folder=directory.empty() ? fs::path{} : directory/"rooms-v2";
        std::set<std::string> buildings;
        std::set<std::string> present;
        for (const auto& [_,object] : level->getAllGObjects()) present.insert(object->getName());
        const auto filename=fs::path(level->getLevelResUrl()).stem().stem().string();
        const auto scene=filename=="narusaka" || filename=="narusaka_night" ? "street" : filename=="market_night" ? "market" : filename;
        for (const auto& room : catalog.rooms)
        {
            if (room.scene!=scene || !present.count(room.building)) continue;
            RoomState state {room,catalog.layout(room)};
            if (preview && folder.empty() && preview->room.id==room.id && catalog.validate(room,preview->layout).empty())
            {
                state.layout=preview->layout;
                state.room.editable=preview->room.editable;
            }
            if (!folder.empty())
            {
                const auto file=folder/(room.id+".json");
                if (fs::exists(file))
                {
                    RoomState saved {room,{}};
                    if (catalog.read(file,saved) && mayRestore(state,saved)) state=std::move(saved);
                    else conflicts.insert(room.id);
                }
            }
            buildings.insert(room.building);
            rooms.push_back(std::move(state));
        }
        if (rooms.empty()) return false;
        for (const auto& [_,object] : level->getAllGObjects())
        {
            if (buildings.count(object->getName()))
            {
                auto* mesh=object->tryGetComponent(MeshComponent);
                auto* body=object->tryGetComponent(RigidBodyComponent);
                hidden.push_back({object,mesh && mesh->isVisible(),body && body->getBodyID()!=UINT32_MAX});
                visibility(*object,false,false);
            }
            auto* light=object->tryGetComponent(PointLightComponent);
            if (!light) continue;
            const auto pos=object->tryGetComponent(TransformComponent)->getPosition();
            for (const auto& state : rooms)
            {
                const auto& r=state.room;
                const auto p=local(r,pos);
                if (std::abs(p.x)>=r.w/2 || p.y<=0 || p.y>=r.d || p.z<0 || p.z>=r.height) continue;
                lights.emplace_back(object,light->m_flux);
                light->m_flux=Vector3::ZERO;
                break;
            }
        }
        objects.resize(rooms.size());
        for (size_t i=0;i<rooms.size();++i)
            if (!build(*level,rooms[i],objects[i])) { detach(); return false; }
        for (const auto& state : rooms) if (state.room.custom && !shells.count(state.room.building))
        {
            Objects batch;
            if (!buildShell(*level,state.room,batch))
            {
                for (auto id : batch) removeFurniture(*level,id);
                detach(); return false;
            }
            installShell(*level,state.room,std::move(batch));
        }
        return true;
    }
    void RoomRuntime::attach(StreetDemo& demo)
    {
        actors=&demo;
        actors->setRooms(&catalog,&rooms);
    }
    void RoomRuntime::detach()
    {
        close();
        if (actors) actors->setRooms(nullptr,nullptr);
        actors=nullptr;
        if (auto level=world.lock())
        {
            for (const auto& batch : objects) for (auto id : batch) removeFurniture(*level,id);
            for (const auto& [_,batch] : shells) for (auto id : batch) removeFurniture(*level,id);
            for (const auto& h : hidden) if (auto object=h.object.lock()) visibility(*object,h.mesh,h.body);
            for (const auto& [handle,flux] : lights) if (auto object=handle.lock()) object->tryGetComponent(PointLightComponent)->m_flux=flux;
        }
        world.reset(); hidden.clear(); lights.clear(); objects.clear(); rooms.clear(); current=target=SIZE_MAX;
        shells.clear(); conflicts.clear();
        notice.clear(); timeout=0;
        reachable.clear(); manualTarget=false;
    }
    bool RoomRuntime::apply(RoomState next)
    {
        auto level=world.lock();
        if (!level) return false;
        const auto& r=next.room;
        if (conflicts.count(r.id)) { notify("存档与当前房间冲突，未覆盖原文件"); return false; }
        std::vector<RoomPose> occupants;
        if (editing)
        {
            if (!mayEdit(rooms[current],next)) { notify("没有权限或库存不足"); return false; }
            for (const auto& p : rooms[current].layout.pieces)
                if (actors && actors->seatBusy(r.id,p.id)) { notify("居民正在使用房间，请稍后再布置"); return false; }
            for (const auto& [_,o] : level->getAllGObjects())
            {
                if (!o->tryGetComponent(AnimationComponent)) continue;
                const auto point=local(r,o->tryGetComponent(TransformComponent)->getPosition());
                if (std::abs(point.z)<.55f && std::abs(point.x)<r.w/2 && point.y>0 && point.y<r.d) occupants.push_back(point);
            }
            if (auto player=level->getCurrentActiveCharacter().lock()) occupants.push_back(local(r,player->getPosition()));
        }
        else if (!mayRestore(rooms[current],next)) { notify("房间状态无效"); return false; }
        auto error=catalog.validate(r,next.layout,occupants);
        if (!error.empty()) { notify(error); return false; }
        Objects batch,shell;
        const auto& old=rooms[current].room;
        const bool replace=r.custom && (!old.custom || old.courses!=r.courses);
        if (!build(*level,next,batch) || (replace && !buildShell(*level,r,shell)) ||
            (!folder.empty() && !catalog.save(folder/(r.id+".json"),next)))
        {
            for (auto id : shell) removeFurniture(*level,id);
            for (auto id : batch) removeFurniture(*level,id);
            notify("创建或保存失败，保留原布置"); return false;
        }
        if (replace) installShell(*level,r,std::move(shell));
        for (auto id : objects[current]) removeFurniture(*level,id);
        objects[current]=std::move(batch);
        auto& state=rooms[current];
        if (editing)
        {
            state=std::move(next);
            actors->refreshRoom(state);
        }
        else
        {
            // Switch and storage transactions preserve the seats held by residents.
            state.layout.stock=std::move(next.layout.stock);
            for (size_t i=0;i<state.layout.pieces.size();++i)
            {
                state.layout.pieces[i].on=next.layout.pieces[i].on;
                state.layout.pieces[i].contents=std::move(next.layout.pieces[i].contents);
            }
        }
        return true;
    }
    void RoomRuntime::tick(float dt)
    {
        timeout-=dt;
        if (modal())
        {
            if (posing) actors->tickPlayerPose(dt);
            actors->holdCamera();
            return;
        }
        if (rooms.empty()) return;
        const size_t previousRoom=current,previousTarget=target;
        current=target=SIZE_MAX;
        reachable.clear();
        auto level=world.lock();
        auto player=level ? level->getCurrentActiveCharacter().lock() : nullptr;
        if (!player) return;
        const auto scene=level->getPhysicsScene().lock();
        const auto foot=player->getPosition();
        const auto avatar=player->getObject().lock();
        const auto* rigid=avatar ? avatar->tryGetComponent(RigidBodyComponent) : nullptr;
        InteractionView view {foot,player->getRotation()*Vector3::NEGATIVE_UNIT_Y,scene.get(),rigid ? rigid->getBodyID() : UINT32_MAX};
        for (size_t i=0;i<rooms.size();++i)
        {
            const auto& r=rooms[i].room;
            const auto point=local(r,foot);
            if (std::abs(point.z)>.55f || std::abs(point.x)>r.w/2-.15f || point.y<.15f || point.y>r.d-.15f) continue;
            current=i;
            if (!level->getInteractionPrompt().empty()) break;
            float nearest=1.85f*1.85f;
            const auto& layout=rooms[i].layout;
            for (size_t j=0;j<layout.pieces.size();++j)
            {
                const auto& p=layout.pieces[j];
                const auto& f=catalog.furniture.at(p.type);
                if (f.action.empty() && p.event.empty()) continue;
                const auto pos=worldPose(r,localPose(catalog,r,layout,p));
                const float distance=(pos.x-foot.x)*(pos.x-foot.x)+(pos.y-foot.y)*(pos.y-foot.y);
                if (distance>=1.85f*1.85f) continue;
                const auto object=level->getGObjectByID(objects[i][j]).lock();
                auto* body=object ? object->tryGetComponent(RigidBodyComponent) : nullptr;
                if (!view.canReach({pos.x,pos.y,pos.z+f.h*.65f-1.f},body ? body->getBodyID() : UINT32_MAX)) continue;
                reachable.push_back(j);
                if (distance<nearest) { nearest=distance; target=j; }
            }
            break;
        }
        if (manualTarget && current==previousRoom && std::find(reachable.begin(),reachable.end(),previousTarget)!=reachable.end())
            target=previousTarget;
        else manualTarget=false;
    }
}
