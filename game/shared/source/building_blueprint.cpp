#include "building_blueprint.h"
#include "building_edit.h"
#include "building_finish.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace Narusaka
{
    namespace fs=std::filesystem;
    namespace
    {
        constexpr float rad=.01745329252f;
        bool copyable(const Piece& p)
        {
            return !p.locked && p.npc && p.event.empty() && p.contents.empty();
        }
    }
    std::string BuildingBlueprint::capture(const RoomCatalog& c,const RoomState& state,int storey,int x,int y,int u,int v)
    {
        const float left=std::min(x,u)*Room::cell-state.room.w/2,bottom=std::min(y,v)*Room::cell;
        const float right=(std::max(x,u)+1)*Room::cell-state.room.w/2,top=(std::max(y,v)+1)*Room::cell;
        std::vector<std::string> roots;
        float ox=right,oy=top;
        for (const auto& p:state.layout.pieces)
        {
            const auto& item=c.furniture.find(p.type);
            if (p.storey!=storey || item==c.furniture.end()) continue;
            if (!p.parent.empty() || p.x<left || p.x>=right || p.y<bottom || p.y>=top) continue;
            if (item->second.mount!="slab" && item->second.mount!="roof") {roots.push_back(p.id);ox=std::min(ox,p.x);oy=std::min(oy,p.y);}
        }
        auto error=capturePieces(c,state,storey,roots);
        if (error.empty())
        {
            ox=std::floor((ox+state.room.w/2)/Room::cell)*Room::cell-state.room.w/2;oy=std::floor(oy/Room::cell)*Room::cell;
            for (auto& p:parts.pieces) if (p.parent.empty()) {p.x+=ox-left;p.y+=oy-bottom;}
        }
        return error;
    }
    std::string BuildingBlueprint::capturePieces(const RoomCatalog& c,const RoomState& state,int storey,const std::vector<std::string>& roots)
    {
        if (roots.empty()) return "没有选中墙体或家具";
        std::unordered_map<std::string_view,const Piece*> all;
        float left=1e9f,bottom=1e9f;
        for (const auto& p:state.layout.pieces) if (p.storey==storey) all.emplace(p.id,&p);
        std::unordered_set<std::string> selected;
        for (const auto& id:roots)
        {
            auto it=all.find(id);
            if (it==all.end() || !it->second->parent.empty()) return "选择无效";
            selected.insert(id);
            left=std::min(left,it->second->x);bottom=std::min(bottom,it->second->y);
        }
        left=std::floor((left+state.room.w/2)/Room::cell)*Room::cell-state.room.w/2;bottom=std::floor(bottom/Room::cell)*Room::cell;
        Layout next;
        for (const auto& p:state.layout.pieces)
        {
            if (p.storey!=storey) continue;
            const auto* root=&p;
            for (size_t depth=0;!root->parent.empty();++depth)
            {
                auto it=all.find(root->parent);
                if (it==all.end() || depth>=all.size()) return "支撑关系无效";
                root=it->second;
            }
            if (!selected.count(root->id)) continue;
            if (!copyable(p)) return "无法复制固定物件、剧情物件或非空容器";
            auto& q=next.pieces.emplace_back(p);
            q.storey=0;q.fromBag=true;
            if (q.parent.empty()) {q.x-=left;q.y-=bottom;}
        }
        parts=std::move(next);
        mirror=false;
        return {};
    }
    std::string BuildingBlueprint::paste(const RoomCatalog& c,const RoomState& state,RoomState& result,int storey,int x,int y,int turns,
                                         const std::vector<RoomPose>& occupants) const
    {
        if (parts.pieces.empty()) return "请先框选或读取蓝图";
        if (!parts.stock.empty()) return "蓝图不能包含库存";
        turns=((turns%4)+4)%4;
        std::unordered_set<std::string> used,groupNames;
        std::map<std::string,std::string> groups;
        for (const auto& p:state.layout.pieces) {used.insert(p.id);groupNames.insert(p.group);}
        std::map<std::string,std::string> ids;
        size_t seq=used.size();
        for (const auto& p:parts.pieces)
        {
            auto def=c.furniture.find(p.type);
            if (!copyable(p) || def==c.furniture.end() || p.id.empty() || p.storey!=0 ||
                def->second.mount=="slab" || def->second.mount=="roof") return "无效的蓝图物件";
            if (!validFinish(c,p)) return "蓝图装修无效";
            std::string name;
            do {name="copy_"+std::to_string(++seq);} while (!used.insert(name).second);
            if (!ids.emplace(p.id,name).second) return "蓝图编号重复";
        }
        RoomState next=state;
        auto& list=next.layout.pieces;
        list.reserve(list.size()+parts.pieces.size());
        for (const auto& p:parts.pieces)
        {
            auto& q=list.emplace_back(p);
            q.storey=storey;q.fromBag=true;q.id=ids.at(p.id);
            if (!p.group.empty())
            {
                auto [it,added]=groups.emplace(p.group,"");
                if (added) {it->second=q.id;while (!groupNames.insert(it->second).second) it->second+='+';}
                q.group=it->second;
            }
            if (mirror)
            {
                if (buildingPart(c.furniture.at(q.type))) return "仅可镜像家具";
                q.x=-q.x;q.angle=std::remainder(-q.angle,360.f);
            }
            if (!p.parent.empty())
            {
                auto it=ids.find(p.parent);
                if (it==ids.end()) return "蓝图缺少支撑物";
                q.parent=it->second;
                continue;
            }
            for (int i=0;i<turns;++i) {const float dx=q.x;q.x=-q.y;q.y=dx;}
            q.x+=x*Room::cell-state.room.w/2;q.y+=y*Room::cell;
            rotateFinish(q,turns);
            q.angle=std::remainder(q.angle+90*turns,360.f);
        }
        auto why=checkBuildingEdit(c,state,next,occupants);
        if (why.empty()) result=std::move(next);
        return why;
    }

    namespace
    {
        bool blank(const std::string& s) {return s.empty() || s.find_first_not_of(" \t\r\n")==std::string::npos;}
        bool component(const std::string& s)
        {
            return !blank(s) && s!="." && s!=".." && s.find_first_of("/\\:")==std::string::npos &&
                   std::none_of(s.begin(),s.end(),[](unsigned char v){return v<32;});
        }
    }
    std::vector<BlueprintCard> blueprintLibrary(const RoomCatalog& c,const std::filesystem::path& directory)
    {
        std::vector<BlueprintCard> cards;
        std::error_code ec;
        for (fs::recursive_directory_iterator it(directory,fs::directory_options::skip_permission_denied,ec),end; !ec && it!=end;it.increment(ec))
        {
            const auto& file=it->path();
            if (it.depth()>=1) it.disable_recursion_pending();
            if (!it->is_regular_file(ec) || file.extension()!=".json") continue;
            Layout layout;
            if (!c.readBlueprint(file,layout)) continue;
            BlueprintCard card;
            card.file=file.string();card.name=file.stem().string();
            if (it.depth()) card.category=file.parent_path().filename().string();
            card.count=layout.pieces.size();
            float minX=1e9f,minY=1e9f,maxX=-1e9f,maxY=-1e9f;
            for (const auto& p:layout.pieces)
            {
                const auto it=c.furniture.find(p.type);
                if (it==c.furniture.end()) continue;
                const auto& f=it->second;
                ++card.items[f.name];
                const auto pose=localPose(c,Room{},layout,p);
                const float a=pose.angle*rad,cs=std::abs(std::cos(a)),sn=std::abs(std::sin(a));
                const float w=cs*f.w+sn*f.d,d=sn*f.w+cs*f.d;
                const bool structure=buildingPart(f) && !f.windowHeight;
                card.rects.push_back({pose.x,pose.y,f.w,f.d,pose.angle,structure});
                minX=std::min(minX,pose.x-w/2);maxX=std::max(maxX,pose.x+w/2);
                minY=std::min(minY,pose.y-d/2);maxY=std::max(maxY,pose.y+d/2);
                for (size_t i=0;i<p.trim.size();++i) if ((f.mount!="slab" || i%2==0) && c.materials.count(p.trim[i])) ++card.materials[p.trim[i]];
            }
            if (card.rects.empty()) continue;
            card.width=maxX-minX;card.height=maxY-minY;
            for (auto& r:card.rects) {r.x-=minX;r.y-=minY;}
            for (const auto& p:layout.pieces)
                for (char ch:p.finish) if (ch!=' ') ++card.materials[ch];
            cards.push_back(std::move(card));
        }
        std::sort(cards.begin(),cards.end(),[](const auto& a,const auto& b){return a.name<b.name;});
        return cards;
    }
    bool saveBlueprintCard(const RoomCatalog& c,const std::filesystem::path& directory,const std::string& name,
                           const std::string& category,const Layout& layout)
    {
        if (!component(name) || (!category.empty() && !component(category))) return false;
        return c.saveBlueprint(directory/category/(name+".json"),layout);
    }
}
