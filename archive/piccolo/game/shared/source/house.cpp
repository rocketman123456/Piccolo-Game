#include "room.h"
#include "building_command.h"
#include "building_structure.h"
#include "building_edit.h"
#include "building_finish.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Narusaka
{
    bool buildingPart(const Furniture& f)
    {
        return f.mount=="edge" || f.mount=="slab" || f.mount=="stairs" || f.mount=="roof";
    }
    static constexpr float cell=Room::cell,half=cell/2;
    void snapBuilding(const Room& r,const Furniture& f,Piece& p)
    {
        p.angle=90*std::round(std::remainder(p.angle,360.f)/90);
        const bool vertical=std::abs(p.angle)==90;
        const float width=f.w,depth=f.d;
        p.x=snapCenter(p.x+r.w/2,vertical?depth:width)-r.w/2;
        p.y=snapCenter(p.y,vertical?width:depth);
    }
    namespace
    {
        bool near(float a,float b){return std::abs(a-b)<.001f;}
        bool vertical(const Piece& p){return near(std::abs(std::remainder(p.angle,180.f)),90);}
        bool at(const Piece& p,float x,float y){return near(p.x,x) && near(p.y,y);}
    }
    enum { Floor=1, Roof=2, Wall=4, Window=8, Shaft=16, Removable=32, Solid=64, Vertical=128 };
    HouseGrid::HouseGrid(const Room& r):nx(std::lround(r.w/cell)),ny(std::lround(r.d/cell)),cells((r.plot?Room::maxStoreys:1)*(nx+1)*(ny+1)) {}
    std::string HouseGrid::add(const Room& r,const Furniture& f,const Piece& p)
    {
        const int levels=r.plot?Room::maxStoreys:1;
        if (p.storey<0 || p.storey>=levels) return "楼层超出范围";
        Piece snapped;snapped.x=p.x;snapped.y=p.y;snapped.angle=p.angle;snapBuilding(r,f,snapped);
        if (!at(p,snapped.x,snapped.y) || !near(std::remainder(p.angle-snapped.angle,360.f),0)) return "构件需要对齐格线";
        const bool v=vertical(p),edge=f.mount=="edge",stairs=f.mount=="stairs";
        const float a=f.w/2,b=f.d/2;
        if (std::abs(p.x)+(v?b:a)>r.w/2+.001f || std::abs(p.y-r.d/2)+(v?a:b)>r.d/2+.001f) return "超出用地";
        if (!r.plot && !edge) return "保留原有承重结构";
        if (stairs && p.storey+1>=levels) return "最高为 16 楼，不能继续向上搭梯";
        const int x=std::lround((p.x+r.w/2-(v?b:a))/cell),y=std::lround((p.y-(v?a:b))/cell);
        const int u=std::lround(f.w/cell),t=std::lround(f.d/cell);
        const int mask=isWindow(f.id)?Window:edge?Wall:stairs?Shaft:f.mount=="slab"?Floor:Roof;
        if (mask==Window && (p.sill<1 || p.sill>maxSill(f))) return "窗户上下至少保留一格墙体";
        for (int i=0;i<u;++i) for (int j=0;j<t;++j)
        {
            const int col=x+(v?j:i),row=y+(v?i:j),index=row*(nx+1)+col,stride=(nx+1)*(ny+1);
            const int here=p.storey*stride+index;
            auto& flags=cells[here];
            if (!stairs && (flags&mask)) return "此处已有构件";
            const int below=p.storey?cells[here-stride]:0;
            const int above=p.storey+1<levels?cells[here+stride]:0;
            if ((mask==Floor && (below&(Roof|Shaft))) ||
                (mask==Roof && ((flags&Shaft) || (above&Floor))) ||
                (stairs && ((flags&Roof) || ((above&Floor) && !(above&Removable)))))
                return "楼板、屋顶或梯井重叠";
            flags|=mask;
            if (buildingSizes(f.id)==wallWidths) flags|=Solid|(v?Vertical:0);
            if (previewStairs && mask==Floor && p.fromBag && !p.locked && p.id.rfind("auto_floor_",0)==0) flags|=Removable;
        }
        if (edge || stairs) structures.push_back(&p);
        return {};
    }
    namespace
    {
        struct Span
        {
            float low,high;
            bool overlaps(Span other) const {return low<other.high-.001f && high>other.low+.001f;}
        };
        // Slice the baked ramp and rails at a grid column. Keep exact Z at storey boundaries.
        template<class Hit> bool stairSlice(const Room& r,const Furniture& f,const Piece& p,float x,float y,Hit hit)
        {
            const float a=p.angle*.01745329252f,u=std::cos(a),v=std::sin(a);
            const float across=(x-p.x)*u+(y-p.y)*v,along=(y-p.y)*u-(x-p.x)*v;
            if (std::abs(across)>=f.w/2 || std::abs(along)>=f.d/2) return false;
            for (const auto& b:f.colliders)
            {
                if (std::abs(across-b.x)>=b.w/2+half-.001f) continue;
                const float c=std::cos(b.pitch),s=std::sin(b.pitch),extent=(b.d*c+b.h*std::abs(s))/2;
                const float lo=std::max(-extent,along-b.y-half),hi=std::min(extent,along-b.y+half);
                if (hi<=lo+.001f) continue;
                const float z=p.storey*r.height+b.z,t=b.h/(2*c),limit=(b.d*std::abs(s)+b.h*c)/2;
                if (hit(Span{z+std::max(-limit,std::min(lo*s,hi*s)/c-t),z+std::min(limit,std::max(lo*s,hi*s)/c+t)})) return true;
            }
            return false;
        }
    }
    bool HouseGrid::stairBlocked(const RoomCatalog& c,const Room& r,const Layout& l,const Piece& p,int i,int j) const
    {
        if (!r.plot || p.storey+1>=Room::maxStoreys) return true;
        const auto& f=c.furniture.at(p.type);
        const float x=(i+.5f)*cell-r.w/2,y=(j+.5f)*cell;
        const int stride=(nx+1)*(ny+1),k=p.storey*stride+j*(nx+1)+i;
        const auto above=cells[k+stride];
        if (!(cells[k]&Floor) && (!p.storey || !(cells[k-stride]&Shaft))) return true;
        if ((cells[k]&Roof) || ((above&Floor) && !(above&Removable))) return true;
        const float w=(vertical(p)?f.d:f.w)/2,d=(vertical(p)?f.w:f.d)/2;
        const bool inside=std::abs(x-p.x)<w && std::abs(y-p.y)<d;
        if (!inside)
        {
            if (cells[k]&Shaft) return true;
            for (const auto& q:l.pieces) if (q.storey==p.storey && coversCell(localPose(c,r,l,q),c.furniture.at(q.type),{x,y,0,0},cell)) return true;
            return false;
        }
        for (const auto& q:l.pieces)
        {
            if (!q.parent.empty()) continue;
            const auto& item=c.furniture.at(q.type);
            const bool supportedAbove=q.storey==p.storey+1 && item.mount!="wall" && item.mount!="ceiling";
            if ((supportedAbove || (q.storey==p.storey && item.mount=="ceiling")) &&
                coversCell(localPose(c,r,l,q),item,{x,y,0,0},cell)) return true;
        }
        return stairSlice(r,f,p,x,y,[&](Span band){
            for (int n:{k,k+stride})
            {
                const float base=(n/stride)*r.height;
                if (band.overlaps({base,base+r.height}) &&
                    (cells[n]&Wall)) return true;
            }
            for (auto q:structures) if (q!=&p && q->type==p.type && std::abs(q->storey-p.storey)<=1 &&
                stairSlice(r,f,*q,x,y,[&](Span other){return band.overlaps(other);})) return true;
            for (const auto& q:l.pieces)
            {
                if (q.storey<p.storey || q.storey>p.storey+1) continue;
                const auto& item=c.furniture.at(q.type);
                if (buildingPart(item)) continue;
                const auto pos=localPose(c,r,l,q);
                if (band.overlaps({pos.z,pos.z+item.h}) && coversCell(pos,item,{x,y,0,0},cell)) return true;
            }
            return false;
        });
    }
    std::string HouseGrid::check(const RoomCatalog& c,const Room& r,const Layout& l) const
    {
        auto tile=[&](int n,int i,int j){return cells[(n*(ny+1)+j)*(nx+1)+i];};
        for (const auto* part:structures)
        {
            const auto& p=*part;
            const auto& f=c.furniture.at(p.type);
            const bool window=isWindow(f.id);
            if (!r.plot && !window) continue;
            const int w=std::lround((vertical(p)?f.d:f.w)/cell),d=std::lround((vertical(p)?f.w:f.d)/cell);
            const int x=std::lround((p.x+r.w/2)/cell-w*.5f),y=std::lround(p.y/cell-d*.5f);
            for (int j=y;j<y+d;++j) for (int i=x;i<x+w;++i)
            {
                const int flags=tile(p.storey,i,j);
                if (window)
                {
                    if (!(flags&Solid) || bool(flags&Vertical)!=vertical(p)) return "窗户需要同层、同方向的连续实墙";
                    continue;
                }
                if (flags&Floor) continue;
                if (f.mount=="stairs" && p.storey && (tile(p.storey-1,i,j)&Shaft)) continue;
                return "下方缺少楼板";
            }
        }
        for (const auto* stair:structures) if (stair->type=="build_stairs")
        {
            const auto& p=*stair;
            const auto& f=c.furniture.at(p.type);
            const float w=(vertical(p)?f.d:f.w)/2,d=(vertical(p)?f.w:f.d)/2;
            const int x=std::lround((p.x+r.w/2-w)/cell),y=std::lround((p.y-d)/cell);
            for (int i=x;i<x+std::lround(2*w/cell);++i) for (int j=y;j<y+std::lround(2*d/cell);++j)
                if (stairBlocked(c,r,{},p,i,j)) return "楼梯与构件相交";
        }
        for (const auto& p:l.pieces)
        {
            const auto& f=c.furniture.at(p.type);
            if (buildingPart(f)) continue;
            const auto pos=localPose(c,r,l,p);
            const float a=pos.angle*.01745329252f,u=std::abs(std::cos(a)),v=std::abs(std::sin(a));
            const float w=(u*f.w+v*f.d)/2,d=(v*f.w+u*f.d)/2;
            auto intersects=[&](float x,float y,float hw,float hd){
                const float dx=x-pos.x,dy=y-pos.y;
                return std::abs(dx)<w+hw-.001f && std::abs(dy)<d+hd-.001f &&
                       std::abs(dx*std::cos(a)+dy*std::sin(a))<f.w/2+u*hw+v*hd-.001f &&
                       std::abs(dy*std::cos(a)-dx*std::sin(a))<f.d/2+v*hw+u*hd-.001f;
            };
            bool mounted=f.mount!="wall";
            if (!r.plot && !mounted)
            {
                const float dx=r.w/2-std::abs(pos.x)-w-r.shell.wall,dy=std::min(pos.y,r.d-pos.y)-d-r.shell.wall;
                const float yaw=std::remainder(pos.angle,360.f);
                mounted=(dx<=.02f && near(yaw,pos.x<0?90:-90)) || (dy<=.02f && near(std::abs(yaw),pos.y<r.d/2?180:0));
            }
            for (const auto* structure:structures)
            {
                const auto& q=*structure;
                const float x=std::abs(pos.x-q.x),y=std::abs(pos.y-q.y);
                if (q.type=="build_stairs")
                {
                    const auto& stairs=c.furniture.at(q.type);
                    if (p.storey<q.storey || p.storey>q.storey+1 || !intersects(q.x,q.y,(vertical(q)?stairs.d:stairs.w)/2,(vertical(q)?stairs.w:stairs.d)/2)) continue;
                    for (int i=std::max(0,int((pos.x+r.w/2-w)/cell));i<nx && i*cell<pos.x+r.w/2+w;++i)
                    for (int j=std::max(0,int((pos.y-d)/cell));j<ny && j*cell<pos.y+d;++j)
                    {
                        const float cx=(i+.5f)*cell-r.w/2,cy=(j+.5f)*cell;
                        if (intersects(cx,cy,half,half) && stairSlice(r,stairs,q,cx,cy,[&](Span s){return s.overlaps({pos.z,pos.z+f.h});})) return "占用楼梯";
                    }
                    continue;
                }
                const auto& part=c.furniture.at(q.type);
                if (p.storey!=q.storey || part.mount!="edge") continue;
                const bool side=vertical(q);
                const float along=side?y:x,dist=side?x-w:y-d;
                const float span=part.w/2,scale=r.plot?1.f:r.ceilingZ()/part.h;
                if ((side?y-d:x-w)>=span-.001f) continue;
                const float bottom=pos.z-p.storey*r.height;
                if (q.type=="build_door")
                {
                    for (const auto& b:part.colliders) if (bottom+f.h>(b.z-b.h/2)*scale && bottom<(b.z+b.h/2)*scale &&
                        intersects(q.x+(side?0:b.x),q.y+(side?b.x:0),(side?b.d:b.w)/2,(side?b.w:b.d)/2)) return "与门框重叠";
                }
                else if (intersects(q.x,q.y,side?part.d/2:span,side?span:part.d/2)) return "与墙体重叠";
                // The hanging anchor can sit on a single narrow wall segment.
                if (isWindow(q.type) && f.mount=="wall" && near(dist,part.d/2+.01f) &&
                    bottom<(q.sill+part.windowHeight)*cell*scale && bottom+f.h>q.sill*cell*scale) return "不能挂在窗玻璃上";
                const bool solid=buildingSizes(q.type)==wallWidths ||
                                 (q.type=="build_door" && bottom>=2.38f*scale);
                if (solid && along<=span+.001f && near(dist,part.d/2+.01f) &&
                    near(std::remainder(pos.angle-(side?(pos.x>q.x?90:-90):(pos.y>q.y?180:0)),360.f),0)) mounted=true;
            }
            if (!mounted) return "请挂在实墙上";
            if (!r.plot || !p.parent.empty() || f.mount=="wall") continue;
            for (int i=std::max(0,int((pos.x+r.w/2-w)/cell));i<nx && i*cell<pos.x+r.w/2+w;++i)
            for (int j=std::max(0,int((pos.y-d)/cell));j<ny && j*cell<pos.y+d;++j)
            {
                if (!intersects((i+.5f)*cell-r.w/2,(j+.5f)*cell,half,half)) continue;
                const int flags=tile(p.storey,i,j);
                if (f.mount!="ceiling" && !(flags&Floor)) return "下方缺少楼板";
                if (f.mount=="ceiling" && !(flags&Roof) && (p.storey+1>=Room::maxStoreys || !(tile(p.storey+1,i,j)&Floor))) return "上方缺少楼板或屋顶";
            }
        }
        return {};
    }
    // Pack whole squares without spanning a shaft, a roof or an existing tile.
    template<class Emit>
    static void tileFloor(int nx,int ny,std::vector<unsigned char>& free,Emit emit)
    {
        for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
        {
            if (!free[y*nx+x]) continue;
            int size=1;
            while (size<4 && x+size<nx && y+size<ny)
            {
                int i=0;
                for (;i<=size;++i)
                    if (!free[(y+size)*nx+x+i] || !free[(y+i)*nx+x+size]) break;
                if (i<=size) break;
                ++size;
            }
            for (int j=0;j<size;++j) std::fill_n(free.begin()+(y+j)*nx+x,size,0);
            emit(x,y,size);
        }
    }
    // Only generated tiles may be cut away by a later staircase. Hand-laid floors stay protected.
    void openStairwell(const RoomCatalog& c,Layout& layout,const Piece& stair)
    {
        const auto& f=c.furniture.at(stair.type);
        const int upper=stair.storey+1;
        const RoomPose pose{stair.x,stair.y,0,stair.angle};
        auto& pieces=layout.pieces;
        std::vector<Piece> fragments;
        auto end=std::remove_if(pieces.begin(),pieces.end(),[&](const Piece& p){
            if (p.storey!=upper || !p.fromBag || p.locked || p.id.rfind("auto_floor_",0)!=0) return false;
            const auto& tile=c.furniture.at(p.type);
            if (tile.mount!="slab" || !coversCell(pose,f,{p.x,p.y,0,0},tile.w)) return false;
            const int n=std::lround(tile.w/cell);
            const float left=p.x-tile.w/2,front=p.y-tile.d/2;
            std::vector<unsigned char> free(n*n);
            for (int j=0;j<n;++j) for (int i=0;i<n;++i)
                free[j*n+i]=!coversCell(pose,f,{left+(i+.5f)*cell,front+(j+.5f)*cell,0,0},cell);
            tileFloor(n,n,free,[&](int i,int j,int size){
                Piece part=p;
                part.id+=":"+std::to_string(j*n+i);part.type=floorTiles[size-1];
                cropFinish(part,n,i,j,size,size);
                part.x=left+(i+size*.5f)*cell;part.y=front+(j+size*.5f)*cell;
                fragments.push_back(std::move(part));
            });
            return true;
        });
        pieces.erase(end,pieces.end());
        if (!fragments.empty())
            pieces.insert(pieces.begin(),std::make_move_iterator(fragments.begin()),std::make_move_iterator(fragments.end()));
    }
    static bool pave(const RoomCatalog& c,RoomState& state,const BuildingStructure::Region& area)
    {
        const auto& r=state.room;
        const int storey=area.level,origin=std::lround(r.w/(2*cell));
        if (!r.plot || storey<0 || storey>=Room::maxStoreys) return false;
        HouseGrid grid(r);
        auto& pieces=state.layout.pieces;
        std::set<std::string> generated;
        for (const auto& p:pieces)
        {
            const auto& f=c.furniture.at(p.type);
            if (!buildingPart(f)) continue;
            if (p.id.rfind("auto_floor_",0)==0) generated.insert(p.id);
            if (!grid.add(r,f,p).empty()) return false;
        }
        const int stride=(grid.nx+1)*(grid.ny+1);
        const auto before=pieces.size();
        std::vector<unsigned char> free(grid.nx*grid.ny);
        for (int j=area.bottom;j<area.top;++j) for (int i=area.left+origin;i<area.right+origin;++i)
        {
            const int k=storey*stride+j*(grid.nx+1)+i;
            if ((storey && (grid.cells[k-stride]&(Shaft|Roof))) || (grid.cells[k]&Floor)) continue;
            free[j*grid.nx+i]=1;
        }
        tileFloor(grid.nx,grid.ny,free,[&](int i,int j,int size){
            const int k=storey*stride+j*(grid.nx+1)+i;
            Piece p{"auto_floor_"+std::to_string(k),floorTiles[size-1],"",(i+size*.5f)*cell-r.w/2,(j+size*.5f)*cell};
            while (generated.count(p.id)) p.id+="_";
            p.fromBag=true;p.storey=storey;pieces.push_back(std::move(p));
        });
        return pieces.size()!=before;
    }
    bool fillFloor(const RoomCatalog& c,RoomState& state,int storey)
    {
        const int side=std::lround(state.room.w/(2*cell));
        return pave(c,state,{storey,-side,0,side,int(std::lround(state.room.d/cell)),false});
    }

    void PlanCommand::snap()
    {
        if (kind!=Wall && kind!=Door) return;
        if (std::abs(endX-x)>=std::abs(endY-y)) {endY=y;if (kind==Door) endX=x+(endX<x?-7:7);}
        else {endX=x;if (kind==Door) endY=y+(endY<y?-7:7);}
    }

    namespace
    {
        struct PlanWriter
        {
            RoomState& s;
            int level;
            std::set<std::string> ids;
            explicit PlanWriter(RoomState& state,int n):s(state),level(n)
            {
                for (const auto& p:s.layout.pieces) ids.insert(p.id);
            }
            void add(Piece p)
            {
                p.id="plan_"+std::to_string(ids.size());
                while (!ids.insert(p.id).second) p.id+="_";
                p.fromBag=true;p.storey=level;s.layout.pieces.push_back(std::move(p));
            }
            void line(bool side,int fixed,int lo,int hi,Piece source={})
            {
                while (lo<=hi)
                {
                    const int n=std::min(4,hi-lo+1);
                    source.type=wallWidths[n-1];source.angle=side?90:0;
                    source.x=(side?fixed+.5f:lo+n*.5f)*cell-s.room.w/2;
                    source.y=(side?lo+n*.5f:fixed+.5f)*cell;
                    add(source);lo+=n;
                }
            }
            // Intersections share their existing solid cell. Never silently bridge an opening.
            bool blocked=false;
            void draw(const BuildingStructure& structure,const BuildingStructure::Axis& axis)
            {
                const int origin=std::lround(s.room.w/(2*cell));
                int start=axis.first;
                for (int i=start;i<=axis.last+1;++i)
                {
                    const int x=axis.vertical?axis.fixed:i,y=axis.vertical?i:axis.fixed;
                    if (i<=axis.last)
                    {
                        const int hit=structure.wallAt(level,x,y);
                        if (hit<0) continue;
                        const auto& wall=structure.walls[hit];
                        for (int id:wall.openings)
                        {
                            const auto& p=s.layout.pieces[id];
                            const float u=(wall.vertical?p.y:p.x)/cell;
                            if (p.type=="build_door" && std::abs((wall.vertical?y:x)+.5f-u)<4) {blocked=true;return;}
                        }
                    }
                    line(axis.vertical,axis.fixed+(axis.vertical?origin:0),start+(axis.vertical?0:origin),i-1+(axis.vertical?0:origin));
                    start=i+1;
                }
            }
            void box(int a,int b,int x,int y)
            {
                for (int j:{b,y}) line(false,j,a,x);
                for (int i:{a,x}) line(true,i,b+1,y-1);
            }
            bool door(const RoomCatalog& c,bool side,int fixed,int lo)
            {
                auto& pieces=s.layout.pieces;
                const float across=(fixed+.5f)*cell-(side?s.room.w/2:0);
                int covered=0;
                for (size_t i=pieces.size();i-->0;)
                {
                    const auto& p=pieces[i];
                    if (p.storey!=level || buildingSizes(p.type)!=wallWidths || vertical(p)!=side || (side?p.x:p.y)!=across) continue;
                    const auto w=c.furniture.at(p.type).w;
                    const int a=std::lround(((side?p.y:p.x+s.room.w/2)-w/2)/cell),b=a+int(std::lround(w/cell));
                    if (a>=lo+8 || b<=lo) continue;
                    if (p.locked || !p.fromBag || !p.event.empty() || !p.npc) return false;
                    covered+=std::min(b,lo+8)-std::max(a,lo);
                    Piece original=p;
                    pieces.erase(pieces.begin()+i);
                    if (a<lo) cropFinish(original,b-a,0,0,lo-a,1);
                    if (b>lo+8) cropFinish(original,b-a,lo+8-a,0,b-lo-8,1);
                    line(side,fixed,a,lo-1,original);line(side,fixed,lo+8,b-1,original);
                }
                if (covered!=8) return false;
                add({"","build_door","",side?across:(lo+4)*cell-s.room.w/2,side?(lo+4)*cell:across,side?90.f:0.f});
                return true;
            }
        };
    }
    std::string PlanCommand::preview(const RoomCatalog& c,const RoomState& state,RoomState& result,const std::vector<RoomPose>& occupants) const
    {
        auto cmd=*this;cmd.snap();
        const int a=std::min(x,cmd.endX),b=std::min(y,cmd.endY),u=std::max(x,cmd.endX),v=std::max(y,cmd.endY);
        const auto& r=state.room;
        if (a<0 || b<0 || u>=r.w/cell || v>=r.d/cell || level<0 || level>=(r.plot?Room::maxStoreys:1)) return "超出建造范围";
        RoomState next=state;
        if (kind==Floor)
        {
            const int side=std::lround(r.w/(2*cell));
            if (!pave(c,next,{level,a-side,b,u+1-side,v+1,false})) return "没有可铺的格子";
        }
        else
        {
            PlanWriter writer(next,level);
            const BuildingStructure structure(c,state.layout);
            const int origin=std::lround(r.w/(2*cell));
            if (kind==Enclosure)
            {
                if (u-a<2 || v-b<2) return "房间内部至少留一格";
                for (int j:{b,v}) writer.draw(structure,{level,j,a-origin,u-origin,false});
                for (int i:{a,u}) writer.draw(structure,{level,i-origin,b+1,v-1,true});
            }
            else if (kind==Door)
            {
                const int wall=structure.wallAt(level,a-origin,b);
                if (wall<0 || !structure.walls[wall].contains(u-origin,v) || !writer.door(c,a==u,a==u?a:b,a==u?b:a)) return "沿连续可改建的实墙拖出八格门洞";
            }
            else if (b==v) writer.draw(structure,{level,b,a-origin,u-origin,false});
            else writer.draw(structure,{level,a-origin,b,v,true});
            if (writer.blocked) return "墙线不能穿过门洞";
            if (kind!=Door && next.layout.pieces.size()==state.layout.pieces.size()) return "此处已有墙体";
        }
        auto problem=checkBuildingEdit(c,state,next,occupants);
        if (problem.empty()) result=std::move(next);
        return problem;
    }

    Layout residence(const RoomCatalog& c,const Room& r,bool upper)
    {
        RoomState s{r,{}};
        const int nx=std::lround(r.w/cell),ny=std::lround(r.d/cell);
        for (int n=0;n<=int(upper);++n)
        {
            fillFloor(c,s,n);
            PlanWriter plan(s,n);
            plan.box(0,0,nx-1,ny-1);
            if (!n) plan.door(c,false,0,nx/2-4);
            else plan.add({"","build_window","",0,half});
            plan.add({"","build_window","",0,r.d-half});
            plan.add({"","build_window","",half-r.w/2,2,90});
            plan.add({"","build_window","",r.w/2-half,7.5f,90});
            // A separate west room, with a cross corridor at each stair landing.
            plan.line(true,nx/2,9,ny-8);
            for (int row:{9,ny-8})
            {
                plan.line(false,row,1,nx/2-1);
                plan.door(c,false,row,nx/2-10);
            }
            plan.add({"","pendant","",-1.375f,n?1.375f:5.125f,0,true});
            if (n) plan.add({"","bed","",-2.25f,1.25f});
            else if (upper)
            {
                plan.add({"","desk","",-1.625f,5.125f});
                plan.add({"","chair","",-1.5f,4.25f,180});
            }
            else plan.add({"","bed","",-1.5f,5});
            if (!n && upper) plan.add({"","build_stairs","",1.75f,5});
            if (n==int(upper)) for (int j=0;j<ny;++j) for (int i=0;i<nx;++i)
                plan.add({"","build_roof","",(i+.5f)*cell-r.w/2,(j+.5f)*cell});
        }
        return std::move(s.layout);
    }
}
