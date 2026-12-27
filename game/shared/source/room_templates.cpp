#include "room.h"
#include "construction_grid.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    Layout RoomCatalog::generate(const Room& r,const std::string& preset,const std::string& style) const
    {
        if (auto custom=templates.find(preset);custom!=templates.end())
        {
            Layout result=custom->second;
            const auto source=templateRooms.find(preset);
            if (source==templateRooms.end()) return result;
            const auto& from=source->second;
            // Keep model and tabletop dimensions fixed; anchor each half to its nearest wall.
            const bool mirror=r.stairs && from.stairs && r.stairs!=from.stairs;
            for (auto& p : result.pieces)
            {
                if (p.parent.empty())
                {
                    if (std::abs(p.x)>.01f) p.x+=(p.x<0?-1:1)*(r.w-from.w)*.5f;
                    if (p.y>from.d*.5f) p.y+=r.d-from.d;
                }
                if (mirror) { p.x=-p.x; p.angle=-p.angle; }
                if (p.parent.empty() && furniture.at(p.type).mount!="wall") alignFurniture(p,furniture.at(p.type));
            }
            return result;
        }
        Layout out;
        for (const auto& [id,f] : furniture) if (f.stock>0) out.stock[id]=f.stock;
        if (preset=="empty") return out;
        const auto palette=variants.find(style);
        const auto type=[&](const std::string& base) {
            return palette!=variants.end() && palette->second.count(base) ? palette->second.at(base) : base;
        };
        const float side=r.stairs ? -r.stairs : -1;
        const float edge=r.w/2-r.shell.wall-.14f;
        auto put=[&](const std::string& base,float x,float y,float angle=0,std::string parent={}) -> std::string {
            const auto id=type(base);
            if (!furniture.count(id)) return {};
            Piece p {"p"+std::to_string(out.pieces.size()+1),id,std::move(parent),x,y,angle};
            const bool wall=furniture.at(id).mount=="wall";
            const auto& f=furniture.at(id);
            if (wall)
            {
                p.wallHeight=r.hang(p.wallHeight,f.h);
                if (std::abs(angle)==90) p.y=snapCenter(y,f.w);
                else p.x=snapCenter(x,f.w);
            }
            else if (p.parent.empty()) alignFurniture(p,f);
            else
            {
                const auto& base=furniture.at(std::find_if(out.pieces.begin(),out.pieces.end(),[&](const Piece& q){return q.id==p.parent;})->type);
                alignFurniture(p,f,&base);
            }
            out.pieces.push_back(p);
            if (!validate(r,out).empty()) {out.pieces.pop_back(); return {};}
            return p.id;
        };
        auto row=[&](const std::string& base,float y,const std::string& top="",float margin=.08f) {
            if (!furniture.count(type(base))) return;
            const auto& f=furniture.at(type(base));
            const float x=side*((f.mount=="wall"?r.w/2-r.shell.wall-.01f:edge-margin)-f.d/2);
            auto id=put(base,x,y,-side*90);
            if (id.empty()) return;
            if (!top.empty() && f.surface>0) put(top,0,0,0,id);
        };
        auto setting=[&](float y,const std::string& table,const std::string& seat,const std::string& item) {
            const float x=side*(edge-1.15f);
            auto id=put(table,x,y);
            if (id.empty()) return;
            put(item,-.19f,0,0,id);
            put("cup",.25f,0,0,id);
            const auto& f=furniture.at(type(table));
            put(seat,x,y-f.d/2-.46f,180);
            if (table=="table") put(seat,x,y+f.d/2+.46f);
        };
        const float front=std::min(3.05f,r.d*.37f),mid=r.d*.55f,rear=r.d-2;
        if (preset=="cafe" || preset=="bar" || preset=="diner")
        {
            setting(front,"table",preset=="bar" ? "stool" : "chair","cup");
            setting(mid,"table","chair","book");
            row("counter",rear,"register");
            if (!r.stairs) put("stove",-side*(edge-.65f),rear);
        }
        else if (preset=="warehouse" || preset=="workshop")
        {
            row("workbench",front,"radio"); row("shelf",mid); row("cabinet",rear);
            for (int i=0;i<3;++i) put("crate",side*(edge-1.72f),mid+i*.87f);
        }
        else if (preset=="market" || preset=="books" || preset=="store" || preset=="stall" || preset=="fish" || preset=="fruit" || preset=="food")
        {
            row("counter",front,"register");
            row(preset=="books" ? "bookshelf" : "shelf",mid);
            if (preset=="books") setting(rear,"desk","chair","book");
            else {row(preset=="food" ? "stove" : "shelf",rear); put("crate",side*(edge-1.76f),rear);}
            put("stool",side*(edge-1.68f),front+.8f);
        }
        else if (preset=="study" || preset=="office" || preset=="studio")
        {
            row(preset=="studio" ? "bench" : "bookshelf",front);
            setting(mid,"desk","chair","book"); row(preset=="studio" ? "workbench" : "cabinet",rear,"radio");
            if (preset=="studio") row("mirror",front+1.3f);
        }
        else if (preset=="home" || preset=="washitsu" || preset=="bedroom")
        {
            const bool tatami=preset=="washitsu" || style=="washitsu";
            const float living=r.d*.48f;
            put("bed",side*(edge-.72f),r.d-1.75f);
            row("cabinet",r.d-3.65f,"radio");
            if (preset=="bedroom") setting(front,"desk","chair","book");
            else
            {
                row("stove",front-.42f);
                setting(living,"table",tatami?"cushion":"chair","book");
            }
            if (!r.stairs)
            {
                put(tatami?"cushion":"sofa",-side*(edge-.65f),living,side*90);
                put("bookshelf",-side*(edge-.6f),rear,side*90);
            }
        }
        else
        {
            const bool tatami=style=="washitsu";
            row(tatami ? "cushion" : preset=="harbor" ? "bench" : "sofa",front);
            put("rug",side*(edge-1.33f),front);
            setting(mid,"table",tatami ? "cushion" : "chair","book");
            put("bed",side*(edge-.85f),rear);
            if (!r.stairs) { put("cabinet",-side*(edge-.7f),rear); put("stove",-side*(edge-.7f),front); }
            else row("cabinet",front+1.47f);
        }
        put("plant",side*(edge-.4f),1.82f);
        put("lamp",side*(edge-1.95f),r.d-.75f);
        if (furniture.count(type("clock")))
        {
            const float y=r.d-r.shell.wall-.01f-furniture.at(type("clock")).d/2;
            if (put("clock",side*(edge-1.4f),y).empty()) put("clock",0,y);
        }
        if (!put("pendant",side*.7f,mid).empty()) out.pieces.back().on=true;
        return out;
    }
}
