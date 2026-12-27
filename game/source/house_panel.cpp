#include "house_panel.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    bool HousePanel::draw(const RoomCatalog& c,const RoomState& state,RoomState& result)
    {
        const auto& r=state.room;
        if (tool.empty()) tool=r.plot?"build_floor":"build_wall";
        if (r.plot)
        {
            ImGui::RadioButton("一楼",&storey,0);ImGui::SameLine();ImGui::RadioButton("二楼",&storey,1);
            if (ImGui::Button("单层蓝图")) confirm=1;
            ImGui::SameLine();if (ImGui::Button("双层蓝图")) confirm=2;
            ImGui::SameLine();if (ImGui::Button("清空")) confirm=3;
            if (confirm)
            {
                ImGui::TextUnformatted("替换整栋并收回家具？");
                if (ImGui::Button("确认替换"))
                {
                    result=state;
                    result.layout=confirm==3?Layout{}:housePlan(r,confirm==2);
                    result.layout.stock=state.layout.stock;
                    for (const auto& p:state.layout.pieces) if (!p.fromBag) ++result.layout.stock[p.type];
                    confirm=0;storey=0;return true;
                }
                ImGui::SameLine();if (ImGui::Button("取消")) confirm=0;
            }
        }
        else ImGui::Text("第 %d 层 · 保留外立面、楼板及楼梯",r.floor);
        int i=0;
        for (const auto* id:{"build_wall","build_window","build_door","build_floor","build_roof","build_stairs"})
        {
            const auto& f=c.furniture.at(id);
            if (!r.plot && f.mount!="edge") continue;
            if (i++%3) ImGui::SameLine();
            if (ImGui::RadioButton(f.name.c_str(),tool==id)) tool=id;
        }
        const auto& f=c.furniture.at(tool);
        const bool edges=f.mount=="edge";
        if (f.mount=="stairs")
        {
            if (ImGui::Button("旋转楼梯")) rotation=(rotation+1)%4;
            ImGui::SameLine();ImGui::Text("上行 %d° · 梯井 8×24 格，两端各 8×8 格",rotation*90);
        }
        ImGui::TextUnformatted("绿：可建或替换   红：受阻   蓝：可拆");
        constexpr float step=Room::cell;
        const int nx=std::lround(r.w/step),ny=std::lround(r.d/step);
        ImGui::Text("%d×%d 格 · 一格田 = 4×4 格",nx,ny);
        const auto origin=ImGui::GetCursorScreenPos();
        const float unit=std::min((ImGui::GetContentRegionAvail().x-22)/r.w,330/r.d);
        auto point=[&](float x,float y){return ImVec2(origin.x+11+(x+r.w/2)*unit,origin.y+11+(r.d-y)*unit);};
        ImGui::InvisibleButton("##plan",{r.w*unit+22,r.d*unit+22});
        auto* draw=ImGui::GetWindowDrawList();
        auto rect=[&](float x,float y,float w,float d,ImU32 color){draw->AddRectFilled(point(x-w/2,y+d/2),point(x+w/2,y-d/2),color);};
        for (const auto& m:r.modules) if (m.kind!="roof")
            rect(m.x,m.y,m.w,m.d,m.kind=="slab"?IM_COL32(75,70,60,255):m.kind=="window"?IM_COL32(100,188,220,255):IM_COL32(190,160,100,140));
        for (const auto& p:state.layout.pieces)
        {
            const auto& def=c.furniture.at(p.type);
            if (p.storey>storey || def.mount=="roof") continue;
            const auto pose=localPose(c,r,state.layout,p);
            const float angle=pose.angle*.01745329252f,cs=std::cos(angle),sn=std::sin(angle);
            auto corner=[&](float u,float v){return point(pose.x+cs*u-sn*v,pose.y+sn*u+cs*v);};
            const float a=def.w/2,b=def.d/2;
            draw->AddQuadFilled(corner(-a,b),corner(a,b),corner(a,-b),corner(-a,-b),
                p.storey!=storey?IM_COL32(130,130,140,90):def.mount=="slab"?IM_COL32(156,124,88,230):IM_COL32(237,215,165,240));
        }
        const auto line=IM_COL32(240,225,195,100);
        const auto major=IM_COL32(240,191,88,230);
        for (int k=0;k<=nx;++k) draw->AddLine(point(step*k-r.w/2,0),point(step*k-r.w/2,r.d),k%4?line:major);
        for (int j=0;j<=ny;++j) draw->AddLine(point(-r.w/2,step*j),point(r.w/2,step*j),j%4?line:major);
        std::string hint=edges?"点击墙边；再次点击同款拆除":"点击格面；再次点击同款拆除";
        // A full blueprint has thousands of parts. Validate only the pointed cell there.
        const bool onDemand=state.layout.pieces.size()>size_t(nx*ny/2);
        const bool rebuild=!onDemand && (roomId!=r.id || cachedEditable!=r.editable || cachedTool!=tool || cachedStorey!=storey ||
                           cachedRotation!=rotation || !sameLayout(cached,state.layout));
        if (rebuild)
        {
            cells.clear();cached=state.layout;roomId=r.id;cachedEditable=r.editable;
            cachedTool=tool;cachedStorey=storey;cachedRotation=rotation;
        }
        size_t index=0;
        bool changed=false;
        auto apply=[&](Layout& next,float x,float y,bool side){
            Piece piece{"",tool,"",x,y,float(edges?(side?90:0):f.mount=="stairs"?rotation*90:0)};
            piece.storey=storey;piece.fromBag=true;
            snapBuilding(r,f,piece);
            auto& list=next.pieces;
            const auto old=std::find_if(list.begin(),list.end(),[&](const Piece& p){
                return p.storey==storey && std::abs(p.x-piece.x)<.001f && std::abs(p.y-piece.y)<.001f &&
                       c.furniture.at(p.type).mount==f.mount && (!edges || std::remainder(p.angle-piece.angle,180.f)==0);
            });
            const bool remove=old!=list.end() && old->type==tool;
            if (remove) list.erase(old);
            else if (old!=list.end()) {piece.id=old->id;*old=piece;}
            else
            {
                int n=int(list.size());
                do piece.id="house_"+std::to_string(n++);while(std::any_of(list.begin(),list.end(),[&](const Piece& p){return p.id==piece.id;}));
                list.push_back(piece);
            }
            return remove;
        };
        RoomState next;
        if (rebuild) next=state;
        constexpr float handleOffset=step*.34f;
        auto cell=[&](float x,float y,bool side){
            const float a=step*(edges?.145f:.46f),b=step*(edges?(f.w>step?.18f:.35f):.46f);
            const auto min=point(x-(side?a:b),y+(side?b:a)),max=point(x+(side?a:b),y-(side?b:a));
            const bool hovered=ImGui::IsItemHovered() && ImGui::IsMouseHoveringRect(min,max);
            if (onDemand && !hovered) return;
            Cell pointed;
            if (rebuild || onDemand)
            {
                if (onDemand) next=state;
                else next.layout.pieces=state.layout.pieces;
                pointed.remove=apply(next.layout,x,y,side);
                pointed.reason=c.validate(r,next.layout);
                if (pointed.reason.empty() && r.editable && !mayEdit(state,next)) pointed.reason="固定物件不可替换";
                if (rebuild) cells.push_back(std::move(pointed));
            }
            const auto& [remove,why]=onDemand?pointed:cells[index++];
            draw->AddRectFilled(min,max,!why.empty()?IM_COL32(193,61,66,165):remove?IM_COL32(66,135,217,175):IM_COL32(48,184,118,165));
            if (hovered)
            {
                hint=why.empty()?(remove?"拆除":"安装 "+f.name):why;
                if (edges && f.w>step) (side?y:x)-=handleOffset;
                float w=side?f.d:f.w,d=side?f.w:f.d;
                if (!edges && rotation%2) std::swap(w,d);
                draw->AddRect(point(x-w/2,y+d/2),point(x+w/2,y-d/2),IM_COL32_WHITE,0.f,2.f);
                if (f.mount=="stairs")
                {
                    const float dx=rotation==1?-2:rotation==3?2:0,dy=rotation==0?2:rotation==2?-2:0;
                    draw->AddLine(point(x-dx,y-dy),point(x+dx,y+dy),IM_COL32_WHITE,2);
                    draw->AddTriangleFilled(point(x+dx,y+dy),point(x+.7f*dx+.15f*dy,y+.7f*dy-.15f*dx),
                                            point(x+.7f*dx-.15f*dy,y+.7f*dy+.15f*dx),IM_COL32_WHITE);
                }
                if (why.empty() && ImGui::IsMouseClicked(0)) {result=state;apply(result.layout,x,y,side);changed=true;}
            }
        };
        for (int j=0;j<=ny;++j) for (int k=0;k<=nx;++k)
        {
            float x=step*k-r.w/2,y=step*j;
            if (edges && f.w>step)
            {
                // Both orientations share a grid vertex. Offset their hit targets along the edge.
                if (j<ny) cell(x,y+handleOffset,true);
                if (k<nx) cell(x+handleOffset,y,false);
            }
            else if (edges)
            {
                if (j<ny) cell(x,y+step/2,true);
                if (k<nx) cell(x+step/2,y,false);
            }
            else if (k<nx && j<ny) cell(x+(f.w==step?step/2:0),y+(f.mount=="stairs"?0:step/2),false);
        }
        ImGui::TextWrapped("%s",hint.c_str());
        return changed;
    }
}
