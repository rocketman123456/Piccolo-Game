#include "room_decor.h"
#include "house_panel.h"
#include "runtime/core/base/macro.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/ui/world_overlay.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/ui/ui_document.h"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <utility>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        constexpr float rad=.01745329252f;
        constexpr auto mint=rgba(133,242,183), coral=rgba(255,129,104), chalk=rgba(249,241,206);
        constexpr const char* mounts[]={"","floor","table","wall","ceiling","rug"};
        constexpr const char* filters[]={"全部家具","落地家具","桌面小物","壁挂家具","吊顶家具","地毯与坐垫"};
        Vector2 rotate(Vector2 v,float degrees)
        {
            const float c=std::cos(degrees*rad),s=std::sin(degrees*rad);
            return {v.x*c-v.y*s,v.x*s+v.y*c};
        }
        template<class L> auto locate(L& l,const std::string& id)
        { return std::find_if(l.pieces.begin(),l.pieces.end(),[&](const Piece& p){return p.id==id;}); }
        void segment(GameCanvas& c,Vector2 a,Vector2 b,UIColor color,float width)
        {
            const auto d=b-a;
            const float len=std::hypot(d.x,d.y);
            if (len==0) return;
            const Vector2 n(-d.y*width/(2*len),d.x*width/(2*len));
            c.quad(a-n,b-n,b+n,a+n,color);
        }
        auto owned(const Layout& layout)
        {
            auto out=layout.stock;
            for (const auto& p : layout.pieces) if (!p.fromBag) ++out[p.type];
            return out;
        }
    }

    struct RoomDecor::State
    {
        UIDocument doc;
        bool loaded=false,exit=false,previewDirty=true,rowsDirty=true,rebuild=false;
        std::vector<RoomPose> occupants;
        std::vector<RoomState> undo,redo;
        std::vector<std::string> rows,under;
        std::set<std::string> group;
        std::string held,type,selected,preset,style,message,reason;
        int page=0,mode=0,filter=0,grid=0,row=-1;
        float angle=0,height=1.55f;
        bool bag=false,building=false;
        HousePanel house;
        float footZ=0;
        std::vector<int> actions;
        Json::array items;
        int cursor=0;
        bool menu() const {return !actions.empty();}
        Vector2 origin{},forward{0,1},offset{},previewPoint{};
        Vector2 targetPoint(const Furniture& f) const
        {
            const auto at=origin+forward*(1.5f+offset.y)+Vector2(forward.y,-forward.x)*offset.x;
            if (f.mount=="table" || f.mount=="wall") return at;
            return {Room::snap(at.x,grid),Room::snap(at.y,grid)};
        }

        std::vector<int> keys;
        RoomState preview;

        bool holding() const {return !type.empty();}
        void dropHand()
        { held.clear();type.clear();rebuild=rowsDirty=previewDirty=true;reason.clear();preview={};offset={};spots.clear();mapDirty=true; }
        void escape()
        {
            keys.clear();row=-1;
            message.clear();
            if (building) building=false;
            else if (menu()) actions.clear();
            else if (bag) bag=false;
            else if (holding()) {dropHand();message="已放回，草案未改变";}
            else exit=true;
        }
        void propose(const RoomCatalog& c,const RoomState& draft)
        {
            if (!holding()) return;
            const auto at=targetPoint(c.furniture.at(type));
            if (!previewDirty && at==previewPoint) return;
            previewPoint=at;previewDirty=false;
            candidate(c,draft,preview,at,height);
            reason=rejection(c,draft,preview);
        }
        void candidate(const RoomCatalog& c,const RoomState& draft,RoomState& next,Vector2 at,float level,bool snap=true) const
        {
            next=draft;
            auto& l=next.layout;
            Piece p;
            if (held.empty())
            {
                p.type=type;
                for (size_t n=1;;++n) {p.id=type+"_"+std::to_string(n); if (locate(l,p.id)==l.pieces.end()) break;}
                p.fromBag=true;
            }
            else p=*locate(l,held);
            p.storey=house.storey;
            c.attach(draft,p,{at.x,at.y,level,angle},snap,grid);
            if (held.empty()) {l.pieces.push_back(std::move(p));return;}
            {
                auto original=locate(l,held);
                if (group.count(held)) for (auto& q : l.pieces)
                {
                    if (q.id==held || !group.count(q.id) || !q.parent.empty()) continue;
                    const auto rel=rotate({q.x-original->x,q.y-original->y},p.angle-original->angle);
                    q.x=Room::snap(p.x+rel.x,grid);q.y=Room::snap(p.y+rel.y,grid);q.angle=std::remainder(q.angle+p.angle-original->angle,360.f);
                }
                *original=std::move(p);
            }
        }
        std::string rejection(const RoomCatalog& c,const RoomState& draft,const RoomState& next) const
        {
            auto error=c.validate(next.room,next.layout,occupants);
            if (error.empty() && !mayEdit(draft,next)) return "家具已锁定或仓库数量不足";
            return error;
        }
        struct Spot {RoomPose pose; int face; bool valid;};
        std::vector<Spot> spots;
        bool mapDirty=true;
        static int faceOf(float angle) {return angle==0?0:angle==180?1:angle==90?2:3;}
        void mapRoom(const RoomCatalog& c,const RoomState& draft,const Furniture& f)
        {
            if (!mapDirty) return;
            spots.clear();mapDirty=false;
            const auto& r=draft.room;
            const bool wall=f.mount=="wall";
            const float step=Room::spacing(grid);
            const float base=house.storey*r.height;
            RoomState probe=preview;
            const bool full=furnishingCount(c,probe.layout)>roomCapacity(r);
            const size_t index=held.empty()?probe.layout.pieces.size()-1:locate(probe.layout,held)-probe.layout.pieces.begin();
            auto sample=[&](float x,float y,float z,float yaw,int face=-1) {
                bool valid=false;
                RoomPose marker{x,y,base+.035f,yaw};
                if (wall) marker.z=base+z+f.h/2;
                else if (f.mount=="ceiling") marker.z=base+r.ceilingZ()-.035f;
                if (!full && (!wall || z>=.1f))
                {
                    if (group.size()>1) candidate(c,draft,probe,{x,y},z,false);
                    auto& p=probe.layout.pieces[index];
                    if (wall) {p.x=x;p.y=y;p.wallHeight=z;p.angle=yaw;}
                    else if (group.size()<=1) c.attach(draft,p,{x,y,z,yaw},f.mount=="table",grid);
                    if (f.mount!="table" || !p.parent.empty())
                    {
                        if (f.mount=="table") marker.z=localPose(c,r,probe.layout,p).z+.01f;
                        valid=c.validate(r,probe.layout,occupants).empty() && (held.empty() || mayEdit(draft,probe));
                    }
                }
                spots.push_back({marker,face,valid});
            };
            if (wall && !r.plot)
            {
                const float in=r.shell.wall+.01f+f.d/2;
                for (int face=0;face<4;++face)
                {
                    const float length=face<2?r.w:r.d;
                    for (int i=0;i*step<length;++i) for (int j=0;j*step<r.ceilingZ();++j)
                    {
                        float u=i*step,z=j*step;
                        sample(face<2?u-r.w/2:face==2?in-r.w/2:r.w/2-in,face<2?(face==0?r.d-in:in):u,z,
                               face==0?0:face==1?180:face==2?90:-90,face);
                    }
                }
            }
            if (wall)
            {
                for (const auto& q:draft.layout.pieces) if (q.storey==house.storey && c.furniture.at(q.type).mount=="edge")
                    for (float a:{q.angle,q.angle+180}) for (int i=0;i*step<c.furniture.at(q.type).w;++i)
                    {
                        auto v=rotate({i*step-c.furniture.at(q.type).w/2,-.09f-f.d/2},a);
                        sample(q.x+v.x,q.y+v.y,r.hang(height,f.h,grid),a);
                    }
            }
            else for (int j=0;j*step<r.d;++j) for (int i=0;i*step<r.w;++i)
                sample(i*step-r.w/2,j*step,height,angle);
        }
        void availability(const Room& r,const Furniture& f,RoomPose target,const Matrix4x4* vp,
                          Vector2 start,Vector2 size,GameCanvas& canvas) const
        {
            const bool wall=f.mount=="wall" && !r.plot && std::none_of(spots.begin(),spots.end(),[](const Spot& s){return s.face<0;});
            const float step=Room::spacing(grid);
            const float scale=std::min({1.f,size.x/960,size.y/620});
            const Vector2 panel=start+Vector2(12,12)*scale;
            const float width=210*scale,row=68*scale;
            const float unit=std::min(width/r.w,width/r.d);
            const Vector2 center=panel+Vector2(117,145)*scale;
            const auto floorPoint=[&](float x,float y) {return center+Vector2(x,r.d/2-y)*unit;};
            auto wallPoint=[&](int face,RoomPose p) {
                // Each elevation is viewed from inside the room.
                const float t=face<2?.5f+p.x/r.w:p.y/r.d;
                return panel+Vector2(12*scale+width*((face==1 || face==3)?1-t:t),
                                     (51+68*face+44*(1-p.z/r.height))*scale);
            };
            if (vp)
            {
                GameCanvas::Clip clip(start,start+size);
                for (const auto& spot : spots)
                {
                    const auto world=worldPose(r,spot.pose);
                    auto corner=[&](float x,float y) {
                        const bool vertical=f.mount=="wall";
                        const auto v=rotate({x*step*.47f,vertical?-f.d*.5f-.015f:y*step*.47f},vertical?world.angle:r.yaw);
                        const auto p=*vp*Vector4(world.x+v.x,world.y+v.y,world.z+(vertical?y*step*.47f:0.f),1.f);
                        if (p.w<.03f) return std::optional<Vector2>{};
                        return std::optional<Vector2>{start+Vector2((1+p.x/p.w)*size.x*.5f,(1+p.y/p.w)*size.y*.5f)};
                    };
                    auto a=corner(-1,-1),b=corner(1,-1),d=corner(1,1),e=corner(-1,1);
                    if (!a || !b || !d || !e) continue;
                    canvas.quad(*a,*b,*d,*e,spot.valid?rgba(68,231,161,74):rgba(244,85,79,53));
                }
            }
            canvas.fill(panel,panel+Vector2(234,wall?316:262)*scale,rgba(15,32,35,226),10*scale);
            canvas.text(panel+Vector2(12,8)*scale,mint,wall?"四面墙":f.mount=="wall"?"墙段":f.mount=="ceiling"?"吊顶":f.mount=="table"?"支撑面":"落点",0,15*scale);
            canvas.text(panel+Vector2(92,8)*scale,mint,"绿 可用",0,14*scale);
            canvas.text(panel+Vector2(162,8)*scale,coral,"红 受阻",0,14*scale);
            constexpr auto bed=rgba(50,71,73),green=rgba(74,196,144);
            if (wall)
            {
                constexpr const char* labels[]={"后墙","前墙","左墙","右墙"};
                for (int face=0;face<4;++face)
                {
                    canvas.text(panel+Vector2(12*scale,33*scale+face*row),chalk,labels[face],0,13*scale);
                    const auto a=panel+Vector2(12*scale,51*scale+face*row);
                    canvas.fill(a,a+Vector2(width,44*scale),bed);
                }
            }
            else canvas.fill(floorPoint(-r.w/2,r.d),floorPoint(r.w/2,0),bed);
            for (const auto& spot : spots)
            {
                if (!wall && spot.face>=0 && std::abs(spot.pose.z-r.hang(height,f.h,grid)-f.h/2)>step/2) continue;
                const auto at=wall?wallPoint(spot.face,spot.pose):floorPoint(spot.pose.x,spot.pose.y);
                const auto half=wall?Vector2(width*step*.5f/(spot.face<2?r.w:r.d),22*step*scale/r.height):Vector2(unit*step*.5f);
                const auto pad=half*.94f;
                canvas.fill(at-pad,at+pad,spot.valid?green:rgba(197,76,76));
            }
            if (!wall)
            {
                const auto at=floorPoint(origin.x,origin.y);
                const Vector2 dir(forward.x,-forward.y),side(-dir.y,dir.x);
                canvas.triangle(at+dir*(9*scale),at+(side-dir)*(5*scale),at-(dir+side)*(5*scale),chalk);
            }
            const float gap=std::min(r.w/2-std::abs(target.x),std::min(target.y,r.d-target.y));
            if (!wall || gap<=r.shell.wall+.01f+f.d/2+.001f)
            {
                target.z+=f.h/2;
                const auto at=wall?wallPoint(faceOf(target.angle),target):floorPoint(target.x,target.y);
                auto corner=[&](float i,float j) {
                    if (wall) return at+Vector2(i*f.w*width/(faceOf(target.angle)<2?r.w:r.d),j*f.h*44*scale/r.height)*.5f;
                    auto v=rotate({i*f.w/2,j*f.d/2},target.angle);
                    return at+Vector2(v.x,-v.y)*unit;
                };
                for (float k:{-1.f,1.f})
                {
                    segment(canvas,corner(k,-1),corner(k,1),chalk,2*scale);
                    segment(canvas,corner(-1,k),corner(1,k),chalk,2*scale);
                }
                canvas.circle(at,5*scale,rgba(15,32,35));
                canvas.circle(at,3.5f*scale,reason.empty()?mint:coral);
            }
        }
        void record(RoomState& draft,RoomState next)
        {
            if (undo.size()==64) undo.erase(undo.begin());
            undo.push_back(std::move(draft));draft=std::move(next);redo.clear();dropHand();
            rowsDirty=true;
        }
        bool change(const RoomCatalog& c,RoomState& draft,RoomState next)
        {
            message=c.validate(next.room,next.layout,occupants);
            if (message.empty() && !mayEdit(draft,next)) message="受保护的家具、柜内物品或仓库数量不允许此操作";
            if (!message.empty()) return false;
            record(draft,std::move(next));return true;
        }
        void arm(const RoomCatalog& c,const RoomState& draft,const Piece& p)
        {
            if (p.locked) {message="这件家具已锁定";return;}
            if (!group.count(p.id)) group.clear();
            held=selected=p.id;type=p.type;
            const auto pose=localPose(c,draft.room,draft.layout,p);
            offset={};angle=pose.angle;height=p.wallHeight;rebuild=true;
            mapDirty=previewDirty=true;message.clear();
        }
        void updateCursor()
        {
            Json::array rows=items;
            auto item=rows[cursor].object_items();
            item["selected"]=true;
            item["text"]="> "+item["text"].string_value();
            rows[cursor]=std::move(item);
            doc.set("actions",std::move(rows));
        }
        void takeOrPlace(const RoomCatalog& c,RoomState& draft)
        {
            if (holding())
            {
                propose(c,draft);
                if (!reason.empty()) {message.clear();return;}
                selected=held.empty()?preview.layout.pieces.back().id:held;
                record(draft,std::move(preview));message="已放下 · 保存布置后生效";
            }
            else if (!under.empty())
            {
                const auto& p=*locate(draft.layout,selected.empty() || std::find(under.begin(),under.end(),selected)==under.end()?under.front():selected);
                if (ImGui::GetIO().KeyShift && !p.locked && p.parent.empty() && c.furniture.at(p.type).mount!="wall")
                {
                    if (!group.erase(p.id)) group.insert(p.id);
                    selected=p.id;message="组合已选 "+std::to_string(group.size())+" 件";
                }
                else
                {
                    const auto& f=c.furniture.at(p.type);
                    items.clear();
                    auto add=[&](int key,const std::string& text) {
                        actions.push_back(key);
                        items.emplace_back(Json::object{{"text",std::to_string(actions.size())+"    "+text}});
                    };
                    cursor=0;
                    if (!p.locked)
                    {
                        add(GLFW_KEY_E,f.mount=="wall"?"移动 / 调整高度":"移动");
                        if (f.mount!="wall") add(GLFW_KEY_R,"原地旋转");
                    }
                    add(GLFW_KEY_C,"从背包复制同款");
                    if (!p.locked && p.contents.empty() && p.npc && p.event.empty() &&
                        std::none_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& q){return q.parent==p.id;}))
                        add(GLFW_KEY_X,p.fromBag?"收回背包":"收回仓库");
                    if (f.action=="switch") add(GLFW_KEY_L,p.on?"关灯":"开灯");
                    if (!p.locked && p.parent.empty() && f.mount!="wall") add(GLFW_KEY_SPACE,group.count(p.id)?"移出组合":"加入组合");
                    doc.set("target",f.name+(p.locked?" · 已锁定":!p.contents.empty()?" · 柜内有物":""));
                    updateCursor();
                }
            }
            else {selected.clear();group.clear();message.clear();}
        }
        void store(const RoomCatalog& c,RoomState& draft)
        {
            if (holding() && held.empty()) {dropHand();return;}
            const auto it=locate(draft.layout,selected);
            if (it==draft.layout.pieces.end()) return;
            if (!it->contents.empty()) {message="请先清空柜内物品";return;}
            for (const auto& q : draft.layout.pieces) if (q.parent==it->id) {message="请先收起上方的小物";return;}
            RoomState next=draft;
            if (!it->fromBag) ++next.layout.stock[it->type];
            next.layout.pieces.erase(locate(next.layout,selected));
            if (change(c,draft,std::move(next))) {group.clear();selected.clear();message="已收回家具";}
        }
        void rebuildRows(const RoomCatalog& c)
        {
            rows.clear();
            if (!mode)
            {
                for (const auto& [id,f] : c.furniture) if (!buildingPart(f) && (!filter || f.mount==mounts[filter])) rows.push_back(id);
            }
            else for (const auto& [id,name] : mode==1?c.presets:c.styles) rows.push_back(id);
            const int pages=std::max(1,(int(rows.size())+6)/7);
            page=(page%pages+pages)%pages;
            Json::array visible;
            for (size_t i=page*7;i<rows.size() && i<size_t(page+1)*7;++i)
            {
                const auto& id=rows[i];
                const auto text=mode==1?c.presets.at(id):mode==2?c.styles.at(id):c.furniture.at(id).name;
                visible.emplace_back(Json::object{{"text",std::to_string(i%7+1)+"   "+text},{"selected",mode==1?id==preset:mode==2?id==style:id==type}});
            }
            doc.set("rows",std::move(visible));doc.set("page",std::to_string(page+1)+" / "+std::to_string(pages));
            doc.set("mode",mode==1?"[M] 布局模板":mode==2?"[M] 房间风格":"[M] 随身家具 · 无限取用");
            doc.set("filter",mode?"[Tab] 套用模板与风格":std::string("[Tab] 分类  /  ")+filters[filter]);rowsDirty=false;
        }
        void choose(const std::string& id)
        {
            if (mode) { (mode==1?preset:style)=id;message="按 Tab 套用所选模板与风格"; }
            else
            {
                dropHand();group.clear();selected.clear();type=id;angle=0;height=1.55f;bag=false;message.clear();

            }
            rowsDirty=true;
        }
        bool command(int k,const RoomCatalog& c,RoomState& draft)
        {
            if (menu())
            {
                if (k==GLFW_KEY_UP || k==GLFW_KEY_DOWN || k==GLFW_KEY_TAB)
                {
                    cursor=(cursor+(k==GLFW_KEY_UP?-1:1)+int(actions.size()))%int(actions.size());
                    updateCursor();
                    return false;
                }
                if (k==GLFW_KEY_E || k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER) k=actions[cursor];
                else if (k>=GLFW_KEY_1 && k<GLFW_KEY_1+int(actions.size())) k=actions[k-GLFW_KEY_1];
                else if (std::find(actions.begin(),actions.end(),k)==actions.end()) return false;
                actions.clear();
                if (k==GLFW_KEY_E) {arm(c,draft,*locate(draft.layout,selected));return false;}
                if (k==GLFW_KEY_SPACE)
                {
                    if (!group.erase(selected)) group.insert(selected);
                    message="组合已选 "+std::to_string(group.size())+" 件";return false;
                }
            }
            if (k==GLFW_KEY_H)
            {
                building=!building;bag=false;dropHand();selected.clear();group.clear();return false;
            }
            if (building && (k==GLFW_KEY_B || k==GLFW_KEY_I)) building=false;
            if (building && k!=GLFW_KEY_Z && k!=GLFW_KEY_Y && k!=GLFW_KEY_ENTER && k!=GLFW_KEY_KP_ENTER) return false;
            if (k==GLFW_KEY_B || k==GLFW_KEY_I)
            {
                bag=!bag;
                if (bag && mode) {mode=page=0;rowsDirty=true;}
                return false;
            }
            if (bag)
            {
                if (k==GLFW_KEY_M && !draft.room.plot) {mode=(mode+1)%3;page=0;rowsDirty=true;}
                if (k==GLFW_KEY_TAB) {if (mode) row=-2;else {filter=(filter+1)%6;page=0;rowsDirty=true;}}
                if (k==GLFW_KEY_PAGE_DOWN || k==GLFW_KEY_PAGE_UP || k==GLFW_KEY_LEFT || k==GLFW_KEY_RIGHT)
                {page+=(k==GLFW_KEY_PAGE_DOWN || k==GLFW_KEY_RIGHT)?1:-1;rowsDirty=true;}
                if (k>=GLFW_KEY_1 && k<=GLFW_KEY_7) {const size_t i=page*7+k-GLFW_KEY_1;if (i<rows.size()) choose(rows[i]);}
                return false;
            }
            if (k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER)
            {
                if (holding()) {message="先确认放下或放回手持家具";return false;}
                message=c.validate(draft.room,draft.layout,occupants);return message.empty();
            }
            if (k==GLFW_KEY_E) {takeOrPlace(c,draft);return false;}
            if (k==GLFW_KEY_X || k==GLFW_KEY_DELETE) {store(c,draft);return false;}
            if (k==GLFW_KEY_Z || k==GLFW_KEY_Y)
            {
                const bool forward=k==GLFW_KEY_Y || ImGui::GetIO().KeyShift;
                auto& from=forward?redo:undo;auto& to=forward?undo:redo;
                dropHand();
                if (!from.empty()) {to.push_back(std::move(draft));draft=std::move(from.back());from.pop_back();selected.clear();group.clear();message=forward?"已重做":"已撤销";rowsDirty=true;}
                return false;
            }
            if (k==GLFW_KEY_TAB && !under.empty() && !holding())
            {
                auto i=std::find(under.begin(),under.end(),selected);
                selected=i==under.end() || ++i==under.end()?under.front():*i;message=c.furniture.at(locate(draft.layout,selected)->type).name;return false;
            }
            if (k==GLFW_KEY_G) {grid=(grid+1)%3;mapDirty=previewDirty=true;message=std::string("吸附：")+(grid==0?"1/8 米":grid==1?"1/16 米":"1/32 米");}
            if (holding() && (k==GLFW_KEY_LEFT || k==GLFW_KEY_RIGHT || k==GLFW_KEY_UP || k==GLFW_KEY_DOWN))
            {
                const float step=Room::spacing(grid);
                const auto& f=c.furniture.at(type);
                if (f.mount=="wall" && (k==GLFW_KEY_UP || k==GLFW_KEY_DOWN))
                {
                    height=draft.room.hang(draft.room.hang(height,f.h,grid)+(k==GLFW_KEY_UP?step:-step),f.h,grid);
                    if (draft.room.plot || std::any_of(spots.begin(),spots.end(),[](const Spot& s){return s.face<0;})) mapDirty=true;
                    previewDirty=true;return false;
                }
                offset+=Vector2(float((k==GLFW_KEY_RIGHT)-(k==GLFW_KEY_LEFT)),float((k==GLFW_KEY_UP)-(k==GLFW_KEY_DOWN)))*step;
                const float reach=std::hypot(draft.room.w,draft.room.d);
                offset.x=std::clamp(offset.x,-reach,reach);
                offset.y=std::clamp(offset.y,-reach,reach);
            }
            auto p=locate(draft.layout,selected);
            if (k==GLFW_KEY_R)
            {
                if (!holding() && p==draft.layout.pieces.end()) return false;
                if (c.furniture.at(holding()?type:p->type).mount=="wall") {message="挂件自动朝向室内";return false;}
                const float turn=ImGui::GetIO().KeyShift?15.f:90.f;
                if (holding()) {angle=std::remainder(angle+turn,360.f);mapDirty=previewDirty=true;}
                else
                {
                    auto next=draft;auto& q=*locate(next.layout,selected);
                    q.angle=std::remainder(q.angle+turn,360.f);change(c,draft,std::move(next));
                }
            }
            if (k==GLFW_KEY_C && p!=draft.layout.pieces.end())
            {
                dropHand();group.clear();selected.clear();type=p->type;height=p->wallHeight;
                angle=localPose(c,draft.room,draft.layout,*p).angle;
            }
            if (k==GLFW_KEY_L && p!=draft.layout.pieces.end() && c.furniture.at(p->type).action=="switch")
            {auto next=draft;auto& q=*locate(next.layout,p->id);q.on=!q.on;change(c,draft,std::move(next));}
            return false;
        }
        void focus(const RoomCatalog& c,const RoomState& draft)
        {
            if (holding() || building) return;
            under.clear();
            float best=1e6f;
            for (const auto& p : draft.layout.pieces)
            {
                const auto& f=c.furniture.at(p.type);
                if (buildingPart(f) || p.storey!=house.storey) continue;
                const auto pose=localPose(c,draft.room,draft.layout,p);
                const auto d=Vector2(pose.x,pose.y)-origin;
                const float along=d.dotProduct(forward);
                if (along<0 || d.squaredLength()>5.76f) continue;
                const auto v=rotate(d-forward*std::clamp(along,.4f,1.7f),-pose.angle);
                if (std::abs(v.x)>f.w*.5f+.24f || std::abs(v.y)>f.d*.5f+.24f) continue;
                under.push_back(p.id);
                const float score=(d-forward*1.5f).squaredLength();
                if (score<best) {best=score;std::swap(under.front(),under.back());}
            }
            if (std::find(under.begin(),under.end(),selected)==under.end())
            {
                actions.clear();selected=under.empty()?"":under.front();
            }
        }
        void highlight(const RoomCatalog& c,const RoomState& draft,const RoomState& scene,Vector2 start,Vector2 size)
        {
            const auto& l=scene.layout;
            const auto it=holding() && held.empty()?l.pieces.end()-1:locate(l,selected);
            if (it==l.pieces.end()) return;
            auto camera=g_runtime_global_context.m_render_system->getRenderCamera();
            const auto local=localPose(c,scene.room,l,*it);
            const auto pose=worldPose(scene.room,local);
            const auto& f=c.furniture.at(it->type);
            const auto color=!holding()?chalk:reason.empty()?mint:coral;
            GameCanvas canvas;
            const auto vp=camera?camera->getPersProjMatrix()*camera->getViewMatrix():Matrix4x4::IDENTITY;
            if (holding() && !bag)
            {
                mapRoom(c,draft,f);
                availability(draft.room,f,local,camera?&vp:nullptr,start,size,canvas);
            }
            if (!camera) return;
            for (float i : {-1.f,1.f}) for (float j : {-1.f,1.f})
            {
                auto corner=[&](float dx,float dy) {
                    const bool wall=f.mount=="wall";
                    auto v=rotate({i*(f.w*.5f+.035f-dx),wall?-f.d*.5f-.05f:j*(f.d*.5f+.035f-dy)},pose.angle);
                    const float z=wall?f.h*.5f+j*(f.h*.5f+.035f-dy):.035f;
                    return projectLabel(vp,{pose.x+v.x,pose.y+v.y,pose.z+z},start,size);
                };
                auto a=corner(0,0), b=corner(std::min(.24f,f.w*.5f),0), d=corner(0,std::min(.24f,(f.mount=="wall"?f.h:f.d)*.5f));
                if (a && b) segment(canvas,*a,*b,color,3);
                if (a && d) segment(canvas,*a,*d,color,3);
            }
        }
    };

    RoomDecor::RoomDecor():state(std::make_unique<State>()) {}
    RoomDecor::~RoomDecor()=default;
    void RoomDecor::reset() {state=std::make_unique<State>();}
    void RoomDecor::setOccupants(std::vector<RoomPose> positions) {state->occupants=std::move(positions);state->mapDirty=state->previewDirty=true;}
    void RoomDecor::aim(RoomPose foot,RoomPose direction)
    {
        auto& s=*state;
        s.footZ=foot.z;s.origin={foot.x,foot.y};s.forward={direction.x,direction.y};
    }
    const RoomState& RoomDecor::scene(const RoomState& draft) const {return state->holding()?state->preview:draft;}
    bool RoomDecor::takeRebuild() {return std::exchange(state->rebuild,false);}
    bool RoomDecor::moving(const Piece& p) const
    {
        const auto& s=*state;
        if (!s.holding()) return false;
        if (s.held.empty()) return p.id==s.preview.layout.pieces.back().id;
        const auto& layout=s.preview.layout;
        const Piece* q=&p;
        for (size_t depth=0;depth<layout.pieces.size();++depth)
        {
            if (q->id==s.held || s.group.count(q->id)) return true;
            if (q->parent.empty()) return false;
            const auto parent=locate(layout,q->parent);
            if (parent==layout.pieces.end()) return false;
            q=&*parent;
        }
        return false;
    }
    bool RoomDecor::cancelled() const {return state->exit;}
    bool RoomDecor::browsing() const {return state->building || state->bag || state->menu();}
    void RoomDecor::key(int k) {if (k==GLFW_KEY_ESCAPE) state->escape();else state->keys.push_back(k);}
    bool RoomDecor::draw(float x,float y,float w,float h,const RoomCatalog& c,RoomState& draft,const std::string& notice)
    {
        if (w<=0 || h<=0 || cancelled()) return false;
        auto& s=*state;
        if (!s.loaded)
        {
            s.loaded=s.doc.load(c.root.parent_path()/"ui/room-decor.ui.json");
            if (!s.loaded) {LOG_ERROR("{}",s.doc.error());s.exit=true;return false;}
            auto bind=[&](const char* id,int k){s.doc.on(id,[&s,k](int){s.keys.push_back(k);});};
            bind("save",GLFW_KEY_ENTER);bind("rotate",GLFW_KEY_R);bind("store",GLFW_KEY_X);bind("undo",GLFW_KEY_Z);bind("redo",GLFW_KEY_Y);
            s.doc.on("exit",[&s](int){s.escape();});
            bind("mode",GLFW_KEY_M);bind("filter",GLFW_KEY_TAB);bind("bag",GLFW_KEY_B);bind("use",GLFW_KEY_E);
            s.doc.set("templates",!draft.room.plot);
            bind("prev",GLFW_KEY_PAGE_UP);bind("next",GLFW_KEY_PAGE_DOWN);
            s.doc.on("row",[&s](int i){s.keys.push_back(GLFW_KEY_1+i);});
            s.preset=draft.room.preset;s.style=draft.room.style;
            if (draft.room.plot) s.house.storey=int(s.footZ>draft.room.height/2);
        }
        bool save=false;
        s.focus(c,draft);
        for (int key : s.keys)
        {
            if (s.bag && s.rowsDirty) s.rebuildRows(c);
            s.message.clear();
            save=s.command(key,c,draft);
            if (save) break;
            s.focus(c,draft);
        }
        s.keys.clear();
        if (s.building)
        {
            ImGui::SetNextWindowPos({x+12,y+12});
            ImGui::SetNextWindowSize({std::min(436.f,w-24),h-24});
            if (ImGui::Begin("住宅建造",nullptr,ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings))
            {
                auto command=[&](const char* label,int key) {if (ImGui::Button(label)) s.keys.push_back(key);};
                command("装修 H",GLFW_KEY_H);ImGui::SameLine();command("背包 I",GLFW_KEY_I);
                ImGui::SameLine();command("撤销 Z",GLFW_KEY_Z);ImGui::SameLine();command("重做 Y",GLFW_KEY_Y);
                ImGui::SameLine();command("保存",GLFW_KEY_ENTER);
                ImGui::TextWrapped("%s",!notice.empty()?notice.c_str():!s.message.empty()?s.message.c_str():"Esc 返回装修 · 再按 Esc 放弃草稿");
                RoomState next;
                if (s.house.draw(c,draft,next) && s.change(c,draft,std::move(next)))
                {s.selected.clear();s.group.clear();s.message="已修改草稿 · Enter 保存";}
            }
            ImGui::End();return save;
        }
        if (s.row==-2)
        {
            RoomState next{draft.room,c.generate(draft.room,s.preset,s.style)};next.room.preset=s.preset;next.room.style=s.style;
            next.layout.stock=owned(draft.layout);
            for (auto& p : next.layout.pieces)
            {
                auto stock=next.layout.stock.find(p.type);
                p.fromBag=stock==next.layout.stock.end() || !stock->second;
                if (!p.fromBag) --stock->second;
            }
            if (s.change(c,draft,std::move(next))) {s.bag=false;s.selected.clear();s.group.clear();s.message="已套用模板 · 可撤销";}
            s.focus(c,draft);
        }
        s.row=-1;
        s.propose(c,draft);
        if (s.bag && s.rowsDirty) s.rebuildRows(c);
        s.doc.set("bagOpen",s.bag);s.doc.set("menuOpen",s.menu());s.doc.set("tools",!browsing());s.doc.set("browsing",browsing());
        s.doc.set("use",s.holding()?"E  确认摆放":"E  家具操作");
        if (s.menu()) s.doc.set("choice","上下选择 · E 确认");
        s.highlight(c,draft,scene(draft),{x,y},{w,h});
        s.doc.set("capacity",std::to_string(draft.room.plot?s.house.storey+1:draft.room.floor)+" 楼  ·  家具  "+std::to_string(furnishingCount(c,draft.layout))+" / "+std::to_string(roomCapacity(draft.room))+" 件");
        std::string status=notice;
        if (status.empty() && s.holding()) status=c.furniture.at(s.type).name+"  ·  "+(s.reason.empty()?"可以放下":s.reason);
        if (status.empty() && !s.selected.empty()) status=c.furniture.at(locate(draft.layout,s.selected)->type).name+"  ·  [E] 家具操作   [Tab] 切换目标";
        if (status.empty()) status="[H] 建造 / 改建   [B] 家具背包   [E] 家具操作";
        if (s.bag) status="随身背包  /  1-7 或点击取用   ·   左右翻页   ·   Tab 分类";
        if (s.menu()) status="选择家具操作  /  点击或按数字键   ·   Esc 返回";
        if (s.holding() && !browsing()) status+=c.furniture.at(s.type).mount=="ceiling"?
            "   ·   绿格正上方可挂":c.furniture.at(s.type).mount=="wall"?"   ·   绿格中心可挂":"   ·   绿格中心可放";
        s.doc.set("status",status);
        const char* controls=browsing()?"Esc 返回布置":s.holding() && c.furniture.at(s.type).mount=="wall"?
            "靠近墙面自动吸附   上下调高度   左右微调   E 挂上   Esc 取消":
            "WASD 移动   方向键微调   R 旋转   G 吸附   左 Alt 切换鼠标";
        s.doc.set("controls",s.message.empty()?controls:s.message);
        const auto& window=g_runtime_global_context.m_window_system;
        s.doc.draw({x,y},{w,h},!window || !window->getFocusMode(),std::min({1.f,w/960.f,h/620.f}));
        return save && !s.exit;
    }
}
