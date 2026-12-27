#include "room_panel.h"
#include "construction_grid.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>
#include <array>
#include <cmath>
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
        bool fixed(const Layout& l, const Piece& p)
        {
            return std::any_of(l.pieces.begin(), l.pieces.end(), [&](const Piece& q) {
                return q.locked && descends(l, q, p.id);
            });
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
        auto ownership(const Layout& l)
        {
            std::map<std::string, int> total = l.stock;
            for (const auto& p : l.pieces)
            {
                ++total[p.type];
                for (const auto& [type, n] : p.contents) total[type] += n;
            }
            return total;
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

    bool RoomPanel::Edit::empty() const
    {
        return before.room.editable == after.room.editable && before.room.preset == after.room.preset &&
               before.room.style == after.room.style && sameLayout(before.layout, after.layout);
    }

    void RoomPanel::reset() { *this = RoomPanel{}; }

    bool RoomPanel::commit(const RoomCatalog& catalog, RoomState& state, RoomState next, bool studio, unsigned gesture)
    {
        for (auto& p : next.layout.pieces)
            if (p.parent.empty() && (p.id==selected || group.count(p.id))) alignFurniture(p,catalog.furniture.at(p.type));
        if (!studio && !mayEdit(state, next))
        {
            message = "该操作涉及受保护的家具或库存不足";
            return false;
        }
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

    void RoomPanel::transformGroup(Layout& layout,const Piece& from,const Piece& to) const
    {
        if (!group.count(from.id)) return;
        for (auto& p : layout.pieces)
        {
            if (p.id==from.id || !group.count(p.id) || !p.parent.empty()) continue;
            const auto v=rotate(p.x-from.x,p.y-from.y,to.angle-from.angle);
            p.x=to.x+v.x; p.y=to.y+v.y;
            p.angle=std::remainder(p.angle+to.angle-from.angle,360.f);
        }
    }
    void RoomPanel::historyStep(RoomState& state, bool redo)
    {
        history.step(redo, [&](const Edit& e) { state = redo ? e.after : e.before; return true; });
        group.clear();
        grabbing = false;
        armed.clear();
        message.clear();
    }

    void RoomPanel::library(const RoomCatalog& catalog, RoomState& state, bool studio)
    {
        if (!ImGui::BeginTabBar("library")) return;
        if (ImGui::BeginTabItem("家具库"))
        {
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##search", "搜索家具", query, sizeof query);
            ImGui::SetNextItemWidth(-1);
            ImGui::Combo("##mount", &mount, "所有类型\0落地\0桌面\0墙面\0吊顶\0地毯\0");
            constexpr const char* mounts[]{"", "floor", "table", "wall", "ceiling", "rug"};
            for (const auto& [id,f] : catalog.furniture)
            {
                if ((mount && f.mount != mounts[mount]) ||
                    (f.name.find(query) == std::string::npos && id.find(query) == std::string::npos)) continue;
                const int n = count(state.layout, id);
                ImGui::PushID(id.c_str());
                ImGui::BeginDisabled(!studio && n <= 0);
                if (ImGui::Selectable((f.name+"  ×"+std::to_string(n)).c_str(), armed == id))
                {
                    armed = armed == id ? "" : id;
                    armedAngle = 0;
                    iso = false;
                }
                if (ImGui::BeginDragDropSource())
                {
                    ImGui::SetDragDropPayload("ROOM_FURNITURE", id.c_str(), id.size()+1);
                    ImGui::TextUnformatted(f.name.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("模板与风格"))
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
                if (!studio)
                {
                    auto stock = ownership(state.layout);
                    next.layout.stock.clear();
                    for (const auto& [id,n] : ownership(next.layout)) stock[id] -= n;
                    next.layout.stock = std::move(stock);
                }
                message = catalog.validate(next.room, next.layout);
                if (message.empty() && commit(catalog, state, std::move(next), studio))
                {
                    selected.clear(); group.clear(); armed.clear(); grabbing = false;
                }
            }
            ImGui::TextWrapped("套用模板会替换当前家具布局，可撤销。");
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    void RoomPanel::viewport(const RoomCatalog& catalog, RoomState& state, bool studio)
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
            constexpr float spacing=cellSize;
            const ImU32 color = IM_COL32(180,190,210,35);
            for (float x = std::ceil(-r.w/2/spacing)*spacing; x < r.w/2; x += spacing)
                dl->AddLine(project(x,0),project(x,r.d),color);
            for (float y = spacing; y < r.d; y += spacing)
                dl->AddLine(project(-r.w/2,y),project(r.w/2,y),color);
        }
        if (clearance)
        {
            const auto color = IM_COL32(255,181,80,70);
            rect(std::max(-r.w/2,r.door-1.18f),0,std::min(r.w/2,r.door+1.18f),1.35f,color);
            if (r.stairs > 0) rect(r.w/2-2.09f,0,r.w/2,r.d,color);
            if (r.stairs < 0) rect(-r.w/2,0,-r.w/2+2.09f,r.d,color);
        }
        dl->AddLine(project(r.door-1,0),project(r.door+1,0),IM_COL32(107,246,191,255),4.f);
        const auto mouse = ImGui::GetMousePos();
        const float x = (mouse.x-center.x)/scale, y = (center.y-mouse.y)/scale+r.d/2;
        const Piece* picked = nullptr;
        float top = -1;
        const auto render = [&](const Piece& p, const Layout& layout, ImU32 tint, bool ghost) {
            const auto& f = catalog.furniture.at(p.type);
            const auto pose = localPose(catalog,r,layout,p);
            std::array<ImVec2,4> bottom, roof;
            const ImVec2 offsets[]{{-f.w/2,-f.d/2},{f.w/2,-f.d/2},{f.w/2,f.d/2},{-f.w/2,f.d/2}};
            for (size_t i=0;i<4;++i)
            {
                const auto delta = rotate(offsets[i].x, offsets[i].y, pose.angle);
                bottom[i] = project(pose.x+delta.x,pose.y+delta.y,pose.z);
                roof[i] = project(pose.x+delta.x,pose.y+delta.y,pose.z+f.h);
            }
            const auto color = tint ? tint : f.mount == "rug" ? IM_COL32(140,114,90,255) :
                p.locked ? IM_COL32(120,108,137,255) : f.mount == "table" ? IM_COL32(196,159,96,255) : IM_COL32(88,132,159,255);
            if (iso)
            {
                const auto side = IM_COL32(60,89,108,255);
                dl->AddQuadFilled(bottom[0],bottom[1],roof[1],roof[0],side);
                dl->AddQuadFilled(bottom[1],bottom[2],roof[2],roof[1],side);
            }
            const auto& q = iso ? roof : bottom;
            dl->AddQuadFilled(q[0],q[1],q[2],q[3],color);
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
                if (catalog.furniture.at(p.type).mount == "rug") return -100.f;
                const auto pose=localPose(catalog,r,state.layout,p);
                return iso ? pose.z*2.f-pose.y : pose.z;
            };
            return rank(*a)<rank(*b);
        });
        for (const auto* p : order) render(*p,state.layout,0,false);
        if (person)
        {
            const auto foot=project(r.door,.8f), head=project(r.door,.8f,1.53f);
            const auto color=IM_COL32(247,212,132,235);
            if (iso) dl->AddLine(foot,head,color,.32f*scale);
            else dl->AddCircle(foot,.32f*scale,color,24,2.f);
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
            if (!picked || !picked->parent.empty()) group.clear();
            else if (ImGui::GetIO().KeyShift)
            {
                if (const auto* prev=piece(state.layout,selected);prev && prev->parent.empty()) group.insert(selected);
                group.insert(picked->id);
            }
            else if (!group.count(picked->id)) group.clear();
            selected = picked ? picked->id : "";
            grabbing = picked && (studio || !fixed(state.layout,*picked));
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
        if (placing || (moving && moved))
        {
            RoomState next = state;
            Piece p;
            RoomPose target{x,y,0,dropping ? 0.f : armedAngle};
            if (placing)
            {
                p.type = dropping ? dropping : armed;
                p.id = idFor(next.layout,p.type);
                if (!studio) --next.layout.stock[p.type];
            }
            else
            {
                p = *moving;
                target = localPose(catalog,r,state.layout,p);
                target.x = x+grabX; target.y = y+grabY;
            }
            const auto& f = catalog.furniture.at(p.type);
            const Piece* support = nullptr;
            RoomPose base{};
            if (f.mount == "table")
            {
                for (const auto& q : next.layout.pieces)
                {
                    const auto& other = catalog.furniture.at(q.type);
                    if (other.surface <= 0 || descends(next.layout,q,p.id)) continue;
                    const auto pose = localPose(catalog,r,next.layout,q);
                    if ((!support || pose.z+other.surface > base.z+catalog.furniture.at(support->type).surface) &&
                        hit(pose,other,target.x,target.y)) { support=&q; base=pose; }
                }
            }
            if (f.mount == "wall")
            {
                const auto a = rotate(1,0,target.angle);
                const float hx = (std::abs(a.x)*f.w+std::abs(a.y)*f.d)/2;
                const float hy = (std::abs(a.y)*f.w+std::abs(a.x)*f.d)/2;
                const float side = std::max(0.f,r.w/2-cellSize-hx), end = cellSize+hy;
                if (end <= r.d-end)
                {
                    if (side-std::abs(target.x) < std::min(target.y-end,r.d-end-target.y))
                    { target.x = std::copysign(side,target.x); target.y=std::clamp(target.y,end,r.d-end); }
                    else { target.x=std::clamp(target.x,-side,side); target.y=target.y<r.d/2?end:r.d-end; }
                }
            }
            position(p,target,support,base);
            if (!support) alignFurniture(p,f);
            if (placing) next.layout.pieces.push_back(p);
            else
            {
                transformGroup(next.layout,*moving,p);
                for (auto& q : next.layout.pieces)
                    if (q.parent.empty() && group.count(q.id)) alignFurniture(q,catalog.furniture.at(q.type));
                *piece(next.layout,p.id) = p;
            }
            auto error = catalog.validate(r,next.layout);
            if (error.empty() && !studio && !mayEdit(state,next)) error = "家具受保护或库存不足";
            for (const auto& q : next.layout.pieces)
                if (q.id==p.id || (!placing && group.count(q.id)))
                    render(q,next.layout,error.empty()?IM_COL32(90,230,165,185):IM_COL32(244,96,95,185),true);
            if (!error.empty() && hovered) ImGui::SetTooltip("%s",error.c_str());
            if ((placing && (click || delivered)) || release)
            {
                if (!hovered && !delivered) message = "请在房间内放置家具";
                else if (!error.empty()) message = std::move(error);
                else if (commit(catalog,state,std::move(next),studio)) { if (placing) group.clear(); selected = p.id; armed.clear(); }
            }
        }
        if (release || (grabbing && !ImGui::IsMouseDown(ImGuiMouseButton_Left))) grabbing = false;
        dl->PopClipRect();
    }

    void RoomPanel::properties(const RoomCatalog& catalog, RoomState& state, bool studio)
    {
        ImGui::TextUnformatted("属性");
        if (studio)
        {
            bool editable = state.room.editable;
            if (ImGui::Checkbox("玩家可布置", &editable))
            { auto next=state; next.room.editable=editable; commit(catalog,state,std::move(next),studio); }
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
            transformGroup(next.layout,*original,p);
            *original=std::move(p);
            commit(catalog,state,std::move(next),studio,gesture);
        };
        Piece p = *current;
        if (group.size()>1 && ImGui::SmallButton("解散多选组合")) group.clear();
        if (studio && ImGui::BeginCombo("材质",f.name.c_str()))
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
        ImGui::BeginDisabled(!studio && fixed(state.layout,p));
        float coordinates[]{p.x,p.y};
        ImGui::SetNextItemWidth(-1);
        if (ImGui::DragFloat2("##position",coordinates,p.parent.empty()?cellSize:.02f,0,0,"%.3f m"))
        { p.x=coordinates[0]; p.y=coordinates[1]; put(p,ImGui::GetActiveID()); }
        ImGui::SetNextItemWidth(-1);
        if (ImGui::DragFloat("##angle",&p.angle,1.f,0,0,"朝向 %.0f°"))
        { p.angle=std::remainder(p.angle,360.f); put(p,ImGui::GetActiveID()); }
        const auto turn = [&](float degrees) { p.angle=std::remainder(p.angle+degrees,360.f); put(p); };
        if (ImGui::SmallButton("旋转 90°")) turn(90.f);
        ImGui::SameLine();
        if (ImGui::SmallButton("旋转 15°")) turn(15.f);
        if (f.mount == "table" && ImGui::BeginCombo("支撑",p.parent.c_str()))
        {
            bool changed = false;
            for (const auto& q : state.layout.pieces)
            {
                if (catalog.furniture.at(q.type).surface <= 0 || descends(state.layout,q,p.id)) continue;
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
        ImGui::EndDisabled();
        ImGui::BeginDisabled(!studio && count(state.layout,p.type)<=0);
        if (ImGui::SmallButton("复制摆放"))
        { armed=p.type; armedAngle=localPose(catalog,state.room,state.layout,p).angle; iso=false; }
        ImGui::EndDisabled();
        ImGui::SameLine();
        const bool supports = std::any_of(state.layout.pieces.begin(),state.layout.pieces.end(),[&](const Piece& q) { return q.parent==p.id; });
        ImGui::BeginDisabled(supports || !p.contents.empty() || (!studio && (p.locked || !p.event.empty() || !p.npc)));
        if (ImGui::SmallButton(studio ? "移除" : "收回库存"))
        {
            auto next = state;
            if (!studio) ++next.layout.stock[p.type];
            next.layout.pieces.erase(std::remove_if(next.layout.pieces.begin(),next.layout.pieces.end(),
                [&](const Piece& q) { return q.id==p.id; }),next.layout.pieces.end());
            if (commit(catalog,state,std::move(next),studio)) selected.clear();
            ImGui::EndDisabled();
            return;
        }
        ImGui::EndDisabled();
        if (studio)
        {
            std::array<char,256> event{};
            std::strncpy(event.data(),p.event.c_str(),event.size()-1);
            ImGui::SetNextItemWidth(-1);
            if (ImGui::InputTextWithHint("##event","交互事件",event.data(),event.size()))
            { p.event=event.data(); put(p,ImGui::GetActiveID()); }
            if (ImGui::Checkbox("锁定家具",&p.locked)) put(p);
            if (ImGui::Checkbox("允许 NPC 使用",&p.npc)) put(p);
        }
        else if (fixed(state.layout,p)) ImGui::TextDisabled("家具或其上方物品已锁定");
        if (f.action=="switch" && ImGui::Checkbox("打开设备",&p.on)) put(p);
        if (!p.contents.empty()) ImGui::SeparatorText("收纳物品");
        for (const auto& [id,n] : p.contents)
        {
            const auto i = catalog.furniture.find(id);
            ImGui::Text("%s ×%d",(i==catalog.furniture.end()?id:i->second.name).c_str(),n);
        }
    }

    bool RoomPanel::draw(const RoomCatalog& catalog, RoomState& state, bool studio)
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
        ImGui::SameLine(); ImGui::Checkbox("通行",&clearance);
        ImGui::SameLine(); ImGui::Checkbox("交互",&interaction);
        ImGui::SameLine(); ImGui::Checkbox("人物",&person);
        ImGui::SameLine(); ImGui::TextDisabled("%.2f m",cellSize);
        if (shortcuts && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_R))
        {
            const float turn = io.KeyShift ? 15.f : 90.f;
            if (!armed.empty()) armedAngle=std::remainder(armedAngle+turn,360.f);
            else if (piece(state.layout,selected))
            {
                auto next=state;
                auto* p=piece(next.layout,selected);
                p->angle=std::remainder(p->angle+turn,360.f);
                transformGroup(next.layout,*piece(state.layout,selected),*p);
                commit(catalog,state,std::move(next),studio);
            }
        }
        const auto region = ImGui::GetContentRegionAvail();
        const float h = std::max(140.f,region.y-3.6f*ImGui::GetFrameHeightWithSpacing());
        if (ImGui::BeginTable("panel",3,ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableSetupColumn("家具库",ImGuiTableColumnFlags_WidthStretch, .9f);
            ImGui::TableSetupColumn("视口",ImGuiTableColumnFlags_WidthStretch, 2.5f);
            ImGui::TableSetupColumn("属性",ImGuiTableColumnFlags_WidthStretch, 1.f);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (ImGui::BeginChild("Library",{0,h})) library(catalog,state,studio);
            ImGui::EndChild();
            ImGui::TableSetColumnIndex(1);
            if (ImGui::BeginChild("Viewport",{0,h},0,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) viewport(catalog,state,studio);
            ImGui::EndChild();
            ImGui::TableSetColumnIndex(2);
            if (ImGui::BeginChild("Properties",{0,h})) properties(catalog,state,studio);
            ImGui::EndChild();
            ImGui::EndTable();
        }
        const auto error = catalog.validate(state.room,state.layout);
        ImGui::TextColored(error.empty()?ImVec4(.45f,.88f,.59f,1):ImVec4(1,.49f,.42f,1),"%s",error.empty()?"布局有效":error.c_str());
        ImGui::SameLine();
        const bool apply = button(studio?"发布":"确认布置",error.empty());
        if (!message.empty()) ImGui::TextWrapped("%s",message.c_str());
        else if (!armed.empty()) ImGui::TextUnformatted("单击放置 · 右键取消 · R 旋转 / Shift+R 微调");
        else ImGui::TextUnformatted("拖动移动家具 · Shift 多选组合 · R 旋转 / Shift+R 微调");
        ImGui::PopID();
        return apply;
    }
}
