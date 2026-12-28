#include "room_runtime.h"
#include "building_finish.h"
#include <unordered_map>
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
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
            if (id==k_invalid_gobject_id) return;
            // Destruction alone leaves stale colliders in ray queries until the next physics tick.
            if (auto object=level.getGObjectByID(id).lock()) visibility(*object,false,false);
            level.deleteGObjectByID(id);
        }
        bool inside(const Room& r,RoomPose p)
        {
            const float margin=r.plot?-.65f:.15f;
            return p.z>=-.55f && p.z<=(r.plot?(Room::maxStoreys-1)*r.height:0)+.55f && std::abs(p.x)<=r.w/2-margin && p.y>=margin && p.y<=r.d-margin;
        }
        void moveFoot(const std::shared_ptr<Character>& player,const Room& r,RoomPose best)
        {
            const auto world=worldPose(r,best);
            const Vector3 destination(world.x,world.y,world.z);
            player->setPosition(destination);
            auto avatar=player->getObject().lock();
            avatar->tryGetComponent(TransformComponent)->setPosition(destination);
            avatar->tryGetComponent(MotorComponent)->resetMotion(destination);
        }
        void restoreFoot(Level& level,const RoomCatalog& catalog,const RoomState& room,const Vector3& safe,int destinationFloor=-1)
        {
            auto player=level.getCurrentActiveCharacter().lock();
            if (!player) return;
            const auto& p=player->getPosition();
            const auto& r=room.room;
            const auto foot=roomLocal(r,{p.x,p.y,p.z,0});
            auto clear=[&](RoomPose q) {
                if (catalog.blocked(room,q,Room::playerRadius)) return false;
                if (!r.plot || q.z<.55f) return true;
                return std::any_of(room.layout.pieces.begin(),room.layout.pieces.end(),[&](const Piece& piece){
                    if (piece.type=="build_stairs")
                    {
                        const float a=piece.angle*.01745329252f,x=q.x-piece.x,y=q.y-piece.y;
                        const float run=y*std::cos(a)-x*std::sin(a);
                        const auto& f=catalog.furniture.at(piece.type);
                        const float z=piece.storey*r.height+std::clamp(run+r.height/2,0.f,r.height);
                        return std::abs(run)<=f.d/2 && std::abs(x*std::cos(a)+y*std::sin(a))<=f.w/2-.1f && std::abs(q.z-z)<.15f;
                    }
                    const auto& tile=catalog.furniture.at(piece.type);
                    return piece.storey>0 && tile.mount=="slab" && std::abs(q.z-piece.storey*r.height)<.55f &&
                           std::abs(piece.x-q.x)<=tile.w/2+.001f && std::abs(piece.y-q.y)<=tile.d/2+.001f;
                });
            };
            auto target=foot;
            if (destinationFloor>=0) target.z=destinationFloor*r.height;
            if (target.z==foot.z && clear(foot)) return;
            auto best=roomLocal(r,{safe.x,safe.y,safe.z,0});
            if (clear(target)) best=target;
            else
            {
                if (!clear(best)) best={r.plot?0.f:r.door,r.plot?-.5f:.72f,0,0};
                auto distance=[&](RoomPose q){return std::hypot(q.x-target.x,q.y-target.y)+std::abs(q.z-target.z);};
                float nearest=destinationFloor>=0 || !clear(best)?1e6f:distance(best);
                auto consider=[&](RoomPose q){
                    const float d=distance(q);
                    if (d<nearest && clear(q)) {nearest=d;best=q;}
                };
                if (destinationFloor<=0)
                {
                    const float margin=Room::playerRadius+r.shell.wall+.02f;
                    for (float y=margin;y<r.d-margin;y+=Room::cell) for (float x=margin-r.w/2;x<r.w/2-margin;x+=Room::cell)
                    {
                        if (r.stairs && r.stairs*x>r.w/2-r.shell.stairWidth && y>r.stairStart() && y<r.stairEnd()) continue;
                        consider({x,y,0,0});
                    }
                }
                if (r.plot) for (const auto& p:room.layout.pieces)
                    if (catalog.furniture.at(p.type).mount=="slab" && p.storey && (destinationFloor<0 || destinationFloor==p.storey))
                        consider({p.x,p.y,p.storey*r.height,0});
            }
            moveFoot(player,r,best);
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
        // A window with a raised sill: scale the lower wall from the floor and the upper wall from the ceiling.
        void sillParts(const Furniture& f,const Piece& p,Transform* parts)
        {
            const float shift=(p.sill-2)*Room::cell;
            const float lintel=f.h-(2+f.windowHeight)*Room::cell;
            parts[0].m_position.z=shift;
            parts[1].m_scale.z=p.sill/2.f;
            parts[2].m_scale.z=1-shift/lintel;
            parts[2].m_position.z=f.h*shift/lintel;
        }
        // Everything that positions finish strips: the painted pieces themselves and the
        // windows cutting them and the room shell height. Equal signatures let the previous
        // strip objects live on.
        std::string finishSignature(const RoomState& state)
        {
            std::string s=state.room.id+":"+state.room.courses+":"+std::to_string(state.room.height)+":"+std::to_string(state.room.ceilingZ());
            for (const auto& p:state.layout.pieces)
            {
                if (p.finish.empty() && p.trim.empty() && !isWindow(p.type)) continue;
                s.append(p.id).append(1,'\0').append(p.type).append(1,char(buildingSizes(p.type)==wallWidths));
                for (float v:{p.x,p.y,float(p.angle),float(p.storey),float(p.sill),float(p.wallHeight)}) s.append(std::to_string(v)).append(1,'|');
                s.append(p.finish).append(1,'\0').append(p.trim).append(2,'\0');
            }
            return s;
        }
    }
    bool RoomRuntime::build(Level& level,const RoomState& state,Objects& ids,bool preview,std::map<std::string,GObjectID>* keep)
    {
        // Collapse contiguous automatic floor tiles into row spans, retaining piece indices
        // for interactions and the moving preview. A lifted tile is always independent.
        const auto& pieces=state.layout.pieces;
        // Window meshes include their sill and lintel. Keep the original wall pieces in the layout.
        WindowCells openings;
        constexpr float cell=Room::cell;
        // Cells a window piece opens; the pointers only distinguish "open" from "closed".
        auto openingsOf=[&](const std::vector<Piece>& layout){
            std::set<std::tuple<int,float,float,bool>> hit;
            for (const auto& p:layout) if (isWindow(p.type))
            {
                const bool side=std::abs(std::remainder(p.angle,180.f))==90;
                const float half=catalog.furniture.at(p.type).w/2;
                for (float t=cell/2-half;t<half;t+=cell)
                    hit.emplace(p.storey,p.x+(side?0:t),p.y+(side?t:0),side);
            }
            return hit;
        };
        for (const auto& p:pieces) if (isWindow(p.type) && !(preview && decor.moving(p) && !decor.validPreview()))
        {
            const bool side=std::abs(std::remainder(p.angle,180.f))==90;
            const float half=catalog.furniture.at(p.type).w/2;
            for (float t=cell/2-half;t<half;t+=cell)
                openings.emplace(std::make_tuple(p.storey,p.x+(side?0:t),p.y+(side?t:0),side),&p);
        }
        // Only independent roots can be retained. Merged floor spans, split walls,
        // surface children and light/finish attachments have separate dependencies.
        std::map<std::string_view,const Piece*> previous;
        const std::vector<Piece>* oldPieces=&pieces;
        std::set<std::string> oldOpenWalls;
        auto cellsOf=[&](const Piece& w){
            const bool side=std::abs(std::remainder(w.angle,180.f))==90;
            const int width=std::lround(catalog.furniture.at(w.type).w/cell);
            std::vector<std::tuple<int,float,float,bool>> hit;
            for (int j=0;j<width;++j)
            {
                const float t=(j+.5f-width*.5f)*cell;
                hit.emplace_back(w.storey,w.x+(side?0:t),w.y+(side?t:0),side);
            }
            return hit;
        };
        if (keep && !keep->empty())
        {
            const auto& old=preview ? stagedPieces : rooms[current].layout.pieces;
            oldPieces=&old;
            // Walls of the previous layout that a window cell touched: they were split.
            auto oldOpenings=openingsOf(old);
            for (const auto& p:old)
                if (p.parent.empty() && buildingSizes(p.type)==wallWidths)
                    for (const auto& c:cellsOf(p)) if (oldOpenings.count(c)) oldOpenWalls.insert(p.id);
            for (const auto& p:old)
            {
                previous.emplace(p.id,&p);
            }
        }
        // A piece renders identically when everything but its painted surfaces is unchanged.
        auto rendersSame=[](const Piece& a,const Piece& b){
            return a.id==b.id && a.type==b.type && a.parent==b.parent && a.x==b.x && a.y==b.y && a.angle==b.angle &&
                   a.storey==b.storey && a.sill==b.sill && a.wallHeight==b.wallHeight;
        };
        // Reuse a live object when an identical piece occupied it; the entry is consumed either way
        // so the caller can tell a replaced piece from a kept one.
        std::map<std::string_view,const Piece*> parents;
        if (!previous.empty()) for (const auto& p:pieces) parents.emplace(p.id,&p);
        auto reuse=[&](const std::string& name,const Piece& p)->GObjectID {
            if (!keep || previous.empty() || (preview && liftedIds.count(p.id))) return k_invalid_gobject_id;
            const auto& prior=preview?stagedRoom:rooms[current].room;
            if ((prior.height!=state.room.height || prior.ceilingZ()!=state.room.ceilingZ()) &&
                (p.storey || catalog.furniture.at(p.type).mount=="ceiling" || catalog.furniture.at(p.type).mount=="edge"))
                return k_invalid_gobject_id;
            const auto it=keep->find(name);
            if (it==keep->end()) return k_invalid_gobject_id;
            const auto id=it->second;
            keep->erase(it);
            if (id==k_invalid_gobject_id || !level.getGObjectByID(id).lock()) return k_invalid_gobject_id;
            for (const Piece* q=&p;;)
            {
                const auto old=previous.find(q->id);
                if (old==previous.end() || !rendersSame(*q,*old->second)) return k_invalid_gobject_id;
                if (q->parent.empty()) return id;
                q=parents.at(q->parent);
            }
        };
        std::vector<ObjectInstanceRes> fragments;
        for (size_t i=0;i<pieces.size();++i)
        {
            const auto& p=pieces[i];
            const auto& f=catalog.furniture.at(p.type);
            const std::string name=state.room.id+":"+p.id;
            const bool lifted=preview && decor.moving(p);
            const bool wall=buildingSizes(p.type)==wallWidths;
            // A wall is kept when no window cell touches it, now or before.
            const auto cells=wall && !openings.empty()?cellsOf(p):decltype(cellsOf(p)){};
            const bool split=std::any_of(cells.begin(),cells.end(),[&](const auto& c){return openings.count(c);});
            const bool automatic=f.mount=="slab" && p.id.rfind("auto_floor_",0)==0 && !lifted && p.angle==0;
            auto span=[&](const std::vector<Piece>& list,size_t first){
                size_t end=first+1;
                while (automatic && end<list.size())
                {
                    const auto& q=list[end];
                    if (q.type!=p.type || q.storey!=p.storey || q.y!=p.y || q.angle!=0 ||
                        q.x!=p.x+(end-first)*f.w || q.id.rfind("auto_floor_",0)!=0 ||
                        (preview && (&list==oldPieces ? liftedIds.count(q.id)!=0 : decor.moving(q)))) break;
                    ++end;
                }
                return end-first;
            };
            const size_t end=i+span(pieces,i);
            if (keep && !lifted && !split && !oldOpenWalls.count(p.id))
            {
                if (const auto id=reuse(name,p); id!=k_invalid_gobject_id &&
                    (!automatic || span(*oldPieces,previous.at(p.id)-oldPieces->data())==end-i))
                {
                    ids.push_back(id);ids.resize(end,k_invalid_gobject_id);i=end-1;
                    continue;
                }
            }
            ObjectInstanceRes item;
            item.m_name=name;
            item.m_definition=f.model;
            auto pos=worldPose(state.room,localPose(catalog,state.room,state.layout,p));
            const float scale=!state.room.plot && f.mount=="edge" ? state.room.ceilingZ()/f.h : 1.f;
            if (split && !lifted)
            {
                const bool side=std::abs(std::remainder(p.angle,180.f))==90;
                const int width=std::lround(f.w/cell);
                int start=0;
                ids.push_back(k_invalid_gobject_id);
                for (int j=0;j<=width;++j)
                {
                    const float t=(j+.5f-width*.5f)*cell;
                    if (j<width && !openings.count({p.storey,p.x+(side?0:t),p.y+(side?t:0),side})) continue;
                    if (j>start)
                    {
                        const float offset=(start+j-width)*cell/2;
                        const auto center=worldPose(state.room,{p.x+(side?0:offset),p.y+(side?offset:0),p.storey*state.room.height,p.angle});
                        item.m_definition=catalog.furniture.at(wallWidths[j-start-1]).model;
                        item.m_instanced_components={transform(center,1,1,scale)};
                        if (ids.back()==k_invalid_gobject_id)
                        {
                            ids.back()=level.createObject(item);
                            if (ids.back()==k_invalid_gobject_id) return false;
                        }
                        else
                        {
                            item.m_name+=":end";
                            fragments.push_back(std::move(item));
                        }
                    }
                    start=j+1;
                }
                continue;
            }
            if (automatic)
            {
                pos=worldPose(state.room,{(p.x+pieces[end-1].x)/2,p.y,p.storey*state.room.height,0});
            }
            item.m_instanced_components.push_back(transform(pos,float(end-i),1,scale));
            const auto id=level.createObject(item);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
            if (f.windowHeight && p.sill!=2)
            {
                // Scale the lower wall from the floor and the upper wall from the ceiling.
                Transform parts[3];sillParts(f,p,parts);
                level.getGObjectByID(id).lock()->tryGetComponent(MeshComponent)->setPartTransforms(0,parts,3);
            }
            if (preview && p.storey>decor.storey() && p.id.rfind("auto_floor_",0)==0)
                if (auto* mesh=level.getGObjectByID(id).lock()->tryGetComponent(MeshComponent)) mesh->setVisible(false);
            ids.resize(end,k_invalid_gobject_id);
            i=end-1;
        }
        // Lamps follow their switch piece: a kept piece keeps its lamp, so its live flux
        // (a switched lamp glows only while on) survives unrelated edits.
        for (const auto& p : pieces)
        {
            const auto& f=catalog.furniture.at(p.type);
            if (!p.on || f.action!="switch") continue;
            const std::string name=state.room.id+":"+p.id+":light";
            if (!(preview && decor.moving(p)))
                if (const auto id=reuse(name,p);id!=k_invalid_gobject_id) {ids.push_back(id);continue;}
            auto pos=worldPose(state.room,localPose(catalog,state.room,state.layout,p));
            pos.z+=f.h*.8f;
            ObjectInstanceRes light;
            light.m_name=name;
            light.m_definition="asset/objects/narusaka/Lamp.object.json";
            const bool shadow=state.room.scene=="market" && state.room.floor==1 && p.storey==0;
            light.m_instanced_components={transform(pos),Json::object{{"$typeName","PointLightComponent"},
                {"$context",Json::object{{"flux",Json::object{{"x",380},{"y",275},{"z",180}}},
                    {"cast_shadows",shadow},{"player_shadow_distance",shadow ? 5 : 0}}}}};
            const auto id=level.createObject(light);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
        }
        // Append split ends after indexed pieces and lamps so their indices remain stable.
        for (auto& item:fragments)
        {
            const auto id=level.createObject(item);
            if (id==k_invalid_gobject_id) return false;
            ids.push_back(id);
        }
        // Finish strips have no identity of their own. While nothing that positions them
        // changed, the previous strips stand in for the fresh ones (same order and count);
        // the decision is made before anything is created so nothing is built twice.
        const std::string prefix="#finish:";
        const std::string signature=prefix+finishSignature(state);
        if (keep)
        {
            size_t k=0;
            while (keep->count(prefix+std::to_string(k)) && level.getGObjectByID((*keep)[prefix+std::to_string(k)]).lock()) ++k;
            if (k && keep->count(signature))
            {
                ids.resize(ids.size()+k,k_invalid_gobject_id);
                for (size_t n=0;n<k;++n) ids[ids.size()-k+n]=(*keep)[prefix+std::to_string(n)];
                for (auto it=keep->begin();it!=keep->end();)
                    if (it->first.compare(0,prefix.size(),prefix)==0) it=keep->erase(it); else ++it;
                keep->emplace(signature,k_invalid_gobject_id);
                for (size_t n=0;n<k;++n) keep->emplace(prefix+std::to_string(n),ids[ids.size()-k+n]);
                return true;
            }
            for (auto it=keep->begin();it!=keep->end();)
                if (it->first.compare(0,prefix.size(),prefix)==0) it=keep->erase(it); else ++it;
        }
        const size_t finishStart=ids.size();
        if (!buildFinish(level,catalog,state,openings,ids)) return false;
        if (keep)
        {
            keep->emplace(signature,k_invalid_gobject_id);
            for (size_t k=finishStart;k<ids.size();++k) keep->emplace(prefix+std::to_string(k-finishStart),ids[k]);
        }
        return true;
    }
    std::map<std::string,GObjectID> RoomRuntime::namesOf(const Objects& ids) const
    {
        std::map<std::string,GObjectID> result;
        if (auto level=world.lock())
            for (auto id:ids) if (id!=k_invalid_gobject_id)
                if (auto o=level->getGObjectByID(id).lock()) result.emplace(o->getName(),id);
        return result;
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
        const auto ui=catalog.root.parent_path()/"ui";
        if (!strip.load(ui/"room-actions.ui.json") || !toast.load(ui/"prompt.ui.json"))
        {
            LOG_ERROR("Room UI: {} {}",strip.error(),toast.error());
            return false;
        }
        strip.on("previous",[this](int){ select(-1); });
        strip.on("next",[this](int){ select(1); });
        strip.on("accept",[this](int){ activate(); });
        strip.on("leave",[this](int){ close(); });
        world=level;
        folder=directory.empty() ? fs::path{} : directory/"buildings-v6";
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
            if (!room.plot) buildings.insert(room.building);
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
        committed.resize(rooms.size());
        for (size_t i=0;i<rooms.size();++i)
        {
            if (!build(*level,rooms[i],objects[i],false,&committed[i])) { detach(); return false; }
            committed[i].merge(namesOf(objects[i]));
        }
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
        hinges.clear();
        world.reset(); hidden.clear(); lights.clear(); objects.clear(); rooms.clear(); current=target=SIZE_MAX;
        committed.clear(); stagedByName.clear(); stagedPieces.clear(); staged.clear(); staging=false; stagedFloor=-1;
        shells.clear(); conflicts.clear(); plotDrafts.clear();
        notice.clear(); timeout=0;
        reachable.clear(); manualTarget=false;
    }
    std::vector<RoomPose> RoomRuntime::occupants() const
    {
        const auto level=world.lock();
        const auto& r=rooms[current].room;
        std::vector<RoomPose> result;
        const auto player=level->getCurrentActiveCharacter().lock();
        const auto avatar=player ? player->getObject().lock() : nullptr;
        for (const auto& [_,o] : level->getAllGObjects())
        {
            if (o==avatar || !o->tryGetComponent(AnimationComponent)) continue;
            const auto* transform=o->tryGetComponent(TransformComponent);
            if (!transform) continue;
            const auto point=local(r,transform->getPosition());
            if (inside(r,point)) result.push_back(point);
        }
        return result;
    }
    void RoomRuntime::showDraft()
    {
        auto level=world.lock();
        if (!level) return;
        const auto& scene=decor.scene(draft);
        if (decor.takeRebuild())
        {
            if (draft.room.plot && stagedFloor!=decor.storey())
            {
                stagedFloor=decor.storey();
                const auto foot=local(draft.room,level->getCurrentActiveCharacter().lock()->getPosition());
                if (std::abs(foot.z-stagedFloor*draft.room.height)>.55f &&
                    (!stagedFloor || std::any_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& p){
                        return p.storey==stagedFloor && catalog.furniture.at(p.type).mount=="slab";
                    }))) restoreFoot(*level,catalog,draft,pickup,stagedFloor);
            }
            else if (&scene==&draft) restoreFoot(*level,catalog,draft,pickup);
            if (&scene!=&draft) pickup=level->getCurrentActiveCharacter().lock()->getPosition();
            // Only pieces that changed since the last preview are built; the rest keep their objects.
            auto keep=stagedByName;
            Objects batch;
            const bool built=build(*level,scene,batch,true,&keep);
            std::set<GObjectID> live(batch.begin(),batch.end());
            live.erase(k_invalid_gobject_id);
            if (!built)
            {
                // The whole preview goes: the objects carried into this pass and the new ones.
                for (auto id : staged) removeFurniture(*level,id);
                for (auto id : batch) if (id!=k_invalid_gobject_id && std::find(staged.begin(),staged.end(),id)==staged.end()) removeFurniture(*level,id);
                staged.clear();stagedByName.clear();stagedPieces.clear();
                close();notify("家具加载失败，保留原布置");return;
            }
            if (!staging)
            {
                for (auto id : objects[current])
                {
                    if (id==k_invalid_gobject_id) continue;
                    auto o=level->getGObjectByID(id).lock();
                    visibility(*o,false,false);
                    if (auto* light=o->tryGetComponent(PointLightComponent)) light->m_flux=Vector3::ZERO;
                }
                staging=true;
            }
            for (auto id : staged) if (id!=k_invalid_gobject_id && !live.count(id)) removeFurniture(*level,id);
            staged=std::move(batch);
            stagedRoom=scene.room;
            stagedPieces=scene.layout.pieces;
            liftedIds.clear();
            for (const auto& p:stagedPieces) if (decor.moving(p)) liftedIds.insert(p.id);
            stagedByName=namesOf(staged);
            for (const auto& [name,id] : keep) if (name[0]=='#') stagedByName.emplace(name,id);
            // Carried tiles above the edited storey were visible in their previous pass.
            for (size_t i=0;i<scene.layout.pieces.size() && i<staged.size();++i)
            {
                const auto& p=scene.layout.pieces[i];
                if (p.id.rfind("auto_floor_",0)!=0 || staged[i]==k_invalid_gobject_id) continue;
                if (auto o=level->getGObjectByID(staged[i]).lock())
                    if (auto* mesh=o->tryGetComponent(MeshComponent)) mesh->setVisible(p.storey<=decor.storey());
            }
        }
        if (!staging || &scene==&draft) return;
        size_t lamp=scene.layout.pieces.size();
        for (size_t i=0;i<scene.layout.pieces.size();++i)
        {
            const auto& p=scene.layout.pieces[i];
            const auto& f=catalog.furniture.at(p.type);
            const bool lit=p.on && f.action=="switch";
            if (decor.moving(p))
            {
                auto pos=worldPose(scene.room,localPose(catalog,scene.room,scene.layout,p));
                auto move=[&](size_t index) {
                    if (staged[index]==k_invalid_gobject_id) return;
                    auto o=level->getGObjectByID(staged[index]).lock();
                    const bool wall=f.windowHeight || f.mount=="wall";
                    visibility(*o,!wall || decor.validPreview(),f.windowHeight && decor.validPreview());
                    auto* t=o->tryGetComponent(TransformComponent);
                    t->setPosition({pos.x,pos.y,pos.z});
                    t->setRotation(Quaternion(Radian(pos.angle*.01745329252f),Vector3::UNIT_Z));
                };
                move(i);
                if (lit) {pos.z+=f.h*.8f;move(lamp);}
            }
            if (lit) ++lamp;
        }
    }
    void RoomRuntime::clearDraft()
    {
        if (!staging) return;
        if (auto level=world.lock())
        {
            for (auto id : staged) removeFurniture(*level,id);
            for (auto id : objects[current])
            {
                if (id==k_invalid_gobject_id) continue;
                auto o=level->getGObjectByID(id).lock();
                visibility(*o,true,true);
                if (auto* light=o->tryGetComponent(PointLightComponent)) light->m_flux={380,275,180};
            }
            // The player may have walked into the space vacated by a lifted piece.
            restoreFoot(*level,catalog,rooms[current],entry);
        }
        staged.clear();stagedByName.clear();stagedPieces.clear();liftedIds.clear();staging=false;stagedFloor=-1;
    }
    bool RoomRuntime::apply(RoomState next)
    {
        auto level=world.lock();
        if (!level) return false;
        const auto& r=next.room;
        if (conflicts.count(r.id)) { notify("存档与当前房间冲突，未覆盖原文件"); return false; }
        if (editing)
        {
            if (!mayEdit(rooms[current],next)) { notify("没有权限或库存不足"); return false; }
            for (const auto& p : rooms[current].layout.pieces)
                if (actors && actors->seatBusy(r.id,p.id)) { notify("居民正在使用房间，请稍后再布置"); return false; }
        }
        else if (!mayRestore(rooms[current],next)) { notify("房间状态无效"); return false; }
        auto error=catalog.validate(r,next.layout,editing ? occupants() : std::vector<RoomPose>{});
        if (!error.empty()) { notify(error); return false; }
        Objects batch,shell;
        const auto& old=rooms[current].room;
        const bool replace=r.custom!=old.custom || old.courses!=r.courses;
        const bool rebuild=editing || !usingPiece;
        // Pieces untouched by the edit keep their objects; the rest are rebuilt. The previous
        // set stays intact until the file is written, so a failure leaves the room as it was.
        auto keep=committed[current];
        std::set<GObjectID> carried;
        const bool built=!rebuild || build(*level,next,batch,false,&keep);
        if (built) for (auto id:batch) if (id!=k_invalid_gobject_id) carried.insert(id);
        const bool shelled=!replace || (built && buildShell(*level,r,shell));
        const bool saved=built && shelled && (folder.empty() || catalog.save(folder/(r.id+".json"),next));
        if (!built || !shelled || !saved)
        {
            for (auto id : shell) removeFurniture(*level,id);
            for (auto id : batch) if (id!=k_invalid_gobject_id && std::find(objects[current].begin(),objects[current].end(),id)==objects[current].end()) removeFurniture(*level,id);
            notify("创建或保存失败，保留原布置"); return false;
        }
        if (replace) installShell(*level,r,std::move(shell));
        if (rebuild)
        {
            // Only the objects the new layout did not carry over are retired.
            for (auto id : objects[current]) if (id!=k_invalid_gobject_id && !carried.count(id)) removeFurniture(*level,id);
            objects[current]=std::move(batch);
            committed[current]=namesOf(objects[current]);
            for (const auto& [name,id] : keep) if (name[0]=='#') committed[current].emplace(name,id);
        }
        auto& state=rooms[current];
        if (editing)
        {
            const auto& a=state.layout.pieces;
            auto& b=next.layout.pieces;
            const bool geometry=replace || !std::equal(a.begin(),a.end(),b.begin(),b.end(),[](const Piece& p,const Piece& q){
                return p.id==q.id && p.type==q.type && p.parent==q.parent && p.storey==q.storey &&
                       p.x==q.x && p.y==q.y && p.angle==q.angle && p.wallHeight==q.wallHeight && p.sill==q.sill;
            });
            if (geometry)
            {
                // Seat and navigation data refer to the old piece vector; residents were
                // already refused while seated, so the registry is rebuilt from scratch.
                state=std::move(next);
                if (actors) actors->refreshRoom(state);
            }
            else
            {
                // Preserve seat pointers and the room navigation grid for cosmetic edits.
                state.room=std::move(next.room);
                state.layout.stock=std::move(next.layout.stock);
                std::move(b.begin(),b.end(),state.layout.pieces.begin());
            }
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
        if (!hinges.empty()) animateStorage(dt);
        if (editing)
        {
            const auto level=world.lock();
            auto player=level ? level->getCurrentActiveCharacter().lock() : nullptr;
            if (!player) {close();return;}
            const auto& r=rooms[current].room;
            auto foot=local(r,player->getPosition());
            if (r.plot)
            {
                constexpr float margin=3.f;
                const float x=std::clamp(foot.x,-r.w/2-margin,r.w/2+margin);
                const float y=std::clamp(foot.y,-margin,r.d+margin);
                if (x!=foot.x || y!=foot.y)
                {
                    foot.x=x;foot.y=y;
                    moveFoot(player,r,foot);
                }
            }
            else if (!inside(r,foot))
            {
                close();current=SIZE_MAX;notify("离开房间，已取消布置");return;
            }
            const auto ahead=local(r,player->getPosition()+player->getRotation()*Vector3::NEGATIVE_UNIT_Y);
            const auto view=player->getObject().lock()->tryGetComponent(CameraComponent)->getForward();
            const float pitch=std::atan2(view.z,std::hypot(view.x,view.y));
            decor.aim(foot,{ahead.x-foot.x,ahead.y-foot.y,pitch,0});
            return;
        }
        if (usingPiece)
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
            if (!inside(r,point)) continue;
            current=i;
            float nearest=1.85f*1.85f;
            const auto& layout=rooms[i].layout;
            for (size_t j=0;j<layout.pieces.size();++j)
            {
                const auto& p=layout.pieces[j];
                const auto& f=catalog.furniture.at(p.type);
                if ((f.action.empty() && p.event.empty()) || std::abs(point.z-p.storey*r.height)>.55f) continue;
                const auto pos=worldPose(r,localPose(catalog,r,layout,p));
                const float distance=(pos.x-foot.x)*(pos.x-foot.x)+(pos.y-foot.y)*(pos.y-foot.y);
                if (distance>=1.85f*1.85f) continue;
                const auto object=level->getGObjectByID(objects[i][j]).lock();
                auto* body=object ? object->tryGetComponent(RigidBodyComponent) : nullptr;
                if (!view.canReach({pos.x,pos.y,pos.z+f.h*.65f-1.f},body ? body->getBodyID() : UINT32_MAX)) continue;
                reachable.push_back(j);
                if (distance<nearest) { nearest=distance; target=j; }
            }
            if (target!=SIZE_MAX) std::rotate(reachable.begin(),std::find(reachable.begin(),reachable.end(),target),reachable.end());
            break;
        }
        if (manualTarget && current==previousRoom && std::find(reachable.begin(),reachable.end(),previousTarget)!=reachable.end())
            target=previousTarget;
        else manualTarget=false;
    }
}
