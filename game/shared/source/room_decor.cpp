#include "room_decor.h"
#include <charconv>
#include <fstream>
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
        constexpr const char* categories[]={"全部","墙门窗","楼板屋顶","楼梯","蓝图"};
        constexpr const char* plans[]={"单层","双层","清空"};
        enum Category {All, Walls, Decks, Stairs, Plans};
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
        bool loaded=false,exit=false,previewDirty=true,rowsDirty=true,rebuild=true;
        std::vector<RoomPose> occupants;
        std::vector<RoomState> undo,redo;
        std::vector<std::string> rows,under;
        std::set<std::string> group;
        std::string held,type,selected,preset,style,message,reason;
        int page=0,mode=0,filter=0,grid=0,row=-1;
        float angle=0,height=1.55f;
        bool bag=false,building=false;
        int storey=0,footLevel=0,confirm=0,furniturePage=0;
        struct Span {unsigned char x,y,end; UIColor color;};
        std::map<std::string,std::vector<Span>> icons;
        int iconSize=0;
        bool loadIcons(const RoomCatalog& c)
        {
            std::ifstream file(c.root/"icons.json");
            std::string error;
            auto atlas=Json::parse(std::string(std::istreambuf_iterator<char>(file),{}),error);
            iconSize=atlas["size"].int_value();
            if (iconSize<=0 || iconSize>255) return false;
            for (const auto& [id,f]:c.furniture)
            {
                const auto& data=atlas["icons"][id].string_value();
                if (data.empty() || data.size()%12) return false;
                auto& spans=icons[id];spans.reserve(data.size()/12);
                for (size_t i=0;i<data.size();i+=12)
                {
                    unsigned char bytes[6];
                    for (int j=0;j<6;++j)
                    {
                        auto p=data.data()+i+2*j;
                        if (std::from_chars(p,p+2,bytes[j],16).ptr!=p+2) return false;
                    }
                    spans.push_back({bytes[0],bytes[1],bytes[2],rgba(bytes[3],bytes[4],bytes[5])});
                }
            }
            return true;
        }
        int category=All;
        int planStart=-1;
        void selectCategory(int index)
        {
            category=(index+int(std::size(categories)))%int(std::size(categories));
            bagCursor=page=0;rowsDirty=true;
        }
        int slotCount() const {return planStart>=0?planStart+3:std::min(9,int(rows.size())-page*9);}
        void paintBag(GameCanvas& canvas,UIRect rect,const RoomCatalog& c) const
        {
            const float pitch=rect.size.x/3,unit=pitch*(building?.61f:.76f)/iconSize;
            const auto pointer=GameCanvas::pointerPosition();
            for (int i=0;i<9;++i)
            {
                const auto pos=rect.pos+Vector2(i%3,i/3)*pitch;
                const size_t index=page*9+i;
                const auto v=pointer-pos;
                const bool hover=v.x>=0 && v.y>=0 && v.x<pitch && v.y<pitch;
                canvas.fill(pos+Vector2(2),pos+Vector2(pitch-2),i==bagCursor?rgba(245,195,101):index>=rows.size()?rgba(222,222,207):hover?rgba(145,202,176):rgba(205,218,204),6);
                if (index>=rows.size())
                {
                    if (planStart>=0 && i<slotCount())
                        canvas.text(pos+Vector2(pitch*.13f,pitch*.38f),rgba(30,62,54),std::to_string(i+1)+" "+plans[i-planStart],0,pitch*.18f);
                    continue;
                }
                const auto origin=pos+(building?Vector2(pitch*.195f,pitch*.06f):Vector2(pitch*.12f));
                if (building)
                {
                    const auto& name=c.furniture.at(rows[index]).name;
                    canvas.text(pos+Vector2(pitch*(.5f-.085f*(name.size()/3)),pitch*.70f),rgba(30,62,54),name,0,pitch*.17f);
                }
                for (auto run:icons.at(rows[index]))
                    canvas.fill(origin+Vector2(run.x,run.y)*unit,origin+Vector2(run.end,run.y+1)*unit,run.color);
                canvas.text(pos+Vector2(5,3),rgba(37,69,65),std::to_string(i+1),0,pitch*.16f);
            }
        }
        float footZ=0;
        std::vector<int> actions;
        Json::array items;
        int cursor=0,bagCursor=0;
        std::optional<Vector2> automatic;
        Vector2 anchor{},heading{};
        bool rebase=false;
        void pointAt(Vector2 target,bool switching=false)
        {
            automatic=target;anchor=origin;heading=forward;rebase=switching;offset={};
        }
        bool menu() const {return !actions.empty();}
        Vector2 origin{},forward{0,1},offset{},previewPoint{};
        Vector2 targetPoint(const Room& r,const Furniture& f) const
        {
            const auto at=automatic.value_or(origin+forward*1.5f)+forward*offset.y+Vector2(forward.y,-forward.x)*offset.x;
            if (buildingPart(f))
            {
                Piece p;p.x=at.x;p.y=at.y;p.angle=angle;
                snapBuilding(r,f,p);
                return {p.x,p.y};
            }
            if (f.mount=="table" || f.stackable || f.mount=="wall") return at;
            return {Room::snap(at.x,grid),Room::snap(at.y,grid)};
        }

        std::vector<int> keys;
        RoomState preview;

        bool holding() const {return !type.empty();}
        void dropHand()
        { held.clear();type.clear();rebuild=rowsDirty=previewDirty=true;reason.clear();preview={};automatic.reset();offset={};spots.clear();mapDirty=true; }
        void escape()
        {
            keys.clear();row=-1;
            message.clear();
            if (confirm) confirm=0;
            else if (menu()) actions.clear();
            else if (bag) bag=false;
            else if (holding()) {dropHand();message="已放回，草案未改变";}
            else exit=true;
        }
        void propose(const RoomCatalog& c,const RoomState& draft)
        {
            if (!holding()) return;
            const auto at=targetPoint(draft.room,c.furniture.at(type));
            if (!previewDirty && at==previewPoint) return;
            previewPoint=at;previewDirty=false;
            candidate(c,draft,preview,at,height);
            const auto& f=c.furniture.at(type);
            if (f.mount=="stairs" && hasAutoFloor(draft,storey+1))
            {
                auto cut=preview;
                openStairwell(c,cut.layout,held.empty()?cut.layout.pieces.back():*locate(cut.layout,held));
                reason=rejection(c,draft,cut);
            }
            else reason=rejection(c,draft,preview);
            mapRoom(c,draft,f);
            if (building || !reason.empty()) return;
            const auto& p=held.empty()?preview.layout.pieces.back():*locate(preview.layout,held);
            const auto pose=localPose(c,draft.room,preview.layout,p);
            const float step=Room::spacing(grid);
            for (const auto& spot:spots)
            {
                if (spot.valid) continue;
                if (f.mount=="wall")
                {
                    if (std::abs(std::remainder(spot.pose.angle-pose.angle,360.f))>.01f) continue;
                    const auto rel=rotate({spot.pose.x-pose.x,spot.pose.y-pose.y},-pose.angle);
                    if (std::abs(rel.y)>.001f || std::abs(rel.x)>=(f.w+step)/2-.001f ||
                        std::abs(spot.pose.z-pose.z-f.h/2)>=(f.h+step)/2-.001f) continue;
                }
                else if (!coversCell(pose,f,spot.pose,step)) continue;
                reason="外框覆盖了红格";break;
            }
        }
        void candidate(const RoomCatalog& c,const RoomState& draft,RoomState& next,Vector2 at,float level,bool snap=true) const
        {
            next=draft;
            auto& l=next.layout;
            Piece p;
            if (held.empty())
            {
                p.type=type;
                for (size_t n=building?l.pieces.size()+1:1;;++n) {p.id=type+"_"+std::to_string(n); if (locate(l,p.id)==l.pieces.end()) break;}
                p.fromBag=true;
            }
            else p=*locate(l,held);
            p.storey=storey;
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
        static bool hasAutoFloor(const RoomState& state,int level)
        {
            return std::any_of(state.layout.pieces.begin(),state.layout.pieces.end(),[level](const Piece& p){return p.storey==level && p.type=="build_floor" && p.id.rfind("auto_floor_",0)==0;});
        }
        struct Spot {RoomPose pose; int face; bool valid;};
        std::vector<Spot> spots;
        bool mapDirty=true;
        static int faceOf(float angle) {return angle==0?0:angle==180?1:angle==90?2:3;}
        void mapRoom(const RoomCatalog& c,const RoomState& draft,const Furniture& f)
        {
            if (!mapDirty && f.mount!="stairs") return;
            spots.clear();mapDirty=false;
            const auto& r=draft.room;
            const bool wall=f.mount=="wall";
            const float step=building?Room::cell:Room::spacing(grid);
            const float base=storey*r.height;
            RoomState probe{r,{}};
            HouseGrid fixed(r);
            // Validate a single tile at its true center, with the held item's vertical extent.
            // Keep the real catalog immutable and exclude the moving family from the obstacles.
            fixed.previewStairs=f.mount=="stairs";
            RoomCatalog tiles;
            tiles.furniture.emplace(type,f);
            auto& tile=tiles.furniture["@tile"]=f;
            const bool footprint=!building || f.mount=="edge";
            if (footprint)
            {
                tile.w=step;
                if (wall) tile.h=step;else tile.d=step;
                tile.colliders.clear();
            }
            std::set<std::string> moving=group;
            if (!held.empty()) moving.insert(held);
            bool more=true;
            while (more)
            {
                more=false;
                for (const auto& p:draft.layout.pieces)
                    if (moving.count(p.parent) && moving.insert(p.id).second) more=true;
            }
            bool canMove=true;
            for (const auto& p:draft.layout.pieces)
            {
                if (moving.count(p.id)) {if (p.locked) canMove=false;continue;}
                if (std::abs(p.storey-storey)>1) continue;
                const auto& part=c.furniture.at(p.type);
                tiles.furniture.try_emplace(p.type,part);
                if (buildingPart(part))
                {
                    fixed.add(r,part,p);
                }
                else if (p.storey==storey || (f.mount=="stairs" && p.storey==storey+1))
                {
                    probe.layout.pieces.push_back(p);
                    for (const auto& [id,n]:p.contents) tiles.furniture.try_emplace(id,c.furniture.at(id));
                }
            }
            Piece cell=held.empty()?preview.layout.pieces.back():*locate(preview.layout,held);
            if (f.mount=="stairs")
            {
                for (int j=0;j<fixed.ny;++j) for (int i=0;i<fixed.nx;++i)
                {
                    RoomPose pos{(i+.5f)*step-r.w/2,(j+.5f)*step,base+.035f,0};
                    spots.push_back({pos,-1,canMove && !fixed.stairBlocked(c,r,probe.layout,cell,i,j)});
                }
                return;
            }
            cell.contents.clear();
            if (footprint) cell.type="@tile";
            probe.layout.pieces.push_back(cell);
            auto& p=probe.layout.pieces.back();
            auto sample=[&](float x,float y,float z,float yaw,int face=-1) {
                RoomPose marker{x,y,base+(f.mount=="roof"?r.height:0.f)+.035f,yaw};
                if (wall)
                {
                    tile.h=std::min(step,r.ceilingZ()-z);
                    marker.z=base+z+step/2;
                    p.x=x;p.y=y;p.wallHeight=z;p.angle=yaw;
                }
                else
                {
                    tiles.attach(probe,p,{x,y,z,building?yaw:0.f},false,grid);
                    if (!p.parent.empty()) marker.z=localPose(tiles,r,probe.layout,p).z+.035f;
                    if (f.mount=="ceiling") marker.z=base+r.ceilingZ()-.035f;
                }
                const bool valid=canMove && (!wall || z>=.1f) && validatePlacement(tiles,r,probe.layout,occupants,&fixed).empty();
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
                        float u=(i+.5f)*step,z=j*step;
                        sample(face<2?u-r.w/2:face==2?in-r.w/2:r.w/2-in,face<2?(face==0?r.d-in:in):u,z,
                               face==0?0:face==1?180:face==2?90:-90,face);
                    }
                }
            }
            if (wall)
            {
                for (const auto& q:draft.layout.pieces) if (q.storey==storey && c.furniture.at(q.type).mount=="edge")
                    for (float a:{q.angle,q.angle+180}) for (int i=0;i*step<c.furniture.at(q.type).w;++i)
                    {
                        auto v=rotate({(i+.5f)*step-c.furniture.at(q.type).w/2,-(c.furniture.at(q.type).d+f.d)/2-.01f},a);
                        for (int j=0;j*step<r.ceilingZ();++j) sample(q.x+v.x,q.y+v.y,j*step,a);
                    }
            }
            else if (!footprint)
            {
                Piece first;first.x=-r.w/2;first.angle=angle;snapBuilding(r,f,first);
                for (float y=first.y;y<=r.d;y+=step) for (float x=first.x;x<=r.w/2;x+=step)
                    sample(x,y,height,angle);
            }
            else for (int j=0;j*step<r.d;++j) for (int i=0;i*step<r.w;++i)
                sample((i+.5f)*step-r.w/2,(j+.5f)*step,height,0);
        }
        void availability(const Room& r,const Furniture& f,RoomPose target,const Matrix4x4* vp,
                          Vector2 start,Vector2 size,GameCanvas& canvas) const
        {
            const bool wall=f.mount=="wall" && !r.plot && std::none_of(spots.begin(),spots.end(),[](const Spot& s){return s.face<0;});
            const float step=building?Room::cell:Room::spacing(grid);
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
                if (!wall && f.mount=="wall" && std::abs(spot.pose.z-storey*r.height-r.hang(height,f.h,grid)-f.h/2)>step/2) continue;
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
                    segment(canvas,corner(k,-1),corner(k,1),reason.empty()?mint:coral,2*scale);
                    segment(canvas,corner(-1,k),corner(1,k),reason.empty()?mint:coral,2*scale);
                }
                canvas.circle(at,5*scale,rgba(15,32,35));
                canvas.circle(at,3.5f*scale,reason.empty()?mint:coral);
            }
        }
        void record(RoomState& draft,RoomState next,bool repeat=false)
        {
            if (undo.size()==64) undo.erase(undo.begin());
            undo.push_back(std::move(draft));draft=std::move(next);redo.clear();
            if (repeat) rebuild=rowsDirty=previewDirty=mapDirty=true;
            else dropHand();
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
            held=selected=p.id;type=p.type;storey=p.storey;
            const auto pose=localPose(c,draft.room,draft.layout,p);
            automatic.reset();offset={};angle=pose.angle;height=p.wallHeight;rebuild=true;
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
                const auto& f=c.furniture.at(type);
                const bool repeat=held.empty() && buildingPart(f);
                if (repeat)
                {
                    // Advance along the material, not the camera axes.
                    const auto delta=rotate({f.w,0},angle);
                    pointAt(previewPoint+delta);
                }
                if (f.mount=="stairs")
                {
                    openStairwell(c,preview.layout,*locate(preview.layout,selected));
                }
                record(draft,std::move(preview),repeat);
                message=!repeat?"已放下 · 保存布置后生效":f.mount=="stairs"?"走近梯顶逐格铺板 · F 切上层 · P 铺满本层":
                    draft.room.plot && storey+1<Room::maxStoreys && f.mount=="edge"?"E 连放墙段 · F 切上层 · P 铺满本层 · Enter 保存":"E 连放 · R 旋转 · Esc 停止 · Enter 保存";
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
        void rebuildRows(const RoomCatalog& c,bool plot)
        {
            rows.clear();planStart=-1;
            if (building)
            {
                for (auto id:materials)
                {
                    const auto& mount=c.furniture.at(id).mount;
                    const int group=mount=="edge"?Walls:mount=="stairs"?Stairs:Decks;
                    if ((plot || group==Walls) && (category==All || category==group)) rows.emplace_back(id);
                }
                if (plot && (category==All || category==Plans)) planStart=int(rows.size());
            }
            else if (!mode)
            {
                for (const auto& [id,f] : c.furniture) if (!buildingPart(f) && (!filter || f.mount==mounts[filter])) rows.push_back(id);
            }
            else for (const auto& [id,name] : mode==1?c.presets:c.styles) rows.push_back(id);
            const int pages=std::max(1,(int(rows.size())+8)/9);
            page=(page%pages+pages)%pages;
            Json::array visible;
            if (mode) for (size_t i=page*9;i<rows.size() && i<size_t(page+1)*9;++i)
            {
                const auto& id=rows[i];
                const auto text=mode==1?c.presets.at(id):c.styles.at(id);
                visible.emplace_back(Json::object{{"text",(int(i%9)==bagCursor?"> ":"  ")+std::to_string(i%9+1)+"   "+text},{"selected",mode==1?id==preset:id==style}});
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
            if (k==GLFW_KEY_H || k==GLFW_KEY_I || k==GLFW_KEY_B)
            {
                const bool materials=k==GLFW_KEY_H;
                if (bag && building==materials) {bag=false;confirm=0;return false;}
                if (!building && !mode) furniturePage=page;
                if (holding()) dropHand();
                actions.clear();selected.clear();group.clear();confirm=mode=0;
                category=All;bagCursor=0;building=materials;page=building?0:furniturePage;bag=rowsDirty=true;
                return false;
            }
            if (confirm)
            {
                if (k==GLFW_KEY_E || k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER)
                {
                    RoomState next{draft.room,confirm==3?Layout{}:housePlan(draft.room,confirm==2)};
                    next.layout.stock=owned(draft.layout);
                    if (change(c,draft,std::move(next))) {bag=false;storey=0;selected.clear();message="已替换草稿 · Z 撤销 · Enter 保存";}
                    confirm=0;
                }
                return false;
            }
            if (draft.room.plot && !menu() && k==GLFW_KEY_P)
            {
                if (!held.empty()) {message="请先放回手持物品";return false;}
                auto next=draft;
                if (!fillFloor(c,next,storey)) {message="本层没有可补的空格";return false;}
                message=rejection(c,draft,next);
                if (message.empty())
                {
                    record(draft,std::move(next),holding());
                    message="已补齐本层楼板 · Z 撤销";
                }
                return false;
            }
            if (draft.room.plot && !menu() && (k==GLFW_KEY_F || k==GLFW_KEY_V))
            {
                if (!held.empty()) {message="请先放回手持物品";return false;}
                const int level=storey+(k==GLFW_KEY_F?1:-1);
                if (level<0 || level>=Room::maxStoreys) {message=level<0?"已在一楼":"最高为 16 楼";return false;}
                automatic.reset();offset={};
                if (level>storey && type=="build_stairs")
                {
                    const auto stair=locate(draft.layout,selected);
                    if (stair!=draft.layout.pieces.end() && stair->storey==storey && stair->type==type)
                    {
                        angle=stair->angle;pointAt({stair->x,stair->y},true);
                        message="已对准下层楼梯 · 确认续建，走动重新瞄准";
                    }
                }
                storey=level;selected.clear();group.clear();rebuild=mapDirty=previewDirty=true;
                if (storey && !holding() && !bag) {building=true;choose("build_floor");}
                return false;
            }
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
            if (bag)
            {
                if (building && (k==GLFW_KEY_TAB || k==GLFW_KEY_PAGE_DOWN || k==GLFW_KEY_PAGE_UP))
                {
                    if (draft.room.plot) selectCategory(category+(k==GLFW_KEY_PAGE_UP?-1:1));
                    return false;
                }
                const int count=slotCount();
                if (k==GLFW_KEY_LEFT || k==GLFW_KEY_RIGHT || k==GLFW_KEY_UP || k==GLFW_KEY_DOWN)
                {
                    const int stride=mode?1:3;
                    const int delta=k==GLFW_KEY_LEFT?-1:k==GLFW_KEY_RIGHT?1:k==GLFW_KEY_UP?-stride:stride;
                    bagCursor=std::clamp(bagCursor+delta,0,std::max(0,count-1));
                    rowsDirty=mode!=0;return false;
                }
                if (k==GLFW_KEY_E) k=GLFW_KEY_1+bagCursor;
                if (planStart>=0 && k>=GLFW_KEY_1+planStart && k<GLFW_KEY_1+count) {confirm=k-GLFW_KEY_1-planStart+1;return false;}
                if (building && k==GLFW_KEY_M) return false;
                if (k==GLFW_KEY_M && !draft.room.plot) {bagCursor=0;mode=(mode+1)%3;page=0;rowsDirty=true;}
                if (k==GLFW_KEY_TAB) {bagCursor=0;if (mode) row=-2;else {filter=(filter+1)%6;page=0;rowsDirty=true;}}
                if (k==GLFW_KEY_PAGE_DOWN || k==GLFW_KEY_PAGE_UP)
                {page+=k==GLFW_KEY_PAGE_DOWN?1:-1;bagCursor=0;rowsDirty=true;}
                if (k>=GLFW_KEY_1 && k<=GLFW_KEY_9) {const size_t i=page*9+k-GLFW_KEY_1;if (i<rows.size()) choose(rows[i]);}
                return false;
            }
            if (k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER)
            {
                if (holding() && building && held.empty()) dropHand();
                if (holding()) {message="先确认放下或放回手持家具";return false;}
                message=c.validate(draft.room,draft.layout,occupants);return message.empty();
            }
            if (building && held.empty() && k>=GLFW_KEY_1 && k<=(draft.room.plot?GLFW_KEY_6:GLFW_KEY_3))
            {
                const float turn=angle;
                choose(materials[k-GLFW_KEY_1]);angle=turn;
                return false;
            }
            if (k==GLFW_KEY_E) {takeOrPlace(c,draft);return false;}
            if (k==GLFW_KEY_X || k==GLFW_KEY_DELETE) {store(c,draft);return false;}
            if (k==GLFW_KEY_Z || k==GLFW_KEY_Y)
            {
                const bool forward=k==GLFW_KEY_Y || ImGui::GetIO().KeyShift;
                auto& from=forward?redo:undo;auto& to=forward?undo:redo;
                dropHand();
                if (!from.empty())
                {
                    to.push_back(std::move(draft));draft=std::move(from.back());from.pop_back();
                    selected.clear();group.clear();message=forward?"已重做":"已撤销";rowsDirty=true;
                    if (draft.room.plot)
                    {
                        int highest=0;
                        for (const auto& p:draft.layout.pieces) highest=std::max(highest,p.storey);
                        storey=std::min(storey,highest);
                    }
                }
                return false;
            }
            if (k==GLFW_KEY_TAB && !under.empty() && !holding())
            {
                auto i=std::find(under.begin(),under.end(),selected);
                selected=i==under.end() || ++i==under.end()?under.front():*i;message=c.furniture.at(locate(draft.layout,selected)->type).name;return false;
            }
            if (!building && k==GLFW_KEY_G) {grid=(grid+1)%3;mapDirty=previewDirty=true;message=std::string("吸附：")+(grid==0?"1/8 米":grid==1?"1/16 米":"1/32 米");}
            if (holding() && (k==GLFW_KEY_LEFT || k==GLFW_KEY_RIGHT || k==GLFW_KEY_UP || k==GLFW_KEY_DOWN))
            {
                const float step=building?Room::cell:Room::spacing(grid);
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
                const float turn=!building && ImGui::GetIO().KeyShift?15.f:90.f;
                if (holding()) {angle=std::remainder(angle+turn,360.f);mapDirty|=building;previewDirty=true;}
                else
                {
                    auto next=draft;auto& q=*locate(next.layout,selected);
                    q.angle=std::remainder(q.angle+turn,360.f);
                    if (building) snapBuilding(next.room,c.furniture.at(q.type),q);
                    change(c,draft,std::move(next));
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
            if (holding() || bag) return;
            under.clear();
            float best=1e6f;
            for (const auto& p : draft.layout.pieces)
            {
                const auto& f=c.furniture.at(p.type);
                if (buildingPart(f)!=building || p.storey!=storey) continue;
                const auto pose=localPose(c,draft.room,draft.layout,p);
                const auto d=Vector2(pose.x,pose.y)-origin;
                const float along=d.dotProduct(forward);
                if (!building && (along<0 || d.squaredLength()>5.76f)) continue;
                const auto v=rotate(d-forward*(building?1.5f:std::clamp(along,.4f,1.7f)),-pose.angle);
                if (std::abs(v.x)>f.w*.5f+.24f || std::abs(v.y)>f.d*.5f+.24f) continue;
                under.push_back(p.id);
                const float score=(d-forward*1.5f).squaredLength()+(f.mount=="slab"?1.f:0.f);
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
                availability(draft.room,f,local,camera?&vp:nullptr,start,size,canvas);
            }
            if (!camera) return;
            for (float i : {-1.f,1.f}) for (float j : {-1.f,1.f})
            {
                auto corner=[&](float dx,float dy) {
                    const bool wall=f.mount=="wall";
                    auto v=rotate({i*(f.w*.5f-dx),wall?-f.d*.5f-.015f:j*(f.d*.5f-dy)},pose.angle);
                    const float z=wall?f.h*.5f+j*(f.h*.5f-dy):f.mount=="ceiling"?f.h-.035f:.035f;
                    return projectLabel(vp,{pose.x+v.x,pose.y+v.y,pose.z+z},start,size);
                };
                auto a=corner(0,0), b=corner(f.w*.5f,0), d=corner(0,(f.mount=="wall"?f.h:f.d)*.5f);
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
        if (!s.automatic) return;
        if (s.rebase) {s.anchor=s.origin;s.heading=s.forward;s.rebase=false;}
        else if ((s.origin-s.anchor).squaredLength()>.01f || s.forward.dotProduct(s.heading)<.99f)
        {
            s.automatic.reset();s.offset={};s.message.clear();
        }
    }
    const RoomState& RoomDecor::scene(const RoomState& draft) const {return state->holding()?state->preview:draft;}
    int RoomDecor::storey() const {return state->storey;}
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
    bool RoomDecor::browsing() const {return state->bag || state->menu();}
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
            if (!s.loadIcons(c)) {LOG_ERROR("无法加载房间物品缩略图");s.exit=true;return false;}
            bind("materials",GLFW_KEY_H);bind("floor",GLFW_KEY_F);bind("lower",GLFW_KEY_V);
            bind("confirm",GLFW_KEY_ENTER);bind("fill",GLFW_KEY_P);
            s.doc.custom("categories",[&s](GameCanvas& canvas,UIRect rect){
                const float width=rect.size.x/std::size(categories);
                for (int i=0;i<int(std::size(categories));++i)
                {
                    const auto pos=rect.pos+Vector2(i*width,0);
                    canvas.fill(pos+Vector2(1,0),pos+Vector2(width-1,rect.size.y),i==s.category?rgba(245,195,101):rgba(205,218,204),5);
                    const float font=width*.225f;
                    canvas.text(pos+Vector2((width-font*(std::char_traits<char>::length(categories[i])/3))/2,(rect.size.y-font)/2),rgba(30,62,54),categories[i],0,font);
                }
            });
            s.doc.on("category",[&s](int){
                const auto rect=s.doc.rect("categories");
                s.selectCategory(int((GameCanvas::pointerPosition().x-rect.pos.x)*std::size(categories)/rect.size.x));
            });
            s.doc.custom("stock",[&s,&c](GameCanvas& canvas,UIRect rect){s.paintBag(canvas,rect,c);});
            s.doc.on("take",[&s](int){
                const auto rect=s.doc.rect("stock");
                const auto v=(GameCanvas::pointerPosition()-rect.pos)*(3.f/rect.size.x);
                const int i=int(v.x)+int(v.y)*3;
                if (i>=0 && i<s.slotCount()) s.keys.push_back(GLFW_KEY_1+i);
            });
            bind("prev",GLFW_KEY_PAGE_UP);bind("next",GLFW_KEY_PAGE_DOWN);
            s.doc.on("row",[&s](int i){s.keys.push_back(GLFW_KEY_1+i);});
            s.preset=draft.room.preset;s.style=draft.room.style;
            if (draft.room.plot) s.footLevel=s.storey=std::clamp(int(std::round(s.footZ/draft.room.height)),0,Room::maxStoreys-1);
        }
        if (draft.room.plot && !browsing() && s.held.empty())
        {
            const int level=std::clamp(int(std::round(s.footZ/draft.room.height)),0,Room::maxStoreys-1);
            if (level!=s.footLevel && std::abs(s.footZ-level*draft.room.height)<=2*Room::cell)
            {
                const bool ascending=level>s.footLevel;
                s.footLevel=level;
                const bool changed=s.storey!=level;
                if (changed)
                {
                    s.storey=level;
                    s.automatic.reset();s.offset={};s.selected.clear();s.group.clear();
                    s.rebuild=s.mapDirty=s.previewDirty=true;
                }
                if (changed && ascending && (!s.holding() || s.type=="build_stairs") &&
                    std::none_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& p){
                        return p.storey==level && p.type=="build_floor";
                    }))
                {
                    s.building=true;s.choose("build_floor");
                    s.message="虚拟网格不承重 · E 逐格铺板 · P 补满本层";
                }
            }
        }
        bool save=false;
        s.focus(c,draft);
        for (int key : s.keys)
        {
            if (s.bag && s.rowsDirty) s.rebuildRows(c,draft.room.plot);
            s.message.clear();
            save=s.command(key,c,draft);
            if (save) break;
            s.focus(c,draft);
        }
        s.keys.clear();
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
        if (s.bag && s.rowsDirty) s.rebuildRows(c,draft.room.plot);
        s.doc.set("tabs",!s.menu() && !s.confirm);s.doc.set("plot",draft.room.plot && !s.menu() && !s.confirm);
        s.doc.set("templates",!s.building && !draft.room.plot);s.doc.set("furniture",!s.building);
        s.doc.set("icons",!s.mode);s.doc.set("options",s.mode!=0);
        s.doc.set("confirming",s.confirm!=0);s.doc.set("categories",s.building && draft.room.plot);s.doc.set("confirmPrompt",s.confirm==3?"确认清空并收回家具？":s.confirm==2?"用双层蓝图替换并收回家具？":"用单层蓝图替换并收回家具？");
        s.doc.set("bagOpen",s.bag && !s.confirm);s.doc.set("menuOpen",s.menu());s.doc.set("tools",!browsing());s.doc.set("browsing",browsing());
        s.doc.set("use",s.holding()?(s.building && s.held.empty()?"E  放置并继续":"E  确认摆放"):s.building?"E  构件操作":"E  家具操作");
        if (s.menu()) s.doc.set("choice","上下选择 · E 确认");
        s.highlight(c,draft,scene(draft),{x,y},{w,h});
        s.doc.set("capacity",std::to_string(draft.room.plot?s.storey+1:draft.room.floor)+" 楼  ·  "+(s.building?"建材":"家具"));
        std::string status=notice;
        if (status.empty() && s.holding()) status=c.furniture.at(s.type).name+"  ·  "+(s.reason.empty()?"可以放下":s.reason);
        if (status.empty() && !s.selected.empty()) status=c.furniture.at(locate(draft.layout,s.selected)->type).name+"  ·  [E] 操作   [X] 收回   [Tab] 切换目标";
        if (status.empty()) status="[H] 建造 / 改建   [B] 家具背包   [E] 家具操作";
        if (s.bag) status=s.confirm?"Enter 确认替换   ·   Esc 返回":s.building?(draft.room.plot?"Tab / PgUp / PgDn 分类 · 方向键选择 · E 取用":"方向键选择 · E 确认 · 也可点击或按数字"):"家具背包   ·   方向键选取 · E 确认 · PgUp/PgDn 翻页   ·   Tab 分类";
        if (s.menu()) status="选择家具操作  /  点击或按数字键   ·   Esc 返回";
        if (s.holding() && !browsing()) status+=s.building?"   ·   R 旋转   E 放置   Esc 停止":"   ·   外框内全绿可放";
        const bool pad=(ImGui::GetIO().BackendFlags&ImGuiBackendFlags_HasGamepad)!=0;
        s.doc.set("materialsLabel",pad?"X 建材背包":"H 建材背包");
        s.doc.set("bagLabel",pad?"LT 家具背包":"I 家具背包");
        s.doc.set("lowerLabel",pad?"LB 下楼":"V 下楼");
        s.doc.set("floorLabel",pad?"RB 上楼":"F 上楼");
        s.doc.set("rotateLabel",pad?"Y 旋转":"R 旋转");
        s.doc.set("storeLabel",pad?"L3 收纳":"X 收纳");
        s.doc.set("undoLabel",pad?"Back 撤销":"Z 撤销");
        s.doc.set("redoLabel",pad?"RT 重做":"Y 重做");
        s.doc.set("saveLabel",pad?"Start 保存布置":"Enter 保存布置");
        s.doc.set("cancelLabel",pad?"B 返回":"Esc 返回");
        s.doc.set("confirmLabel",pad?"A 确认":"E 确认");
        if (pad) s.doc.set("use",s.holding()?"A 放置":"A 操作");
        if (pad && s.bag) status=s.confirm?"A 确认替换 · B 返回":s.building && draft.room.plot?"LB / RB 分类 · 十字键选择 · A 取用 · B 返回":"十字键选择 · A 取用 · LB / RB 翻页 · B 返回";
        if (pad && s.menu()) {status="十字键选择 · A 确认 · B 返回";s.doc.set("choice",status);}
        if (pad && !browsing()) status=s.holding()?c.furniture.at(s.type).name+" · "+(s.reason.empty()?"可以放下":s.reason):"X 建材 · LT 家具 · A 操作";
        s.doc.set("status",status);
        const char* controls=browsing()?"Esc 返回布置":s.building?"方向键微调   R 转向   E 连放   Esc 收手   Enter 保存":s.holding() && c.furniture.at(s.type).mount=="wall"?
            "靠近墙面自动吸附   上下调高度   左右微调   E 挂上   Esc 取消":
            "WASD 移动   方向键微调   R 旋转   G 吸附   左 Alt 切换鼠标";
        s.doc.set("controls",pad?"左摇杆移动 · 十字键微调 · Y 旋转 · A 确认 · B 返回 · LB / RB 切层 · Start 保存":s.message.empty()?controls:s.message);
        const auto& window=g_runtime_global_context.m_window_system;
        s.doc.draw({x,y},{w,h},!window || !window->getFocusMode(),std::min({1.f,w/960.f,h/620.f}));
        return save && !s.exit;
    }
}
