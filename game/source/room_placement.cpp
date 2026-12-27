#include "room.h"
#include "construction_grid.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace Narusaka
{
    namespace
    {
        constexpr float rad=.01745329252f;
        RoomPose compose(RoomPose a,RoomPose b)
        {
            const float c=std::cos(a.angle*rad), s=std::sin(a.angle*rad);
            return {a.x+b.x*c-b.y*s,a.y+b.x*s+b.y*c,a.z+b.z,a.angle+b.angle};
        }
        struct Box
        {
            float x,y,w,d,c,s;
            Box(RoomPose p,float width,float depth) : x(p.x),y(p.y),w(width/2),d(depth/2),c(std::cos(p.angle*rad)),s(std::sin(p.angle*rad)) {}
            bool near(float px,float py,float radius) const
            {
                const float a=std::max(0.f,std::abs((px-x)*c+(py-y)*s)-w);
                const float b=std::max(0.f,std::abs((py-y)*c-(px-x)*s)-d);
                return a*a+b*b<radius*radius;
            }
            float width() const {return std::abs(w*c)+std::abs(d*s);}
            float depth() const {return std::abs(w*s)+std::abs(d*c);}
            bool separates(const Box& b) const
            {
                const float u=std::abs(c*b.c+s*b.s),v=std::abs(c*b.s-s*b.c);
                return std::abs((x-b.x)*c+(y-b.y)*s)>=w+b.w*u+b.d*v-.001f ||
                       std::abs((y-b.y)*c-(x-b.x)*s)>=d+b.d*u+b.w*v-.001f;
            }
        };
        const Piece* find(const Layout& layout,const std::string& id)
        {
            for (const auto& p : layout.pieces) if (p.id==id) return &p;
            return nullptr;
        }
    }
    size_t roomCapacity(const Room& room)
    {
        return static_cast<size_t>(std::max(1.f,std::floor(room.w*room.d*(room.plot?1.f:.5f))));
    }
    size_t furnishingCount(const RoomCatalog& catalog,const Layout& layout)
    {
        return std::count_if(layout.pieces.begin(),layout.pieces.end(),[&](const Piece& p){return !buildingPart(catalog.furniture.at(p.type));});
    }
    RoomPose worldPose(const Room& r, RoomPose p) {return compose({r.x,r.y,r.z,r.yaw},p);}
    RoomPose roomLocal(const Room& r, RoomPose p) {return compose({0,0,0,-r.yaw},{p.x-r.x,p.y-r.y,p.z-r.z,p.angle});}
    RoomPose localPose(const RoomCatalog& catalog,const Room& r,const Layout& layout,const Piece& p)
    {
        RoomPose pose {p.x,p.y,0,p.angle};
        const Piece* parent=&p;
        for (size_t i=0; i<layout.pieces.size() && !parent->parent.empty(); ++i)
        {
            parent=find(layout,parent->parent);
            if (!parent) return pose;
            pose=compose({parent->x,parent->y,catalog.furniture.at(parent->type).surface,parent->angle},pose);
        }
        const auto& f=catalog.furniture.at(parent->type);
        pose.z+=parent->storey*r.height+(f.mount=="ceiling"?r.ceilingZ()-f.h:f.mount=="wall"?parent->wallHeight:f.mount=="roof"?r.height:0.f);
        return pose;
    }
    void RoomCatalog::attach(const RoomState& state,Piece& p,RoomPose target,bool snap,int grid) const
    {
        const auto& r=state.room;
        const auto& f=furniture.at(p.type);
        p.parent.clear();p.x=target.x;p.y=target.y;p.angle=target.angle;
        if (buildingPart(f)) {snapBuilding(r,f,p);return;}
        auto fit=[&](float w,float d,float inset) {
            Box b({p.x,p.y,0,p.angle},f.w,f.d);
            const float x=w/2-inset-b.width(),y=d/2-inset-b.depth();
            if (snap && x>=0 && y>=0)
            {
                auto fitAxis=[&](float v,float limit) {
                    const float edge=std::floor(limit/Room::spacing(grid)+.0001f)*Room::spacing(grid);
                    return std::clamp(Room::snap(v,grid),-edge,edge);
                };
                p.x=fitAxis(p.x,x);p.y=fitAxis(p.y,y);
            }
        };
        if (f.mount=="table")
        {
            float highest=-1;
            for (const auto& q:state.layout.pieces)
            {
                const auto& base=furniture.at(q.type);
                if (base.surface<=0 || q.storey!=p.storey || q.id==p.id) continue;
                auto* ancestor=&q;
                for (size_t n=0;ancestor && ancestor->id!=p.id && !ancestor->parent.empty() && n<state.layout.pieces.size();++n)
                    ancestor=find(state.layout,ancestor->parent);
                if (!ancestor || ancestor->id==p.id || !ancestor->parent.empty()) continue;
                const auto pos=localPose(*this,r,state.layout,q);
                const auto rel=compose({0,0,0,-pos.angle},{target.x-pos.x,target.y-pos.y,0,target.angle});
                if (std::abs(rel.x)>base.w/2 || std::abs(rel.y)>base.d/2 || pos.z+base.surface<=highest) continue;
                highest=pos.z+base.surface;p.parent=q.id;p.x=rel.x;p.y=rel.y;p.angle=rel.angle;
                fit(base.w,base.d,base.inset);
            }
            return;
        }
        if (f.mount=="wall")
        {
            p.wallHeight=snap?r.hang(target.z,f.h,grid):target.z;
            float best=.8f;
            auto face=[&](float x,float y,float a,float length,float inset) {
                const auto v=compose({0,0,0,-a},{target.x-x,target.y-y,0,0});
                const float margin=std::max(0.f,(length-f.w)/2);
                const float edge=std::floor(margin/Room::spacing(grid)+.0001f)*Room::spacing(grid);
                const float u=snap?std::clamp(Room::snap(v.x,grid),-edge,edge):v.x;
                const float distance=std::hypot(u-v.x,v.y+inset);
                if (distance>=best || std::abs(v.x)>length/2+.1f) return;
                best=distance;
                auto pos=compose({x,y,0,a},{u,-inset,0,0});p.x=pos.x;p.y=pos.y;p.angle=a;
            };
            const float inset=r.shell.wall+.01f+f.d/2;
            if (!r.plot)
            {
                face(0,r.d,0,r.w-2*r.shell.wall,inset);face(0,0,180,r.w-2*r.shell.wall,inset);
                face(-r.w/2,r.d/2,90,r.d-2*r.shell.wall,inset);face(r.w/2,r.d/2,-90,r.d-2*r.shell.wall,inset);
            }
            for (const auto& q:state.layout.pieces) if (q.storey==p.storey && furniture.at(q.type).mount=="edge")
                for (float a:{q.angle,q.angle+180}) face(q.x,q.y,a,furniture.at(q.type).w,.09f+f.d/2);
            return;
        }
        p.y-=r.d/2;fit(r.w,r.d,r.plot?0:r.shell.wall);p.y+=r.d/2;
    }
    static bool obstructs(const Furniture& f,RoomPose pos,RoomPose point,float radius)
    {
        if (!f.solid) return false;
        auto hit=[&](RoomPose center,float w,float d,float h) {
            return center.z-h/2<point.z+1.7f && center.z+h/2>point.z+.01f && Box(center,w,d).near(point.x,point.y,radius);
        };
        if (f.colliders.empty()) {pos.z+=f.h/2;return hit(pos,f.w,f.d,f.h);}
        for (const auto& b:f.colliders)
        {
            auto center=compose(pos,{b.x,b.y,b.z,0});
            if (!b.pitch) {if (hit(center,b.w,b.d,b.h)) return true;continue;}
            const float c=std::cos(b.pitch),s=std::sin(b.pitch);
            const float along=(point.y-center.y)*std::cos(pos.angle*rad)-(point.x-center.x)*std::sin(pos.angle*rad);
            center.z+=std::clamp(along/c,-b.d/2,b.d/2)*s;
            if (hit(center,b.w,b.d*c+b.h*std::abs(s),b.h/c)) return true;
        }
        return false;
    }
    bool RoomCatalog::blocked(const RoomState& state,RoomPose point,float radius) const
    {
        for (const auto& block : state.room.blocks)
        {
            if (block.h<=0) continue;  // h==0 是地面铺装，不阻挡行走
            if (block.z-block.h/2<point.z+1.7f && block.z+block.h/2>point.z &&
                Box({block.x,block.y,0,0},block.w,block.d).near(point.x,point.y,radius)) return true;
        }
        for (const auto& p:state.layout.pieces)
            if (obstructs(furniture.at(p.type),localPose(*this,state.room,state.layout,p),point,radius)) return true;
        return false;
    }
    std::string RoomCatalog::validate(const Room& r,const Layout& layout,const std::vector<RoomPose>& occupants) const
    {
        auto validCounts=[&](const auto& counts) {
            for (const auto& [id,n] : counts) if (!furniture.count(id) || n<0 || n>10000) return false;
            return true;
        };
        if (!validCounts(layout.stock)) return "家具库存无效";
        std::set<std::string> ids;
        for (const auto& p : layout.pieces)
            if (p.id.empty() || !ids.insert(p.id).second || !furniture.count(p.type) ||
                !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.angle) ||
                !std::isfinite(p.wallHeight) || p.wallHeight<0) return "家具编号或坐标无效";
        const auto count=furnishingCount(*this,layout);
        const bool construction=count!=layout.pieces.size();
        if (count>roomCapacity(r)) return "已达到本房间的家具上限";
        struct Bounds {Box box; float low,high; const Furniture* f; const Piece* piece;};
        std::vector<Bounds> placed;
        std::vector<Box> obstacles;
        placed.reserve(count);
        const float inset=r.plot?0:r.shell.wall;
        const float side=r.w/2-inset;
        for (const auto& p : layout.pieces)
        {
            const auto& f=furniture.at(p.type);
            if (p.storey<0 || p.storey>int(r.plot)) return "楼层或建筑类型无效";
            if (p.parent.empty() && f.mount=="table") return f.name+"需要桌面支撑";
            if (!p.parent.empty() && f.mount!="table") return f.name+"不能摆在桌面";
            if (!p.contents.empty() && ((f.action!="store" && f.action!="open") || !validCounts(p.contents))) return "收纳内容无效";
            if (!p.parent.empty())
            {
                const Piece* parent=&p;
                for (size_t count=0; !parent->parent.empty(); ++count)
                {
                    parent=find(layout,parent->parent);
                    if (!parent || parent->storey!=p.storey || count>=layout.pieces.size()) return "支撑关系无效";
                }
                const auto& base=furniture.at(find(layout,p.parent)->type);
                Box b({p.x,p.y,0,p.angle},f.w,f.d);
                if (base.surface<=0 || std::abs(p.x)+b.width()>base.w/2-base.inset+.001f || std::abs(p.y)+b.depth()>base.d/2-base.inset+.001f)
                    return f.name+"超出支撑面";
            }
            auto pos=localPose(*this,r,layout,p);
            for (auto point:occupants) if (obstructs(f,pos,point,Room::playerRadius)) return "家具与居民重叠";
            if (buildingPart(f) && r.plot) continue;
            Box b(pos,f.w,f.d);
            const float dx=side-std::abs(b.x)-b.width(),dy=std::min(b.y,r.d-b.y)-b.depth()-inset;
            if (std::min(dx,dy)<-.002f || pos.z<p.storey*r.height-.001f || (f.mount!="edge" && pos.z+f.h>p.storey*r.height+r.ceilingZ()+.001f)) return f.name+"超出房间边界";
            if (!r.plot && f.mount=="wall")
            {
                const float a=std::remainder(pos.angle,360.f);
                const bool sideFace=dx<=.02f && std::abs(a-(b.x<0?90.f:-90.f))<.01f;
                const bool endFace=dy<=.02f && std::abs(std::abs(a)-(b.y<r.d/2?180.f:0.f))<.01f;
                if (!construction && !sideFace && !endFace) return f.name+"需要贴墙并朝向室内";
                if ((sideFace || endFace) && !r.custom && pos.z<2.25f && pos.z+f.h>.75f)
                    for (const auto& m:r.modules) if (m.kind=="window" && (m.d>m.w)==sideFace)
                    {
                        const float along=sideFace?b.y-m.y:b.x-m.x;
                        const float normal=sideFace?b.x-m.x:b.y-m.y;
                        const float pane=std::max(m.w,m.d);
                        if (std::abs(normal)<=r.shell.wall+.02f+f.d/2 && std::abs(along)<(pane+f.w)/2-.001f)
                            return "不能挂在窗玻璃上";
                    }
            }
            auto overlaps=[&](const Box& area) {return !b.separates(area) && !area.separates(b);};
            const auto& g=r.shell;
            if (r.hasDoor() && pos.z<g.doorHeight && overlaps(Box({r.door,g.doorDepth/2,0,0},g.doorWidth,g.doorDepth))) return "请留出一楼门口";
            if (r.stairs && overlaps(Box({r.stairs*(r.w/2-g.stairWidth/2),(r.stairStart()+r.stairEnd())/2,0,0},g.stairWidth,r.landingEnd()-r.landingStart()))) return "不能占用楼梯或平台";
            for (const auto& block : r.blocks)
            {
                if (block.h<=0) continue;  // 铺装与家具互不阻挡（桌腿可立在铺装上）
                if (block.z-block.h/2>=pos.z+f.h-.002f || pos.z>=block.z+block.h/2-.002f) continue;
                const Box other({block.x,block.y,0,0},block.w,block.d);
                if (!b.separates(other) && !other.separates(b)) return f.name+"与建筑结构重叠";
            }
            if (!r.blocks.empty() && f.solid && pos.z<1.7f && p.type!="build_door") obstacles.push_back(b);
            if (buildingPart(f)) continue;
            for (const auto& other:placed)
            {
                if (other.high<=pos.z+.002f || pos.z+f.h<=other.low+.002f || p.parent==other.piece->id || other.piece->parent==p.id) continue;
                const bool rug=f.mount=="rug" && f.action.empty(),under=other.f->mount=="rug" && other.f->action.empty();
                if (rug!=under) continue;
                if (overlaps(other.box)) return f.name+"与"+other.f->name+"重叠";
            }
            placed.push_back({b,pos.z,pos.z+f.h,&f,&p});
        }
        if (r.plot || construction)
        {
            auto error=validateHouse(*this,r,layout);
            if (!error.empty()) return error;
        }
        if (r.blocks.empty()) return {};
        for (const auto& block : r.blocks)
        {
            if (block.h>0 && block.z-block.h/2<1.7f && block.z+block.h/2>0)
                obstacles.emplace_back(RoomPose{block.x,block.y,0,0},block.w,block.d);
        }
        // Flood the actual free space from the door. Reserve one continuous route to the stair return.
        constexpr float step=cellSize;
        const int width=int((r.w-1)/step)+1,height=int((r.d-1)/step)+1;
        if (width<=1 || height<=1) return "房间太小";
        std::vector<unsigned char> grid(width*height);
        std::vector<int> queue;
        auto visit=[&](int i,int j) {
            if (i<0 || i>=width || j<0 || j>=height || grid[i+j*width]) return;
            auto& cell=grid[i+j*width];
            cell=1;
            const float x=.5f-r.w/2+i*step,y=.5f+j*step;
            if (r.stairs && r.stairs*x>r.w/2-2.30f && y>1.2f && y<r.d-1.2f) return;
            for (const auto& b : obstacles) if (b.near(x,y,.31f)) return;
            cell=2;
            queue.push_back(i+j*width);
        };
        visit(std::clamp(int(std::round((r.door+r.w/2-.5f)/step)),0,width-1),1);
        bool back=!r.stairs;
        for (size_t n=0;n<queue.size();++n)
        {
            const int i=queue[n]%width,j=queue[n]/width;
            if (j>=height-2 && r.stairs*(.5f-r.w/2+i*step)>r.w/2-2.9f) back=true;
            visit(i+1,j); visit(i-1,j); visit(i,j-1); visit(i,j+1);
        }
        if (queue.empty() || !back) return "入口到楼梯的通道被阻挡";
        for (const auto& p : occupants)
        {
            for (const auto& box : obstacles) if (box.near(p.x,p.y,.32f)) return "家具挡住了人物";
            if (r.stairs && r.stairs*p.x>r.w/2-2.30f) continue;
            if (std::none_of(queue.begin(),queue.end(),[&](int cell) {
                return std::hypot(.5f-r.w/2+(cell%width)*step-p.x,.5f+(cell/width)*step-p.y)<.45f;
            })) return "人物无法走到出口";
        }
        for (size_t index=0;index<placed.size();++index)
        {
            const auto& b=placed[index];
            if (b.f->action.empty() && b.piece->event.empty()) continue;
            bool accessible=false;
            for (int cell : queue)
            {
                const float x=.5f-r.w/2+(cell%width)*step,y=.5f+(cell/width)*step;
                if (b.box.near(x,y,.88f)) { accessible=true; break; }
            }
            if (!accessible) return b.f->name+"没有可到达的交互位置";
        }
        return {};
    }
}
