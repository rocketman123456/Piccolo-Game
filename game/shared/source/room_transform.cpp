#include "room_transform.h"
#include "building_topology.h"
#include "building_structure.h"
#include "building_finish.h"
#include "building_edit.h"
#include <algorithm>
#include <set>

namespace Narusaka
{
    std::string RoomTransform::select(const RoomCatalog& c,const RoomState& state,int level,int x,int y)
    {
        cancel();
        BuildingTopology map(c,state);
        const int room=map.region(level,x,y);
        if (room<0) return "请点击封闭房间内部";
        const int half=map.width()/2;
        auto inside=[&](int i,int j){return map.region(level,i,j)==room;};
        auto boundary=[&](int i,int j){
            for (int a=i-1;a<=i+1;++a) for (int b=j-1;b<=j+1;++b) if (inside(a,b)) return true;
            return false;
        };
        std::set<std::string> ids;
        const auto& pieces=state.layout.pieces;
        BuildingStructure structure(c,state.layout);
        std::map<int,Piece> clipped;
        for (const auto& w:structure.walls) if (w.level==level)
        {
            int first=w.last+1,last=w.first-1;
            bool adjacent=false;
            for (int k=w.first;k<=w.last;++k)
            {
                const int i=half+(w.vertical?w.fixed:k),j=w.vertical?k:w.fixed;
                if (!boundary(i,j)) continue;
                if (first<=last && k!=last+1) return "墙线多次穿过房间边界，请先分离墙体";
                first=std::min(first,k);last=k;
                for (int sign:{-1,1})
                {
                    const int other=map.region(level,i+(w.vertical?sign:0),j+(w.vertical?0:sign));
                    if (other>=0 && other!=room) adjacent=true;
                }
            }
            if (first>last) continue;
            shared|=adjacent || first!=w.first || last!=w.last;
            for (auto list:{&w.spans,&w.openings,&w.hangers}) for (int id:*list)
            {
                const auto& p=pieces[id];
                const float center=(w.vertical?p.y:p.x)/Room::cell;
                if (list==&w.hangers)
                {
                    if (center>=first && center<last+1) ids.insert(p.id);
                    continue;
                }
                const int n=std::lround(c.furniture.at(p.type).w/Room::cell);
                const int start=std::lround(center-n*.5f);
                const int lo=std::max(first,start),hi=std::min(last+1,start+n);
                if (lo>=hi) continue;
                if (hi-lo!=n)
                {
                    if (list!=&w.spans) return "门窗跨越了房间边界";
                    auto& q=clipped[id]=p;
                    cropFinish(q,n,lo-start,0,hi-lo,1);
                    q.type=wallWidths[hi-lo-1];
                    (w.vertical?q.y:q.x)=(lo+hi)*Room::cell/2;
                }
                ids.insert(p.id);
            }
        }
        for (int index:structure.furnishings)
        {
            const auto& p=pieces[index];int i,j;
            if (p.parent.empty() && p.storey==level && map.cell(level,p.x,p.y,i,j) && inside(i,j)) ids.insert(p.id);
        }
        bool added;
        do {
            added=false;
            for (const auto& p:pieces) if (ids.count(p.parent)) added|=ids.insert(p.id).second;
        } while (added);
        Layout selected;
        for (const auto& p:pieces) if (ids.count(p.id))
        {
            if (p.locked || !p.npc || !p.event.empty() || !p.contents.empty()) return "房间含固定、剧情物件或非空容器";
            const auto it=clipped.find(int(&p-pieces.data()));
            auto& q=selected.pieces.emplace_back(it==clipped.end()?p:it->second);q.storey=0;
            if (q.parent.empty()) {q.x-=(x-half)*Room::cell;q.y-=y*Room::cell;}
        }
        if (selected.pieces.empty()) return "没有可移动的墙体或家具";
        plan.parts=std::move(selected);copy=shared;
        return {};
    }
    std::string RoomTransform::place(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,int x,int y,int rotation,bool duplicate,const std::vector<RoomPose>& occupants) const
    {
        // Blueprint origins are grid vertices; keep the selected cell centre under the cursor.
        if (rotation==1 || rotation==2) ++x;
        if (rotation==2 || rotation==3) ++y;
        if (duplicate) return plan.paste(c,state,result,level,x,y,rotation,occupants);
        if (shared || plan.parts.pieces.empty()) return "共用墙只能复制，不能移动";
        RoomState next=state;
        std::map<std::string_view,Piece*> byId;
        for (auto& p:next.layout.pieces) byId.emplace(p.id,&p);
        for (const auto& source:plan.parts.pieces)
        {
            auto it=byId.find(source.id);
            if (it==byId.end()) return "请重新选择房间";
            auto& p=*it->second;
            if (!p.parent.empty()) continue;
            p.x=source.x;p.y=source.y;
            for (int i=0;i<rotation;++i) {const float dx=p.x;p.x=-p.y;p.y=dx;}
            p.x+=x*Room::cell-state.room.w/2;p.y+=y*Room::cell;
            rotateFinish(p,rotation);p.angle=std::remainder(p.angle+90*rotation,360.f);
        }
        auto why=checkBuildingEdit(c,state,next,occupants);
        if (why.empty()) result=std::move(next);
        return why;
    }
    bool RoomTransform::controls(const RoomCatalog& c,const RoomState&,RoomState&,int,const std::filesystem::path& dir,const std::vector<RoomPose>&)
    {
        if (ImGui::Button("重新选择")) cancel();
        ImGui::SameLine();ImGui::BeginDisabled(shared);ImGui::Checkbox("复制",&copy);ImGui::EndDisabled();
        ImGui::SameLine();if (ImGui::Button("旋转 90°")) turns=(turns+1)%4;
        ImGui::SameLine();ImGui::Text("%zu 件 · %d°",plan.parts.pieces.size(),90*turns);
        ImGui::SetNextItemWidth(90);ImGui::SliderInt("房间槽位",&slot,1,9);
        const auto file=dir/"blueprints"/("room_"+std::to_string(slot)+".json");
        ImGui::SameLine();if (ImGui::Button("保存房间")) message=c.saveBlueprint(file,plan.parts)?"已保存":"请选择房间或检查写入权限";
        ImGui::SameLine();if (ImGui::Button("读取房间"))
        {
            cancel();if (c.readBlueprint(file,plan.parts)) copy=shared=true;else message="无法读取房间";
        }
        ImGui::SameLine();if (ImGui::Button("删除房间蓝图")) {std::error_code ec;message=std::filesystem::remove(file,ec)?"已删除":"无法删除";}
        ImGui::TextWrapped("%s",message.empty()?"点选房间，再点目标格。移动墙体、门窗和家具，保留原地基。":message.c_str());
        return false;
    }
    bool RoomTransform::canvas(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,int x,int y,bool hovered,bool clicked,ImVec2 origin,float unit,const std::vector<RoomPose>& occupants)
    {
        if (!hovered) return false;
        if (plan.parts.pieces.empty()) {if (clicked) message=select(c,state,level,x,y);return false;}
        auto why=place(c,state,result,level,x,y,turns,copy,occupants);
        for (const auto& p:plan.parts.pieces) if (p.parent.empty())
        {
            float a=p.x/Room::cell-.5f,b=p.y/Room::cell-.5f;
            for (int i=0;i<turns;++i) {float old=a;a=-b;b=old;}
            ImGui::GetWindowDrawList()->AddCircleFilled({origin.x+(x+.5f+a)*unit,origin.y-(y+.5f+b)*unit},unit*.45f,why.empty()?IM_COL32(50,230,160,220):IM_COL32(250,65,65,220));
        }
        if (!why.empty()) ImGui::TextWrapped("%s",why.c_str());
        if (!clicked || !why.empty()) return false;
        cancel();return true;
    }
}
