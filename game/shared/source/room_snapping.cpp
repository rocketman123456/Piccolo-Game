#include "room_snapping.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace Narusaka
{
    namespace
    {
        constexpr float rad=.01745329252f, step=Room::cell;
        // Axis-aligned half extents of a footprint, also when it is turned by 90 degrees.
        void extents(const Furniture& f,float angle,float& hx,float& hy)
        {
            const float c=std::abs(std::cos(angle*rad)),s=std::abs(std::sin(angle*rad));
            hx=(c*f.w+s*f.d)/2;hy=(s*f.w+c*f.d)/2;
        }
    }

    void SnapEngine::reset() {*this=SnapEngine{};}
    void SnapEngine::cancel() {candidates_.clear();held_.clear();cycling_=false;active_=false;cursor_=0;guide_={};}

    void SnapEngine::rebuild(const RoomCatalog& catalog,const RoomState& state,int storey)
    {
        size_t matched=0;
        for (const auto& p:state.layout.pieces)
        {
            if (p.storey!=storey || !p.parent.empty() || (buildingSizes(p.type)!=wallWidths && !applies(catalog.furniture.at(p.type)))) continue;
            if (matched==entries_.size()) {++matched;break;}
            const auto& e=entries_[matched];
            if (e.id!=p.id || e.type!=p.type || e.angle!=p.angle || e.x!=p.x || e.y!=p.y) break;
            ++matched;
        }
        if (matched==entries_.size()) return;
        entries_.clear();cells_.clear();marks_.clear();stamp_=0;
        for (const auto& p:state.layout.pieces)
        {
            if (p.storey!=storey || !p.parent.empty()) continue;
            const auto it=catalog.furniture.find(p.type);
            if (it==catalog.furniture.end() || (buildingSizes(p.type)!=wallWidths && !applies(it->second))) continue;
            float hx,hy;extents(it->second,p.angle,hx,hy);
            const int index=int(entries_.size());
            entries_.push_back({p.x,p.y,hx,hy,p.angle,p.id,p.type});
            // Bucket the footprint over the uniform 0.25 m grid, padded by the capture reach, so a
            // query only visits the cells its own padded footprint touches.
            const int x0=int(std::floor((p.x-hx-reach)/step)),x1=int(std::floor((p.x+hx+reach)/step));
            const int y0=int(std::floor((p.y-hy-reach)/step)),y1=int(std::floor((p.y+hy+reach)/step));
            for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) cells_[{x,y}].push_back(index);
        }
        marks_.assign(entries_.size(),0);
    }

    bool SnapEngine::applies(const Furniture& f)
    { return !f.structure && !buildingPart(f) && f.mount!="wall" && f.mount!="ceiling" && !f.windowHeight && f.mount!="table" && !f.stackable; }

    void SnapEngine::rank(RoomPose free,float angle,const Furniture& moving,const Room& room,
                          const std::set<std::string>* ignore)
    {
        candidates_.clear();guide_={};
        float hw,hd;extents(moving,angle,hw,hd);
        const float inset=room.plot?0:room.shell.wall;
        // Never propose a pose that would leave the room.
        const float lx=room.w/2-inset-hw,ly=inset+hd,uy=room.d-inset-hd;
        auto add=[&](float x,float y,float distance,std::string key,std::string label,
                     bool edge=false,RoomPose a={},RoomPose b={}) {
            if (std::abs(x)>lx+.001f || y<ly-.001f || y>uy+.001f) return;
            candidates_.push_back({x,y,distance,std::move(key),std::move(label),false,edge,a,b});
        };
        // Room walls: each inner wall line, flush against it, within reach only.
        if (!room.plot)
        {
            struct Wall {float distance,x,y,ax,ay,bx,by;const char* side;};
            const Wall walls[]{
                {std::abs(free.y-ly),free.x,ly,-room.w/2,ly,room.w/2,ly,"front"},
                {std::abs(free.y-uy),free.x,uy,-room.w/2,uy,room.w/2,uy,"back"},
                {std::abs(free.x+lx),-lx,free.y,-lx,inset,-lx,room.d-inset,"left"},
                {std::abs(free.x-lx),lx,free.y,lx,inset,lx,room.d-inset,"right"}};
            for (const auto& w:walls)
                if (w.distance<=reach)
                    add(w.x,w.y,w.distance,std::string("wall:")+w.side,"墙",true,{w.ax,w.ay,0,0},{w.bx,w.by,0,0});
        }
        // Neighbours through the spatial index: only the cells the padded target touches.
        // `ignore` lists the pieces that move together with the target and must not attract it.
        ++stamp_;
        const int x0=int(std::floor((free.x-hw-reach)/step)),x1=int(std::floor((free.x+hw+reach)/step));
        const int y0=int(std::floor((free.y-hd-reach)/step)),y1=int(std::floor((free.y+hd+reach)/step));
        auto visit=[&](int i) {
            const auto& e=entries_[size_t(i)];
            if (marks_[size_t(i)]==stamp_ || (ignore && ignore->count(e.id))) return;
            marks_[size_t(i)]=stamp_;
            const float gx=e.hx+hw,gy=e.hy+hd;
            const float dx=free.x-e.x,dy=free.y-e.y;
            const float ax=std::abs(dx),ay=std::abs(dy);
            const std::string key="piece:"+e.id;
            if (ay<=gy && std::abs(ax-gx)<=reach)
                add(e.x+std::copysign(gx,dx),free.y,std::abs(ax-gx),key+(dx<0?":left":":right"),"贴边",true,
                    {e.x+std::copysign(e.hx,dx),e.y-e.hy,0,0},{e.x+std::copysign(e.hx,dx),e.y+e.hy,0,0});
            if (ax<=gx && std::abs(ay-gy)<=reach)
                add(free.x,e.y+std::copysign(gy,dy),std::abs(ay-gy),key+(dy<0?":front":":back"),"贴边",true,
                    {e.x-e.hx,e.y+std::copysign(e.hy,dy),0,0},{e.x+e.hx,e.y+std::copysign(e.hy,dy),0,0});
            if (buildingSizes(e.type)==wallWidths) return;
            if (ax<=reach && ay>=gy && ay<=gy+reach) add(e.x,free.y,ax,key+":cx","中线");
            if (ay<=reach && ax>=gx && ax<=gx+reach) add(free.x,e.y,ay,key+":cy","中线");
        };
        for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x)
        {
            const auto it=cells_.find({x,y});
            if (it!=cells_.end()) for (int i:it->second) visit(i);
        }
        std::stable_sort(candidates_.begin(),candidates_.end(),[](const Candidate& a,const Candidate& b) {
            if (a.edge!=b.edge) return a.edge;      // a shared edge outranks a centre line
            return a.distance<b.distance;           // nearer targets win
        });
        // Keep the list short enough to cycle through.
        if (candidates_.size()>4) candidates_.resize(4);
        {
            // The plain cell centre is kept as the "no snap" way out even after truncation.
            Piece p;p.x=free.x;p.y=free.y;p.angle=angle;
            alignFurniture(p,moving);
            if (lx>=0 && ly<=uy) {p.x=std::clamp(p.x,-lx,lx);p.y=std::clamp(p.y,ly,uy);}
            candidates_.push_back({p.x,p.y,std::hypot(p.x-free.x,p.y-free.y),"grid","格",true,false,{},{}});
        }
        // Hold the chosen candidate by key across frames: the list is rebuilt on every solve.
        cursor_=0;
        if (!held_.empty())
            for (size_t i=0;i<candidates_.size();++i)
                if (candidates_[i].key==held_) {cursor_=int(i);break;}
    }

    SnapResult SnapEngine::solve(RoomPose free,float angle,const Furniture& moving,const Room& room,
                                 bool enabled,const std::set<std::string>* ignore)
    {
        rank(free,angle,moving,room,ignore);
        active_=false;
        const auto& grid=candidates_.back();    // always present
        SnapResult out{free.x,free.y,angle,false,{}};
        if (!enabled)
        {
            // Pass-through: only the plain cell alignment applies, and the held candidate is dropped.
            const float gx=grid.x,gy=grid.y;
            cancel();
            out.x=gx;out.y=gy;
            return out;
        }
        const Candidate* chosen=nullptr;
        if (cycling_) chosen=&candidates_[size_t(cursor_)];       // a hand cycle keeps its pick
        if (!chosen) for (const auto& c:candidates_)
            if (!c.grid && c.key==held_ && c.distance<=reach) {chosen=&c;break;}   // hysteresis
        if (!chosen)
        {
            cycling_=false;held_.clear();          // the held target is gone: pick the nearest again
            for (const auto& c:candidates_) if (!c.grid) {chosen=&c;break;}
        }
        if (!chosen || chosen->grid)
        {
            // Nothing within reach (or snapping was cycled off): stay on the plain cell centre.
            out.x=grid.x;out.y=grid.y;
            guide_={};cursor_=int(candidates_.size()-1);
            held_=chosen&&chosen->grid?"grid":"";
            return out;
        }
        out.x=chosen->x;out.y=chosen->y;out.angle=angle;out.snapped=true;active_=true;
        held_=chosen->key;
        cursor_=int(chosen-&candidates_.front());
        guide_=SnapGuide{{free.x,free.y,0,0},{chosen->x,chosen->y,0,0},chosen->edgeA,chosen->edgeB,chosen->edge,chosen->distance,chosen->label};
        out.guide=guide_;
        return out;
    }

    void SnapEngine::next()
    {
        if (count()<2) return;
        cursor_=(cursor_+1)%count();cycling_=true;held_=candidates_[size_t(cursor_)].key;
    }
    void SnapEngine::previous()
    {
        if (count()<2) return;
        cursor_=(cursor_+count()-1)%count();cycling_=true;held_=candidates_[size_t(cursor_)].key;
    }
}
