#include "building_structure.h"
#include "building_edit.h"
#include "building_finish.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace Narusaka
{
    namespace
    {
        constexpr float step=Room::cell;
        bool vertical(const Piece& p) {return std::abs(std::remainder(p.angle,180.f))>45;}
        int width(const RoomCatalog& c,const Piece& p) {return std::lround(c.furniture.at(p.type).w/step);}
        int begin(const RoomCatalog& c,const Piece& p) {return std::lround((vertical(p)?p.y:p.x)/step-width(c,p)*.5f);}
        int fixed(const Piece& p) {return std::lround((vertical(p)?p.x:p.y)/step-.5f);}
        using Axis=BuildingStructure::Axis;
        void offset(Piece& p,bool alongY,int cells) {(alongY?p.y:p.x)+=cells*step;}
    }

    BuildingStructure::BuildingStructure(const RoomCatalog& c,const Layout& layout)
    {
        const auto& parts=layout.pieces;
        std::map<std::tuple<int,bool,int>,std::vector<int>> rows;
        std::map<std::tuple<int,bool,int,int>,int> tiles;
        std::vector<int> attached;
        for (int i=0;i<int(parts.size());++i)
        {
            const auto& p=parts[i];
            const auto& f=c.furniture.at(p.type);
            if (buildingSizes(p.type)==wallWidths || p.type=="build_door") rows[{p.storey,vertical(p),fixed(p)}].push_back(i);
            else if (f.mount=="slab" || f.mount=="roof")
            {
                const auto key=std::make_tuple(p.storey,f.mount=="roof",int(std::lround((p.y-f.d/2)/step)),int(std::lround((p.x-f.w/2)/step)));
                if (!tiles.emplace(key,i).second) valid=false;
            }
            else if (f.mount=="stairs") stairs.push_back(i);
            else if (f.mount=="wall" || f.windowHeight) attached.push_back(i);
            else furnishings.push_back(i);
        }
        for (auto& [key,ids]:rows)
        {
            const auto [level,side,line]=key;
            std::sort(ids.begin(),ids.end(),[&](int a,int b){return begin(c,parts[a])<begin(c,parts[b]);});
            Axis* wall=nullptr;
            for (int id:ids)
            {
                const auto& p=parts[id];
                const int a=begin(c,p);
                if (wall && wall->last>=a) valid=false;
                if (!wall || wall->last+1!=a)
                {
                    walls.push_back({level,line,a,a,side});wall=&walls.back();
                }
                wall->last=a+width(c,p)-1;
                (p.type=="build_door"?wall->openings:wall->spans).push_back(id);
            }
        }
        for (int id:attached)
        {
            const auto& p=parts[id];
            const auto& f=c.furniture.at(p.type);
            const bool side=vertical(p);
            const float u=(side?p.y:p.x)/step;
            const float normal=side?p.x:p.y;
            const float a=p.angle*.01745329252f;
            const float anchor=normal-(f.windowHeight?0:(side?std::sin(a):-std::cos(a))*((step+f.d)/2+.01f));
            auto it=std::find_if(walls.begin(),walls.end(),[&](const Axis& w){
                return w.vertical==side && w.level==p.storey && std::abs(anchor-(w.fixed+.5f)*step)<.001f && u>=w.first && u<=w.last+1;
            });
            if (it==walls.end()) furnishings.push_back(id); // Fixed shell or a detached clipboard fragment.
            else (f.windowHeight?it->openings:it->hangers).push_back(id);
        }
        // Sorted by bottom edge: check each tile against earlier tiles still occupying its rows.
        std::map<std::tuple<int,bool,int>,std::map<int,int>> intervals;
        for (const auto& [key,id]:tiles)
        {
            const auto [level,roof,y,x]=key;
            if (roof) continue; // Roof tiles are single cells, checked at insertion.
            const int n=width(c,parts[id]);
            for (int j=y;j<y+n;++j)
            {
                auto& row=intervals[{level,roof,j}];
                auto next=row.lower_bound(x);
                if ((next!=row.end() && next->first<x+n) || (next!=row.begin() && std::prev(next)->second>x)) valid=false;
                row.emplace_hint(next,x,x+n);
            }
        }
        // Consume maximal rectangles of equal-depth rows, retaining tile identities for stock and undo.
        while (!tiles.empty())
        {
            const auto [n,roof,y,x]=tiles.begin()->first;
            const int size=width(c,parts[tiles.begin()->second]);
            Region r{n,x,y,x,y,roof};
            for (int j=y;;j+=size)
            {
                const auto start=r.tiles.size();
                int i=x;
                while (j==y || i<r.right)
                {
                    const auto it=tiles.find({n,roof,j,i});
                    if (it==tiles.end() || width(c,parts[it->second])!=size) break;
                    r.tiles.push_back(it->second);i+=size;
                }
                if (i==x || (j!=y && i!=r.right)) {r.tiles.resize(start);break;}
                r.right=i;r.top=j+size;
                for (int k=x;k<i;k+=size) tiles.erase({n,roof,j,k});
            }
            surfaces.emplace_back(std::move(r));
        }
    }
    int BuildingStructure::wallAt(int level,int x,int y) const
    {
        for (int i=0;i<int(walls.size());++i) if (walls[i].level==level && walls[i].contains(x,y)) return i;
        return -1;
    }

    std::string BuildingStructure::edit(const RoomCatalog& c,const RoomState& source,RoomState& out,int index,Action op,int delta,
                                        const std::vector<RoomPose>& occupants,int opening) const
    {
        if (index<0 || index>=int(walls.size())) return "请选择自建墙";
        const auto& wall=walls[index];
        RoomState next=source;
        auto& pieces=next.layout.pieces;
        std::set<std::string> ids;
        for (const auto& p:pieces) ids.insert(p.id);
        int serial=0;
        std::set<int> erase;
        auto resize=[&](const Axis& w,int lo,int hi)->std::string {
            if (lo>hi) return "墙体至少保留一格";
            for (int id:w.openings)
            {
                const auto& p=pieces[id];
                if (begin(c,p)<lo || begin(c,p)+width(c,p)>hi+1) return "门窗超出墙体，请先移动门窗";
            }
            for (int id:w.hangers)
            {
                const auto& p=pieces[id];const float u=(w.vertical?p.y:p.x)/step;
                if (u<lo || u>hi+1) return "挂件超出墙体";
            }
            for (int id:w.spans)
            {
                auto& p=pieces[id];
                const int a=begin(c,p),b=a+width(c,p)-1;
                if (a>=lo && b<=hi) continue;
                if (p.locked || !p.fromBag || !p.npc || !p.event.empty()) return "不可裁切受保护的墙";
                const int l=std::max(a,lo),h=std::min(b,hi);
                if (l>h) {erase.insert(id);continue;}
                cropFinish(p,b-a+1,l-a,0,h-l+1,1);
                p.type=wallWidths[h-l];(w.vertical?p.y:p.x)=(l+h+1)*step/2;
            }
            auto extend=[&](int start,int end){
                if (start>end) return;
                const int edge=start<w.first?w.first:w.last;
                Piece sample;
                for (int id:w.spans)
                {
                    const auto& p=source.layout.pieces[id];
                    const int i=edge-begin(c,p),n=width(c,p);
                    if (i<0 || i>=n) continue;
                    sample=p;cropFinish(sample,n,i,0,1,1);break;
                }
                while (start<=end)
                {
                    const int n=std::min(4,end-start+1);
                    Piece p;
                    do p.id="span_"+std::to_string(serial++);while (!ids.insert(p.id).second);
                    for (int i=0;i<n;++i) {p.finish+=sample.finish;p.trim+=sample.trim;}
                    p.fromBag=true;p.storey=w.level;p.angle=w.vertical?90:0;p.type=wallWidths[n-1];
                    (w.vertical?p.y:p.x)=(start+n*.5f)*step;(w.vertical?p.x:p.y)=(w.fixed+.5f)*step;
                    pieces.push_back(std::move(p));start+=n;
                }
            };
            extend(lo,w.first-1);extend(w.last+1,hi);return {};
        };
        if (op==Start || op==End)
        {
            auto why=resize(wall,wall.first+(op==Start?delta:0),wall.last+(op==End?delta:0));
            if (!why.empty()) return why;
        }
        else if (op==MoveOpening)
        {
            if (std::find(wall.openings.begin(),wall.openings.end(),opening)==wall.openings.end()) return "请选择门或窗";
            auto& p=pieces[opening];
            const int a=begin(c,p),b=a+width(c,p)-1;
            if (a+delta<wall.first || b+delta>wall.last) return "开口超出墙体";
            for (int id:wall.openings) if (id!=opening)
            {
                const auto& q=pieces[id];
                const int first=begin(c,q);
                if (first<=b+std::max(delta,0) && first+width(c,q)>a+std::min(delta,0)) return "移动路径上有其他门窗";
            }
            if (p.type=="build_door")
            {
                // Slide the strip traversed by the door into its old position, preserving its finishes.
                const int l=delta>0?b+1:a+delta,h=delta>0?b+delta:a-1;
                for (int id:wall.spans)
                {
                    const Piece original=pieces[id];
                    const int start=begin(c,original),end=start+width(c,original)-1;
                    if (end<l || start>h) continue;
                    if (original.locked || !original.fromBag || !original.npc || !original.event.empty()) return "不能移动受保护的墙段";
                    erase.insert(id);
                    for (int i=start;i<=end;++i)
                    {
                        Piece cell=original;cropFinish(cell,end-start+1,i-start,0,1,1);cell.type=wallWidths[0];
                        do cell.id="span_"+std::to_string(serial++);while (!ids.insert(cell.id).second);
                        (wall.vertical?cell.y:cell.x)=(i+.5f+(i>=l && i<=h?(delta>0?a-b-1:b-a+1):0))*step;
                        pieces.push_back(std::move(cell));
                    }
                }
            }
            offset(pieces[opening],wall.vertical,delta);
        }
        else
        {
            for (const auto* members:{&wall.spans,&wall.openings,&wall.hangers}) for (int id:*members)
            {
                auto& p=pieces[id];
                if (p.locked || !p.npc || !p.event.empty()) return "墙上有受保护物件";
                if (op==Remove) {erase.insert(id);if (!p.fromBag) ++next.layout.stock[p.type];}
                else if (op==Slide) offset(p,!wall.vertical,delta);
                else
                {
                    const float x=((wall.vertical?wall.fixed:wall.first)+.5f)*step,y=((wall.vertical?wall.first:wall.fixed)+.5f)*step;
                    const float dx=p.x-x;p.x=x-(p.y-y);p.y=y+dx;
                    rotateFinish(p,1);p.angle=std::remainder(p.angle+90,360.f);
                }
            }
            if (op==Slide) for (const auto& join:walls)
            {
                if (join.level!=wall.level || join.vertical==wall.vertical || join.fixed<wall.first-1 || join.fixed>wall.last+1) continue;
                int lo=join.first,hi=join.last;
                if ((lo==wall.fixed+1 && join.fixed>=wall.first && join.fixed<=wall.last) || (lo==wall.fixed && (join.fixed<wall.first || join.fixed>wall.last))) lo+=delta;
                else if ((hi==wall.fixed-1 && join.fixed>=wall.first && join.fixed<=wall.last) || (hi==wall.fixed && (join.fixed<wall.first || join.fixed>wall.last))) hi+=delta;
                else continue;
                auto why=resize(join,lo,hi);if (!why.empty()) return why;
            }
        }
        if (!erase.empty())
        {
            size_t dst=0;
            for (size_t i=0;i<pieces.size();++i) if (!erase.count(int(i)))
            {
                if (i!=dst) pieces[dst]=std::move(pieces[i]);
                ++dst;
            }
            pieces.resize(dst);
        }
        auto why=checkBuildingEdit(c,source,next,occupants);
        if (why.empty()) out=std::move(next);
        return why;
    }
}
