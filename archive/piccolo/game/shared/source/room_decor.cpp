#include "room_decor.h"
#include "room_snapping.h"
#include "building_edit.h"
#include "house_panel.h"
#include "building_finish.h"
#include "icon_atlas.h"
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
        constexpr const char* categories[]={"全部","墙与门","窗户","楼板屋顶","楼梯","蓝图"};
        constexpr const char* plans[]={"单层","双层","清空"};
        enum Category {All, Walls, Windows, Decks, Stairs, Plans};
        constexpr const char* mounts[]={"","floor","table","wall","ceiling","rug"};
        constexpr const char* filters[]={"全部家具","落地家具","桌面小物","墙面与窗户","吊顶家具","地毯与坐垫"};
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
        SnapEngine snap;          // smart snapping for held furniture
        bool snapOff=false;       // Shift while holding: pass the aim point through untouched
        BuildingHistory history;
        HousePanel plan;
        bool planning=false;
        std::vector<std::string> rows,under;
        bool openTarget=false;
        std::set<std::string> group;
        std::string held,type,selected,preset,style,message,reason;
        int page=0,mode=0,filter=0,row=-1;
        float angle=0,height=1.55f;
        bool bag=false,building=false;
        int storey=0,footLevel=0,confirm=0,furniturePage=0;
        std::optional<IconAtlas> icons;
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
            const float pitch=rect.size.x/3,inset=pitch*3/80;
            const auto pointer=GameCanvas::pointerPosition();
            for (int i=0;i<9;++i)
            {
                const auto pos=rect.pos+Vector2(i%3,i/3)*pitch;
                const size_t index=page*9+i;
                const auto v=pointer-pos;
                const bool hover=v.x>=0 && v.y>=0 && v.x<pitch && v.y<pitch;
                canvas.fill(pos+Vector2(inset),pos+Vector2(pitch-inset),i==bagCursor?rgba(245,195,101):index>=rows.size()?rgba(222,222,207):hover?rgba(145,202,176):rgba(205,218,204),6);
                if (index>=rows.size())
                {
                    if (planStart>=0 && i<slotCount())
                        canvas.text(pos+Vector2(pitch*.13f,pitch*.38f),rgba(30,62,54),std::to_string(i+1)+" "+plans[i-planStart],0,pitch*.18f);
                    continue;
                }
                if (isWindow(rows[index]))
                {
                    // The installed mesh includes the wall above and below the opening.
                    const auto frame=rgba(97,65,47);
                    canvas.fill(pos+Vector2(.19f,.14f)*pitch,pos+Vector2(.81f,.63f)*pitch,frame,2);
                    for (float x:{.24f,.52f})
                        canvas.fill(pos+Vector2(x,.19f)*pitch,pos+Vector2(x+.24f,.58f)*pitch,rgba(138,213,227),1);
                    canvas.text(pos+Vector2(.33f,.70f)*pitch,rgba(30,62,54),"窗户",0,pitch*.17f);
                }
                else
                {
                    const auto origin=pos+(building?Vector2(pitch*.195f,pitch*.06f):Vector2(pitch*.12f));
                    if (building)
                    {
                        const auto& name=c.furniture.at(rows[index]).name;
                        canvas.text(pos+Vector2(pitch*(.5f-.085f*(name.size()/3)),pitch*.70f),rgba(30,62,54),name,0,pitch*.17f);
                    }
                    icons->draw(canvas,rows[index],origin,pitch*(building?.61f:.76f));
                }
                canvas.text(pos+Vector2(5,3),rgba(37,69,65),std::to_string(i+1),0,pitch*.16f);
            }
        }
        float footZ=0;
        std::vector<int> actions;
        Json::array items;
        int cursor=0,bagCursor=0;
        std::optional<Vector2> automatic;
        float sizeWheel=0;
        Vector2 anchor{},heading{};
        std::optional<float> initialPitch;
        int pitchCells=0,anchorPitchCells=0;
        float pitch=0,wallPitch=0;
        void startHeight(float z) {height=z;wallPitch=pitch/rad;}
        float aimDistance(bool structure) const {return 1.5f+(structure?pitchCells*Room::cell:0.f);}
        bool rebase=false;
        void pointAt(Vector2 target,bool switching=false)
        {
            automatic=target;anchor=origin;heading=forward;rebase=switching;offset={};
            anchorPitchCells=pitchCells;
        }
        bool menu() const {return !actions.empty();}
        Vector2 origin{},forward{0,1},offset{},previewPoint{};
        // Tangent points to the player's right; depth is measured into the wall.
        struct Face
        {
            Vector2 right,normal;
            float yaw,depth,lo,hi,hit;
            bool shell;
            Vector2 point(float u,float inset=0) const {return right*u+normal*(depth-inset);}
        };
        std::optional<Face> face;
        Vector2 wallOrigin{};
        static bool wallPiece(const Piece& p) {return p.type=="build_door" || buildingSizes(p.type)==wallWidths;}
        static bool sideWall(const Piece& p) {return std::abs(std::remainder(p.angle,180.f))==90;}
        bool obscures(const Piece& p,const Furniture& part,Vector2 target) const
        {
            const bool side=sideWall(p);
            const auto delta=target-origin;
            const float depth=side?delta.x:delta.y;
            if (std::abs(depth)<.001f) return false;
            const float t=((side?p.x-origin.x:p.y-origin.y)-std::copysign(part.d/2,depth))/depth;
            if (t<0 || t>=.9999f) return false;
            const auto at=origin+delta*t;
            return std::abs(side?at.y-p.y:at.x-p.x)<part.w/2;
        }
        std::optional<Face> facing(const RoomCatalog& c,const RoomState& draft) const
        {
            const auto& r=draft.room;
            std::optional<Face> result;
            float nearest=r.w+r.d+10;
            auto test=[&](Vector2 center,Vector2 normal,float yaw,float width,float half,bool shell) {
                const float dir=forward.dotProduct(normal);
                if (dir<.0001f) return;
                const float depth=center.dotProduct(normal),t=(depth-half-origin.dotProduct(normal))/dir;
                if (t<-.001f || t>=nearest) return;
                const Vector2 right(normal.y,-normal.x);
                const float u=(origin+forward*t).dotProduct(right),mid=center.dotProduct(right);
                if (std::abs(u-mid)>width/2+.001f) return;
                nearest=t;result=Face{right,normal,yaw,depth,mid-width/2,mid+width/2,u,shell};
            };
            if (!r.plot)
            {
                test({0,r.d-r.shell.wall},{0,1},0,r.w,0,true);
                test({0,r.shell.wall},{0,-1},180,r.w,0,true);
                test({r.shell.wall-r.w/2,0.5f*r.d},{-1,0},90,r.d,0,true);
                test({r.w/2-r.shell.wall,0.5f*r.d},{1,0},-90,r.d,0,true);
            }
            for (const auto& q:draft.layout.pieces) if (q.storey==storey && wallPiece(q))
            {
                const auto& part=c.furniture.at(q.type);
                const bool side=sideWall(q);
                const float sign=(side?forward.x:forward.y)>0?1.f:-1.f;
                test({q.x,q.y},side?Vector2(sign,0):Vector2(0,sign),side?-90*sign:sign>0?0:180,part.w,part.d/2,false);
            }
            return result;
        }
        void aimWall(const RoomCatalog& c,const RoomState& draft)
        {
            if (wallOrigin!=origin) {wallOrigin=origin;mapDirty=previewDirty=true;}
            auto hit=facing(c,draft);
            if (hit && face && hit->yaw==face->yaw && hit->depth==face->depth && hit->shell==face->shell &&
                hit->hit>=face->lo && hit->hit<=face->hi) {face->hit=hit->hit;return;}
            if (!hit && !face) return;
            face=hit;offset={};previewDirty=mapDirty=true;
            if (!face) return;
            angle=face->yaw;
            if (face->shell) return;
            // Adjacent construction pieces form one elevation, including seams.
            bool grew;
            do
            {
                grew=false;
                for (const auto& q:draft.layout.pieces) if (q.storey==storey && wallPiece(q) && sideWall(q)==(std::abs(angle)==90))
                {
                    const auto& part=c.furniture.at(q.type);
                    const Vector2 center(q.x,q.y);
                    if (center.dotProduct(face->normal)!=face->depth) continue;
                    const float u=center.dotProduct(face->right),a=u-part.w/2,b=u+part.w/2;
                    if (a>face->hi || b<face->lo) continue;
                    if (a<face->lo) {face->lo=a;grew=true;}
                    if (b>face->hi) {face->hi=b;grew=true;}
                }
            } while (grew);
        }
        float inset(const Furniture& f) const
        {return f.windowHeight?0.f:(face->shell?0.f:Room::cell/2)+.01f+f.d/2;}
        float wallCenter(const Furniture& f) const
        {
            const float span=face->hi-face->lo;
            if (span<f.w) return (face->lo+face->hi)/2;
            const float center=std::clamp(snapCenter(face->hit-face->lo,f.w),f.w/2,span-f.w/2);
            return face->lo+std::clamp(center+offset.x,f.w/2,span-f.w/2);
        }
        Vector2 targetPoint(const Room& r,const Furniture& f) const
        {
            const bool structure=buildingPart(f);
            const auto base=automatic ? *automatic+forward*((pitchCells-anchorPitchCells)*Room::cell) : origin+forward*aimDistance(structure);
            auto axis=forward;
            if (!structure)
                axis=std::abs(forward.x)>std::abs(forward.y)?Vector2(std::copysign(1.f,forward.x),0):Vector2(0,std::copysign(1.f,forward.y));
            const auto at=base+axis*offset.y+Vector2(axis.y,-axis.x)*offset.x;
            if (structure)
            {
                Piece p;p.x=at.x;p.y=at.y;p.angle=angle;
                snapBuilding(r,f,p);
                if (f.mount=="slab" && std::abs(at.x)<=r.w/2 && at.y>=0 && at.y<=r.d)
                {
                    p.x=std::clamp(p.x,(f.w-r.w)/2,(r.w-f.w)/2);
                    p.y=std::clamp(p.y,f.d/2,r.d-f.d/2);
                }
                return {p.x,p.y};
            }
            if (f.mount=="table" || f.stackable) return at;
            Piece p;p.x=at.x;p.y=at.y;p.angle=angle;
            alignFurniture(p,f);
            return {p.x,p.y};
        }

        std::vector<int> keys;
        RoomState preview;

        bool holding() const {return !type.empty();}
        bool resizable() const {return isWindow(type) || (building && held.empty() && buildingSizes(type));}
        void dropHand()
        { held.clear();type.clear();rebuild=rowsDirty=previewDirty=true;reason.clear();preview={};automatic.reset();offset={};face.reset();spots.clear();mapDirty=true;snap.reset(); }
        void escape()
        {
            keys.clear();row=-1;
            message.clear();
            if (planning) {planning=false;plan.cancel();}
            else if (confirm) confirm=0;
            else if (menu()) actions.clear();
            else if (bag) bag=false;
            else if (holding()) {dropHand();message="已放回，草案未改变";}
            else if (guarded) leaving=true;
            else exit=true;
        }
        bool guarded=false,leaving=false;
        void propose(const RoomCatalog& c,const RoomState& draft)
        {
            if (!holding()) return;
            const auto& f=c.furniture.at(type);
            const bool window=f.windowHeight,wall=window || f.mount=="wall";
            if (wall)
            {
                aimWall(c,draft);
                const float z=pitchedHeight(draft.room,f,height,pitch/rad,wallPitch);
                if (z!=height) {height=z;previewDirty=true;}
            }
            auto at=face?face->point(wallCenter(f),inset(f)):targetPoint(draft.room,f);
            bool gridSnap=true;
            if (!face && !offset.x && !offset.y && SnapEngine::applies(f))
            {
                // Smart snapping: rank the nearby targets around the free aim point. Shift disables it,
                // Tab cycles the list. The index follows the draft so moved pieces are not targets.
                snap.rebuild(c,draft,storey);
                // A held piece drags its group along; a fresh placement has no partners yet.
                static const std::set<std::string> none;
                const std::set<std::string>* ignore=held.empty()?&none:&group;
                const auto hit=snap.solve({at.x,at.y,0,angle},angle,f,draft.room,!snapOff,ignore);
                at={hit.x,hit.y};angle=hit.angle;gridSnap=!hit.snapped;
            }
            else snap.cancel();
            if (!previewDirty && at==previewPoint) return;
            const bool wasOpen=window && reason.empty();
            previewPoint=at;previewDirty=false;
            candidate(c,draft,preview,at,height,gridSnap);
            if (!held.empty() && !locate(preview.layout,held)->finish.empty()) rebuild=true;
            if (wall && !face) reason="请面向墙面";
            else if (window && face->shell) reason="请对准自建实墙";
            else if (window && face->hi-face->lo<f.w) reason="墙段太短，请缩小窗宽";
            else if (wall && std::any_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& q){
                return q.storey==storey && wallPiece(q) && obscures(q,c.furniture.at(q.type),face->point(wallCenter(f),face->shell?0:Room::cell/2));
            })) reason="此处被前方墙面遮挡";
            else if (f.mount=="stairs" && hasAutoFloor(draft,storey+1))
            {
                auto cut=preview;
                openStairwell(c,cut.layout,held.empty()?cut.layout.pieces.back():*locate(cut.layout,held));
                reason=rejection(c,draft,cut);
            }
            else reason=rejection(c,draft,preview);
            mapRoom(c,draft,f);
            if (window) rebuild|=wasOpen || reason.empty();
            if (wall || buildingPart(f) || !reason.empty()) return;
            const auto& p=held.empty()?preview.layout.pieces.back():*locate(preview.layout,held);
            const auto pose=localPose(c,draft.room,preview.layout,p);
            constexpr float step=Room::cell;
            for (const auto& spot:spots)
            {
                if (spot.valid || !coversCell(pose,f,spot.pose,step)) continue;
                reason="外框覆盖了红格";break;
            }
        }
        void candidate(const RoomCatalog& c,const RoomState& draft,RoomState& next,Vector2 at,float level,bool gridSnap=true) const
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
            p.storey=storey;p.type=type;
            const auto& f=c.furniture.at(type);
            if (f.mount=="wall")
            {
                p.x=at.x;p.y=at.y;p.angle=angle;p.wallHeight=draft.room.hang(level,f.h);
            }
            else
            {
                // A smart-snapped pose is already flush; only plain aims go through the grid alignment.
                c.attach(draft,p,{at.x,at.y,level,angle},gridSnap);
                if (f.windowHeight) p.sill=std::lround(level/Room::cell);
            }
            if (held.empty()) {l.pieces.push_back(std::move(p));return;}
            {
                auto original=locate(l,held);
                rotateFinish(*original,int(std::lround((p.angle-original->angle)/90))&3);
                p.finish=std::move(original->finish);
                if (group.count(held)) for (auto& q : l.pieces)
                {
                    if (q.id==held || !group.count(q.id) || !q.parent.empty()) continue;
                    const auto rel=rotate({q.x-original->x,q.y-original->y},p.angle-original->angle);
                    rotateFinish(q,int(std::lround((p.angle-original->angle)/90))&3);
                    q.x=p.x+rel.x;q.y=p.y+rel.y;q.angle=std::remainder(q.angle+p.angle-original->angle,360.f);
                    alignFurniture(q,c.furniture.at(q.type));
                }
                *original=std::move(p);
            }
        }
        std::string rejection(const RoomCatalog& c,const RoomState& draft,const RoomState& next) const
        {
            return checkBuildingEdit(c,draft,next,occupants);
        }
        static bool hasAutoFloor(const RoomState& state,int level)
        {
            return std::any_of(state.layout.pieces.begin(),state.layout.pieces.end(),[level](const Piece& p){return p.storey==level && p.id.rfind("auto_floor_",0)==0;});
        }
        struct Spot {RoomPose pose; bool valid;};
        std::vector<Spot> spots;
        bool mapDirty=true;
        void mapRoom(const RoomCatalog& c,const RoomState& draft,const Furniture& f)
        {
            if (!mapDirty && f.mount!="stairs") return;
            spots.clear();mapDirty=false;
            const auto& r=draft.room;
            const bool wall=f.mount=="wall" || f.windowHeight;
            if (wall && !face) return;
            constexpr float step=Room::cell;
            const float base=storey*r.height;
            RoomState probe{r,{}};
            HouseGrid fixed(r);
            // Validate a single tile at its true center, with the held item's vertical extent.
            // Keep the real catalog immutable and exclude the moving family from the obstacles.
            fixed.previewStairs=f.mount=="stairs";
            RoomCatalog tiles;
            tiles.furniture.emplace(type,f);
            auto& tile=tiles.furniture["@tile"]=f;
            const bool structure=buildingPart(f);
            const bool footprint=!wall && (!structure || f.mount=="edge" || f.mount=="slab");
            if (footprint)
            {
                tile.w=step;
                tile.d=step;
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
                    spots.push_back({pos,canMove && !fixed.stairBlocked(c,r,probe.layout,cell,i,j)});
                }
                return;
            }
            cell.contents.clear();
            if (footprint) cell.type="@tile";
            probe.layout.pieces.push_back(cell);
            auto& p=probe.layout.pieces.back();
            if (wall)
            {
                // Each marker tests the entire item at this anchor, not a single empty tile.
                const float scale=f.windowHeight && !r.plot?r.ceilingZ()/f.h:1.f;
                const float z0=step*scale;
                const float h=f.windowHeight?f.windowHeight*step*scale:f.h;
                const float z1=f.windowHeight?maxSill(f)*z0:r.ceilingZ()-h;
                p.angle=face->yaw;
                const float margin=std::min(f.w,face->hi-face->lo)/2;
                for (float u=face->lo+margin;u<=face->hi-margin+.001f;u+=step)
                {
                    const auto surface=face->point(u,face->shell?0:Room::cell/2);
                    if (std::any_of(fixed.structures.begin(),fixed.structures.end(),[&](const Piece* q){
                        return q->storey==storey && wallPiece(*q) && obscures(*q,c.furniture.at(q->type),surface);
                    })) continue;
                    const auto at=face->point(u,inset(f));
                    p.x=at.x;p.y=at.y;
                    for (int row=1;row*z0<=z1+.001f;++row)
                    {
                        const float z=row*z0;
                        if (f.windowHeight) p.sill=row;
                        else p.wallHeight=z;
                        const bool valid=canMove && (!f.windowHeight || (!face->shell && margin>=f.w/2)) &&
                            validatePlacement(tiles,r,probe.layout,occupants,&fixed).empty();
                        spots.push_back({{at.x,at.y,base+z+h/2,p.angle},valid});
                    }
                }
                return;
            }
            auto sample=[&](float x,float y,float z,float yaw) {
                RoomPose marker{x,y,base+(f.mount=="roof"?r.height:0.f)+.035f,yaw};
                tiles.attach(probe,p,{x,y,z,structure?yaw:0.f},false);
                if (!p.parent.empty()) marker.z=localPose(tiles,r,probe.layout,p).z+.035f;
                if (f.mount=="ceiling") marker.z=base+r.ceilingZ()-.035f;
                spots.push_back({marker,canMove && validatePlacement(tiles,r,probe.layout,occupants,&fixed).empty()});
            };
            if (!footprint)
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
            const bool wall=f.mount=="wall" || f.windowHeight;
            if (wall && !face) return;
            constexpr float step=Room::cell;
            const float scale=std::min({1.f,size.x/960,size.y/620});
            const Vector2 panel=start+Vector2(12,12)*scale;
            const float width=210*scale;
            const float span=wall?face->hi-face->lo:r.w;
            const float unit=width/std::max(span,wall?r.ceilingZ():r.d);
            const float rise=wall?r.ceilingZ()*unit:210*scale;
            const Vector2 center=panel+Vector2(117*scale,40*scale+rise/2);
            auto point=[&](RoomPose p) {
                if (!wall) return center+Vector2(p.x,r.d/2-p.y)*unit;
                const float u=face->right.dotProduct({p.x,p.y});
                return center+Vector2(u-(face->lo+face->hi)/2,r.ceilingZ()/2+storey*r.height-p.z)*unit;
            };
            const float openingScale=f.windowHeight && !r.plot?r.ceilingZ()/f.h:1.f;
            const float extent=f.windowHeight?f.windowHeight*step*openingScale:wall?f.h:f.d;
            const float markerHeight=step*openingScale;
            if (vp)
            {
                GameCanvas::Clip clip(start,start+size);
                for (const auto& spot : spots)
                {
                    const auto world=worldPose(r,spot.pose);
                    auto corner=[&](float x,float y) {
                        const auto v=rotate({x*step*.47f,wall?-f.d*.5f-.015f:y*step*.47f},wall?world.angle:r.yaw);
                        const auto p=*vp*Vector4(world.x+v.x,world.y+v.y,world.z+(wall?y*markerHeight*.47f:0.f),1.f);
                        if (p.w<.03f) return std::optional<Vector2>{};
                        return std::optional<Vector2>{start+Vector2((1+p.x/p.w)*size.x*.5f,(1+p.y/p.w)*size.y*.5f)};
                    };
                    auto a=corner(-1,-1),b=corner(1,-1),d=corner(1,1),e=corner(-1,1);
                    if (!a || !b || !d || !e) continue;
                    canvas.quad(*a,*b,*d,*e,spot.valid?rgba(68,231,161,74):rgba(244,85,79,53));
                }
            }
            canvas.fill(panel,panel+Vector2(234*scale,rise+52*scale),rgba(15,32,35,226),10*scale);
            canvas.text(panel+Vector2(12,8)*scale,mint,wall?"当前墙面":f.mount=="ceiling"?"吊顶":f.mount=="table"?"支撑面":"落点",0,15*scale);
            canvas.text(panel+Vector2(92,8)*scale,mint,"绿 可用",0,14*scale);
            canvas.text(panel+Vector2(162,8)*scale,coral,"红 受阻",0,14*scale);
            const auto bed=Vector2(span,wall?r.ceilingZ():r.d)*(unit/2);
            canvas.fill(center-bed,center+bed,rgba(50,71,73));
            const auto pad=Vector2(step,markerHeight)*(.47f*unit);
            for (const auto& spot:spots)
            {
                const auto at=point(spot.pose);
                canvas.fill(at-pad,at+pad,spot.valid?rgba(74,196,144):rgba(197,76,76));
            }
            if (!wall)
            {
                const auto at=point({origin.x,origin.y,0,0});
                const Vector2 dir(forward.x,-forward.y),side(-dir.y,dir.x);
                canvas.triangle(at+dir*(9*scale),at+(side-dir)*(5*scale),at-(dir+side)*(5*scale),chalk);
            }
            else target.z+=extent/2+(f.windowHeight?height*openingScale:0);
            const auto at=point(target);
            auto corner=[&](float i,float j) {
                if (wall) return at+Vector2(i*f.w,j*extent)*(unit/2);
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
        void record(RoomState& draft,RoomState next,bool repeat=false)
        {
            history.record({draft,next});
            draft=std::move(next);
            if (repeat) rebuild=rowsDirty=previewDirty=mapDirty=true;
            else dropHand();
        }
        bool change(const RoomCatalog& c,RoomState& draft,RoomState next)
        {
            message=rejection(c,draft,next);
            if (!message.empty()) return false;
            record(draft,std::move(next));return true;
        }
        void arm(const RoomCatalog& c,const RoomState& draft,const Piece& p)
        {
            if (p.locked) {message="这件家具已锁定";return;}
            if (!group.count(p.id)) group.clear();
            held=selected=p.id;type=p.type;storey=p.storey;
            const auto pose=localPose(c,draft.room,draft.layout,p);
            automatic.reset();offset={};angle=pose.angle;rebuild=true;
            startHeight(isWindow(type)?p.sill*Room::cell:p.wallHeight);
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
                const bool repeat=held.empty() && buildingPart(f) && !f.windowHeight;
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
                message=!repeat?"已放下 · 保存布置后生效":f.mount=="stairs"?"走近梯顶逐块铺板 · {menu} 上楼或铺满本层":
                    draft.room.plot && storey+1<Room::maxStoreys && f.mount=="edge"?"{E} 连放墙段 · {menu} 上楼或铺满本层 · {Enter} 保存":"{E} 连放 · {menu} 旋转 · {Esc} 停止 · {Enter} 保存";
            }
            else if (!under.empty())
            {
                const auto& p=*locate(draft.layout,selected.empty() || std::find(under.begin(),under.end(),selected)==under.end()?under.front():selected);
                if (ImGui::GetIO().KeyShift && !p.locked && p.parent.empty() && !isWindow(p.type) && c.furniture.at(p.type).mount!="wall")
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
                        add(GLFW_KEY_E,f.mount=="wall" || f.windowHeight?"移动 / 调整高度":"移动");
                        if (f.mount!="wall" && !f.windowHeight) add(GLFW_KEY_R,"原地旋转");
                    }
                    add(GLFW_KEY_C,"从背包复制同款");
                    if (!p.locked && p.contents.empty() && p.npc && p.event.empty() &&
                        std::none_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& q){return q.parent==p.id;}))
                        add(GLFW_KEY_X,p.fromBag?"收回背包":"收回仓库");
                    if (f.action=="switch") add(GLFW_KEY_L,p.on?"关灯":"开灯");
                    if (!p.locked && p.parent.empty() && !f.windowHeight && f.mount!="wall") add(GLFW_KEY_SPACE,group.count(p.id)?"移出组合":"加入组合");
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
                    const auto& f=c.furniture.at(id);
                    const int group=f.windowHeight?Windows:f.mount=="edge"?Walls:f.mount=="stairs"?Stairs:Decks;
                    if ((plot || f.mount=="edge") && (category==All || category==group)) rows.emplace_back(id);
                }
                if (plot && (category==All || category==Plans)) planStart=int(rows.size());
            }
            else if (!mode)
            {
                if (!filter || filter==3) rows.emplace_back("build_window");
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
            rowsDirty=false;
        }
        void choose(const std::string& id,const RoomCatalog& c,const Room& room)
        {
            if (mode) { (mode==1?preset:style)=id;message="按 {Tab} 套用所选模板与风格"; }
            else
            {
                dropHand();group.clear();selected.clear();type=id;angle=0;bag=false;message.clear();
                const auto& f=c.furniture.at(type);
                // Leave one upward step for tall hangings even under low ceilings.
                startHeight(f.windowHeight?2*Room::cell:f.mount=="wall"?
                    std::max(Room::cell,room.hang(1.75f,f.h)-Room::cell):1.55f);
            }
            rowsDirty=true;
        }
        bool command(int k,const RoomCatalog& c,RoomState& draft)
        {
            if (k==GLFW_KEY_G)
            {
                dropHand();actions.clear();selected.clear();group.clear();confirm=mode=0;bag=false;
                plan.cancel();plan.storey=storey;planning=!planning;
                return false;
            }
            if (k==GLFW_KEY_M && !draft.room.plot && (!bag || building))
            {
                planning=false;
                command(GLFW_KEY_I,c,draft);
            }
            if (bag && !confirm && (k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER || k==GLFW_KEY_Z || k==GLFW_KEY_Y))
            {
                bag=false;
                confirm=0;
            }
            if (planning && k!=GLFW_KEY_Z && k!=GLFW_KEY_Y) return k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER;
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
                    RoomState next{draft.room,confirm==3?Layout{}:residence(c,draft.room,confirm==2)};
                    next.layout.stock=owned(draft.layout);
                    if (change(c,draft,std::move(next))) {bag=false;storey=0;selected.clear();message="已替换草稿 · {menu} 撤销 · {Enter} 保存";}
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
                    message="已补齐本层楼板 · {menu} 撤销";
                }
                return false;
            }
            if (draft.room.plot && !menu() && (k==GLFW_KEY_F || k==GLFW_KEY_V))
            {
                if (!held.empty()) {message="请先放回手持物品";return false;}
                const int level=storey+(k==GLFW_KEY_F?1:-1);
                if (level<0 || level>=Room::maxStoreys) {message=level<0?"已在一楼":"最高为 16 楼";return false;}
                automatic.reset();offset={};face.reset();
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
                if (storey && !holding() && !bag) {building=true;choose("build_floor",c,draft.room);}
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
                if (k==GLFW_KEY_M && !draft.room.plot) {bagCursor=0;mode=(mode+1)%3;page=0;rowsDirty=true;}
                if (k==GLFW_KEY_TAB) {bagCursor=0;if (mode) row=-2;else {filter=(filter+1)%6;page=0;rowsDirty=true;}}
                if (k==GLFW_KEY_PAGE_DOWN || k==GLFW_KEY_PAGE_UP)
                {page+=k==GLFW_KEY_PAGE_DOWN?1:-1;bagCursor=0;rowsDirty=true;}
                if (k>=GLFW_KEY_1 && k<=GLFW_KEY_9) {const size_t i=page*9+k-GLFW_KEY_1;if (i<rows.size()) choose(rows[i],c,draft.room);}
                return false;
            }
            if (k==GLFW_KEY_ENTER || k==GLFW_KEY_KP_ENTER)
            {
                if (holding() && (building || isWindow(type)) && held.empty()) dropHand();
                if (holding()) {message="先确认放下或放回手持家具";return false;}
                message=c.validate(draft.room,draft.layout,occupants);return message.empty();
            }
            const bool verticalSize=k==GLFW_KEY_PAGE_UP || k==GLFW_KEY_PAGE_DOWN;
            const bool smaller=k==GLFW_KEY_MINUS || k==GLFW_KEY_KP_SUBTRACT || k==GLFW_KEY_PAGE_DOWN;
            if (resizable() && (verticalSize || smaller || k==GLFW_KEY_EQUAL || k==GLFW_KEY_KP_ADD))
            {
                if (isWindow(type))
                {
                    const auto& f=c.furniture.at(type);
                    int width=std::lround(f.w/Room::cell),high=f.windowHeight;
                    int& n=verticalSize?high:width;
                    const int next=std::clamp(n+(smaller?-2:2),2,8);
                    if (next==n) return false;
                    n=next;type=windowType(width,high);
                    if (verticalSize) startHeight(wallLevel(draft.room,c.furniture.at(type),height));
                    previewDirty=mapDirty=rebuild=true;message.clear();
                }
                else if (const auto sizes=buildingSizes(type))
                {
                    const int size=std::lround(c.furniture.at(type).w/Room::cell);
                    const int next=std::clamp(size+(smaller?-1:1),1,4);
                    if (next==size) return false;
                    if (automatic)
                    {
                        // Keep the joining edge fixed when changing size mid-run.
                        const float shift=(next-size)*Room::cell/2;
                        *automatic+=rotate({shift,sizes==floorTiles?shift:0.f},angle);
                    }
                    type=sizes[next-1];
                    previewDirty=mapDirty=rebuild=true;message.clear();
                }
                return false;
            }
            if (building && held.empty() && k>=GLFW_KEY_1 && k<=(draft.room.plot?GLFW_KEY_6:GLFW_KEY_3))
            {
                const float turn=angle;
                choose(materials[k-GLFW_KEY_1],c,draft.room);angle=turn;
                return false;
            }
            if (k==GLFW_KEY_E) {takeOrPlace(c,draft);return false;}
            if (k==GLFW_KEY_X || k==GLFW_KEY_DELETE) {store(c,draft);return false;}
            if (k==GLFW_KEY_Z || k==GLFW_KEY_Y)
            {
                const bool forward=k==GLFW_KEY_Y || ImGui::GetIO().KeyShift;
                dropHand();
                if (history.step(forward,[&](const BuildingEdit& edit){ edit.apply(draft,forward);return true; }))
                {
                    selected.clear();group.clear();message=forward?"已重做":"已撤销";rowsDirty=true;
                    if (draft.room.plot)
                    {
                        int highest=0;
                        for (const auto& p:draft.layout.pieces) highest=std::max(highest,p.storey);
                        storey=std::min(storey,highest);
                        if (planning) {plan.cancel();plan.storey=storey;}
                    }
                }
                return false;
            }
            if (holding() && k==GLFW_KEY_TAB && !bag && SnapEngine::applies(c.furniture.at(type)))
            { snap.next();previewDirty=true;message="吸附候选 "+std::to_string(snap.index()+1)+" / "+std::to_string(snap.count());return false; }
            if (k==GLFW_KEY_TAB && !under.empty() && !holding())
            {
                auto i=std::find(under.begin(),under.end(),selected);
                selected=i==under.end() || ++i==under.end()?under.front():*i;message=c.furniture.at(locate(draft.layout,selected)->type).name;return false;
            }
            if (holding() && (k==GLFW_KEY_LEFT || k==GLFW_KEY_RIGHT || k==GLFW_KEY_UP || k==GLFW_KEY_DOWN))
            {
                constexpr float step=Room::cell;
                const auto& f=c.furniture.at(type);
                if ((f.mount=="wall" || f.windowHeight) && (k==GLFW_KEY_UP || k==GLFW_KEY_DOWN))
                {
                    startHeight(wallLevel(draft.room,f,wallLevel(draft.room,f,height)+(k==GLFW_KEY_UP?step:-step)));
                    previewDirty=true;return false;
                }
                if (f.mount=="wall" || f.windowHeight)
                {
                    aimWall(c,draft);
                    if (face && (k==GLFW_KEY_RIGHT || k==GLFW_KEY_LEFT))
                    {
                        const float before=wallCenter(f);
                        offset.x+=k==GLFW_KEY_RIGHT?step:-step;
                        if (wallCenter(f)==before) offset.x+=k==GLFW_KEY_RIGHT?-step:step;
                    }
                    return false;
                }
                if (offset.x || offset.y) snap.cancel();
                offset+=Vector2(float((k==GLFW_KEY_RIGHT)-(k==GLFW_KEY_LEFT)),float((k==GLFW_KEY_UP)-(k==GLFW_KEY_DOWN)))*step;
                const float reach=std::hypot(draft.room.w,draft.room.d);
                offset.x=std::clamp(offset.x,-reach,reach);
                offset.y=std::clamp(offset.y,-reach,reach);
            }
            auto p=locate(draft.layout,selected);
            if (k==GLFW_KEY_R)
            {
                if (!holding() && p==draft.layout.pieces.end()) return false;
                const auto& f=c.furniture.at(holding()?type:p->type);
                if (f.mount=="wall" || f.windowHeight) {message="自动朝向角色所在的一侧";return false;}
                const float turn=!buildingPart(f) && ImGui::GetIO().KeyShift?15.f:90.f;
                if (holding()) {angle=std::remainder(angle+turn,360.f);mapDirty|=buildingPart(f);previewDirty=true;}
                else
                {
                    auto next=draft;auto& q=*locate(next.layout,selected);
                    rotateFinish(q,1);
                    q.angle=std::remainder(q.angle+turn,360.f);
                    if (buildingPart(f)) snapBuilding(next.room,f,q);
                    else alignFurniture(q,c.furniture.at(q.type),q.parent.empty()?nullptr:&c.furniture.at(locate(next.layout,q.parent)->type));
                    change(c,draft,std::move(next));
                }
            }
            if (k==GLFW_KEY_C && p!=draft.layout.pieces.end())
            {
                dropHand();group.clear();selected.clear();type=p->type;
                startHeight(isWindow(type)?p->sill*Room::cell:p->wallHeight);
                angle=localPose(c,draft.room,draft.layout,*p).angle;
            }
            if (k==GLFW_KEY_L && p!=draft.layout.pieces.end() && c.furniture.at(p->type).action=="switch")
            {auto next=draft;auto& q=*locate(next.layout,p->id);q.on=!q.on;change(c,draft,std::move(next));}
            return false;
        }
        void focus(const RoomCatalog& c,const RoomState& draft)
        {
            if (holding() || bag || menu()) return;
            under.clear();
            float best=1e6f;
            const auto surface=facing(c,draft);
            for (const auto& p : draft.layout.pieces)
            {
                const auto& f=c.furniture.at(p.type);
                const bool structure=buildingPart(f);
                if ((!f.windowHeight && structure!=building) || p.storey!=storey) continue;
                const auto pose=localPose(c,draft.room,draft.layout,p);
                const auto d=Vector2(pose.x,pose.y)-origin;
                float score;
                if (f.windowHeight || f.mount=="wall")
                {
                    if (!surface) continue;
                    const auto& s=*surface;
                    const Vector2 pos(pose.x,pose.y);
                    const float inset=f.windowHeight?0.f:(s.shell?0.f:Room::cell/2)+.01f+f.d/2;
                    const float delta=std::abs(pos.dotProduct(s.right)-s.hit);
                    if (std::abs(std::remainder(pose.angle-s.yaw,f.windowHeight?180.f:360.f))>.01f ||
                        std::abs(pos.dotProduct(s.normal)+inset-s.depth)>.01f || delta>f.w/2+.01f) continue;
                    score=delta-f.w/2-1;
                }
                else
                {
                    const float along=d.dotProduct(forward);
                    if (!structure && (along<0 || d.squaredLength()>5.76f)) continue;
                    const float reach=aimDistance(structure);
                    const auto v=rotate(d-forward*(structure?reach:std::clamp(along,.4f,1.7f)),-pose.angle);
                    if (std::abs(v.x)>f.w*.5f+.24f || std::abs(v.y)>f.d*.5f+.24f) continue;
                    score=(d-forward*reach).squaredLength()+(f.mount=="slab"?1.f:0.f);
                }
                under.push_back(p.id);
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
            auto pose=worldPose(scene.room,local);
            const auto& f=c.furniture.at(it->type);
            if (holding() && (f.windowHeight || f.mount=="wall") && !face) return;
            if (f.windowHeight && rotate(origin-Vector2(local.x,local.y),-local.angle).y>0) pose.angle+=180;
            const auto color=!holding()?chalk:reason.empty()?mint:coral;
            GameCanvas canvas;
            const auto vp=camera?camera->getPersProjMatrix()*camera->getViewMatrix():Matrix4x4::IDENTITY;
            if (holding() && !bag)
            {
                availability(draft.room,f,local,camera?&vp:nullptr,start,size,canvas);
                if (camera && snap.snapped())
                {
                    // Guide line along the snapped edge plus the measured distance from the aim point.
                    const auto& g=snap.guide();
                    const auto z=pose.z+.05f;
                    auto screen=[&](RoomPose p) {
                        const auto w=worldPose(scene.room,{p.x,p.y,z,0});
                        return projectLabel(vp,{w.x,w.y,w.z},start,size);
                    };
                    const auto tint=rgba(245,195,101);
                    if (g.edge) if (auto a=screen(g.edgeA),b=screen(g.edgeB); a && b) segment(canvas,*a,*b,tint,2);
                    if (auto a=screen(g.a),b=screen(g.b); a && b)
                    {
                        segment(canvas,*a,*b,tint,1.5f);
                        canvas.text((*a+*b)*.5f+Vector2(6,-6),tint,g.label+" "+std::to_string(int(std::lround(g.distance*100)))+" 厘米",0,13);
                    }
                }
            }
            if (!camera) return;
            for (float i : {-1.f,1.f}) for (float j : {-1.f,1.f})
            {
                auto corner=[&](float dx,float dy) {
                    const bool wall=f.mount=="wall" || f.windowHeight;
                    auto v=rotate({i*(f.w*.5f-dx),wall?-f.d*.5f-.015f:j*(f.d*.5f-dy)},pose.angle);
                    const float scale=f.windowHeight && !scene.room.plot?scene.room.ceilingZ()/f.h:1.f;
                    const float z=f.windowHeight?(it->sill*Room::cell+f.windowHeight*Room::cell*.5f+j*(f.windowHeight*Room::cell*.5f-dy))*scale:wall?f.h*.5f+j*(f.h*.5f-dy):f.mount=="ceiling"?f.h-.035f:.035f;
                    return projectLabel(vp,{pose.x+v.x,pose.y+v.y,pose.z+z},start,size);
                };
                auto a=corner(0,0), b=corner(f.w*.5f,0), d=corner(0,(f.windowHeight?f.windowHeight*Room::cell:f.mount=="wall"?f.h:f.d)*.5f);
                if (a && b) segment(canvas,*a,*b,color,3);
                if (a && d) segment(canvas,*a,*d,color,3);
            }
        }
    };

    RoomDecor::RoomDecor():state(std::make_unique<State>()) {}
    RoomDecor::~RoomDecor()=default;
    void RoomDecor::reset() {state=std::make_unique<State>();}
    void RoomDecor::setBlueprintDirectory(const std::filesystem::path& folder) {state->plan.directory=folder;}
    void RoomDecor::setOccupants(std::vector<RoomPose> positions) {state->occupants=std::move(positions);state->mapDirty=state->previewDirty=true;}
    void RoomDecor::aim(RoomPose foot,RoomPose direction)
    {
        auto& s=*state;
        s.footZ=foot.z;s.origin={foot.x,foot.y};s.forward={direction.x,direction.y};
        // Relative to entry so the street and hillside cameras start at the same reach.
        s.pitch=direction.z;
        if (!s.initialPitch) s.initialPitch=direction.z;
        const float cells=std::clamp((direction.z-*s.initialPitch)/(8.f*rad),-3.f,3.f);
        // Keep a small dead band on either side of each half-cell boundary.
        if (std::abs(cells-s.pitchCells)>.65f) s.pitchCells=int(std::round(cells));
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
    bool RoomDecor::validPreview() const {return state->reason.empty();}
    bool RoomDecor::cancelled() const {return state->exit;}
    bool RoomDecor::browsing() const {return state->planning || state->bag || state->menu();}
    bool RoomDecor::holding() const {return state->holding();}
    bool RoomDecor::canUndo() const {return state->history.canUndo();}
    bool RoomDecor::canRedo() const {return state->history.canRedo();}
    bool RoomDecor::modified() const {return state->history.modified();}
    void RoomDecor::guardExit(bool on) {state->guarded=on;}
    bool RoomDecor::takeLeave() {return std::exchange(state->leaving,false);}
    bool RoomDecor::resizing() const {return state->holding() && state->resizable() && !browsing();}
    bool RoomDecor::canRotate(const RoomCatalog& c,const RoomState& draft) const
    {
        const auto p=locate(draft.layout,state->selected);
        if (!holding() && (p==draft.layout.pieces.end() || p->locked)) return false;
        const auto& f=c.furniture.at(holding()?state->type:p->type);
        return !f.windowHeight && f.mount!="wall";
    }
    bool RoomDecor::available(int key,const RoomCatalog& c,const RoomState& draft) const
    {
        const auto& s=*state;
        if (key==GLFW_KEY_G) return true;
        if (key==GLFW_KEY_ENTER) return !holding() || (s.held.empty() && (s.building || isWindow(s.type)));
        if (key==GLFW_KEY_Z || key==GLFW_KEY_Y) return !s.confirm && !s.menu() && (key==GLFW_KEY_Z?canUndo():canRedo());
        if (s.planning) return false;
        if (key==GLFW_KEY_H || key==GLFW_KEY_I) return true;
        if (key==GLFW_KEY_E) return holding() || !s.selected.empty() || browsing();
        if (key==GLFW_KEY_M) return !draft.room.plot && (!s.bag || s.building);
        if (s.menu()) return std::find(s.actions.begin(),s.actions.end(),key)!=s.actions.end() || key==GLFW_KEY_TAB ||
            (key>=GLFW_KEY_1 && key<GLFW_KEY_1+int(s.actions.size()));
        if (s.confirm) return false;
        if (key==GLFW_KEY_R) return canRotate(c,draft);
        if (key==GLFW_KEY_X) return canStore(draft);
        if (key==GLFW_KEY_P || key==GLFW_KEY_F || key==GLFW_KEY_V)
            return draft.room.plot && s.held.empty() && (key!=GLFW_KEY_F || s.storey+1<Room::maxStoreys) && (key!=GLFW_KEY_V || s.storey>0);
        if (key>=GLFW_KEY_1 && key<=GLFW_KEY_9)
            return s.bag ? key-GLFW_KEY_1<s.slotCount() : s.building && s.held.empty() && key<=(draft.room.plot?GLFW_KEY_6:GLFW_KEY_3);
        if (resizing())
        {
            const auto& part=c.furniture.at(s.type);
            const int width=std::lround(part.w/Room::cell);
            if (key==GLFW_KEY_MINUS) return width>(part.windowHeight?2:1);
            if (key==GLFW_KEY_EQUAL) return width<(part.windowHeight?8:4);
            if (key==GLFW_KEY_PAGE_DOWN) return part.windowHeight?part.windowHeight>2:width>1;
            if (key==GLFW_KEY_PAGE_UP) return part.windowHeight?part.windowHeight<8:width<4;
        }
        return true;
    }
    bool RoomDecor::canStore(const RoomState& draft) const
    {
        if (holding() && state->held.empty()) return true;
        const auto p=locate(draft.layout,state->selected);
        return p!=draft.layout.pieces.end() && !p->locked && p->contents.empty() && p->event.empty() && p->npc &&
            std::none_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& q){return q.parent==p->id;});
    }
    void RoomDecor::seedHistory(const RoomState& before,const RoomState& after)
    {
        // The caller has just persisted "after", so undo may move back but the draft reads as saved.
        state->history.record(BuildingEdit(before,after));
        state->history.markSaved();
    }
    HeldItem RoomDecor::heldItem(const RoomCatalog& c) const
    {
        HeldItem item;
        if (!state->holding()) return item;
        const auto& f=c.furniture.at(state->type);
        item.id=state->type;
        item.kind=state->building && state->held.empty() ? HeldItem::Kind::Material : HeldItem::Kind::Furniture;
        item.hint=f.name+(state->reason.empty()?"":std::string(" · ")+state->reason);
        return item;
    }
    void RoomDecor::focus(const std::string& pieceId)
    {
        state->selected=pieceId;
        state->under={pieceId};
        state->openTarget=true;
        state->keys.push_back(GLFW_KEY_E);
    }
    Controls::Mode RoomDecor::controlMode() const
    {
        if (browsing()) return Controls::Mode::Catalog;
        if (!state->holding()) return Controls::Mode::Decor;
        if (state->resizable()) return Controls::Mode::Sizing;
        return state->building?Controls::Mode::Building:Controls::Mode::Placement;
    }
    void RoomDecor::key(int k) {if (k==GLFW_KEY_ESCAPE) state->escape();else state->keys.push_back(k);}
    bool RoomDecor::draw(float x,float y,float w,float h,const RoomCatalog& c,RoomState& draft,const std::string& notice)
    {
        if (w<=0 || h<=0 || cancelled()) return false;
        auto& s=*state;
        if (!s.loaded)
        {
            s.loaded=s.doc.load(c.root.parent_path()/"ui/room-decor.ui.json");
            if (!s.loaded) {LOG_ERROR("{}",s.doc.error());s.exit=true;return false;}
            s.doc.set("stockSize",3*Controls::slotPitch);
            auto bind=[&](const char* id,int k){s.doc.on(id,[&s,k](int){s.keys.push_back(k);});};
            bind("save",GLFW_KEY_ENTER);bind("rotate",GLFW_KEY_R);bind("store",GLFW_KEY_X);bind("undo",GLFW_KEY_Z);bind("redo",GLFW_KEY_Y);
            s.doc.on("exit",[&s](int){s.escape();});
            bind("mode",GLFW_KEY_M);bind("filter",GLFW_KEY_TAB);bind("bag",GLFW_KEY_B);bind("use",GLFW_KEY_E);
            s.icons.emplace(c.root/"icons.json");
            for (const auto& [id,def]:c.furniture)
                if (!s.icons->contains(id)) {LOG_ERROR("无法加载房间物品缩略图 {}",id);s.exit=true;return false;}
            bind("materials",GLFW_KEY_H);bind("floor",GLFW_KEY_F);bind("lower",GLFW_KEY_V);
            bind("confirm",GLFW_KEY_ENTER);bind("fill",GLFW_KEY_P);
            bind("shorter",GLFW_KEY_PAGE_DOWN);bind("taller",GLFW_KEY_PAGE_UP);
            bind("smaller",GLFW_KEY_MINUS);bind("larger",GLFW_KEY_EQUAL);
            s.doc.custom("categories",[&s](GameCanvas& canvas,UIRect rect){
                const float width=rect.size.x/std::size(categories);
                for (int i=0;i<int(std::size(categories));++i)
                {
                    const auto pos=rect.pos+Vector2(i*width,0);
                    canvas.fill(pos+Vector2(1,0),pos+Vector2(width-1,rect.size.y),i==s.category?rgba(245,195,101):rgba(205,218,204),5);
                    const float font=std::min(11.f,width*.225f);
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
                    s.automatic.reset();s.offset={};s.face.reset();s.selected.clear();s.group.clear();
                    s.rebuild=s.mapDirty=s.previewDirty=true;
                }
                if (changed && ascending && (!s.holding() || s.type=="build_stairs") &&
                    std::none_of(draft.layout.pieces.begin(),draft.layout.pieces.end(),[&](const Piece& p){
                        return p.storey==level && c.furniture.at(p.type).mount=="slab";
                    }))
                {
                    s.building=true;s.choose("build_floor",c,draft.room);
                    s.message="虚拟网格不承重 · {E} 逐格铺板 · {menu} 补满本层";
                }
            }
        }
        bool save=false;
        if (s.resizable() && !browsing())
        {
            const float wheel=ImGui::GetIO().MouseWheel;
            if (wheel*s.sizeWheel<0) s.sizeWheel=0;
            s.sizeWheel+=wheel;
            const int steps=std::clamp(int(s.sizeWheel),-3,3);
            s.sizeWheel-=std::trunc(s.sizeWheel);
            const bool high=isWindow(s.type) && ImGui::GetIO().KeyShift;
            for (int i=0;i<std::abs(steps);++i) s.keys.push_back(high?(steps>0?GLFW_KEY_PAGE_UP:GLFW_KEY_PAGE_DOWN):(steps>0?GLFW_KEY_EQUAL:GLFW_KEY_MINUS));
        }
        else s.sizeWheel=0;
        const auto& window=g_runtime_global_context.m_window_system;
        if (s.holding() && !browsing() && window && window->getFocusMode() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            (isWindow(s.type) || c.furniture.at(s.type).mount=="wall")) s.keys.push_back(GLFW_KEY_E);
        // Shift while holding furniture turns smart snapping off for as long as it is held.
        const bool shift=ImGui::GetIO().KeyShift;
        if (s.holding() && !browsing() && s.snapOff!=shift && SnapEngine::applies(c.furniture.at(s.type)))
        { s.snapOff=shift;s.snap.cancel();s.previewDirty=true; }
        // A left click on a snapped preview cycles to the next candidate.
        if (s.holding() && !browsing() && window && window->getFocusMode() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            !isWindow(s.type) && SnapEngine::applies(c.furniture.at(s.type)) && c.furniture.at(s.type).mount!="wall")
            s.keys.push_back(GLFW_KEY_TAB);
        if (!std::exchange(s.openTarget,false)) s.focus(c,draft);
        for (int key : s.keys)
        {
            if (s.bag && s.rowsDirty) s.rebuildRows(c,draft.room.plot);
            s.message.clear();
            save=s.command(key,c,draft);
            if (save) break;
            s.focus(c,draft);
        }
        s.keys.clear();
        if (!s.holding()) { s.snapOff=false;s.snap.cancel(); }
        if (s.planning)
        {
            ImGui::SetNextWindowPos({x+w*.5f,y+h*.5f},ImGuiCond_Always,{.5f,.5f});
            ImGui::SetNextWindowSize({std::min(540.f,w),std::min(730.f,h)},ImGuiCond_Always);
            if (ImGui::Begin("住宅平面图###building-plan",nullptr,ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings))
            {
                if (ImGui::Button("返回布置")) s.escape();
                ImGui::SameLine();
                ImGui::BeginDisabled(!s.history.canUndo());
                if (ImGui::Button("撤销")) s.command(GLFW_KEY_Z,c,draft);
                ImGui::EndDisabled();ImGui::SameLine();
                ImGui::BeginDisabled(!s.history.canRedo());
                if (ImGui::Button("重做")) s.command(GLFW_KEY_Y,c,draft);
                ImGui::EndDisabled();ImGui::SameLine();
                if (ImGui::Button("保存布置")) save=true;
                if (!s.message.empty() || !notice.empty()) ImGui::TextWrapped("%s",(s.message.empty()?notice:s.message).c_str());
                RoomState next;
                if (s.plan.draw(c,draft,next,s.occupants) && s.change(c,draft,std::move(next))) s.message.clear();
                if (s.storey!=s.plan.storey) {s.storey=s.plan.storey;s.rebuild=s.previewDirty=s.mapDirty=true;}
            }
            ImGui::End();
            return save;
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
        if (s.bag && s.rowsDirty) s.rebuildRows(c,draft.room.plot);
        const auto sizes=s.building && !browsing() && s.held.empty()?buildingSizes(s.type):nullptr;
        const bool windowSize=!browsing() && isWindow(s.type);
        s.doc.set("sizing",sizes || windowSize);s.doc.set("windowSize",windowSize);
        if (windowSize) s.doc.set("windowHeight","窗高 "+std::to_string(c.furniture.at(s.type).windowHeight)+" 格");
        if (sizes || windowSize)
        {
            const auto n=std::to_string(std::lround(c.furniture.at(s.type).w/Room::cell));
            s.doc.set("dimensions",windowSize?"窗宽 "+n+" 格":sizes==wallWidths?"墙宽 "+n+" 格":"地板 "+n+" × "+n+" 格");
        }
        s.doc.set("tabs",!s.menu() && !s.confirm);s.doc.set("plot",draft.room.plot && !s.menu() && !s.confirm);
        s.doc.set("templates",!s.building && !draft.room.plot);s.doc.set("furniture",!s.building);
        s.doc.set("icons",!s.mode);s.doc.set("options",s.mode!=0);
        s.doc.set("confirming",s.confirm!=0);s.doc.set("categories",s.building && draft.room.plot);s.doc.set("confirmPrompt",s.confirm==3?"确认清空并收回家具？":s.confirm==2?"用双层蓝图替换并收回家具？":"用单层蓝图替换并收回家具？");
        s.doc.set("bagOpen",s.bag && !s.confirm);s.doc.set("menuOpen",s.menu());s.doc.set("tools",!browsing());s.doc.set("browsing",browsing());
        Controls::setMode(controlMode());
        const auto hint=[&](const char* id,std::string_view text) { s.doc.set(id,Controls::hints(text)); };
        if (s.bag)
        {
            hint("mode",(s.mode==1?"布局模板":s.mode==2?"房间风格":"随身家具 · 无限取用"));
            hint("filter",s.mode?"[Tab] 套用模板与风格":std::string("[Tab] 分类  /  ")+filters[s.filter]);
        }
        hint("use",s.holding()?(s.building && s.held.empty() && !windowSize?"{E}  放置并继续":"{E}  确认摆放"):s.building?"{E}  构件操作":"{E}  家具操作");
        if (s.menu()) hint("choice","{上下}选择 · {E} 确认");
        s.highlight(c,draft,scene(draft),{x,y},{w,h});
        s.doc.set("capacity",std::to_string(draft.room.plot?s.storey+1:draft.room.floor)+" 楼  ·  "+(s.building?"建材":"家具"));
        std::string status=notice;
        if (status.empty() && s.holding()) status=c.furniture.at(s.type).name+"  ·  "+(s.reason.empty()?"可以放下":s.reason);
        if (status.empty() && !s.selected.empty()) status=c.furniture.at(locate(draft.layout,s.selected)->type).name+"  ·  [E] 操作   [menu] 更多操作";
        if (status.empty()) status=std::string("{menu} 操作   {E} 家具操作");
        if (s.bag) status=s.confirm?"{E} 确认替换 · {Esc} 返回":s.building?(draft.room.plot?"{PgUp/PgDn} 分类 · {方向键}选择 · {E} 取用":"{方向键}选择 · {E} 确认"):"家具背包 · {方向键}选取 · {E} 确认 · {PgUp/PgDn} 翻页"+std::string(" · {Tab} 分类");
        if (s.menu()) status="选择家具操作  /  {上下}选择 · {E} 确认 · {Esc} 返回";
        if (sizes || windowSize)
        {
            if (Controls::usingPad()) status+=windowSize?"  ·  {furniture}+{左右}调宽  {furniture}+{上下}调高":"  ·  {furniture}+{方向键}调大小";
            else status+=windowSize?"  ·  滚轮调宽  Shift+滚轮调高":"   ·   滚轮或 - / = 调大小   {menu} 旋转   {E} 放置";
        }
        else if (s.holding() && !browsing()) status+=c.furniture.at(s.type).mount=="wall"?"   ·   绿格表示挂件中心可放":s.building?"   ·   {menu} 旋转   {E} 放置   {Esc} 停止":"   ·   外框内全绿可放";
        const bool wallTool=s.holding() && (windowSize || c.furniture.at(s.type).mount=="wall");
        if (wallTool && !browsing())
        {
            const auto& f=c.furniture.at(s.type);
            const float scale=f.windowHeight && !draft.room.plot?draft.room.ceilingZ()/f.h:1.f;
            const int cm=std::lround(100*scale*wallLevel(draft.room,f,s.height));
            status+="  ·  距本层地面 "+std::to_string(cm)+" 厘米";
            if (!Controls::usingPad()) status+="  ·  左键确认";
        }
        s.doc.set("canRotate",!wallTool);
        s.doc.set("materialsLabel",Text::get("room.materials"));
        s.doc.set("bagLabel",Text::get("room.furniture"));
        s.doc.set("lowerLabel",Text::get("room.down"));
        s.doc.set("floorLabel",Text::get("room.up"));
        s.doc.set("fillLabel",Text::get("room.fill"));
        s.doc.set("rotateLabel",Text::get("room.rotate"));
        s.doc.set("storeLabel",Text::get("room.store"));
        s.doc.set("undoLabel",Text::get("room.undo"));
        s.doc.set("redoLabel",Text::get("room.redo"));
        s.doc.set("saveLabel",Text::get("room.save"));
        s.doc.set("cancelLabel",Text::get("room.back"));
        s.doc.set("exitLabel",Text::get("room.return"));
        s.doc.set("confirmLabel",Text::get("room.confirm"));
        hint("status",status);
        const char* controls=browsing()?"{Esc} 返回布置":windowSize?"俯仰或{上下}调窗台   {左右}沿墙移动   {E} 嵌窗   {Esc} 取消":s.building?"{方向键}微调   {menu} 转向   {E} 连放   {Esc} 收手   {Enter} 保存":s.holding() && c.furniture.at(s.type).mount=="wall"?
            "俯仰或{上下}调高度   {左右}沿墙移动   {E} 挂上   {Esc} 取消":
            s.holding() && SnapEngine::applies(c.furniture.at(s.type)) && c.furniture.at(s.type).mount!="wall"?
            "{WASD} 移动   {方向键}移动 0.25 米   {Tab} 切换吸附   按住 {Shift} 关闭吸附   {menu} 旋转   {E} 放下":
            "{WASD} 移动   {方向键}移动 0.25 米   {menu} 旋转   {Enter} 保存";
        hint("controls",s.message.empty()?controls:s.message);
        s.doc.draw({x,y},{w,h},!window || !window->getFocusMode(),Controls::inventoryScale(w,h));
        return save && !s.exit;
    }
}
