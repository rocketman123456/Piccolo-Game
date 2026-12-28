#include "house_panel.h"
#include "building_command.h"
#include "building_edit.h"
#include "building_structure.h"
#include "building_topology.h"
#include "building_finish.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Narusaka
{
    void HousePanel::cancel()
    {
        preview.reset();structure.reset();
        drag=paste=false;confirm=candidate=0;anchorX=anchorY=-1;
        rooms.cancel();storeys.cancel();finishes.cancel();groups.cancel();view.cancel();
    }
    bool HousePanel::selectFloor(const RoomCatalog& c,const RoomState& state,RoomState& result,const std::vector<RoomPose>& occupants)
    {
        if (ImGui::Button("下楼") && storey>0) {cancel();--storey;}
        ImGui::SameLine();ImGui::Text("%d / %d 楼",storey+1,Room::maxStoreys);ImGui::SameLine();
        if (ImGui::Button("上楼") && storey+1<Room::maxStoreys) {cancel();++storey;}
        ImGui::SameLine();
        if (!ImGui::Button("铺满本层")) return false;
        result=state;
        return fillFloor(c,result,storey) && checkBuildingEdit(c,state,result,occupants).empty();
    }
    void HousePanel::windowSize(const RoomCatalog& c,std::string& type)
    {
        const auto& f=c.furniture.at(type);
        int width=std::lround(f.w/Room::cell),height=f.windowHeight;
        auto dimension=[](const char* label,int& n) {
            int index=n/2-1;
            if (ImGui::Combo(label,&index,"2 格\0" "4 格\0" "6 格\0" "8 格\0")) n=2*(index+1);
        };
        dimension("窗宽",width);dimension("窗高",height);
        if (height!=f.windowHeight || width*Room::cell!=f.w) type=windowType(width,height);
    }
    bool HousePanel::draw(const RoomCatalog& c,const RoomState& state,RoomState& result,const std::vector<RoomPose>& occupants)
    {
        const auto& r=state.room;
        if (activeRoom!=r.id || courses!=r.courses)
        {
            cancel();courses=r.courses;roomId.clear();topology.reset();activeRoom=r.id;tool=r.plot?"build_floor":"build_wall";
            if (!r.plot) storey=0;
        }
        if (r.plot)
        {
            if (selectFloor(c,state,result,occupants)) return true;
            if (ImGui::Button("单层蓝图")) confirm=1;
            ImGui::SameLine();if (ImGui::Button("双层蓝图")) confirm=2;
            ImGui::SameLine();if (ImGui::Button("清空")) confirm=3;
            if (confirm)
            {
                ImGui::TextUnformatted("替换整栋并收回家具？");
                if (ImGui::Button("确认替换"))
                {
                    result=state;
                    result.layout=confirm==3?Layout{}:residence(c,r,confirm==2);
                    result.layout.stock=state.layout.stock;
                    for (const auto& p:state.layout.pieces) if (!p.fromBag) ++result.layout.stock[p.type];
                    feedback=checkBuildingEdit(c,state,result,occupants);
                    if (feedback.empty()) {cancel();storey=0;return true;}
                }
                ImGui::SameLine();if (ImGui::Button("取消")) {confirm=0;feedback.clear();}
                if (!feedback.empty()) ImGui::TextWrapped("%s",feedback.c_str());
            }
        }
        else ImGui::Text("第 %d 层 · 保留外立面、楼板及楼梯",r.floor);
        if (ImGui::Combo("工具",&mode,"单件\0墙线\0房间\0区域铺板\0沿墙开门\0查看房间\0组合蓝图\0表面装修\0编辑墙体\0整间操作\0楼层与屋顶\0精细装修\0家具与图库\0三维建造\0")) {cancel();feedback.clear();}
        ImGui::SameLine();
        if (ImGui::Button(mode==13?"平面图":"三维")) {cancel();mode=mode==13?5:13;}
        const auto& library=directory.empty()?c.root:directory;
        if (mode==13) return view.draw(c,state,result,storey,occupants);
        if (mode==8)
        {
            if (ImGui::Combo("操作",&wallAction,"平移并缩放房间\0调整起点\0调整终点\0逆时针旋转\0拆除整墙及附属物\0沿墙移动门窗\0")) cancel();
            ImGui::TextWrapped("起点在左或下。移动墙体时，门窗和挂件随墙移动，连接墙自动伸缩。");
        }
        if (mode==9 && rooms.controls(c,state,result,storey,library,occupants)) return true;
        if (mode==10 && storeys.controls(c,state,result,storey,occupants)) return true;
        if (mode==11 && finishes.controls(c,state,result,storey,occupants)) return true;
        if (mode==12 && groups.controls(c,state,result,storey,library,occupants)) return true;
        if (mode==7)
        {
            ImGui::Combo("表面",&brush,"墙面（下或左）\0墙面（上或右）\0地板\0整间内墙\0整间地板\0");
            if (ImGui::BeginCombo("材料",material==' '?"还原":c.materials.at(material).label.c_str()))
            {
                if (ImGui::Selectable("还原",material==' ')) material=' ';
                for (const auto& [key,m]:c.materials) if (ImGui::Selectable(m.label.c_str(),material==key)) material=key;
                ImGui::EndCombo();
            }
            if (!feedback.empty()) ImGui::TextWrapped("%s",feedback.c_str());
        }
        if (mode==6)
        {
            if (ImGui::RadioButton("框选",!paste)) paste=false;
            ImGui::SameLine();if (ImGui::RadioButton("粘贴",paste)) paste=true;
            ImGui::SameLine();if (ImGui::Button("旋转 90°")) turns=(turns+1)%4;
            ImGui::SameLine();ImGui::Text("%zu 件 · %d°",blueprint.parts.pieces.size(),turns*90);
            ImGui::SetNextItemWidth(100);
            ImGui::SliderInt("槽位",&slot,1,9);
            const auto file=(directory.empty()?c.root:directory)/"blueprints"/(std::to_string(slot)+".json");
            ImGui::SameLine();if (ImGui::Button("保存组合"))
                feedback=!blueprint.parts.pieces.empty() && c.saveBlueprint(file,blueprint.parts)?"组合已保存":"组合为空或无法写入";
            ImGui::SameLine();if (ImGui::Button("读取组合"))
            {
                if (c.readBlueprint(file,blueprint.parts)) {paste=true;turns=0;feedback="已读取";}
                else feedback="无法读取组合";
            }
            ImGui::TextWrapped("%s",feedback.empty()?"框选物件中心，含桌面物品，不含楼板和屋顶":feedback.c_str());
        }
        int i=0;
        if (!mode) for (const auto* id:materials)
        {
            const auto& f=c.furniture.at(id);
            if (!r.plot && f.mount!="edge") continue;
            if (i++%3) ImGui::SameLine();
            if (ImGui::RadioButton(f.windowHeight?"窗户":f.name.c_str(),tool==id || (f.windowHeight && isWindow(tool)) || (buildingSizes(id) && buildingSizes(tool)==buildingSizes(id)))) tool=id;
        }
        if (const auto sizes=buildingSizes(tool);!mode && sizes)
        {
            int size=std::lround(c.furniture.at(tool).w/Room::cell);
            if (ImGui::SliderInt(sizes==wallWidths?"墙宽（格）":"方砖边长（格）",&size,1,4,"%d",ImGuiSliderFlags_AlwaysClamp))
                tool=sizes[size-1];
        }
        if (!mode && isWindow(tool))
        {
            windowSize(c,tool);
            const int limit=maxSill(c.furniture.at(tool));
            sill=std::min(sill,limit);
            ImGui::SliderInt("窗台离地（格）",&sill,1,limit,"%d",ImGuiSliderFlags_AlwaysClamp);
            ImGui::TextUnformatted("先砌连续实墙，沿墙嵌窗；点窗拆除");
        }
        const auto& f=c.furniture.at(tool);
        const bool rotate=f.mount=="edge" || f.mount=="stairs";
        if (!mode && f.mount=="edge" && ImGui::Button(f.windowHeight?"旋转窗户":"旋转墙段")) rotation=(rotation+1)%4;
        if (!mode && f.mount=="stairs")
        {
            if (ImGui::Button("旋转楼梯")) rotation=(rotation+1)%4;
            ImGui::SameLine();ImGui::Text("上行 %d° · 45° · 占地 8×14 格",rotation*90);
        }
        if (mode<=8) ImGui::TextUnformatted(!mode?"绿：可建或替换   红：受阻   蓝：可拆":mode==5?"指向房间查看面积和通道":
                               mode==7?"单击对应格，整间装修请点房间内部":mode==6 && paste?"单击粘贴，左下角为旋转原点":"拖动预览，松开应用，移出网格取消");
        constexpr float step=Room::cell;
        const int nx=std::lround(r.w/step),ny=std::lround(r.d/step);
        ImGui::Text("%d×%d 格 · 一格田 = 4×4 格",nx,ny);
        const bool align=(mode>=1 && mode<=4) || (!mode && f.mount=="edge");
        if (align) {ImGui::SameLine();ImGui::Checkbox("吸附",&magnet);ImGui::SameLine();ImGui::TextUnformatted("Shift 暂停 · Tab / 中键切换");}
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
            if (p.storey>storey || p.storey+1<storey || def.mount=="roof") continue;
            const auto pose=localPose(c,r,state.layout,p);
            const float angle=pose.angle*.01745329252f,cs=std::cos(angle),sn=std::sin(angle);
            auto corner=[&](float u,float v){return point(pose.x+cs*u-sn*v,pose.y+sn*u+cs*v);};
            const float a=def.w/2,b=def.d/2;
            draw->AddQuadFilled(corner(-a,b),corner(a,b),corner(a,-b),corner(-a,-b),
                p.storey!=storey?IM_COL32(130,130,140,90):isWindow(p.type)?IM_COL32(87,194,225,255):def.mount=="slab"?IM_COL32(156,124,88,230):IM_COL32(237,215,165,240));
        }
        if (mode==7 || mode==11) for (const auto& p:state.layout.pieces) if (p.storey==storey && !p.finish.empty())
        {
            const auto& def=c.furniture.at(p.type);
            const bool side=std::abs(std::remainder(p.angle,180.f))==90;
            const float w=side?def.d:def.w,d=side?def.w:def.d;
            const int width=std::lround(w/step);
            for (size_t i=0;i<p.finish.size();++i) if (p.finish[i]!=' ')
            {
                const auto rgb=c.materials.at(p.finish[i]).color;
                const float shift=i%3==2?0:i%3?step/4:-step/4;
                rect(p.x-w/2+(i/3%width+.5f)*step+(side?shift:0),p.y-d/2+(i/3/width+.5f)*step+(side?0:shift),
                     side && shift?step/2:step,!side && shift?step/2:step,IM_COL32(rgb>>16,(rgb>>8)&255,rgb&255,255));
            }
        }
        const auto line=IM_COL32(240,225,195,100);
        const auto major=IM_COL32(240,191,88,230);
        for (int k=0;k<=nx;++k) draw->AddLine(point(step*k-r.w/2,0),point(step*k-r.w/2,r.d),k%4?line:major);
        for (int j=0;j<=ny;++j) draw->AddLine(point(-r.w/2,step*j),point(r.w/2,step*j),j%4?line:major);
        const auto cursor=ImGui::GetMousePos();
        int x=std::floor((cursor.x-origin.x-11)/(step*unit)),y=std::floor((r.d-(cursor.y-origin.y-11)/unit)/step);
        const bool inside=ImGui::IsItemHovered() && x>=0 && y>=0 && x<nx && y<ny;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsMouseClicked(1)) {cancel();return false;}
        if (!inside || !magnet || ImGui::GetIO().KeyShift) {anchorX=anchorY=-1;candidate=0;}
        if (inside && (mode==5 || (align && magnet && !ImGui::GetIO().KeyShift)))
        {
            if (roomId!=r.id || !sameLayout(cached,state.layout))
            {
                cached=state.layout;roomId=r.id;cachedStorey=-1;topology.reset();preview.reset();structure.reset();
            }
            if (!topology) topology.emplace(c,state);
            if (align)
            {
                struct Target {int x,y,rank;const char* label;};
                Target targets[9];int count=0;
                auto barrier=[&](int a,int b){
                    const auto k=topology->kind(storey,a,b);
                    return k==BuildingTopology::Wall || k==BuildingTopology::Gap;
                };
                for (int radius=0;radius<=2;++radius) for (int j=-1;j<=1;++j) for (int i=-1;i<=1;++i)
                {
                    if (i*i+j*j!=radius) continue;
                    const auto k=topology->kind(storey,x+i,y+j);
                    if (k!=BuildingTopology::Wall && k!=BuildingTopology::Gap) continue;
                    // Never turn a near miss into a demolition.
                    if (!mode && radius && (!f.windowHeight || k==BuildingTopology::Gap)) continue;
                    const int a=x+i,b=y+j;
                    if (drag && (mode==1 || mode==4))
                    {
                        PlanCommand cmd{PlanCommand::Kind(mode-1),storey,startX,startY,a,b};cmd.snap();
                        if (cmd.endX!=a || cmd.endY!=b) continue;
                    }
                    const int horizontal=barrier(a-1,b)+barrier(a+1,b),vertical=barrier(a,b-1)+barrier(a,b+1);
                    const bool corner=horizontal && vertical,end=horizontal+vertical<=1;
                    const int rank=radius==0?0:radius+(corner?0:end?1:3);
                    int pos=count++;
                    while (pos && targets[pos-1].rank>rank) {targets[pos]=targets[pos-1];--pos;}
                    targets[pos]={a,b,rank,corner?"交点":end?"端点":"墙线"};
                }
                if (anchorX!=x || anchorY!=y) {anchorX=x;anchorY=y;candidate=0;}
                if (count)
                {
                    if (ImGui::IsKeyPressed(ImGuiKey_Tab) || ImGui::IsMouseClicked(2)) ++candidate;
                    const auto& target=targets[candidate%count];
                    const int a=target.x,b=target.y;
                    const auto pos=point((a+.5f)*step-r.w/2,(b+.5f)*step);
                    draw->AddCircle(pos,step*unit*.65f,IM_COL32_WHITE,12,2);
                    draw->AddLine(cursor,pos,IM_COL32_WHITE,2);
                    char tip[80];std::snprintf(tip,sizeof(tip),"%s %d/%d · %.0f 厘米",target.label,candidate%count+1,count,100*step*std::hypot(a-x,b-y));
                    draw->AddText({pos.x+10,pos.y-22},IM_COL32_WHITE,tip);
                    x=a;y=b;
                }
            }
        }
        if (mode)
        {
            if (mode>=9)
            {
                auto canvas=[&](auto& panel){return panel.canvas(c,state,result,storey,x,y,inside,inside && ImGui::IsItemClicked(),
                                                                point(-r.w/2,0),step*unit,occupants);};
                if (mode==9) return canvas(rooms);
                if (mode==10) return canvas(storeys);
                if (mode==11) return canvas(finishes);
                return canvas(groups);
            }
            if (mode==7)
            {
                if (!inside || !ImGui::IsItemClicked()) return false;
                result=state;
                feedback=paintSurface(c,result,storey,x,y,Brush(brush),material);
                if (feedback.empty()) feedback=checkBuildingEdit(c,state,result,occupants);
                return feedback.empty();
            }
            if (mode==5)
            {
                if (!inside) return false;
                const auto& map=*topology;
                const int id=map.region(storey,x,y);
                if (id<0) ImGui::TextUnformatted(map.wall(storey,x,y)?"墙体":"室外或无楼板");
                else
                {
                    for (int j=0;j<ny;++j) for (int i=0;i<nx;++i) if (map.region(storey,i,j)==id)
                        rect((i+.5f)*step-r.w/2,(j+.5f)*step,step,step,IM_COL32(80,200,185,150));
                    ImGui::Text("房间 %d · %.2f 平方米 · %d 条通道",id+1,map.area(id)*step*step,map.links(id));
                }
                return false;
            }
            if (mode==6 && paste)
            {
                if (!inside) return false;
                const auto why=blueprint.paste(c,state,result,storey,x,y,turns,occupants);
                if (!why.empty()) ImGui::TextWrapped("%s",why.c_str());
                else for (size_t i=state.layout.pieces.size();i<result.layout.pieces.size();++i)
                {
                    const auto& p=result.layout.pieces[i];
                    const auto& def=c.furniture.at(p.type);
                    const auto pos=localPose(c,r,result.layout,p);
                    const float a=pos.angle*.01745329252f,u=std::abs(std::cos(a)),v=std::abs(std::sin(a));
                    rect(pos.x,pos.y,u*def.w+v*def.d,v*def.w+u*def.d,IM_COL32(45,210,153,195));
                }
                return why.empty() && ImGui::IsItemClicked();
            }
            if (inside && ImGui::IsItemActivated())
            {
                preview.reset();structure.reset();drag=true;startX=x;startY=y;
            }
            if (!drag) return false;
            const bool released=ImGui::IsMouseReleased(0);
            if (!ImGui::IsMouseDown(0)) drag=false;
            if (!inside) return false;
            if (mode==6)
            {
                draw->AddRectFilled(point(std::min(startX,x)*step-r.w/2,(std::max(startY,y)+1)*step),
                                    point((std::max(startX,x)+1)*step-r.w/2,std::min(startY,y)*step),IM_COL32(70,160,230,100));
                if (released)
                {
                    feedback=blueprint.capture(c,state,storey,startX,startY,x,y);
                    paste=feedback.empty();turns=0;
                }
                return false;
            }
            // A stationary pointer must not rebuild or validate a whole tower every frame.
            if (roomId!=r.id || !sameLayout(cached,state.layout))
            {
                cached=state.layout;roomId=r.id;cachedStorey=-1;topology.reset();preview.reset();structure.reset();
            }
            auto evaluate=[&](int a,int b,auto compute)->const std::string& {
                if (!preview || preview->x!=a || preview->y!=b ||
                    !std::equal(occupants.begin(),occupants.end(),preview->occupants.begin(),preview->occupants.end(),
                                [](RoomPose u,RoomPose v){return u.x==v.x && u.y==v.y && u.z==v.z && u.angle==v.angle;}))
                {
                    preview.emplace();preview->x=a;preview->y=b;preview->occupants=occupants;
                    preview->error=compute(preview->result);
                }
                if (released && preview->error.empty()) result=std::move(preview->result);
                return preview->error;
            };
            if (mode==8)
            {
                if (!structure) structure.emplace(c,state.layout);
                const auto& model=*structure;
                const int index=model.wallAt(storey,startX-nx/2,startY);
                if (index<0) {ImGui::TextUnformatted("从自建墙、门或窗开始拖动");return false;}
                const auto& axis=model.walls[index];
                const auto action=BuildingStructure::Action(wallAction);
                const int along=axis.vertical?y-startY:x-startX;
                const int delta=action==BuildingStructure::Slide?(axis.vertical?x-startX:y-startY):along;
                int opening=-1;
                for (int id:axis.openings)
                {
                    const auto& p=state.layout.pieces[id];
                    if (coversCell({p.x,p.y,0,p.angle},c.furniture.at(p.type),{(startX+.5f)*step-r.w/2,(startY+.5f)*step,0,0},step)) opening=id;
                }
                const auto& why=evaluate(delta,opening,[&](RoomState& next){return model.edit(c,state,next,index,action,delta,occupants,opening);});
                const float fixed=(axis.fixed+.5f)*step;
                auto mark=[&](float u,float v){return axis.vertical?point(v,u):point(u,v);};
                draw->AddLine(mark(axis.first*step,fixed),mark((axis.last+1)*step,fixed),IM_COL32(79,173,244,195),step*unit);
                const int lo=axis.first+(action==BuildingStructure::Start?delta:0),hi=axis.last+(action==BuildingStructure::End?delta:0);
                const float target=fixed+(action==BuildingStructure::Slide?delta*step:0);
                const auto col=why.empty() && action!=BuildingStructure::Remove?IM_COL32(69,221,146,210):IM_COL32(235,69,68,210);
                auto a=mark((lo+.5f)*step,target),b=mark((hi+.5f)*step,target);
                if (action==BuildingStructure::Rotate) b={a.x+b.y-a.y,a.y-(b.x-a.x)};
                draw->AddLine(a,b,col,step*unit*.75f);
                for (auto q:{a,b}) draw->AddCircleFilled(q,4,col);
                if (action==BuildingStructure::MoveOpening && opening>=0)
                {
                    const auto& p=state.layout.pieces[opening];const auto& item=c.furniture.at(p.type);
                    rect(p.x+(axis.vertical?0:delta*step),p.y+(axis.vertical?delta*step:0),axis.vertical?step:item.w,axis.vertical?item.w:step,col);
                }
                if (why.empty()) ImGui::Text("墙长 %.2f m · 门窗 %zu · 挂件 %zu",(hi-lo+1)*step,axis.openings.size(),axis.hangers.size());
                else ImGui::TextWrapped("%s",why.c_str());
                return released && why.empty() && (delta || action==BuildingStructure::Rotate || action==BuildingStructure::Remove);
            }
            PlanCommand cmd{PlanCommand::Kind(mode-1),storey,startX,startY,x,y};cmd.snap();
            const auto& why=evaluate(cmd.endX,cmd.endY,[&](RoomState& next){return cmd.preview(c,state,next,occupants);});
            const auto lo=point(std::min(startX,cmd.endX)*step-r.w/2,(std::max(startY,cmd.endY)+1)*step);
            const auto hi=point((std::max(startX,cmd.endX)+1)*step-r.w/2,std::min(startY,cmd.endY)*step);
            const auto color=why.empty()?IM_COL32(48,200,128,190):IM_COL32(233,65,70,195);
            if (cmd.kind==PlanCommand::Enclosure) draw->AddRect(lo,hi,color,0,step*unit);
            else draw->AddRectFilled(lo,hi,color);
            if (why.empty()) ImGui::Text("%d × %d 格",1+std::abs(startX-cmd.endX),1+std::abs(startY-cmd.endY));
            else ImGui::TextWrapped("%s",why.c_str());
            return released && why.empty();
        }
        std::string hint="点击格面；再次点击同款拆除";
        // A full blueprint has thousands of parts. Validate only the pointed cell there.
        const bool onDemand=f.mount=="stairs" || f.windowHeight || !occupants.empty() || state.layout.pieces.size()>size_t(nx*ny/2);
        const bool rebuild=!onDemand && (roomId!=r.id || cachedEditable!=r.editable || cachedTool!=tool || cachedStorey!=storey ||
                           cachedRotation!=rotation || !sameLayout(cached,state.layout));
        if (rebuild)
        {
            cells.clear();
            if (roomId!=r.id || !sameLayout(cached,state.layout)) {topology.reset();cached=state.layout;roomId=r.id;}
            cachedEditable=r.editable;
            cachedTool=tool;cachedStorey=storey;cachedRotation=rotation;
        }
        size_t index=0;
        bool changed=false;
        auto existing=[&](float x,float y)->const Piece* {
            if (buildingSizes(tool) || isWindow(tool)) for (const auto& p:state.layout.pieces)
                if ((p.type==tool || (isWindow(tool) && isWindow(p.type))) && p.storey==storey && coversCell({p.x,p.y,0,p.angle},c.furniture.at(p.type),{x,y,0,0},step)) return &p;
            return nullptr;
        };
        auto apply=[&](Layout& next,float x,float y){
            if (auto hit=existing(x,y))
            {
                next.pieces.erase(next.pieces.begin()+(hit-state.layout.pieces.data()));
                return true;
            }
            Piece piece{"",tool,"",x,y,float(rotate?rotation*90:0)};
            piece.storey=storey;piece.fromBag=true;
            if (f.windowHeight) piece.sill=sill;
            snapBuilding(r,f,piece);
            auto& list=next.pieces;
            const auto old=std::find_if(list.begin(),list.end(),[&](const Piece& p){
                return p.storey==storey && std::abs(p.x-piece.x)<.001f && std::abs(p.y-piece.y)<.001f &&
                       isWindow(p.type)==isWindow(tool) && c.furniture.at(p.type).mount==f.mount;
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
            if (!remove && f.mount=="stairs") openStairwell(c,next,piece);
            return remove;
        };
        RoomState next;
        if (rebuild) next=state;
        const float targetX=(x+.5f)*step-r.w/2,targetY=(y+.5f)*step;
        auto cell=[&](float x,float y){
            const float a=step*.5f;
            const auto min=point(x-a,y+a),max=point(x+a,y-a);
            const bool hovered=inside && (f.mount=="stairs" || (x==targetX && y==targetY));
            if (onDemand && !hovered) return;
            Cell pointed;
            if (rebuild || onDemand)
            {
                if (onDemand) next=state;
                else next.layout.pieces=state.layout.pieces;
                pointed.remove=apply(next.layout,x,y);
                pointed.reason=checkBuildingEdit(c,state,next,occupants);
                if (rebuild) cells.push_back(std::move(pointed));
            }
            const auto& [remove,why]=onDemand?pointed:cells[index++];
            draw->AddRectFilled(min,max,!why.empty()?IM_COL32(193,61,66,165):remove?IM_COL32(66,135,217,175):IM_COL32(48,184,118,165));
            if (hovered)
            {
                hint=why.empty()?(remove?"拆除":"安装 "+f.name):why;
                const auto hit=existing(x,y);
                const float clickX=x,clickY=y;
                float w=f.w,d=f.d;
                if (hit)
                {
                    if (std::abs(std::remainder(hit->angle,180.f))>45) std::swap(w,d);
                    x=hit->x;y=hit->y;
                }
                else
                {
                    if (rotate && rotation%2) std::swap(w,d);
                    x=snapCenter(x+r.w/2,w)-r.w/2;y=snapCenter(y,d);
                }
                draw->AddRect(point(x-w/2,y+d/2),point(x+w/2,y-d/2),IM_COL32_WHITE,0.f,2.f);
                if (f.mount=="stairs")
                {
                    const float dx=rotation==1?-1.5f:rotation==3?1.5f:0,dy=rotation==0?1.5f:rotation==2?-1.5f:0;
                    draw->AddLine(point(x-dx,y-dy),point(x+dx,y+dy),IM_COL32_WHITE,2);
                    draw->AddTriangleFilled(point(x+dx,y+dy),point(x+.7f*dx+.15f*dy,y+.7f*dy-.15f*dx),
                                            point(x+.7f*dx-.15f*dy,y+.7f*dy+.15f*dx),IM_COL32_WHITE);
                }
                if (why.empty() && ImGui::IsMouseClicked(0)) {
                    result=state;
                    apply(result.layout,clickX,clickY);
                    changed=true;
                }
            }
        };
        if (f.mount=="stairs")
        {
            const auto mouse=ImGui::GetMousePos();
            Piece stair{"",tool,"",(mouse.x-origin.x-11)/unit-r.w/2,r.d-(mouse.y-origin.y-11)/unit,float(rotation*90)};
            stair.storey=storey;
            snapBuilding(r,f,stair);
            HouseGrid fixed(r);
            fixed.previewStairs=true;
            Layout furniture;
            for (const auto& p:state.layout.pieces)
            {
                const auto& part=c.furniture.at(p.type);
                if (buildingPart(part)) fixed.add(r,part,p);
                else furniture.pieces.push_back(p);
            }
            for (int j=0;j<ny;++j) for (int i=0;i<nx;++i)
            {
                const float x=i*step-r.w/2,y=j*step;
                const bool blocked=fixed.stairBlocked(c,r,furniture,stair,i,j);
                draw->AddRectFilled(point(x,y+step*.95f),point(x+step*.95f,y),blocked?IM_COL32(193,61,66,165):IM_COL32(48,184,118,165));
            }
            if (ImGui::IsItemHovered()) cell(stair.x,stair.y);
        }
        else for (int j=0;j<ny;++j) for (int k=0;k<nx;++k)
            cell((k+.5f)*step-r.w/2,(j+.5f)*step);
        ImGui::TextWrapped("%s",hint.c_str());
        return changed;
    }
}
