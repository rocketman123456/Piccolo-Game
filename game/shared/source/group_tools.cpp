#include "group_tools.h"
#include "building_edit.h"
#include "building_finish.h"
#include <algorithm>
#include <cctype>
#include <cmath>

namespace Narusaka
{
    namespace
    {
        constexpr float rad=.01745329252f;
        namespace fs=std::filesystem;
        bool blank(const char* s) {return !s || !*s;}
        bool contains(const std::string& text,const std::string& needle)
        {
            return std::search(text.begin(),text.end(),needle.begin(),needle.end(),
                               [](unsigned char a,unsigned char b){return std::tolower(a)==std::tolower(b);})!=text.end();
        }
        const Piece* find(const Layout& l,const std::string& id)
        {
            for (const auto& p:l.pieces) if (p.id==id) return &p;
            return nullptr;
        }
        const Piece* root(const Layout& l,const Piece& p)
        {
            const Piece* node=&p;
            for (size_t n=0;n<l.pieces.size() && !node->parent.empty();++n)
            {
                node=find(l,node->parent);
                if (!node) return &p;
            }
            return node;
        }
        std::set<std::string> resolve(const RoomState& s,const std::vector<std::string>& sel,int level)
        {
            std::set<std::string> ids,groups;
            for (const auto& key:sel) if (const auto* p=find(s.layout,key);p && p->storey==level && p->parent.empty())
            {ids.insert(key);if (!p->group.empty()) groups.insert(p->group);}
            for (const auto& p:s.layout.pieces) if (p.storey==level && p.parent.empty() && groups.count(p.group)) ids.insert(p.id);
            return ids;
        }
        std::vector<const Piece*> rootsOf(const RoomState& s,const std::set<std::string>& ids)
        {
            std::vector<const Piece*> out;
            for (const auto& p:s.layout.pieces) if (ids.count(p.id) && p.parent.empty()) out.push_back(&p);
            return out;
        }
        std::vector<std::string> list(const std::set<std::string>& ids) {return {ids.begin(),ids.end()};}
        void rotateAbout(Piece& q,float cx,float cy)
        {
            const float dx=q.x-cx,dy=q.y-cy;
            q.x=cx-dy;q.y=cy+dx;
            q.angle=std::remainder(q.angle+90.f,360.f);
            rotateFinish(q,1);
        }
    }
    std::string GroupTools::regroup(const RoomCatalog& c,const RoomState& s,RoomState& result,const std::set<std::string>& ids,const std::string& group,const std::vector<RoomPose>& occupants)
    {
        if (ids.empty()) return "请先多选物件";
        RoomState next=s;
        for (auto& p:next.layout.pieces)
        {
            if (ids.count(p.id)) p.group=group;
            else if (!group.empty() && p.group==group) return "组合名称已存在";
        }
        auto error=checkBuildingEdit(c,s,next,occupants);
        if (error.empty()) result=std::move(next);
        return error;
    }
    std::string GroupTools::transform(const RoomCatalog& c,const RoomState& s,RoomState& result,const std::set<std::string>& ids,int dx,int dy,int turns,const std::vector<RoomPose>& occupants)
    {
        if (ids.empty()) return "请先多选物件";
        float cx=0,cy=0;
        if (turns)
        {
            for (const auto& p:s.layout.pieces) if (ids.count(p.id)) {cx+=p.x;cy+=p.y;}
            cx/=float(ids.size());cy/=float(ids.size());
        }
        RoomState next=s;
        for (auto& p:next.layout.pieces) if (p.parent.empty() && ids.count(p.id))
        {
            for (int i=0;i<(turns%4+4)%4;++i) rotateAbout(p,cx,cy);
            p.x+=dx*Room::cell;p.y+=dy*Room::cell;
        }
        auto error=checkBuildingEdit(c,s,next,occupants);
        if (error.empty()) result=std::move(next);
        return error;
    }
    static std::string prepareArray(const RoomCatalog& c,BuildingBlueprint& array,const BuildingBlueprint& bp,int& x,int& y,int cols,int rows,int gapX,int gapY)
    {
        if (bp.parts.pieces.empty() || cols<1 || rows<1 || cols>8 || rows>8) return "阵列尺寸无效";
        float left=1e9f,bottom=1e9f,right=-1e9f,top=-1e9f;
        for (const auto& p:bp.parts.pieces) if (p.parent.empty())
        {
            const auto it=c.furniture.find(p.type);if (it==c.furniture.end()) return "未知家具";
            const auto& f=it->second;
            float cs=std::abs(std::cos(p.angle*rad)),sn=std::abs(std::sin(p.angle*rad));
            float w=(cs*f.w+sn*f.d)/2,d=(cs*f.d+sn*f.w)/2,px=bp.mirror?-p.x:p.x;
            left=std::min(left,px-w);right=std::max(right,px+w);bottom=std::min(bottom,p.y-d);top=std::max(top,p.y+d);
        }
        if (right<left) return "蓝图缺少支撑物";
        const int sx=int(std::ceil((right-left)/Room::cell-.0001f))+gapX,sy=int(std::ceil((top-bottom)/Room::cell-.0001f))+gapY;
        x-=int(std::floor(left/Room::cell+.0001f));y-=int(std::floor(bottom/Room::cell+.0001f));
        array.mirror=bp.mirror;
        array.parts.pieces.reserve(bp.parts.pieces.size()*cols*rows);
        for (int i=0;i<cols;++i) for (int j=0;j<rows;++j)
        {
            const auto prefix=std::to_string(i*rows+j)+":";
            for (auto p:bp.parts.pieces)
            {
                p.id=prefix+p.id;
                if (p.parent.empty()) {p.x+=(bp.mirror?-1:1)*i*sx*Room::cell;p.y+=j*sy*Room::cell;}
                else p.parent=prefix+p.parent;
                if (!p.group.empty()) p.group=prefix+p.group;
                array.parts.pieces.emplace_back(std::move(p));
            }
        }
        return {};
    }
    std::string GroupTools::placeCopies(const RoomCatalog& c,const RoomState& s,RoomState& result,const BuildingBlueprint& bp,int level,int x,int y,int cols,int rows,int gapX,int gapY,const std::vector<RoomPose>& occupants)
    {
        BuildingBlueprint array;
        auto error=prepareArray(c,array,bp,x,y,cols,rows,gapX,gapY);
        return error.empty()?array.paste(c,s,result,level,x,y,0,occupants):error;
    }
    std::vector<std::string> GroupTools::hitRoots(const RoomCatalog& c,const RoomState& s,int level,float px,float py) const
    {
        std::vector<std::string> out;
        for (const auto& p:s.layout.pieces)
        {
            if (p.storey!=level || !p.parent.empty()) continue;
            const auto& f=c.furniture.at(p.type);
            if (buildingPart(f)) continue;
            const float a=p.angle*rad,cs=std::cos(a),sn=std::sin(a),dx=px-p.x,dy=py-p.y;
            if (std::abs(dx*cs+dy*sn)>f.w/2+.05f || std::abs(dy*cs-dx*sn)>f.d/2+.05f) continue;
            out.push_back(p.id);
        }
        return out;
    }
    std::vector<std::string> GroupTools::boxRoots(const RoomCatalog& c,const RoomState& s,int level,int x0,int y0,int x1,int y1) const
    {
        const float l=std::min(x0,x1)*Room::cell-s.room.w/2,r=(std::max(x0,x1)+1)*Room::cell-s.room.w/2;
        const float b=std::min(y0,y1)*Room::cell,t=(std::max(y0,y1)+1)*Room::cell;
        std::vector<std::string> out;
        for (const auto& p:s.layout.pieces)
        {
            if (p.storey!=level || !p.parent.empty() || p.x<l || p.x>=r || p.y<b || p.y>=t) continue;
            const auto& f=c.furniture.at(p.type);
            if (buildingPart(f)) continue;
            out.push_back(p.id);
        }
        return out;
    }

    bool GroupTools::controls(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,const std::filesystem::path& directory,
                              const std::vector<RoomPose>& occupants)
    {
        if (ImGui::Combo("操作",&op,"多选\0成组\0解组\0整体移动旋转\0阵列\0镜像\0蓝图库\0")) {feedback.clear();drag=false;}
        const auto ids=resolve(state,selected,level);
        const auto roots=rootsOf(state,ids);
        if (!feedback.empty()) ImGui::TextWrapped("%s",feedback.c_str());
        if (op==Select)
        {
            ImGui::TextUnformatted("单击选中物件或组合，Shift 加选，拖动框选。");
            ImGui::SameLine();
            if (ImGui::SmallButton("全不选")) selected.clear();
            return false;
        }
        ImGui::Text("已选 %zu 件",roots.size());
        if (op==Group)
        {
            ImGui::SetNextItemWidth(160);
            ImGui::InputText("组合名称",name,sizeof(name));
            ImGui::SameLine();
            if (ImGui::Button("成组"))
            {
                if (roots.empty()) feedback="请先多选物件";
                else if (blank(name)) feedback="请输入组合名称";
                else
                {
                    feedback=regroup(c,state,result,ids,name,occupants);
                    if (feedback.empty()) {selected=list(ids);return true;}
                }
            }
            return false;
        }
        if (op==Ungroup)
        {
            if (ImGui::Button("解组选中"))
            {
                std::set<std::string> hit;
                for (auto* r:roots) if (!r->group.empty()) hit.insert(r->group);
                if (hit.empty()) feedback="选中内容不含组合";
                else
                {
                    feedback=regroup(c,state,result,ids,"",occupants);
                    if (feedback.empty()) {selected=list(ids);return true;}
                }
            }
            return false;
        }
        if (op==Move)
        {
            ImGui::TextUnformatted("在图上拖动平移；旋转以选中中心为轴。");
            const bool left=ImGui::Button("左转 90°");
            ImGui::SameLine();
            const bool right=ImGui::Button("右转 90°");
            if (left || right)
            {
                if (ids.empty()) feedback="请先多选物件";
                else
                {
                    feedback=transform(c,state,result,ids,0,0,left?1:-1,occupants);
                    if (feedback.empty()) return true;
                }
            }
            return false;
        }
        if (op==Array)
        {
            ImGui::SliderInt("列数",&count[0],1,8);
            ImGui::SliderInt("行数",&count[1],1,8);
            ImGui::SliderInt("列距（格）",&gap[0],1,12);
            ImGui::SliderInt("行距（格）",&gap[1],1,12);
            ImGui::TextUnformatted("悬停预览，单击放置阵列左下角。");
            return false;
        }
        if (op==Mirror)
        {
            ImGui::TextUnformatted("左右镜像选中内容，单击图面放置副本。");
            return false;
        }
        // 蓝图库
        if (libraryDir!=directory/"blueprints") {libraryDir=directory/"blueprints";library=blueprintLibrary(c,libraryDir);picked.clear();pasteFile.clear();pasteParts={};}
        ImGui::SetNextItemWidth(200);
        if (ImGui::InputText("搜索",search,sizeof(search))) feedback.clear();
        ImGui::SetNextItemWidth(120);
        ImGui::InputText("新蓝图分类",category,sizeof(category));
        std::set<std::string> cats;
        for (const auto& k:library) if (!k.category.empty()) cats.insert(k.category);
        ImGui::SetNextItemWidth(120);
        if (ImGui::BeginCombo("分类筛选",filter.empty()?"全部":filter.c_str()))
        {
            if (ImGui::Selectable("全部",filter.empty())) filter.clear();
            for (const auto& k:cats) if (ImGui::Selectable(k.c_str(),filter==k)) filter=k;
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("刷新")) {library=blueprintLibrary(c,libraryDir);pasteParts={};}
        ImGui::SetNextItemWidth(160);
        ImGui::InputText("蓝图名称",name,sizeof(name));
        ImGui::SameLine();
        if (ImGui::Button("存为蓝图"))
        {
            if (roots.empty()) feedback="请先多选物件";
            else if (blank(name)) feedback="请输入蓝图名称";
            else
            {
                BuildingBlueprint bp;
                const auto err=bp.capturePieces(c,state,level,list(ids));
                if (!err.empty()) feedback=err;
                else if (saveBlueprintCard(c,libraryDir,name,category,bp.parts)) {library=blueprintLibrary(c,libraryDir);pasteParts={};feedback="已保存到蓝图库";}
                else feedback="无法写入蓝图";
            }
        }
        ImGui::BeginChild("library",ImVec2(0,200),ImGuiChildFlags_Borders);
        int shown=0;
        for (const auto& k:library)
        {
            if (!filter.empty() && k.category!=filter) continue;
            if (!blank(search) && !contains(k.name,search) && !contains(k.category,search)) continue;
            ++shown;
            ImGui::PushID(k.file.c_str());
            const bool active=picked==k.file;
            if (ImGui::Selectable("##card",active,0,ImVec2(0,72)))
            {
                picked=active?"":k.file;feedback.clear();
                if (!picked.empty() && pasteFile!=picked) {pasteParts={};pasteFile=picked;}
            }
            const auto at=ImGui::GetItemRectMin();
            drawCard(k,at);
            auto* draw=ImGui::GetWindowDrawList();
            const auto text=ImGui::GetColorU32(ImGuiCol_Text);
            draw->AddText({at.x+78,at.y+2},text,k.name.c_str());
            draw->AddText({at.x+78,at.y+18},text,(k.category+" · "+std::to_string(k.count)+" 件").c_str());
            std::string mats,items;
            for (const auto& [ch,n]:k.materials) mats+=(c.materials.count(ch)?c.materials.at(ch).label:std::string(1,ch))+"×"+std::to_string(n)+" ";
            for (const auto& [label,n]:k.items) items+=label+"×"+std::to_string(n)+" ";
            draw->AddText({at.x+78,at.y+34},text,items.c_str());
            draw->AddText({at.x+78,at.y+50},text,mats.c_str());
            ImGui::PopID();
        }
        if (!shown) ImGui::TextUnformatted("没有匹配的蓝图");
        ImGui::EndChild();
        if (!picked.empty())
        {
            if (ImGui::Button("旋转 90°")) turn=(turn+1)%4;
            ImGui::SameLine();ImGui::Text("粘贴 %d° · 单击图面放置",turn*90);
            ImGui::SameLine();
            if (ImGui::Button("删除"))
            {
                std::error_code ec;fs::remove(picked,ec);
                feedback=ec?"无法删除":"已删除";
                if (!ec) {picked.clear();pasteFile.clear();pasteParts={};library=blueprintLibrary(c,libraryDir);}
            }
        }
        return false;
    }

    void GroupTools::drawCard(const BlueprintCard& k,ImVec2 at) const
    {
        auto* draw=ImGui::GetWindowDrawList();
        const float s=std::min(64.f/std::max(k.width,.01f),64.f/std::max(k.height,.01f));
        auto corner=[&](const BlueprintCard::Rect& r,float u,float v){
            const float a=r.angle*rad,cs=std::cos(a),sn=std::sin(a);
            return ImVec2(at.x+36+(r.x+cs*u-sn*v-k.width/2)*s,at.y+36-(r.y+sn*u+cs*v-k.height/2)*s);
        };
        draw->AddRectFilled({at.x+2,at.y+2},{at.x+70,at.y+70},IM_COL32(40,38,34,255));
        for (const auto& r:k.rects)
            draw->AddQuadFilled(corner(r,-r.w/2,r.d/2),corner(r,r.w/2,r.d/2),corner(r,r.w/2,-r.d/2),corner(r,-r.w/2,-r.d/2),
                                r.structure?IM_COL32(237,215,165,255):IM_COL32(150,205,160,255));
    }

    bool GroupTools::canvas(const RoomCatalog& c,const RoomState& state,RoomState& result,int level,int x,int y,bool hovered,bool clicked,
                            ImVec2 origin,float cell,const std::vector<RoomPose>& occupants)
    {
        auto* draw=ImGui::GetWindowDrawList();
        const auto& r=state.room;
        auto point=[&](float px,float py){return ImVec2(origin.x+(px+r.w/2)/Room::cell*cell,origin.y-py/Room::cell*cell);};
        auto outline=[&](const RoomState& s,const std::set<std::string>& ids,ImU32 color){
            for (const auto& p:s.layout.pieces)
            {
                if (p.storey!=level) continue;
                const auto* rt=root(s.layout,p);
                if (!rt || !ids.count(rt->id)) continue;
                const auto& f=c.furniture.at(p.type);
                const auto pose=localPose(c,s.room,s.layout,p);
                const float a=pose.angle*rad,cs=std::cos(a),sn=std::sin(a),w=f.w/2,d=f.d/2;
                auto corner=[&](float u,float v){return point(pose.x+cs*u-sn*v,pose.y+sn*u+cs*v);};
                const ImVec2 quad[]={corner(-w,d),corner(w,d),corner(w,-d),corner(-w,-d)};
                draw->AddPolyline(quad,4,color,ImDrawFlags_Closed,2.f);
            }
        };
        if (!hovered && !ImGui::IsMouseDown(0)) drag=false;
        const auto ids=resolve(state,selected,level);
        outline(state,ids,IM_COL32(255,90,70,255));
        if (op==Select)
        {
            if (!drag) {if (clicked) {start[0]=x;start[1]=y;drag=true;}return false;}
            draw->AddRect(point(std::min(start[0],x)*Room::cell-r.w/2,std::min(start[1],y)*Room::cell),
                          point((std::max(start[0],x)+1)*Room::cell-r.w/2,(std::max(start[1],y)+1)*Room::cell),IM_COL32(255,90,70,220));
            if (ImGui::IsMouseDown(0)) return false;
            drag=false;
            const auto mouse=ImGui::GetMousePos();
            auto hit=(start[0]==x && start[1]==y)?hitRoots(c,state,level,(mouse.x-origin.x)*Room::cell/cell-r.w/2,(origin.y-mouse.y)*Room::cell/cell):boxRoots(c,state,level,start[0],start[1],x,y);
            if (ImGui::GetIO().KeyShift) {for (auto& h:hit) selected.push_back(h);std::sort(selected.begin(),selected.end());selected.erase(std::unique(selected.begin(),selected.end()),selected.end());}
            else selected=std::move(hit);
            return false;
        }
        if (op==Group || op==Ungroup) return false;
        if (!hovered) return false;
        if (op==Move)
        {
            if (!drag)
            {
                if (!clicked || ids.empty()) return false;
                const auto mouse=ImGui::GetMousePos();
                const auto hit=hitRoots(c,state,level,(mouse.x-origin.x)*Room::cell/cell-r.w/2,(origin.y-mouse.y)*Room::cell/cell);
                if (std::none_of(hit.begin(),hit.end(),[&](const auto& id){return ids.count(id);})) return false;
                start[0]=x;start[1]=y;drag=true;return false;
            }
            RoomState next;
            const auto err=transform(c,state,next,ids,x-start[0],y-start[1],0,occupants);
            if (err.empty()) outline(next,ids,IM_COL32(90,200,255,255));
            if (ImGui::IsMouseDown(0)) return false;
            drag=false;feedback=err;if (!err.empty()) return false;
            result=std::move(next);return true;
        }
        auto place=[&](const BuildingBlueprint& bp,int cx,int cy,int turns){
            if (clicked) {feedback=bp.paste(c,state,result,level,cx,cy,turns,occupants);return feedback.empty();}
            const float rot=turns*90.f*rad,cr=std::cos(rot),sr=std::sin(rot);
            for (const auto& p:bp.parts.pieces)
            {
                const auto& f=c.furniture.at(p.type);
                auto pose=localPose(c,state.room,bp.parts,p);
                if (bp.mirror) {pose.x=-pose.x;pose.angle=-pose.angle;}
                const float wx=cx*Room::cell-r.w/2+cr*pose.x-sr*pose.y,wy=cy*Room::cell+sr*pose.x+cr*pose.y;
                const float a=pose.angle*rad+rot,cs=std::cos(a),sn=std::sin(a);
                auto corner=[&](float u,float v){return point(wx+cs*u-sn*v,wy+sn*u+cs*v);};
                const float w=f.w/2,d=f.d/2;
                const ImVec2 quad[]={corner(-w,d),corner(w,d),corner(w,-d),corner(-w,-d)};
                draw->AddPolyline(quad,4,IM_COL32(90,200,255,255),ImDrawFlags_Closed,2.f);
            }
            return false;
        };
        if (op==Array || op==Mirror)
        {
            BuildingBlueprint bp;
            auto err=bp.capturePieces(c,state,level,list(ids));
            bp.mirror=op==Mirror;
            BuildingBlueprint array;
            if (err.empty()) err=prepareArray(c,array,bp,x,y,bp.mirror?1:count[0],bp.mirror?1:count[1],gap[0],gap[1]);
            if (!err.empty()) {if (clicked) feedback=err;return false;}
            return place(array,x,y,0);
        }
        if (op==Library && !picked.empty())
        {
            if (pasteParts.parts.pieces.empty() && !c.readBlueprint(picked,pasteParts.parts)) {if (clicked) feedback="无法读取蓝图";return false;}
            return place(pasteParts,x,y,turn);
        }
        return false;
    }
}
