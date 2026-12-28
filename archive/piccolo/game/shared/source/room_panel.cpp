#include "room_panel.h"
#include "construction_grid.h"
#include "building_finish.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace Narusaka
{
    namespace
    {
        constexpr float rad = .01745329252f;
        template<class L> auto piece(L& layout, const std::string& id)
        {
            const auto it = std::find_if(layout.pieces.begin(), layout.pieces.end(),
                                         [&](const Piece& p) { return p.id == id; });
            return it == layout.pieces.end() ? nullptr : &*it;
        }
        int count(const Layout& layout, const std::string& type)
        {
            const auto i = layout.stock.find(type);
            return i == layout.stock.end() ? 0 : i->second;
        }
        bool descends(const Layout& l, const Piece& p, const std::string& ancestor)
        {
            auto* q = &p;
            for (size_t i = 0; q && i <= l.pieces.size(); ++i)
            {
                if (q->id == ancestor) return true;
                q = q->parent.empty() ? nullptr : piece(l, q->parent);
            }
            return false;
        }
        std::string idFor(const Layout& l, const std::string& type)
        {
            for (size_t i = 1;; ++i)
            {
                auto id = type + "_" + std::to_string(i);
                if (!piece(l, id)) return id;
            }
        }
        ImVec2 rotate(float x, float y, float a)
        {
            const float c = std::cos(a * rad), s = std::sin(a * rad);
            return {x*c-y*s, x*s+y*c};
        }
        void position(Piece& p, RoomPose target, const Piece* support, RoomPose base)
        {
            const auto local = rotate(target.x-base.x, target.y-base.y, -base.angle);
            p.parent = support ? support->id : "";
            p.x = local.x; p.y = local.y; p.angle = std::remainder(target.angle-base.angle, 360.f);
        }
        bool hit(RoomPose pose, const Furniture& f, float x, float y)
        {
            const auto v = rotate(x-pose.x, y-pose.y, -pose.angle);
            return std::abs(v.x) <= f.w/2 && std::abs(v.y) <= f.d/2;
        }
        void selector(const char* label, const std::map<std::string,std::string>& values, std::string& value)
        {
            const auto i = values.find(value);
            if (ImGui::BeginCombo(label, i == values.end() ? value.c_str() : i->second.c_str()))
            {
                for (const auto& [id, name] : values)
                {
                    ImGui::PushID(id.c_str());
                    if (ImGui::Selectable(name.c_str(), id == value)) value = id;
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
        }
    }

    void RoomPanel::reset() { *this = RoomPanel{}; }

    bool RoomPanel::commit(const RoomCatalog&, RoomState& state, RoomState next, unsigned gesture)
    {
        for (const auto& p : state.layout.pieces)
        {
            if (p.contents.empty()) continue;
            const auto* q = piece(next.layout, p.id);
            if (!q || q->type != p.type || q->contents != p.contents)
            {
                message = "请先清空家具内的物品";
                return false;
            }
        }
        history.record({state, next}, gesture);
        state = std::move(next);
        message.clear();
        return true;
    }

    void RoomPanel::transformGroup(const RoomCatalog& catalog,Layout& layout,const Piece& from,const Piece& to) const
    {
        if (!group.count(from.id)) return;
        for (auto& p : layout.pieces)
        {
            if (p.id==from.id || !group.count(p.id) || !p.parent.empty()) continue;
            const auto v=rotate(p.x-from.x,p.y-from.y,to.angle-from.angle);
            p.x=to.x+v.x; p.y=to.y+v.y;
            rotateFinish(p,int(std::lround((to.angle-from.angle)/90))&3);
            p.angle=std::remainder(p.angle+to.angle-from.angle,360.f);
            alignFurniture(p,catalog.furniture.at(p.type));
        }
    }
    void RoomPanel::historyStep(RoomState& state, bool redo)
    {
        house.cancel();
        history.step(redo, [&](const BuildingEdit& e) { e.apply(state,redo); return true; });
        group.clear();
        grabbing = false;
        armed.clear();
        message.clear();
    }

    void RoomPanel::library(const RoomCatalog& catalog, RoomState& state)
    {
        if (!ImGui::BeginTabBar("library")) return;
        if (ImGui::BeginTabItem("家具装修"))
        {
            if (state.room.plot)
            {
                const int previous=house.storey;
                RoomState next;
                if (house.selectFloor(catalog,state,next)) commit(catalog,state,std::move(next));
                if (previous!=house.storey) {selected.clear();group.clear();grabbing=false;}
            }
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##search", "搜索家具", query, sizeof query);
            ImGui::SetNextItemWidth(-1);
            ImGui::Combo("##mount", &mount, "所有类型\0落地\0桌面\0墙面与窗户\0吊顶\0地毯\0");
            if (isWindow(armed))
            {
                HousePanel::windowSize(catalog,armed);
                ImGui::TextWrapped("对准连续实墙，R 转向，单击安装窗户");
            }
            constexpr const char* mounts[]{"", "floor", "table", "wall", "ceiling", "rug"};
            for (const auto& [id,f] : catalog.furniture)
            {
                const bool window=id=="build_window";
                if ((!window && buildingPart(f)) || (mount && (window?mount!=3:f.mount!=mounts[mount])) ||
                    (f.name.find(query)==std::string::npos && id.find(query)==std::string::npos &&
                     !(window && std::strstr("窗户",query)))) continue;
                const bool active=window?isWindow(armed):armed==id;
                ImGui::PushID(id.c_str());
                if (ImGui::Selectable(window?"窗户":(f.name+"  ×"+std::to_string(count(state.layout,id))).c_str(),active))
                {
                    armed = active ? "" : id;
                    armedAngle = 0;
                    iso = false;
                }
                if (ImGui::BeginDragDropSource())
                {
                    const auto& model=window && isWindow(armed)?armed:id;
                    ImGui::SetDragDropPayload("ROOM_FURNITURE",model.c_str(),model.size()+1);
                    ImGui::TextUnformatted(f.name.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("住宅建造",nullptr,firstTab && state.room.plot?ImGuiTabItemFlags_SetSelected:0))
        {
            const int previous=house.storey;
            RoomState next;
            if (house.draw(catalog,state,next)) commit(catalog,state,std::move(next));
            if (previous!=house.storey || !piece(state.layout,selected)) {selected.clear();group.clear();grabbing=false;}
            armed.clear();
            ImGui::EndTabItem();
        }
        firstTab=false;
        if (!state.room.plot && ImGui::BeginTabItem("模板与风格"))
        {
            if (preset.empty()) preset = state.room.preset;
            if (style.empty()) style = state.room.style;
            ImGui::SetNextItemWidth(-1);
            selector("##preset", catalog.presets, preset);
            for (const auto& [id, layout] : catalog.templates)
                if (!catalog.presets.count(id) && ImGui::Selectable(id.c_str(), preset == id)) preset = id;
            ImGui::SetNextItemWidth(-1);
            selector("##style", catalog.styles, style);
            if (ImGui::Button("套用模板"))
            {
                RoomState next{state.room, catalog.generate(state.room, preset, style)};
                next.room.preset = preset;
                next.room.style = style;
                message = catalog.validate(next.room, next.layout);
                if (message.empty() && commit(catalog, state, std::move(next)))
                {
                    selected.clear(); group.clear(); armed.clear(); grabbing = false;
                }
            }
            ImGui::TextWrapped("套用模板会替换当前家具布局，可撤销。");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    void RoomPanel::viewport(const RoomCatalog& catalog, RoomState& state)
    {
        const auto at = ImGui::GetCursorScreenPos();
        const auto avail = ImGui::GetContentRegionAvail();
        const ImVec2 size{std::max(1.f, avail.x), std::max(1.f, avail.y)};
        ImGui::InvisibleButton("canvas", size);
        const bool hovered = ImGui::IsItemHovered();
        const auto& r = state.room;
        const float scale = std::min(size.x/(r.w + (iso ? r.d*.7f : 0.f)+1),
                                     size.y/(iso ? r.d*.48f+r.w*.24f+r.height+1 : r.d+1));
        const ImVec2 center{at.x+size.x/2, at.y+size.y/2};
        const auto project = [&](float x, float y, float z = 0.f) -> ImVec2 {
            const float v = y-r.d/2;
            return iso ? ImVec2{center.x+scale*(x+.7f*v), center.y+scale*(.24f*x-.48f*v-z+r.height/2)}
                       : ImVec2{center.x+scale*x, center.y-scale*v};
        };
        auto* dl = ImGui::GetWindowDrawList();
        dl->PushClipRect(at, {at.x+size.x,at.y+size.y}, true);
        dl->AddRectFilled(at, {at.x+size.x,at.y+size.y}, IM_COL32(26,30,37,255));
        const auto rect = [&](float x0, float y0, float x1, float y1, ImU32 color) {
            dl->AddQuadFilled(project(x0,y0),project(x1,y0),project(x1,y1),project(x0,y1),color);
        };
        rect(-r.w/2,0,r.w/2,r.d,IM_COL32(66,72,81,255));
        for (const auto& b : r.blocks)
            if (b.z-b.h/2<r.height)
                rect(b.x-b.w/2,b.y-b.d/2,b.x+b.w/2,b.y+b.d/2,
                     IM_COL32(b.color>>16,(b.color>>8)&255,b.color&255,b.h?210:90));
        if (showGrid)
        {
            constexpr float spacing = Room::cell;
            const ImU32 color = IM_COL32(180,190,210,35);
            for (float x = -r.w/2+spacing; x < r.w/2; x += spacing)
                dl->AddLine(project(x,0),project(x,r.d),color);
            for (float y = spacing; y < r.d; y += spacing)
                dl->AddLine(project(-r.w/2,y),project(r.w/2,y),color);
        }
        if (clearance)
        {
            const auto color = IM_COL32(255,181,80,70);
            if (r.stairs > 0) rect(r.w/2-r.shell.stairWidth,r.stairStart(),r.w/2,r.stairEnd(),color);
            if (r.stairs < 0) rect(-r.w/2,r.stairStart(),-r.w/2+r.shell.stairWidth,r.stairEnd(),color);
        }
        if (r.hasDoor()) dl->AddLine(project(r.door-r.shell.doorWidth/2,0),project(r.door+r.shell.doorWidth/2,0),IM_COL32(107,246,191,255),4.f);
        const auto mouse = ImGui::GetMousePos();
        const float x = (mouse.x-center.x)/scale, y = (center.y-mouse.y)/scale+r.d/2;
        const Piece* picked = nullptr;
        float top = -1;
        const auto render = [&](const Piece& p, const Layout& layout, ImU32 tint, bool ghost) {
            const auto& f = catalog.furniture.at(p.type);
            if (p.storey!=house.storey || f.mount=="roof") return;
            auto pose = localPose(catalog,r,layout,p);
            pose.z-=house.storey*r.height;
            std::array<ImVec2,4> bottom, roof;
            const ImVec2 offsets[]{{-f.w/2,-f.d/2},{f.w/2,-f.d/2},{f.w/2,f.d/2},{-f.w/2,f.d/2}};
            for (size_t i=0;i<4;++i)
            {
                const auto delta = rotate(offsets[i].x, offsets[i].y, pose.angle);
                bottom[i] = project(pose.x+delta.x,pose.y+delta.y,pose.z);
                roof[i] = project(pose.x+delta.x,pose.y+delta.y,pose.z+f.h);
            }
            const auto color = tint ? tint : f.windowHeight ? IM_COL32(87,194,225,255) :
                f.mount=="slab" ? IM_COL32(68,94,92,155) : f.mount == "rug" ? IM_COL32(140,114,90,255) :
                p.locked ? IM_COL32(120,108,137,255) : f.mount == "table" ? IM_COL32(196,159,96,255) : IM_COL32(88,132,159,255);
            if (iso)
            {
                const auto side = IM_COL32(60,89,108,255);
                dl->AddQuadFilled(bottom[0],bottom[1],roof[1],roof[0],side);
                dl->AddQuadFilled(bottom[1],bottom[2],roof[2],roof[1],side);
            }
            const auto& q = iso ? roof : bottom;
            dl->AddQuadFilled(q[0],q[1],q[2],q[3],color);
            if (buildingPart(f) && !f.windowHeight) return;
            const bool chosen = p.id == selected || group.count(p.id);
            const auto line = chosen ? IM_COL32_WHITE : collision && f.solid ? IM_COL32(255,125,110,255) : IM_COL32(24,35,44,255);
            for (size_t i=0;i<4;++i) dl->AddLine(q[i],q[(i+1)%4],line,chosen ? 2.f : 1.f);
            const auto label = project(pose.x,pose.y,pose.z+(iso ? f.h : 0.f));
            if (interaction && !f.action.empty() && !ghost)
                dl->AddCircleFilled({label.x,label.y-5},3.f,IM_COL32(141,239,192,255));
            if (!ghost && (chosen || f.w*scale > 54))
                dl->AddText({label.x-ImGui::CalcTextSize(f.name.c_str()).x/2,label.y},IM_COL32_WHITE,f.name.c_str());
            if (!ghost && hovered && !iso && pose.z >= top && hit(pose,f,x,y)) { picked = &p; top = pose.z; }
        };
        // Draw rugs first, and supported pieces after their supporting surfaces.
        std::vector<const Piece*> order;
        order.reserve(state.layout.pieces.size());
        for (const auto& p : state.layout.pieces) if (catalog.furniture.count(p.type)) order.push_back(&p);
        std::stable_sort(order.begin(),order.end(),[&](const Piece* a,const Piece* b) {
            const auto rank = [&](const Piece& p) {
                if (catalog.furniture.at(p.type).mount == "slab") return -200.f;
                if (catalog.furniture.at(p.type).mount == "rug") return -100.f;
                if (buildingSizes(p.type)==wallWidths) return -50.f;
                const auto pose=localPose(catalog,r,state.layout,p);
                return iso ? pose.z*2.f-pose.y : pose.z;
            };
            return rank(*a)<rank(*b);
        });
        for (const auto* p : order) render(*p,state.layout,0,false);
        if (person)
        {
            const float px=r.hasDoor()?r.door:r.stairs*(r.w/2-r.shell.stairWidth/2), py=r.plot?-.45f:r.hasDoor()?.8f:r.stairEnd()+.8f;
            const auto foot=project(px,py), head=project(px,py,1.53f);
            const auto color=IM_COL32(247,212,132,235);
            if (iso) dl->AddLine(foot,head,color,Room::playerRadius*scale);
            else dl->AddCircle(foot,Room::playerRadius*scale,color,24,2.f);
            dl->AddCircleFilled(head,.16f*scale,color);
        }
        if ((hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
        { armed.clear(); grabbing = false; }
        const char* dropping = nullptr;
        bool delivered = false;
        if (!iso && ImGui::BeginDragDropTarget())
        {
            if (const auto* payload = ImGui::AcceptDragDropPayload("ROOM_FURNITURE", ImGuiDragDropFlags_AcceptBeforeDelivery))
            {
                dropping = static_cast<const char*>(payload->Data);
                delivered = payload->IsDelivery();
            }
            ImGui::EndDragDropTarget();
        }
        const bool click = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (click && armed.empty() && !iso)
        {
            if (!picked || !picked->parent.empty() || isWindow(picked->type)) group.clear();
            else if (ImGui::GetIO().KeyShift)
            {
                if (const auto* prev=piece(state.layout,selected);prev && prev->parent.empty() && !isWindow(prev->type)) group.insert(selected);
                group.insert(picked->id);
            }
            else if (!group.count(picked->id)) group.clear();
            selected = picked ? picked->id : "";
            grabbing = picked != nullptr;
            moved = false;
            if (grabbing)
            {
                const auto pose = localPose(catalog,r,state.layout,*picked);
                grabX = pose.x-x; grabY = pose.y-y;
            }
        }
        const auto* moving = grabbing ? piece(state.layout, selected) : nullptr;
        const bool release = grabbing && ImGui::IsMouseReleased(ImGuiMouseButton_Left);
        if (grabbing && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) moved = true;
        const bool placing = !iso && (dropping || (hovered && !armed.empty()));
        // Smart snapping follows the layout under the pointer, so it is rebuilt on every gesture.
        // Cycle the ranked candidates with Q (or the middle button); the last entry is the plain cell
        // centre, i.e. snapping off. Shift passes the pointer through untouched.
        const std::string gestureType = placing ? (dropping ? std::string(dropping) : armed) : moving ? moving->type : armed;
        const bool snapping = !gestureType.empty() && (placing || (moving && moved)) &&
                               SnapEngine::applies(catalog.furniture.at(gestureType));
        if (snapping)
        {
            snap.rebuild(catalog,state,house.storey);
            if (hovered && (ImGui::IsKeyPressed(ImGuiKey_Q,true) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
                snap.next();
        }
        else snap.cancel();
        snapOff = ImGui::GetIO().KeyShift;
        if (placing || (moving && moved))
        {
            RoomState next = state;
            Piece p;
            RoomPose target{x,y,0,dropping && armed!=dropping ? 0.f : armedAngle};
            if (placing)
            {
                p.type = dropping ? dropping : armed;
                p.fromBag=isWindow(p.type);
                p.id = idFor(next.layout,p.type);
            }
            else
            {
                p = *moving;
                target = localPose(catalog,r,state.layout,p);
                target.x = x+grabX; target.y = y+grabY;
            }
            p.storey=house.storey;
            target.z=p.wallHeight;
            bool snapEdges = true;
            if (snapping)
            {
                // Rank the targets around the pointer and take the winning pose. Shift passes the
                // pointer through, the plain cell centre stays the fallback.
                // The dragged piece and its group move together; a placement has no partners yet.
                std::set<std::string> ignore;
                if (!placing) {ignore=group;ignore.insert(p.id);}
                const auto hit=snap.solve({target.x,target.y,target.z,target.angle},target.angle,
                                          catalog.furniture.at(p.type),r,!snapOff,&ignore);
                target.x=hit.x;target.y=hit.y;target.angle=hit.angle;snapEdges=!hit.snapped;
            }
            catalog.attach(state,p,target,snapEdges);
            if (placing) next.layout.pieces.push_back(p);
            else
            {
                transformGroup(catalog,next.layout,*moving,p);
                *piece(next.layout,p.id) = p;
            }
            auto error = catalog.validate(r,next.layout);
            for (const auto& q : next.layout.pieces)
                if (q.id==p.id || (!placing && group.count(q.id)))
                    render(q,next.layout,error.empty()?IM_COL32(90,230,165,185):IM_COL32(244,96,95,185),true);
            if (snapping && snap.snapped())
            {
                // Guide line along the shared edge plus the measured distance from the pointer.
                const auto& g=snap.guide();
                const auto tint=IM_COL32(247,212,132,235);
                if (g.edge) dl->AddLine(project(g.edgeA.x,g.edgeA.y),project(g.edgeB.x,g.edgeB.y),tint,2.f);
                const auto a=project(g.a.x,g.a.y),b=project(g.b.x,g.b.y);
                dl->AddLine(a,b,tint,1.5f);
                char text[32];std::snprintf(text,sizeof text,"%s %.0f cm",g.label.c_str(),g.distance*100);
                dl->AddText({(a.x+b.x)/2+6,(a.y+b.y)/2-14},tint,text);
            }
            if (!error.empty() && hovered) ImGui::SetTooltip("%s",error.c_str());
            if ((placing && (click || delivered)) || release)
            {
                if (!hovered && !delivered) message = "请在房间内放置家具";
                else if (!error.empty()) message = std::move(error);
                else if (commit(catalog,state,std::move(next))) { if (placing) group.clear(); selected = p.id; armed.clear(); }
            }
        }
        if (release || (grabbing && !ImGui::IsMouseDown(ImGuiMouseButton_Left))) grabbing = false;
        if (!placing && !(moving && moved)) snap.cancel();
        dl->PopClipRect();
    }

    void RoomPanel::properties(const RoomCatalog& catalog, RoomState& state)
    {
        ImGui::TextUnformatted("属性");
        {
            bool editable = state.room.editable;
            if (ImGui::Checkbox("玩家可布置", &editable))
            { auto next=state; next.room.editable=editable; commit(catalog,state,std::move(next)); }
        }
        const auto* current = piece(state.layout,selected);
        if (!current)
        {
            ImGui::TextWrapped("选择家具查看属性；从家具库选择或拖入家具。");
            return;
        }
        const auto& f = catalog.furniture.at(current->type);
        ImGui::TextWrapped("%s · %s",f.name.c_str(),current->id.c_str());
        ImGui::Text("%.2f × %.2f × %.2f m", f.w,f.d,f.h);
        const auto put = [&](Piece p, unsigned gesture = 0) {
            auto next = state;
            auto* original=piece(next.layout,p.id);
            if (buildingPart(f)) snapBuilding(state.room,catalog.furniture.at(p.type),p);
            else if (!buildingPart(f) && f.mount!="wall")
                alignFurniture(p,catalog.furniture.at(p.type),p.parent.empty()?nullptr:&catalog.furniture.at(piece(next.layout,p.parent)->type));
            transformGroup(catalog,next.layout,*original,p);
            *original=std::move(p);
            if (f.windowHeight && !(message=catalog.validate(next.room,next.layout)).empty()) return;
            commit(catalog,state,std::move(next),gesture);
        };
        Piece p = *current;
        if (group.size()>1 && ImGui::SmallButton("解散多选组合")) group.clear();
        if (f.windowHeight)
        {
            HousePanel::windowSize(catalog,p.type);
            if (p.type!=current->type)
            {
                p.sill=std::min(p.sill,maxSill(catalog.furniture.at(p.type)));
                put(p);return;
            }
            if (ImGui::SliderInt("窗台离地（格）",&p.sill,1,maxSill(f),"%d",ImGuiSliderFlags_AlwaysClamp))
                put(p,ImGui::GetActiveID());
        }
        else if (ImGui::BeginCombo("材质",f.name.c_str()))
        {
            auto base=p.type;
            for (const auto& [_,variants] : catalog.variants)
                for (const auto& [key,id] : variants) if (id==p.type) base=key;
            for (const auto& [id,name] : catalog.styles)
            {
                const auto it=catalog.variants.find(id);
                const auto type=it!=catalog.variants.end() && it->second.count(base)?it->second.at(base):base;
                if (catalog.furniture.count(type) && ImGui::Selectable(name.c_str(),type==p.type))
                { p.type=type; put(p); }
            }
            ImGui::EndCombo();
        }
        if (f.mount=="wall" && ImGui::DragFloat("挂高",&p.wallHeight,Room::cell,.1f,state.room.ceilingZ()-f.h))
        { p.wallHeight=state.room.hang(p.wallHeight,f.h); put(p,ImGui::GetActiveID()); }
        float coordinates[]{p.x,p.y};
        ImGui::SetNextItemWidth(-1);
        if (ImGui::DragFloat2("##position",coordinates,Room::cell,0,0,"%.2f m"))
        {
            p.x=coordinates[0];p.y=coordinates[1];
            if (f.mount=="wall") catalog.attach(state,p,{p.x,p.y,p.wallHeight,p.angle});
            put(p,ImGui::GetActiveID());
        }
        if (!buildingPart(f))
        {
            ImGui::SetNextItemWidth(-1);
            if (ImGui::DragFloat("##angle",&p.angle,1.f,0,0,"朝向 %.0f°"))
            { p.angle=std::remainder(p.angle,360.f); put(p,ImGui::GetActiveID()); }
        }
        const auto turn = [&](float degrees) { rotateFinish(p,1); p.angle=std::remainder(p.angle+degrees,360.f); put(p); };
        if (ImGui::SmallButton("旋转 90°")) turn(90.f);
        if (!buildingPart(f)) {ImGui::SameLine();if (ImGui::SmallButton("旋转 15°")) turn(15.f);}
        if (f.mount == "table" && ImGui::BeginCombo("支撑",p.parent.c_str()))
        {
            bool changed = false;
            for (const auto& q : state.layout.pieces)
            {
                if (q.storey!=p.storey || catalog.furniture.at(q.type).surface <= 0 || descends(state.layout,q,p.id)) continue;
                if (ImGui::Selectable(q.id.c_str(),p.parent == q.id))
                {
                    const auto base = localPose(catalog,state.room,state.layout,q);
                    const auto pose = localPose(catalog,state.room,state.layout,p);
                    position(p,{base.x,base.y,0,pose.angle},&q,base);
                    changed = true;
                    break;
                }
            }
            ImGui::EndCombo();
            if (changed) put(p);
        }
        if (ImGui::SmallButton("复制摆放"))
        { armed=p.type; armedAngle=localPose(catalog,state.room,state.layout,p).angle; iso=false; }
        ImGui::SameLine();
        const bool supports = std::any_of(state.layout.pieces.begin(),state.layout.pieces.end(),[&](const Piece& q) { return q.parent==p.id; });
        ImGui::BeginDisabled(supports || !p.contents.empty());
        if (ImGui::SmallButton("移除"))
        {
            auto next = state;
            next.layout.pieces.erase(std::remove_if(next.layout.pieces.begin(),next.layout.pieces.end(),
                [&](const Piece& q) { return q.id==p.id; }),next.layout.pieces.end());
            if (commit(catalog,state,std::move(next))) selected.clear();
            ImGui::EndDisabled();
            return;
        }
        ImGui::EndDisabled();
        {
            std::array<char,256> event{};
            std::strncpy(event.data(),p.event.c_str(),event.size()-1);
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##event","交互事件",event.data(),event.size()))
            { p.event=event.data(); put(p,ImGui::GetActiveID()); }
            if (ImGui::Checkbox("锁定家具",&p.locked)) put(p);
            if (ImGui::Checkbox("允许 NPC 使用",&p.npc)) put(p);
        }
        if (f.action=="switch" && ImGui::Checkbox("打开设备",&p.on)) put(p);
        if (!p.contents.empty()) ImGui::SeparatorText("收纳物品");
        for (const auto& [id,n] : p.contents)
        {
            const auto i = catalog.furniture.find(id);
            ImGui::Text("%s ×%d",(i==catalog.furniture.end()?id:i->second.name).c_str(),n);
        }
    }

    bool RoomPanel::draw(const RoomCatalog& catalog, RoomState& state)
    {
        ImGui::PushID("RoomPanel");
        history.finishUnless(ImGui::GetActiveID());
        const auto& io = ImGui::GetIO();
        const bool shortcuts = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !io.WantTextInput;
        const auto button = [](const char* label,bool enabled) {
            ImGui::BeginDisabled(!enabled);
            const bool clicked = ImGui::Button(label);
            ImGui::EndDisabled();
            return clicked;
        };
        if (button("撤销",history.canUndo()) || (shortcuts && io.KeyCtrl && !io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) historyStep(state,false);
        ImGui::SameLine();
        if (button("重做",history.canRedo()) || (shortcuts && io.KeyCtrl && io.KeyShift && ImGui::IsKeyPressed(ImGuiKey_Z))) historyStep(state,true);
        ImGui::SameLine();
        if (ImGui::Button(iso ? "返回平面编辑" : "立体预览")) { iso = !iso; grabbing = false; }
        ImGui::SameLine(); ImGui::Checkbox("网格",&showGrid);
        ImGui::SameLine(); ImGui::Checkbox("碰撞",&collision);
        ImGui::SameLine(); ImGui::Checkbox("梯段",&clearance);
        ImGui::SameLine(); ImGui::Checkbox("交互",&interaction);
        ImGui::SameLine(); ImGui::Checkbox("人物",&person);
        ImGui::SameLine(); ImGui::TextUnformatted("0.25 米/格");
        if (shortcuts && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_R))
        {
            const float turn = io.KeyShift ? 15.f : 90.f;
            if (!armed.empty()) armedAngle=std::remainder(armedAngle+(isWindow(armed)?90.f:turn),360.f);
            else if (piece(state.layout,selected))
            {
                auto next=state;
                auto* p=piece(next.layout,selected);
                const auto& f=catalog.furniture.at(p->type);
                rotateFinish(*p,1);
                p->angle=std::remainder(p->angle+(buildingPart(f)?90.f:turn),360.f);
                if (buildingPart(f)) snapBuilding(state.room,f,*p);
                if (!buildingPart(f) && f.mount!="wall")
                    alignFurniture(*p,f,p->parent.empty()?nullptr:&catalog.furniture.at(piece(next.layout,p->parent)->type));
                transformGroup(catalog,next.layout,*piece(state.layout,selected),*p);
                if (!f.windowHeight || (message=catalog.validate(next.room,next.layout)).empty())
                    commit(catalog,state,std::move(next));
            }
        }
        const auto region = ImGui::GetContentRegionAvail();
        const float h = std::max(140.f,region.y-3.6f*ImGui::GetFrameHeightWithSpacing());
        if (ImGui::BeginTable("panel",3,ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableSetupColumn("家具库",ImGuiTableColumnFlags_WidthStretch, state.room.plot?2.f:.9f);
            ImGui::TableSetupColumn("视口",ImGuiTableColumnFlags_WidthStretch, 2.5f);
            ImGui::TableSetupColumn("属性",ImGuiTableColumnFlags_WidthStretch, 1.f);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (ImGui::BeginChild("Library",{0,h})) library(catalog,state);
            ImGui::EndChild();
            ImGui::TableSetColumnIndex(1);
            if (ImGui::BeginChild("Viewport",{0,h},0,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) viewport(catalog,state);
            ImGui::EndChild();
            ImGui::TableSetColumnIndex(2);
            if (ImGui::BeginChild("Properties",{0,h})) properties(catalog,state);
            ImGui::EndChild();
            ImGui::EndTable();
        }
        const auto error = catalog.validate(state.room,state.layout);
        ImGui::TextColored(error.empty()?ImVec4(.45f,.88f,.59f,1):ImVec4(1,.49f,.42f,1),"%s",error.empty()?"布局有效":error.c_str());
        ImGui::SameLine();
        const bool apply = button("发布",error.empty());
        if (!message.empty()) ImGui::TextWrapped("%s",message.c_str());
        else if (isWindow(armed)) ImGui::TextUnformatted("沿实墙安装窗户 · 右键取消 · R 旋转");
        else if (!armed.empty()) ImGui::TextUnformatted("单击放置 · 右键取消 · R 旋转 / Shift+R 微调");
        else ImGui::TextUnformatted("拖动移动家具 · Shift 多选组合 · R 旋转 / Shift+R 微调");
        ImGui::PopID();
        return apply;
    }
}
