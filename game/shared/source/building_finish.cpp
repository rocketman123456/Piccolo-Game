#include "building_finish.h"
#include "building_topology.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/resource/res_type/common/object.h"
#include <optional>

namespace Narusaka
{
    namespace
    {
        constexpr float step=Room::cell;
        bool vertical(const Piece& p) {return std::abs(std::remainder(p.angle,180.f))==90;}
        bool opening(const Piece& p) {return isWindow(p.type) || p.type=="build_door";}
        bool editable(const Piece& p) {return !p.locked && p.npc && p.event.empty();}
        struct Grid
        {
            int x,y,w,d;
            Grid(const Room& r,const Piece& p,const Furniture& f)
            {
                w=std::lround((vertical(p)?f.d:f.w)/step);d=std::lround((vertical(p)?f.w:f.d)/step);
                x=std::lround((p.x+r.w/2)/step-w*.5f);y=std::lround(p.y/step-d*.5f);
            }
        };
        int stride(const Piece& p) {return buildingSizes(p.type)==wallWidths?6:buildingSizes(p.type)==floorTiles?2:1;}
        int count(const Furniture& f) {return std::lround(f.w*f.d/(step*step));}
        bool primary(FinishLayer l) {return l==FinishLayer::Wall || l==FinishLayer::Floor;}
        int slot(const Piece& p,FinishHit hit,FinishLayer l)
        {
            if (l==FinishLayer::Wall) return 3*hit.cell+hit.face;
            if (l==FinishLayer::Floor) return 3*hit.cell+2;
            if (l==FinishLayer::Frame) return 0;
            if (l==FinishLayer::Ceiling || l==FinishLayer::Grain) return stride(p)*hit.cell+(l==FinishLayer::Grain);
            return 6*hit.cell+3*hit.face+int(l)-int(FinishLayer::Skirt);
        }
        void compact(std::string& s) {if (s.find_first_not_of(' ')==s.npos) s.clear();}
    }
    bool validTrim(const RoomCatalog& c,const Piece& p)
    {
        if (p.trim.empty()) return true;
        auto it=c.furniture.find(p.type);
        if (it==c.furniture.end() || (!opening(p) && !buildingSizes(p.type) && p.type!="build_roof")) return false;
        const int unit=stride(p),n=opening(p)?1:count(it->second);
        if (int(p.trim.size())!=unit*n) return false;
        for (size_t i=0;i<p.trim.size();++i) if (char v=p.trim[i];v!=' ' &&
            (unit==2 && i%2 ? v!='X' && v!='Y' : !c.materials.count(v))) return false;
        return true;
    }
    bool validFinish(const RoomCatalog& c,const Piece& p)
    {
        if (!validTrim(c,p)) return false;
        if (p.finish.empty()) return true;
        auto it=c.furniture.find(p.type);
        if (it==c.furniture.end() || !buildingSizes(p.type) || int(p.finish.size())!=3*count(it->second)) return false;
        const bool slab=buildingSizes(p.type)==floorTiles;
        for (size_t i=0;i<p.finish.size();++i) if (p.finish[i]!=' ' && ((i%3==2)!=slab || !c.materials.count(p.finish[i]))) return false;
        return true;
    }
    void cropFinish(Piece& p,int originalWidth,int x,int y,int width,int height)
    {
        auto crop=[&](std::string& s,int unit){
            if (s.empty()) return;
            size_t dst=0;
            for (int j=0;j<height;++j){const auto n=width*unit;std::char_traits<char>::move(s.data()+dst,s.data()+((y+j)*originalWidth+x)*unit,n);dst+=n;}
            s.resize(dst);compact(s);
        };
        crop(p.finish,3);crop(p.trim,stride(p));
    }
    void rotateFinish(Piece& p,int turns)
    {
        if (!buildingSizes(p.type) || (p.finish.empty() && p.trim.empty())) return;
        const bool slab=buildingSizes(p.type)==floorTiles;
        const int unit=stride(p),cells=p.finish.empty()?int(p.trim.size())/unit:int(p.finish.size())/3,n=slab?int(std::sqrt(cells)):cells;
        bool side=vertical(p);
        for (int t=0;t<(turns%4+4)%4;++t,side=!side)
        {
            auto rotate=[&](std::string& data,int k,bool trim){
                if (data.empty()) return;
                const auto old=data;
                for (int i=0;i<cells;++i){
                    int to=slab?(i%n)*n+n-1-i/n:side?n-1-i:i;
                    for (int j=0;j<k;++j){int channel=j;
                        if (!slab && !side) channel=trim?(j+3)%6:j<2?1-j:j;
                        char v=old[k*i+j];if (slab && trim && j==1 && v!=' ') v=v=='X'?'Y':'X';
                        data[k*to+channel]=v;
                    }
                }
            };
            rotate(p.finish,3,false);rotate(p.trim,unit,true);
        }
    }
    FinishHit finishHit(const RoomCatalog& c,const RoomState& s,int level,int x,int y,int face,FinishLayer l)
    {
        for (int k=0;k<int(s.layout.pieces.size());++k){const auto& p=s.layout.pieces[k];
            if (l==FinishLayer::Ceiling){if (!(p.storey==level && p.type=="build_roof") && !(p.storey==level+1 && buildingSizes(p.type)==floorTiles)) continue;}
            else if (p.storey!=level || (l==FinishLayer::Frame?!opening(p):buildingSizes(p.type)!=((l==FinishLayer::Floor || l==FinishLayer::Grain)?floorTiles:wallWidths))) continue;
            Grid g(s.room,p,c.furniture.at(p.type));int i=x-g.x,j=y-g.y;
            if (i>=0 && j>=0 && i<g.w && j<g.d) return {k,j*g.w+i,face};
        }
        return {};
    }
    char finishSample(const Piece& p,FinishHit hit,FinishLayer l)
    {
        const auto& s=primary(l)?p.finish:p.trim;
        if (hit.cell<0 || (size_t(hit.cell)>=s.size() && l!=FinishLayer::Frame)) return ' ';
        const auto index=size_t(slot(p,hit,l));
        return index<s.size()?s[index]:' ';
    }
    bool finishPaint(const RoomCatalog& c,Piece& p,FinishHit hit,FinishLayer l,char v)
    {
        const auto sizes=buildingSizes(p.type);
        const bool supported=l==FinishLayer::Frame?opening(p):
            l==FinishLayer::Ceiling?(sizes==floorTiles || p.type=="build_roof"):
            (l==FinishLayer::Floor || l==FinishLayer::Grain)?sizes==floorTiles:sizes==wallWidths;
        if (!supported || hit.face<0 || hit.face>1 || hit.cell<0 || hit.cell>=count(c.furniture.at(p.type))) return false;
        if (!editable(p) || (v!=' ' && (l==FinishLayer::Grain?v!='X' && v!='Y':!c.materials.count(v))) || finishSample(p,hit,l)==v) return false;
        auto& data=primary(l)?p.finish:p.trim;
        if (data.empty()) data.assign(opening(p)?1:(primary(l)?3:stride(p))*count(c.furniture.at(p.type)),' ');
        data[slot(p,hit,l)]=v;if (v==' ') compact(data);return true;
    }
    int replaceFinish(const RoomCatalog& c,RoomState& s,int level,char from,char to)
    {
        if (!c.materials.count(from) || (to!=' ' && !c.materials.count(to)) || from==to) return 0;
        int changes=0;
        for (auto& p:s.layout.pieces) if (editable(p)){
            if (p.storey==level) for (auto& v:p.finish) if (v==from){v=to;++changes;}
            const bool slab=buildingSizes(p.type)==floorTiles;
            if (p.storey==(slab?level+1:level)) for (size_t i=0;i<p.trim.size();++i) if ((!slab || !(i%2)) && p.trim[i]==from){p.trim[i]=to;++changes;}
            if (to==' '){compact(p.finish);compact(p.trim);}
        }
        return changes;
    }
    std::string paintSurface(const RoomCatalog& c,RoomState& s,int level,int x,int y,Brush brush,char key)
    {
        if (key!=' ' && !c.materials.count(key)) return "材料无效";
        const bool slab=brush==Brush::Floor || brush==Brush::RoomFloor;
        std::optional<BuildingTopology> rooms;int id=-1;
        if (brush==Brush::RoomWalls || brush==Brush::RoomFloor){rooms.emplace(c,s);id=rooms->region(level,x,y);if(id<0)return "请点击封闭房间内部";}
        bool changed=false;
        for (auto& p:s.layout.pieces){
            if (p.storey!=level || !editable(p) || buildingSizes(p.type)!=(slab?floorTiles:wallWidths)) continue;
            Grid g(s.room,p,c.furniture.at(p.type));
            for(int j=0;j<g.d;++j)for(int i=0;i<g.w;++i)for(int f=slab?2:0;f<(slab?3:2);++f){
                int a=g.x+i,b=g.y+j,off=slab?0:f?1:-1;
                if (rooms?rooms->region(level,a+(vertical(p)?off:0),b+(vertical(p)?0:off))!=id:a!=x || b!=y || f!=int(brush)) continue;
                changed|=finishPaint(c,p,{0,j*g.w+i,slab?0:f},slab?FinishLayer::Floor:FinishLayer::Wall,key);
            }
        }
        return changed?"":"没有可更改的表面";
    }
    bool buildFinish(Piccolo::Level& level,const RoomCatalog& c,const RoomState& state,const WindowCells& openings,std::vector<Piccolo::GObjectID>& ids)
    {
        using namespace Piccolo;
        const auto& r=state.room;
        auto add=[&](char key,RoomPose local,float w,float d,float h){
            if(key==' ' || h<=0)return true;
            auto pos=worldPose(r,local);const float a=pos.angle*.00872664626f;
            Json pose=Json::object{{"position",Json::object{{"x",pos.x},{"y",pos.y},{"z",pos.z}}},{"rotation",Json::object{{"x",0},{"y",0},{"z",std::sin(a)},{"w",std::cos(a)}}},{"scale",Json::object{{"x",w},{"y",d},{"z",h}}}};
            Piccolo::ObjectInstanceRes item;item.m_name=r.id+":finish:"+std::to_string(ids.size());
            item.m_definition=std::string("asset/objects/narusaka/Finish")+key+".object.json";
            item.m_instanced_components={Json::object{{"$typeName","TransformComponent"},{"$context",Json::object{{"transform",pose}}}}};
            const auto id=level.createObject(item);if(id==Piccolo::k_invalid_gobject_id)return false;ids.push_back(id);return true;
        };
        for(const auto& p:state.layout.pieces){
            if(p.finish.empty() && p.trim.empty())continue;
            const auto& f=c.furniture.at(p.type);const float base=p.storey*r.height,top=r.plot?f.h:r.ceilingZ();const bool side=vertical(p);
            if(opening(p)){
                const float scale=top/f.h;float bottom=p.sill*step*scale,head=(p.sill+f.windowHeight)*step*scale,half=f.w/2;
                if(!isWindow(p.type)){bottom=0;head=top;for(const auto& b:f.colliders){if(b.w>=f.w)head=(b.z-b.h/2)*scale;else if(b.x>0)half=b.x-b.w/2;}}
                auto bar=[&](float u,float z,float w,float h){return add(p.trim.front(),{p.x+(side?0:u),p.y+(side?u:0),base+z+h/2,side?90.f:0.f},w,f.d+.028f,h);};
                constexpr float t=.045f;
                if(!bar(-half+t/2,bottom,t,head-bottom)||!bar(half-t/2,bottom,t,head-bottom)||!bar(0,head,2*half,t)||(isWindow(p.type)&&!bar(0,bottom-t,2*half,t)))return false;
                continue;
            }
            Grid g(r,p,f);
            for(int j=0;j<g.d;++j)for(int i=0;i<g.w;++i){int k=j*g.w+i;
                float x=(g.x+i+.5f)*step-r.w/2,y=(g.y+j+.5f)*step;
                auto sample=[&](FinishLayer l,int face=0){return finishSample(p,{0,k,face},l);};
                if(f.mount=="slab" || p.type=="build_roof"){
                    const bool roof=p.type=="build_roof";char ceiling=sample(FinishLayer::Ceiling),floor=roof?' ':sample(FinishLayer::Floor),grain=roof?' ':sample(FinishLayer::Grain);
                    int n=1;while(i+n<g.w && (p.trim.empty() || !p.trim.compare(k*stride(p),stride(p),p.trim,(k+n)*stride(p),stride(p))) && (p.finish.empty() || p.finish[3*(k+n)+2]==floor))++n;
                    if(!add(ceiling,{x+(n-1)*step/2,y,base+(roof?r.height:0)-f.h-.003f,0},n*step,step,.004f))return false;
                    if(grain==' '){if(!add(floor,{x+(n-1)*step/2,y,base+.002f,0},n*step,step,.003f))return false;}
                    else for(int u=0;u<n;++u)for(float off:{-.25f,.25f}){const bool turn=grain=='Y';if(!add(floor,{x+u*step+(turn?off*step:0),y+(turn?0:off*step),base+.003f,turn?90.f:0.f},step-.002f,step/2-.003f,.004f))return false;}
                    i+=n-1;continue;
                }
                auto window=[&](int n){auto it=openings.find({p.storey,x+(side?0:n*step),y+(side?n*step:0),side});return it==openings.end()?nullptr:it->second;};
                const Piece* q=window(0);float low=top,high=top;
                if(q){const auto& win=c.furniture.at(q->type);low=q->sill*step*top/win.h;high=(q->sill+win.windowHeight)*step*top/win.h;}
                int n=1;while(n+(side?j:i)<(side?g.d:g.w) && window(n)==q && (p.finish.empty() || !p.finish.compare(3*k,2,p.finish,3*(k+n),2)) && (p.trim.empty() || !p.trim.compare(6*k,6,p.trim,6*(k+n),6)))++n;
                for(int face=0;face<2;++face){
                    auto band=[&](FinishLayer layer,float z0,float z1,float depth){char key=sample(layer,face);float shift=(face?1:-1)*(step/2+depth/2),offset=(n-1)*step/2;
                        auto strip=[&](float lo,float hi){return hi<=lo || add(key,{x+(side?shift:offset),y+(side?offset:shift),base+(lo+hi)/2,0},side?depth:n*step,side?n*step:depth,hi-lo);};
                        return strip(z0,std::min(z1,low)) && strip(std::max(z0,high),z1);};
                    if(!band(FinishLayer::Wall,0,top,.004f)||!band(FinishLayer::Dado,0,std::min(.9f,top),.012f)||!band(FinishLayer::Skirt,0,.095f,.022f)||!band(FinishLayer::Crown,top-.08f,top,.03f))return false;
                }
                (side?j:i)+=n-1;
            }
        }
        return true;
    }
}
