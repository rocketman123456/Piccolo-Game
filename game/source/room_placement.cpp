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
            float width() const {return std::abs(w*c)+std::abs(d*s);}
            float depth() const {return std::abs(w*s)+std::abs(d*c);}
            bool near(float px,float py,float radius) const
            {
                const float a=std::max(0.f,std::abs((px-x)*c+(py-y)*s)-w);
                const float b=std::max(0.f,std::abs((py-y)*c-(px-x)*s)-d);
                return a*a+b*b<radius*radius;
            }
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
    RoomPose worldPose(const Room& r, RoomPose p) {return compose({r.x,r.y,r.z,r.yaw},p);}
    RoomPose roomLocal(const Room& r, RoomPose p) {return compose({0,0,0,-r.yaw},{p.x-r.x,p.y-r.y,p.z-r.z,p.angle});}
    RoomPose localPose(const RoomCatalog& catalog,const Room& r,const Layout& layout,const Piece& p)
    {
        const auto& f=catalog.furniture.at(p.type);
        RoomPose pose {p.x,p.y,f.mount=="ceiling" ? r.height-f.h-.12f : f.mount=="wall" ? 1.55f : 0.f,p.angle};
        const Piece* parent=&p;
        for (size_t i=0; i<layout.pieces.size() && !parent->parent.empty(); ++i)
        {
            parent=find(layout,parent->parent);
            if (!parent) break;
            pose=compose({parent->x,parent->y,catalog.furniture.at(parent->type).surface,parent->angle},pose);
        }
        return pose;
    }
    bool RoomCatalog::blocked(const RoomState& state,RoomPose point,float radius) const
    {
        for (const auto& p : state.layout.pieces)
        {
            const auto& f=furniture.at(p.type);
            if (!f.solid) continue;
            auto pos=localPose(*this,state.room,state.layout,p);
            if (pos.z<point.z+1.7f && pos.z+f.h>point.z && Box(pos,f.w,f.d).near(point.x,point.y,radius)) return true;
        }
        for (const auto& block : state.room.blocks)
        {
            if (block.h<=0) continue;  // h==0 是地面铺装，不阻挡行走
            if (block.z-block.h/2<point.z+1.7f && block.z+block.h/2>point.z &&
                Box({block.x,block.y,0,0},block.w,block.d).near(point.x,point.y,radius)) return true;
        }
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
                !std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.angle)) return "家具编号或坐标无效";
        struct Bounds {Box box; float low,high; const Furniture* f;};
        std::vector<Bounds> placed;
        std::vector<Box> obstacles;
        const float side=r.w/2-cellSize;
        for (const auto& p : layout.pieces)
        {
            const auto& f=furniture.at(p.type);
            if (p.parent.empty() && f.mount=="table") return f.name+"需要桌面支撑";
            if (!p.parent.empty() && f.mount!="table") return f.name+"不能摆在桌面";
            if (!p.contents.empty() && ((f.action!="store" && f.action!="open") || !validCounts(p.contents))) return "收纳内容无效";
            if (!p.parent.empty())
            {
                const Piece* parent=&p;
                for (size_t count=0; !parent->parent.empty(); ++count)
                {
                    parent=find(layout,parent->parent);
                    if (!parent || count>=layout.pieces.size()) return "支撑关系无效";
                }
                const auto& base=furniture.at(find(layout,p.parent)->type);
                Box b({p.x,p.y,0,p.angle},f.w,f.d);
                if (base.surface<=0 || std::abs(p.x)+b.width()>base.w/2+.001f || std::abs(p.y)+b.depth()>base.d/2+.001f)
                    return f.name+"超出支撑面";
            }
            auto pos=localPose(*this,r,layout,p);
            Box b(pos,f.w,f.d);
            const float dx=side-std::abs(b.x)-b.width(), dy=std::min(b.y,r.d-b.y)-b.depth()-cellSize;
            if (std::min(dx,dy)<-.002f || pos.z<0 || pos.z+f.h>r.height-.09f) return f.name+"超出房间边界";
            if (f.mount=="wall" && std::min(dx,dy)>.1f) return f.name+"需要贴墙";
            if (b.y-b.depth()<1.35f && (std::abs(b.x-r.door)<1.18f+b.width() || r.stairs)) return "请留出入口和楼梯平台";
            if (r.stairs && r.stairs*b.x+b.width()>r.w/2-2.09f) return "不能占用楼梯或平台";
            for (const auto& block : r.blocks)
            {
                if (block.h<=0) continue;  // 铺装与家具互不阻挡（桌腿可立在铺装上）
                if (block.z-block.h/2>=pos.z+f.h-.002f || pos.z>=block.z+block.h/2-.002f) continue;
                const Box other({block.x,block.y,0,0},block.w,block.d);
                if (!b.separates(other) && !other.separates(b)) return f.name+"与建筑结构重叠";
            }
            for (const auto& other : placed)
            {
                if (other.high<=pos.z+.002f || pos.z+f.h<=other.low+.002f ||
                    ((other.f->mount=="rug")!=(f.mount=="rug"))) continue;
                if (!b.separates(other.box) && !other.box.separates(b)) return f.name+"与"+other.f->name+"重叠";
            }
            placed.push_back({b,pos.z,pos.z+f.h,&f});
            if (f.solid && pos.z<1.7f) obstacles.push_back(b);
        }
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
            if (b.f->action.empty() && layout.pieces[index].event.empty()) continue;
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
