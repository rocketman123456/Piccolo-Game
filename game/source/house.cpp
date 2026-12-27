#include "room.h"
#include <algorithm>
#include <cmath>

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
        const bool edge=f.mount=="edge", vertical=std::abs(p.angle)==90;
        const float width=f.w,depth=edge?0:f.d;
        p.x=snapCenter(p.x+r.w/2,vertical?depth:width)-r.w/2;
        p.y=snapCenter(p.y,vertical?width:depth);
    }
    namespace
    {
        bool near(float a,float b){return std::abs(a-b)<.001f;}
        bool vertical(const Piece& p){return near(std::abs(std::remainder(p.angle,180.f)),90);}
        bool at(const Piece& p,float x,float y){return near(p.x,x) && near(p.y,y);}
    }
    std::string validateHouse(const RoomCatalog& c,const Room& r,const Layout& l)
    {
        // Index occupied cells and oriented edges once, including every bay of wide parts.
        enum { Floor=1, Roof=2, Horizontal=4, Vertical=8, Shaft=16 };
        const int nx=std::lround(r.w/cell),ny=std::lround(r.d/cell);
        std::vector<unsigned char> grid(2*(nx+1)*(ny+1));
        auto tile=[&](int n,int i,int j)->unsigned char& {return grid[(n*(ny+1)+j)*(nx+1)+i];};
        auto col=[&](float x){return int(std::lround((x+r.w/2-half)/cell));};
        auto row=[](float y){return int(std::lround((y-half)/cell));};
        for (const auto& p:l.pieces)
        {
            const auto& f=c.furniture.at(p.type);
            if (!buildingPart(f)) continue;
            Piece snapped;snapped.x=p.x;snapped.y=p.y;snapped.angle=p.angle;snapBuilding(r,f,snapped);
            if (!at(p,snapped.x,snapped.y) || !near(p.angle,snapped.angle)) return "构件需要对齐格线";
            const bool v=vertical(p),edge=f.mount=="edge",stairs=f.mount=="stairs";
            const float a=f.w/2,b=edge?0:f.d/2;
            if (std::abs(p.x)+(v?b:a)>r.w/2+.001f || std::abs(p.y-r.d/2)+(v?a:b)>r.d/2+.001f) return "超出用地";
            if (!r.plot && !edge) return "保留原有承重结构";
            if (stairs && p.storey) return "楼梯从一楼起步";
            const int x=std::lround((p.x+r.w/2-(v?b:a))/cell),y=std::lround((p.y-(v?a:b))/cell);
            const int u=std::lround(f.w/cell),t=edge?1:std::lround(f.d/cell);
            const int mask=edge?(v?Vertical:Horizontal):stairs?Shaft:f.mount=="slab"?Floor:Roof;
            for (int i=0;i<u;++i) for (int j=0;j<t;++j)
            {
                auto& flags=tile(p.storey,x+(v?j:i),y+(v?i:j));
                if (flags&mask) return "此处已有构件";
                flags|=mask;
            }
        }
        auto supported=[&](int n,int i,int j){return i>=0 && i<nx && j>=0 && j<ny &&
            ((tile(n,i,j)&Floor) || (n && (tile(0,i,j)&Shaft)));};
        if (r.plot) for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j)
        {
            const int base=tile(0,i,j),upper=tile(1,i,j);
            if ((upper&Floor) && !(base&Floor)) return "需要下层楼板";
            if ((upper&Floor) && (base&Roof)) return "上层已有楼板";
            if ((base&Shaft) && (!(base&Floor) || (upper&Floor) || (base&Roof))) return "楼梯需要 8×24 格楼板，上方留空";
            for (int n:{0,1})
            {
                const auto flags=tile(n,i,j);
                if (!flags || supported(n,i,j)) continue;
                if (flags&Roof) return "屋顶下方没有支撑";
                if (((flags&Horizontal) && !supported(n,i,j-1)) || ((flags&Vertical) && !supported(n,i-1,j))) return "墙边需要相邻楼板";
            }
        }
        for (const auto& p:l.pieces) if (p.type=="build_stairs")
        {
            const int dx=-std::lround(std::sin(p.angle*.01745329252f)),dy=std::lround(std::cos(p.angle*.01745329252f));
            constexpr int across=int(1/cell),run=int(3/cell),landing=int(2/cell);
            for (int i=-across;i<across;++i) for (int j=-run-landing;j<run+landing;++j)
            {
                const int x=col(p.x+cell*((j+.5f)*dx+(i+.5f)*dy));
                const int y=row(p.y+cell*((j+.5f)*dy-(i+.5f)*dx));
                if (j< -run || j>=run)
                {
                    if (x<0 || x>=nx || y<0 || y>=ny || !(tile(j>0,x,y)&Floor)) return "楼梯两端各需 8×8 格平台";
                    continue;
                }
                for (int n:{0,1})
                {
                    const auto flags=tile(n,x,y);
                    if ((flags&(dx?Vertical:Horizontal)) || (tile(n,x+std::abs(dx),y+std::abs(dy))&(dx?Vertical:Horizontal)) ||
                        (((dy?dy:-dx)>0 ? i> -across : i<across-1) && (flags&(dx?Horizontal:Vertical)))) return "墙挡住楼梯";
                }
            }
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
            for (const auto& q:l.pieces)
            {
                const float x=std::abs(pos.x-q.x),y=std::abs(pos.y-q.y);
                if (q.type=="build_stairs")
                {
                    if (intersects(q.x,q.y,vertical(q)?3:1,vertical(q)?1:3)) return "占用楼梯";
                    const float t=q.angle*.01745329252f,run=p.storey?3.55f:-3.55f;
                    if (pos.z-p.storey*r.height<1.8f && intersects(q.x-run*std::sin(t),q.y+run*std::cos(t),
                        vertical(q)?.55f:.9f,vertical(q)?.9f:.55f)) return "请留出楼梯平台";
                }
                const auto& part=c.furniture.at(q.type);
                if (p.storey!=q.storey || part.mount!="edge") continue;
                const bool side=vertical(q);
                const float along=side?y:x,dist=side?x-w:y-d;
                const float span=part.w/2,scale=r.plot?1.f:r.ceilingZ()/part.h;
                if ((side?y-d:x-w)>=span-.001f) continue;
                if (intersects(q.x,q.y,side?.08f:span,side?span:.08f)) return "与墙体重叠";
                const float bottom=pos.z-p.storey*r.height;
                if (q.type=="build_door" && bottom<2.38f*scale && intersects(q.x,q.y,side?.6f:.68f,side?.68f:.6f)) return "请留出门洞";
                // The hanging anchor can sit on a single narrow wall segment.
                const bool solid=q.type=="build_wall" || (q.type=="build_window" && (bottom>=2.3f*scale || bottom+f.h<=.84f*scale)) ||
                                 (q.type=="build_door" && bottom>=2.38f*scale);
                if (solid && along<=span+.001f && near(dist,.09f) &&
                    near(std::remainder(pos.angle-(side?(pos.x>q.x?90:-90):(pos.y>q.y?180:0)),360.f),0)) mounted=true;
            }
            if (!mounted) return "请挂在实墙上";
            if (!r.plot || !p.parent.empty()) continue;
            for (int i=0;i<nx;++i) for (int j=0;j<ny;++j)
            {
                if (!intersects((i+.5f)*cell-r.w/2,(j+.5f)*cell,half,half)) continue;
                const int flags=tile(p.storey,i,j);
                if (!(flags&Floor)) return "下方缺少楼板";
                if (f.mount=="ceiling" && !(flags&Roof) && (p.storey || !(tile(1,i,j)&Floor))) return "上方缺少楼板或屋顶";
            }
        }
        return {};
    }
    Layout housePlan(const Room& r,bool upper)
    {
        Layout out;
        for (int n=0;n<=int(upper);++n)
        {
            auto add=[&](const char* type,float x,float y,float angle=0){
                Piece p{"house_"+std::to_string(out.pieces.size()),type,"",x,y,angle};
                p.fromBag=true;p.storey=n;out.pieces.push_back(p);
            };
            for (int i=0;i<std::lround(r.w/cell);++i)
            {
                const float x=(i+.5f)*cell-r.w/2;
                for (int j=0;j<std::lround(r.d/cell);++j)
                {
                    const float y=(j+.5f)*cell;
                    if (!(n && x>1 && y>2 && y<8)) add("build_floor",x,y);
                    if (n==int(upper)) add("build_roof",x,y);
                }
                if (i%int(2/cell)==0) add(!n && near(x-half+1,0)?"build_door":"build_window",x-half+1,0);
                add("build_wall",x,r.d);
            }
            for (float side:{-r.w/2,r.w/2}) for (int j=0;j<std::lround(r.d/cell);++j)
            {
                if (j==int(4/cell)) add("build_window",side,5,90);
                else if (j<int(4/cell) || j>=int(6/cell)) add("build_wall",side,(j+.5f)*cell,90);
            }
            if (!n && upper) add("build_stairs",2,5);
        }
        return out;
    }
}
