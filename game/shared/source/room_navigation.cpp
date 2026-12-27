#include "room_navigation.h"
#include <algorithm>
#include <limits>
#include <queue>

namespace Narusaka
{
    namespace
    {
        constexpr float step=Room::cell;
        // Pieces that shape the grid: slabs support, stairs link and block, solid bodies block.
        bool shapes(const Furniture& f,const std::string& type)
        {
            return f.mount=="slab" || type=="build_stairs" || (f.solid && f.mount!="slab" && f.mount!="stairs" && f.mount!="roof");
        }
        bool isSlab(const Furniture& f) {return f.mount=="slab";}
        bool isStairs(const std::string& type) {return type=="build_stairs";}
        // Exact field comparison; paint, switch state and contents never matter to the grid.
        bool sameShape(const Piece& a,const Piece& b)
        {
            return a.type==b.type && a.x==b.x && a.y==b.y && a.angle==b.angle && a.storey==b.storey && a.parent==b.parent && a.wallHeight==b.wallHeight && a.sill==b.sill;
        }
        bool sameShell(const Room& a,const Room& b)
        {
            if (a.x!=b.x || a.y!=b.y || a.z!=b.z || a.yaw!=b.yaw || a.w!=b.w || a.d!=b.d || a.height!=b.height || a.ceilingZ()!=b.ceilingZ() || a.plot!=b.plot || a.blocks.size()!=b.blocks.size()) return false;
            for (size_t i=0;i<a.blocks.size();++i)
            {
                const auto& x=a.blocks[i]; const auto& y=b.blocks[i];
                if (x.x!=y.x || x.y!=y.y || x.z!=y.z || x.w!=y.w || x.d!=y.d || x.h!=y.h) return false;
            }
            return true;
        }
        int storeysOf(const RoomState& state)
        {
            int n=1;
            for (const auto& p:state.layout.pieces) n=std::max(n,p.storey+1+(p.type=="build_stairs"));
            return n;
        }
    }

    int RoomNavigation::index(RoomPose p) const
    {
        const int x=int(std::floor((p.x+room->w/2)/step)),y=int(std::floor(p.y/step));
        const int floor=int(std::round(p.z/room->height));
        if (x<0 || x>=width || y<0 || y>=depth || floor<0 || floor>=floors) return -1;
        return floor*plane+y*width+x;
    }
    RoomPose RoomNavigation::center(int i) const
    {
        return {(i%width+.5f)*step-room->w/2,(i%plane/width+.5f)*step,i/plane*room->height,0};
    }
    bool RoomNavigation::inside(Point p) const
    {
        const auto q=roomLocal(*room,{p.x,p.y,p.z,0});
        return std::abs(q.x)<room->w/2 && q.y>=0 && q.y<room->d && q.z>=-.15f && q.z<cells.size()/plane*room->height-.15f;
    }
    bool RoomNavigation::walkable(Point world) const
    {
        const auto q=roomLocal(*room,{world.x,world.y,world.z,0});
        const int i=index(q);
        return i>=0 && cells[i].open();
    }

    void RoomNavigation::build(const RoomCatalog& catalog,const RoomState& state)
    {
        room=state.room;
        width=int(std::lround(room->w/step)); depth=int(std::lround(room->d/step)); plane=width*depth;
        floors=storeysOf(state);
        cells.assign(plane*floors,Cell{});
        for (auto& c:cells) c.plot=room->plot;
        ramps.clear();
        traces.clear();
        nextId=1;
        changed=0;touched=0;
        // Shell blocks are blockers with a stable synthetic identity.
        for (size_t i=0;i<room->blocks.size();++i)
        {
            const auto& b=room->blocks[i];
            if (b.h<=0) continue;
            Trace t; t.id=nextId++; t.piece.id="#shell"+std::to_string(i);
            t.def=Furniture{}; t.def.solid=true; t.def.w=b.w; t.def.d=b.d; t.def.h=b.h;
            t.pose={b.x,b.y,b.z-b.h/2,0};
            rasterize(catalog,t);
            // Shell cells live until the next full build; no incremental trace needed.
        }
        for (const auto& p:state.layout.pieces)
        {
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end() || !shapes(it->second,p.type)) continue;
            Trace t; t.id=nextId++; t.piece=p; t.def=it->second;
            t.pose=localPose(catalog,*room,state.layout,p);
            rasterize(catalog,t);
            traces.emplace(p.id,std::move(t));
        }
        refreshRamps();
    }

    void RoomNavigation::update(const RoomCatalog& catalog,const RoomState& state)
    {
        if (!room || !sameShell(*room,state.room) || storeysOf(state)!=floors) { build(catalog,state); return; }
        changed=0;touched=0;
        std::map<std::string,const Piece*> current;
        for (const auto& p:state.layout.pieces)
        {
            const auto it=catalog.furniture.find(p.type);
            if (it!=catalog.furniture.end() && shapes(it->second,p.type)) current.emplace(p.id,&p);
        }
        // Retire records whose piece left or moved; the cells they held are released.
        for (auto it=traces.begin();it!=traces.end();)
        {
            const auto now=current.find(it->first);
            bool moved=now==current.end() || !sameShape(*now->second,it->second.piece);
            if (!moved && !now->second->parent.empty())
            {
                const auto pose=localPose(catalog,*room,state.layout,*now->second);
                const auto& old=it->second.pose;
                moved=pose.x!=old.x || pose.y!=old.y || pose.z!=old.z || pose.angle!=old.angle;
            }
            if (moved)
            {
                release(it->second);
                it=traces.erase(it);
            }
            else ++it;
        }
        for (const auto& [id,p]:current)
            if (!traces.count(id))
            {
                Trace t; t.id=nextId++; t.piece=*p; t.def=catalog.furniture.at(p->type);
                t.pose=localPose(catalog,*room,state.layout,*p);
                rasterize(catalog,t);
                traces.emplace(id,std::move(t));
            }
        refreshRamps();
    }

    // A blocking holder lands on a cell; the cell is counted when its walkability flips.
    void RoomNavigation::block(int cell,Trace& t)
    {
        if (cell<0) return;
        auto& c=cells[cell];
        const bool was=c.open();
        if (std::find(c.blockers.begin(),c.blockers.end(),t.id)==c.blockers.end()) c.blockers.push_back(t.id);
        changed+=c.open()!=was;
        t.held.push_back(cell);
    }

    void RoomNavigation::refreshRamps()
    {
        ramps.clear();
        for (const auto& [_,t]:traces) if (isStairs(t.piece.type)) ramps.insert(ramps.end(),t.bottoms.begin(),t.bottoms.end());
        std::sort(ramps.begin(),ramps.end());
        ramps.erase(std::unique(ramps.begin(),ramps.end()),ramps.end());
    }

    // Adds or removes one holder, counting the cell when its walkability flips.
    void RoomNavigation::release(const Trace& t)
    {
        for (auto c:t.held)
        {
            if (c<0)
            {
                // A landing this flight supported.
                auto& cell=cells[-c-1];
                const bool was=cell.open();
                --cell.landings;
                if (std::find(t.bottoms.begin(),t.bottoms.end(),-c-1)!=t.bottoms.end()) cell.up=-1;
                else cell.down=-1;
                changed+=cell.open()!=was;
                continue;
            }
            auto& cell=cells[c];
            const bool was=cell.open();
            if (isSlab(t.def)) cell.slabs.erase(std::remove(cell.slabs.begin(),cell.slabs.end(),t.id),cell.slabs.end());
            else cell.blockers.erase(std::remove(cell.blockers.begin(),cell.blockers.end(),t.id),cell.blockers.end());
            changed+=cell.open()!=was;
        }
    }

    void RoomNavigation::rasterize(const RoomCatalog& catalog,Trace& t)
    {
        ++touched;
        const auto& f=t.def;
        const auto& p=t.pose;
        if (isSlab(f))
        {
            const int start=index({p.x-f.w/2+step/2,p.y-f.d/2+step/2,t.piece.storey*room->height,0});
            const int w=int(std::lround(f.w/step)),d=int(std::lround(f.d/step));
            for (int j=0;j<d;++j) for (int i=0;i<w;++i)
            {
                const int k=start+j*width+i;
                if (k<0) continue;
                auto& cell=cells[k];
                const bool was=cell.open();
                cell.slabs.push_back(t.id);
                changed+=cell.open()!=was;
                t.held.push_back(k);
            }
        }
        else if (isStairs(t.piece.type))
        {
            const auto& s=t.piece;
            const float a=s.angle*.01745329252f,c=std::cos(a),sine=std::sin(a);
            for (float u=step/2-f.w/2;u<f.w/2;u+=step)
            {
                auto at=[&](float v,int level){return index({s.x+c*u-sine*v,s.y+sine*u+c*v,(s.storey+level)*room->height,0});};
                const float end=(f.d-step)/2;
                for (float v=-end+step;v<=end;v+=step) {const int k=at(v,0); if (k<0) continue; block(k,t);}
                if (std::abs(u)+Room::playerRadius>f.w/2-.1f) continue;
                const int bottom=at(-end,0),top=at(end,1);
                if (bottom<0 || top<0) continue;
                auto& lo=cells[bottom]; const bool wasLo=lo.open();
                ++lo.landings; lo.up=top;
                t.held.push_back(-1-bottom); t.bottoms.push_back(bottom);
                auto& hi=cells[top]; const bool wasHi=hi.open();
                ++hi.landings; hi.down=bottom;
                t.held.push_back(-1-top);
                changed+=lo.open()!=wasLo; changed+=hi.open()!=wasHi;
            }
        }
        else
        {
            const float radius=std::hypot(f.w,f.d)/2+Room::playerRadius;
            const int left=std::max(0,int((p.x+room->w/2-radius)/step)), right=std::min(width-1,int((p.x+room->w/2+radius)/step));
            const int front=std::max(0,int((p.y-radius)/step)), back=std::min(depth-1,int((p.y+radius)/step));
            for (int level=0;level<floors;++level)
            {
                if (p.z>=level*room->height+1.73f || p.z+f.h<=level*room->height) continue;
                for (int y=front;y<=back;++y) for (int x=left;x<=right;++x)
                {
                    const int k=level*plane+y*width+x;
                    auto q=center(k); q.z+=.03f;
                    if (!obstructs(f,p,q,Room::playerRadius)) continue;
                    block(k,t);
                }
            }
        }
        (void)catalog;
    }

    bool RoomNavigation::route(Point from,const Point* to,std::vector<Point>& path) const
    {
        path.clear();
        const auto local=[&](Point p){return roomLocal(*room,{p.x,p.y,p.z,0});};
        const auto pos=local(from),dest=to?local(*to):RoomPose{};
        const int start=index(pos),target=to?index(dest):-1;
        if (start<0 || (to && (target<0 || !cells[target].open() || std::abs(dest.z-center(target).z)>.15f))) return false;
        const auto goal=to?center(target):RoomPose{};
        auto estimate=[&](int i){
            const auto p=center(i);
            if (to) return std::sqrt((goal.x-p.x)*(goal.x-p.x)+(goal.y-p.y)*(goal.y-p.y)+(goal.z-p.z)*(goal.z-p.z));
            const int x=i%width,y=i%plane/width;
            const float edge=step*std::min({x,width-1-x,y,depth-1-y});
            return std::sqrt(edge*edge+p.z*p.z);
        };
        struct Node {float cost=std::numeric_limits<float>::infinity();int parent=-1;};
        std::vector<Node> nodes(cells.size());
        using Entry=std::pair<float,int>;
        std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
        auto visit=[&](int i,int parent,float cost){
            if (i<0 || !cells[i].open() || cost>=nodes[i].cost) return;
            nodes[i]={cost,parent};
            queue.emplace(cost+estimate(i),i);
        };
        const float flight=std::hypot(room->height+step,room->height);
        if (cells[start].open() && std::abs(center(start).z-pos.z)<=.15f) visit(start,-1,0);
        else
        {
            // The inclined section starts half a cell past the landing centre.
            int bottom=-1;
            float best=step,fraction=0;
            for (int i:ramps)
            {
                const auto a=center(i),b=center(cells[i].up);
                const float rise=pos.z-a.z;
                if (rise<0 || rise>room->height+.05f) continue;
                const float t=(rise+step/2)/(room->height+step);
                const float d=std::hypot(pos.x-a.x-t*(b.x-a.x),pos.y-a.y-t*(b.y-a.y));
                if (d<best) {best=d;bottom=i;fraction=t;}
            }
            if (bottom<0) return false;
            visit(bottom,-1,flight*fraction);
            visit(cells[bottom].up,-1,flight*(1-fraction));
        }
        while (!queue.empty())
        {
            const auto [score,i]=queue.top();
            queue.pop();
            const auto cost=nodes[i].cost;
            if (score>cost+estimate(i)) continue;
            const int x=i%width,y=i%plane/width;
            const bool exit=i<plane && (x==0 || x==width-1 || y==0 || y==depth-1);
            if (to?i==target:exit)
            {
                if (to) path.push_back(*to);
                int next=-1;
                for (int k=i;k>=0;k=nodes[k].parent)
                {
                    const int prev=nodes[k].parent;
                    if (prev<0 || next<0 || k-prev!=next-k || prev/plane!=next/plane)
                    {
                        const auto q=worldPose(*room,center(k));
                        const Point point(q.x,q.y,q.z+.03f);
                        if (path.empty() || (path.back()-point).squaredLength()>1.e-6f) path.push_back(point);
                    }
                    next=k;
                }
                std::reverse(path.begin(),path.end());
                return true;
            }
            if (x) visit(i-1,i,cost+step);
            if (x+1<width) visit(i+1,i,cost+step);
            if (y) visit(i-width,i,cost+step);
            if (y+1<depth) visit(i+width,i,cost+step);
            visit(cells[i].up,i,cost+flight);
            visit(cells[i].down,i,cost+flight);
        }
        return false;
    }
}
