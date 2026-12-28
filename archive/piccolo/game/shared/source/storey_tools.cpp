#include "storey_tools.h"
#include "building_edit.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace Narusaka {
namespace {
constexpr float step=Room::cell;
struct Rect {int x,y,u,v;}; // Half-open cell bounds.
int count(float metres){return int(std::lround(metres/step));}
Rect footprint(const Room& r,const Furniture& f,const Piece& p){
    const bool side=std::abs(std::remainder(p.angle,180.f))>45;
    const float w=side?f.d:f.w,d=side?f.w:f.d;
    const int x=count(p.x+r.w/2-w/2),y=count(p.y-d/2);
    return {x,y,x+count(w),y+count(d)};
}
bool inside(Rect b,const Room& r){return b.x>=0&&b.y>=0&&b.u<=count(r.w)&&b.v<=count(r.d);}
struct Grid {
    int w; std::vector<unsigned char> cells;
    Grid(const RoomCatalog& c,const RoomState& s,int level):w(count(s.room.w)),cells(w*count(s.room.d)){
        for(const auto& p:s.layout.pieces){
            if(p.storey!=level)continue;
            const auto& f=c.furniture.at(p.type);
            const unsigned char mask=f.mount=="slab"?1:f.mount=="roof"?2:f.mount=="stairs"?4:0;
            if(!mask)continue;
            auto b=footprint(s.room,f,p);
            for(int j=b.y;j<b.v;++j)for(int i=b.x;i<b.u;++i)cells[j*w+i]|=mask;
        }
    }
    unsigned char& at(int x,int y){return cells[y*w+x];}
};
struct Names {
    std::set<std::string> used; unsigned n=0;
    explicit Names(const Layout& l){for(const auto& p:l.pieces){used.insert(p.id);if(!p.group.empty())used.insert(p.group);}}
    std::string get(const char* prefix){std::string id;do{id=prefix+std::to_string(n++);}while(!used.insert(id).second);return id;}
};
Piece part(const Room& r,std::string id,const char* type,Rect b,int level,int angle=0){
    Piece p{std::move(id),type,"",(b.x+b.u)*step/2-r.w/2,(b.y+b.v)*step/2,float(angle)};
    p.fromBag=true;p.storey=level;return p;
}
std::string publish(const RoomCatalog& c,const RoomState& s,RoomState& next,RoomState& result,const std::vector<RoomPose>& occupants){
    auto why=checkBuildingEdit(c,s,next,occupants);if(why.empty())result=std::move(next);return why;
}
bool editable(const Piece& p){return !p.locked&&p.npc&&p.event.empty()&&p.contents.empty();}
struct Section{Rect b;int offset,heading;}; // heading -1 means paved landing
std::vector<Section> sections(const Furniture& f,StoreyTools::Stair shape,int x,int y,int turns,bool left){
    const int w=count(f.w),d=count(f.d),side=left?-1:1;
    auto rotate=[&](int i,int j){for(int n=0;n<(turns&3);++n){int a=i;i=-j;j=a;}return std::pair<int,int>{x+i,y+j};};
    std::vector<Section> out;
    auto add=[&](int i,int j,int u,int v,int level,int heading){auto a=rotate(i,j),b=rotate(u,v);out.push_back({{std::min(a.first,b.first),std::min(a.second,b.second),std::max(a.first,b.first),std::max(a.second,b.second)},level,heading<0?-1:(turns+heading)&3});};
    add(0,0,w,d,0,0);
    if(shape==StoreyTools::Stair::Straight)add(0,d,w,d+1,1,-1);
    else if(shape==StoreyTools::Stair::L){
        add(0,d,w,d+w,1,-1);
        int start=left?0:w,end=start+side*d;
        add(start,d,end,d+w,1,left?1:3);add(end,d,end+side,d+w,2,-1);
    }else{
        const int start=side*w;add(std::min(0,start),d,std::max(w,start+w),d+w,1,-1);
        add(start,0,start+w,d,1,2);add(start,-1,start+w,0,2,-1);
    }return out;
}
void pave(RoomState& s,Grid& grid,Names& ids,Rect b,int level){
    for(int j=b.y;j<b.v;++j)for(int i=b.x;i<b.u;++i){
        if(grid.at(i,j)&1)continue;
        int size=1;
        for(int k=2;k<=4&&i+k<=b.u&&j+k<=b.v;++k){bool free=true;for(int y=j;y<j+k;++y)for(int x=i;x<i+k;++x)free&=!(grid.at(x,y)&1);if(!free)break;size=k;}
        s.layout.pieces.push_back(part(s.room,ids.get("auto_floor_"),floorTiles[size-1],{i,j,i+size,j+size},level));
        for(int y=j;y<j+size;++y)for(int x=i;x<i+size;++x)grid.at(x,y)|=1;
    }
}
}
std::string StoreyTools::roof(const RoomCatalog& c,const RoomState& s,RoomState& result,int level,Roof mode,int x,int y,int u,int v,const std::vector<RoomPose>& occupants){
    if(!s.room.plot||level<0||level>=Room::maxStoreys)return "请选择宅基地楼层";
    Rect b=mode==Roof::Auto?Rect{0,0,count(s.room.w),count(s.room.d)}:Rect{std::min(x,u),std::min(y,v),std::max(x,u)+1,std::max(y,v)+1};
    if(!inside(b,s.room))return "屋顶超出用地";
    RoomState next=s;auto& ps=next.layout.pieces;const auto old=ps.size();
    if(mode==Roof::Erase){
        for(auto it=ps.begin();it!=ps.end();){const auto& f=c.furniture.at(it->type);
            if(it->storey==level&&f.mount=="roof"){auto box=footprint(s.room,f,*it);if(box.x>=b.x&&box.u<=b.u&&box.y>=b.y&&box.v<=b.v){if(!editable(*it))return "不能拆除受保护的屋顶";it=ps.erase(it);continue;}}
            ++it;
        }
    }else{
        Grid here(c,s,level),up(c,s,level+1);Names ids(s.layout);
        for(int j=b.y;j<b.v;++j)for(int i=b.x;i<b.u;++i){const auto h=here.at(i,j);if(h&2)continue;
            if(mode==Roof::Auto&&(!(h&1)||(h&4)||(up.at(i,j)&1)))continue;
            ps.push_back(part(s.room,ids.get("roof_"),"build_roof",{i,j,i+1,j+1},level));}
    }
    if(ps.size()==old)return "没有需要更改的屋顶";
    return publish(c,s,next,result,occupants);
}
std::string StoreyTools::stairs(const RoomCatalog& c,const RoomState& s,RoomState& result,int level,Stair shape,int x,int y,int rotation,bool left,const std::vector<RoomPose>& occupants){
    if(!s.room.plot||level<0||level+(shape==Stair::Straight?1:2)>=Room::maxStoreys)return "楼梯超出楼层范围";
    auto parts=sections(c.furniture.at("build_stairs"),shape,x,y,rotation,left);
    for(auto& p:parts)if(!inside(p.b,s.room))return "梯段或平台超出用地";
    RoomState next=s;Names ids(s.layout);
    for(const auto& p:parts){int n=level+p.offset;
        if(p.offset){Grid grid(c,next,n);pave(next,grid,ids,p.b,n);}
        if(p.heading>=0){auto flight=part(s.room,ids.get("stair_"),"build_stairs",p.b,n,p.heading*90);next.layout.pieces.push_back(flight);openStairwell(c,next.layout,flight);}
    }return publish(c,s,next,result,occupants);
}
std::string StoreyTools::copy(const RoomCatalog& c,const RoomState& s,RoomState& result,int from,int to,const std::vector<RoomPose>& occupants){
    if(!s.room.plot||from==to||std::min(from,to)<0||std::max(from,to)>=Room::maxStoreys)return "请选择不同的有效楼层";
    Names names(s.layout);std::map<std::string,std::string> ids,groups;
    for(const auto& p:s.layout.pieces)if(p.storey==from){if(!editable(p))return "源层包含受保护或有库存的物件";
        ids.emplace(p.id,names.get(p.id.rfind("auto_floor_",0)==0?"auto_floor_":"copy_"));if(!p.group.empty()&&!groups.count(p.group))groups.emplace(p.group,names.get("group_"));}
    if(ids.empty())return "源层为空";
    RoomState next=s;Grid base(c,s,from);
    if(to==from+1){auto& ps=next.layout.pieces;ps.erase(std::remove_if(ps.begin(),ps.end(),[&](const Piece& p){if(p.storey!=from||c.furniture.at(p.type).mount!="roof")return false;auto b=footprint(s.room,c.furniture.at(p.type),p);return bool(base.at(b.x,b.y)&1);}),ps.end());}
    std::vector<Piece> flights;
    for(const auto& p:s.layout.pieces){if(p.type=="build_stairs"&&p.storey==to-1)flights.push_back(p);if(p.storey!=from)continue;
        auto q=p;q.id=ids.at(p.id);q.storey=to;q.fromBag=true;if(!q.group.empty())q.group=groups.at(q.group);
        if(!p.parent.empty()){if(!ids.count(p.parent))return "不能跨层复制支撑关系";q.parent=ids.at(p.parent);}
        if(q.type=="build_stairs")flights.push_back(q);next.layout.pieces.push_back(std::move(q));}
    for(const auto& p:flights)openStairwell(c,next.layout,p);
    return publish(c,s,next,result,occupants);
}
bool StoreyTools::controls(const RoomCatalog& c,const RoomState& s,RoomState& result,int level,const std::vector<RoomPose>& occupants){
    ImGui::Checkbox("上层轮廓",&above);ImGui::SameLine();ImGui::Checkbox("下层轮廓",&below);
    if(ImGui::Combo("楼层操作",&mode,"自动屋顶\0绘制屋顶\0拆除屋顶\0直跑楼梯\0L 型楼梯（跨两层）\0U 型楼梯（跨两层）\0复制整层\0"))cancel();
    if(mode==0&&ImGui::Button("为本层外露楼板加盖")){feedback=roof(c,s,result,level,Roof::Auto,0,0,0,0,occupants);return feedback.empty();}
    if(mode==1||mode==2)ImGui::TextUnformatted(anchor<0?"选择矩形的第一个角":"选择矩形的另一角");
    if(mode>=3&&mode<=5){if(ImGui::Button("转向 90°"))rotation=(rotation+1)%4;ImGui::SameLine();ImGui::Text("%d°",90*rotation);if(mode!=3)ImGui::Checkbox("向左折返",&left);}
    if(mode==6){ImGui::SliderInt("目标层（地面为 0）",&destination,0,Room::maxStoreys-1);if(ImGui::Button("复制本层到目标层")){feedback=copy(c,s,result,level,destination,occupants);return feedback.empty();}}
    if(!feedback.empty())ImGui::TextWrapped("%s",feedback.c_str());return false;
}
bool StoreyTools::canvas(const RoomCatalog& c,const RoomState& s,RoomState& result,int level,int x,int y,bool hovered,bool clicked,ImVec2 origin,float unit,const std::vector<RoomPose>& occupants){
    auto* draw=ImGui::GetWindowDrawList();auto point=[&](float i,float j){return ImVec2(origin.x+i*unit,origin.y-j*unit);};
    for(const auto& p:s.layout.pieces){const auto& f=c.furniture.at(p.type);bool roof=p.storey==level&&f.mount=="roof";
        if(!roof&&!(above&&p.storey==level+1)&&!(below&&p.storey==level-1))continue;
        auto pose=localPose(c,s.room,s.layout,p);const float a=pose.angle*.01745329252f,co=std::cos(a),si=std::sin(a);
        ImVec2 corners[4];for(int k=0;k<4;++k){float u=k==1||k==2?f.w/2:-f.w/2,v=k>=2?f.d/2:-f.d/2;corners[k]=point((pose.x+s.room.w/2+co*u-si*v)/step,(pose.y+si*u+co*v)/step);}
        draw->AddQuad(corners[0],corners[1],corners[2],corners[3],roof?IM_COL32(200,130,80,150):p.storey>level?IM_COL32(85,165,245,120):IM_COL32(190,140,210,120));}
    if(!hovered||!s.room.plot)return false;
    auto rect=[&](Rect b,ImU32 color){draw->AddRectFilled(point(b.x,b.v),point(b.u,b.y),color);};
    if(mode==1||mode==2){int a=anchor<0?x:anchor,b=anchor<0?y:anchorY;rect({std::min(a,x),std::min(b,y),std::max(a,x)+1,std::max(b,y)+1},mode==1?IM_COL32(60,200,130,110):IM_COL32(240,100,90,110));
        if(clicked){if(anchor<0){anchor=x;anchorY=y;}else{anchor=-1;feedback=roof(c,s,result,level,mode==1?Roof::Draw:Roof::Erase,a,b,x,y,occupants);return feedback.empty();}}}
    if(mode>=3&&mode<=5){auto shape=static_cast<Stair>(mode-3);for(auto& p:sections(c.furniture.at("build_stairs"),shape,x,y,rotation,left))rect(p.b,inside(p.b,s.room)?(p.heading<0?IM_COL32(240,190,70,120):IM_COL32(50,180,210,120)):IM_COL32(240,80,80,120));
        if(clicked){feedback=stairs(c,s,result,level,shape,x,y,rotation,left,occupants);return feedback.empty();}}
    return false;
}
}
