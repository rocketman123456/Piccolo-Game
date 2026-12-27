#include "building_topology.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    namespace
    {
        constexpr float step=Room::cell,eps=.001f,rad=.01745329252f;
        bool vertical(float angle) {return std::abs(std::remainder(angle,180.f))==90;}
    }

    BuildingTopology::BuildingTopology(const RoomCatalog& catalog,const RoomState& state)
    {
        const auto& r=state.room;
        nx=int(std::lround(r.w/step)); ny=int(std::lround(r.d/step));
        levels=std::max(1,r.floor);
        for (const auto& p:state.layout.pieces) levels=std::max(levels,p.storey+1+(p.type=="build_stairs"));
        plane=nx*ny;
        kinds.assign(size_t(levels)*plane,Empty);
        ids.assign(size_t(levels)*plane,-1);
        hosts.assign(state.layout.pieces.size(),-1);

        auto cover=[&](float px,float py,float w,float d,float angle,Kind kind,int storey) {
            if (storey<0 || storey>=levels) return;
            const bool v=vertical(angle);
            const float ww=(v?d:w)/2,dd=(v?w:d)/2;
            const int x0=std::max(0,int(std::ceil((px-ww+r.w/2)/step-eps))),x1=std::min(nx,int(std::floor((px+ww+r.w/2)/step+eps)));
            const int y0=std::max(0,int(std::ceil((py-dd)/step-eps))),y1=std::min(ny,int(std::floor((py+dd)/step+eps)));
            for (int y=y0;y<y1;++y) for (int x=x0;x<x1;++x) kinds[index(storey,x,y)]=kind;
        };
        // 1. Slabs make a cell walkable; shell rooms are floored over their whole footprint.
        if (!r.plot)
            for (int s=0;s<levels;++s) for (int k=s*plane;k<(s+1)*plane;++k) kinds[k]=Floor;
        for (const auto& p:state.layout.pieces)
        {
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end() || it->second.mount!="slab") continue;
            cover(p.x,p.y,it->second.w,it->second.d,p.angle,Floor,p.storey);
        }
        // 2. Walls. Shell rooms carry wall modules; plots carry edge pieces.
        auto line=[&](float px,float py,float w,float d,float angle,int storey,int piece) {
            const bool v=vertical(angle) || d>w;
            const float length=std::max(w,d);
            const int n=int(lines.size());
            lines.push_back({storey,v?px:px-length/2,v?py-length/2:py,v?px:px+length/2,v?py+length/2:py,piece});
            carried.emplace_back();
            if (piece>=0) hosts[size_t(piece)]=n;
        };
        if (!r.plot)
        {
            for (const auto& m:r.modules) if (m.kind=="wall")
            {
                line(m.x,m.y,m.w,m.d,m.d>m.w?90.f:0.f,0,-1);
                cover(m.x,m.y,m.w,m.d,0,Wall,0);
            }
            // Upper storeys of shell rooms are bounded by the same wall footprint.
            for (int s=1;s<levels;++s) for (const auto& m:r.modules) if (m.kind=="wall")
                cover(m.x,m.y,m.w,m.d,0,Wall,s);
        }
        for (size_t i=0;i<state.layout.pieces.size();++i)
            {
                const auto& p=state.layout.pieces[i];
                const auto it=catalog.furniture.find(p.type);
                if (it==catalog.furniture.end() || it->second.mount!="edge" || isWindow(p.type) || p.type=="build_door") continue;
                const auto& f=it->second;
                cover(p.x,p.y,f.w,f.d,p.angle,Wall,p.storey);
                line(p.x,p.y,f.w,f.d,p.angle,p.storey,int(i));
            }
        // Openings cut wall cells so that regions are separated by their doors.
        auto cut=[&](float px,float py,float w,float d,float angle,int storey) { cover(px,py,w,d,angle,Gap,storey); };
        if (!r.plot)
            for (const auto& m:r.modules)
                if (m.kind=="door" || m.kind=="window")
                    for (int s=0;s<levels;++s) cut(m.x,m.y,m.w,m.d,0,s);
        for (const auto& p:state.layout.pieces)
        {
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end() || (p.type!="build_door" && !isWindow(p.type))) continue;
            cut(p.x,p.y,it->second.w,it->second.d,p.angle,p.storey);
        }
        // Stairs hold their cells on both storeys without being walls.
        std::vector<size_t> flights;
        for (size_t i=0;i<state.layout.pieces.size();++i)
        {
            const auto& p=state.layout.pieces[i];
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end() || it->second.mount!="stairs") continue;
            cover(p.x,p.y,it->second.w,it->second.d,p.angle,Stairs,p.storey);
            cover(p.x,p.y,it->second.w,it->second.d,p.angle,Stairs,p.storey+1);
            flights.push_back(i);
        }
        // 3. Air: no slab above ground is outdoors for a plot.
        for (int s=0;s<levels;++s) for (int k=s*plane;k<(s+1)*plane;++k) if (kinds[k]==Empty) kinds[k]=Outdoor;

        // 4. Regions: connected floored cells per storey.
        std::vector<int> queue;
        for (int s=0;s<levels;++s) for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
        {
            const int k=index(s,x,y);
            if (kinds[k]!=Floor || ids[k]>=0) continue;
            bool outside=false;
            const int id=int(sizes.size());
            sizes.push_back(0); queue.assign(1,k); ids[k]=id;
            for (size_t h=0;h<queue.size();++h)
            {
                const int c=queue[h],cx=c%nx,cy=(c%plane)/nx;
                ++sizes[size_t(id)];
                if (r.plot && (!cx || !cy || cx+1==nx || cy+1==ny)) outside=true;
                const int around[4]={cy?c-nx:-1,cy+1<ny?c+nx:-1,cx?c-1:-1,cx+1<nx?c+1:-1};
                for (int n:around) if (n>=0 && kinds[n]==Floor && ids[n]<0) {ids[n]=id;queue.push_back(n);}
            }
            if (outside)
            {
                sizes.pop_back();
                for (int n:queue) {ids[n]=-1;kinds[n]=Outdoor;}
            }
        }
        counts.assign(sizes.size(),{});

        // 5. Doors and windows. A door joins the cells on either side of its line.
        auto opening=[&](float px,float py,float w,float d,float angle,int storey,int piece,bool window) {
            if (storey<0 || storey>=levels) return;
            const bool v=vertical(angle) || d>w;
            const float length=std::max(w,d),across=(std::min(w,d)+step)/2;
            const int n=int(lines.size());
            Segment g {storey,v?px:px-length/2,v?py-length/2:py,v?px:px+length/2,v?py+length/2:py,piece};
            lines.push_back(g); carried.emplace_back();
            if (piece>=0) hosts[size_t(piece)]=n;
            const int h=int(holes.size());
            holes.push_back({storey,piece,n,px,py,length,window});
            carried[size_t(n)].push_back(h);
            
            auto side=[&](int dir) {
                const float qx=px+(v?dir*across:0),qy=py+(v?0:dir*across);
                const int x=int(std::floor((qx+r.w/2)/step)),y=int(std::floor(qy/step));
                if (x<0||x>=nx||y<0||y>=ny) return -1;
                return kinds[index(storey,x,y)]==Floor?ids[index(storey,x,y)]:-1;
            };
            const int a=side(-1),b=side(1);
            if (a>=0) ++(window?counts[a].windows:counts[a].doors);
            if (b>=0 && b!=a) ++(window?counts[b].windows:counts[b].doors);
        };
        if (!r.plot)
        {
            for (const auto& m:r.modules)
            {
                if (m.kind=="door") opening(m.x,m.y,m.w,m.d,m.d>m.w?90.f:0.f,0,-1,false);
                else if (m.kind=="window") opening(m.x,m.y,m.w,m.d,m.d>m.w?90.f:0.f,0,-1,true);
            }
        }
        for (size_t i=0;i<state.layout.pieces.size();++i)
        {
            const auto& p=state.layout.pieces[i];
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end()) continue;
            const bool window=isWindow(p.type);
            if (p.type!="build_door" && !window) continue;
            opening(p.x,p.y,it->second.w,it->second.d,p.angle,p.storey,int(i),window);
        }
        // 6. Flights: the foot and head cells join two regions across storeys.
        for (size_t i:flights)
        {
            const auto& p=state.layout.pieces[i];
            const auto& f=catalog.furniture.at(p.type);
            const float c=std::cos(p.angle*rad),s=std::sin(p.angle*rad),end=(f.d-step)/2;
            auto landing=[&](float v,int level) {
                const float x=p.x-s*v,y=p.y+c*v;
                const int cx=int(std::floor((x+r.w/2)/step)),cy=int(std::floor(y/step));
                if (cx<0||cx>=nx||cy<0||cy>=ny || p.storey+level<0 || p.storey+level>=levels) return -1;
                return ids[index(p.storey+level,cx,cy)];
            };
            const int lower=landing(-end-step,0),upper=landing(end+step,1);
            stairs.push_back({int(i),lower,upper});
            if (lower>=0) ++counts[size_t(lower)].flights;
            if (upper>=0 && upper!=lower) ++counts[size_t(upper)].flights;
        }

        // 7. A one-metre bucket grid indexes segments for the box query.
        bx=std::max(1,int(std::ceil(r.w/tile))); by=std::max(1,int(std::ceil(r.d/tile)));
        buckets.assign(size_t(bx)*by,{});
        for (size_t i=0;i<lines.size();++i)
        {
            const auto& g=lines[i];
            const int x0=std::clamp(int(std::floor((std::min(g.x0,g.x1)+r.w/2)/tile)),0,bx-1),x1=std::clamp(int(std::floor((std::max(g.x0,g.x1)+r.w/2)/tile)),0,bx-1);
            const int y0=std::clamp(int(std::floor(std::min(g.y0,g.y1)/tile)),0,by-1),y1=std::clamp(int(std::floor(std::max(g.y0,g.y1)/tile)),0,by-1);
            for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) buckets[size_t(y)*bx+x].walls.push_back(int(i));
        }
    }

    int BuildingTopology::region(int storey,int x,int y) const
    {
        if (storey<0 || storey>=levels || x<0 || x>=nx || y<0 || y>=ny) return -1;
        const int k=index(storey,x,y);
        return kinds[k]==Floor?ids[k]:-1;
    }
    int BuildingTopology::area(int region) const { return region>=0 && region<int(sizes.size())?sizes[size_t(region)]:0; }
    int BuildingTopology::links(int region) const
    {
        if (region<0 || region>=int(counts.size())) return 0;
        const auto& p=counts[size_t(region)];
        return p.doors+p.flights;
    }
    bool BuildingTopology::wall(int storey,int x,int y) const { return kind(storey,x,y)==Wall; }
    BuildingTopology::Kind BuildingTopology::kind(int storey,int x,int y) const
    {
        if (storey<0 || storey>=levels || x<0 || x>=nx || y<0 || y>=ny) return Empty;
        return Kind(kinds[index(storey,x,y)]);
    }
    bool BuildingTopology::inside(int storey,int x,int y) const { return region(storey,x,y)>=0; }
    bool BuildingTopology::walkable(int storey,int x,int y) const
    {
        const auto k=kind(storey,x,y);
        if (k!=Gap) return k==Floor;
        float px,py;center(x,y,px,py);
        const int opening=openingAt(storey,px,py);
        return opening>=0 && !holes[opening].window;
    }
    BuildingTopology::Portals BuildingTopology::portals(int region) const
    {
        return region>=0 && region<int(counts.size())?counts[size_t(region)]:Portals{};
    }
    std::vector<int> BuildingTopology::cells(int region) const
    {
        std::vector<int> out;
        if (region<0) return out;
        out.reserve(size_t(area(region)));
        for (int k=0;k<levels*plane;++k) if (ids[k]==region && kinds[k]==Floor) out.push_back(k);
        return out;
    }
    void BuildingTopology::center(int x,int y,float& px,float& py) const
    {
        px=(x+.5f)*step-nx*step/2;
        py=(y+.5f)*step;
    }
    bool BuildingTopology::cell(int storey,float px,float py,int& x,int& y) const
    {
        if (storey<0 || storey>=levels) return false;
        const int cx=int(std::floor((px+nx*step/2)/step)),cy=int(std::floor(py/step));
        if (cx<0 || cx>=nx || cy<0 || cy>=ny) return false;
        x=cx; y=cy;
        return true;
    }
    std::vector<int> BuildingTopology::segments(int storey,float x0,float y0,float x1,float y1) const
    {
        std::vector<int> out;
        if (x0>x1) std::swap(x0,x1);
        if (y0>y1) std::swap(y0,y1);
        const int bx0=std::clamp(int(std::floor((x0+nx*step/2)/tile)),0,bx-1),bx1=std::clamp(int(std::floor((x1+nx*step/2)/tile)),0,bx-1);
        const int by0=std::clamp(int(std::floor(y0/tile)),0,by-1),by1=std::clamp(int(std::floor(y1/tile)),0,by-1);
        for (int j=by0;j<=by1;++j) for (int i=bx0;i<=bx1;++i)
            for (int n:buckets[size_t(j)*bx+i].walls)
            {
                const auto& g=lines[size_t(n)];
                if (g.storey!=storey) continue;
                const bool v=std::abs(g.x1-g.x0)<std::abs(g.y1-g.y0);
                const bool hit=v?g.x0>=x0-step/2 && g.x0<=x1+step/2 && g.y1>=y0-step/2 && g.y0<=y1+step/2
                               :g.y0>=y0-step/2 && g.y0<=y1+step/2 && g.x1>=x0-step/2 && g.x0<=x1+step/2;
                if (hit && std::find(out.begin(),out.end(),n)==out.end()) out.push_back(n);
            }
        std::sort(out.begin(),out.end());
        return out;
    }
    std::vector<int> BuildingTopology::openings(int segment) const
    {
        return segment>=0 && segment<int(carried.size())?carried[size_t(segment)]:std::vector<int>{};
    }
    int BuildingTopology::openingAt(int storey,float px,float py) const
    {
        for (size_t h=0;h<holes.size();++h)
        {
            const auto& o=holes[h];
            if (o.storey!=storey) continue;
            const auto& g=lines[size_t(o.segment)];
            const bool v=std::abs(g.x1-g.x0)<std::abs(g.y1-g.y0);
            const float along=v?py-g.y0:px-g.x0,across=v?px-g.x0:py-g.y0;
            if (along>=0 && along<=o.width && std::abs(across)<=step/2+eps) return int(h);
        }
        return -1;
    }
    int BuildingTopology::host(int piece) const { return piece>=0 && piece<int(hosts.size())?hosts[size_t(piece)]:-1; }
    void BuildingTopology::neighbours(int storey,int x,int y,int out[4]) const
    {
        if (storey<0 || storey>=levels) {std::fill_n(out,4,-1);return;}
        // The cell one step past the wall on each side, -1 for air or the outdoors.
        const int dx[4]={0,0,-1,1},dy[4]={-1,1,0,0};
        for (int i=0;i<4;++i)
        {
            out[i]=-1;
            int cx=x,cy=y;
            for (int n=0;n<std::max(nx,ny);++n)
            {
                cx+=dx[i]; cy+=dy[i];
                if (cx<0 || cx>=nx || cy<0 || cy>=ny) break;
                const auto k=Kind(kinds[index(storey,cx,cy)]);
                if (k==Wall) continue;
                out[i]=k==Floor?ids[index(storey,cx,cy)]:-1;
                break;
            }
        }
    }
}
