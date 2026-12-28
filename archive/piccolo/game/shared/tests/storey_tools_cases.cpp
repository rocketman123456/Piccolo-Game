#include "storey_tools.h"
#include <algorithm>
#include <stdexcept>
using namespace Narusaka;
namespace {
void need(bool yes,const std::string& why){if(!yes)throw std::runtime_error("storey tools: "+why);}
Piece floorAt(const Room& r,int x,int y,int size,int level){Piece p{"auto_floor_"+std::to_string(level)+":"+std::to_string(x)+":"+std::to_string(y),floorTiles[size-1],"",(x+size*.5f)*Room::cell-r.w/2,(y+size*.5f)*Room::cell};p.fromBag=true;p.storey=level;return p;}
}
void storeyToolsCases(const RoomCatalog& c,const Room& r){
    using T=StoreyTools;
    RoomState s{r,{}},next;
    s.layout.pieces.push_back(floorAt(r,2,2,2,0));s.layout.pieces.push_back(floorAt(r,2,2,1,1));
    auto why=T::roof(c,s,next,0,T::Roof::Draw,3,3,3,3);need(why.empty(),why);s=next;
    why=T::roof(c,s,next,0,T::Roof::Auto,0,0,0,0);need(why.empty(),why);
    need(std::count_if(next.layout.pieces.begin(),next.layout.pieces.end(),[](const Piece& p){return p.type=="build_roof";})==3,"roof only exposed cells, retaining old tile");
    auto capped=next;why=T::roof(c,capped,next,8,T::Roof::Draw,3,3,3,3);need(why.empty(),why);s=next;
    why=T::roof(c,s,next,8,T::Roof::Erase,3,3,3,3);need(why.empty(),why);need(sameLayout(next.layout,capped.layout),"upper erase must not change ground roof");
    for(auto shape:{T::Stair::Straight,T::Stair::L,T::Stair::U}){
        RoomState house{r,{}};for(int j=0;j<20;j+=4)for(int i=0;i<12;i+=4)house.layout.pieces.push_back(floorAt(r,i,j,4,0));
        house.layout.pieces.push_back(floorAt(r,4,4,4,1));
        why=T::stairs(c,house,next,0,shape,1,2,0,false);need(why.empty(),why);
        need(std::none_of(next.layout.pieces.begin(),next.layout.pieces.end(),[](const Piece& p){return p.id=="auto_floor_1:4:4";}),"generated upper slab opens into stairwell");
        if(shape!=T::Stair::Straight)need(std::any_of(next.layout.pieces.begin(),next.layout.pieces.end(),[&](const Piece& p){return p.type=="build_stairs"&&p.storey==1&&p.angle==(shape==T::Stair::L?270.f:180.f);}),"return flight on landing storey");
        house.layout.pieces.back().id="hand_floor";const auto saved=next;
        need(!T::stairs(c,house,next,0,shape,1,2,0,false).empty()&&sameLayout(next.layout,saved.layout),"protected shaft rejection is atomic");
    }
    RoomState copySource{r,{}};copySource.layout.pieces.push_back(floorAt(r,2,6,2,0));copySource.layout.pieces[0].group="foundation";
    why=T::copy(c,copySource,next,0,3);need(why.empty(),why);const auto& a=copySource.layout.pieces.front();const auto& b=next.layout.pieces.back();
    need(b.storey==3&&b.type==a.type&&b.x==a.x&&b.y==a.y&&b.id!=a.id&&b.id.rfind("auto_floor_",0)==0&&b.group!=a.group&&!b.group.empty(),"copy footprint with independent group");
    copySource.layout.pieces.front().locked=true;need(!T::copy(c,copySource,next,0,3).empty(),"do not duplicate protected pieces");
}
