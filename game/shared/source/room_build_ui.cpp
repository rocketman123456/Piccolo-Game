#include "room_build_ui.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        UIRect fit(UIRect rect,RoomGrid g)
        {
            const float pitch=std::min(rect.size.x/g.nx,rect.size.y/g.ny);
            Vector2 size{pitch*g.nx,pitch*g.ny};
            return {rect.pos+(rect.size-size)*.5f,size};
        }
        UIColor tint(unsigned rgb,int alpha=255) { return rgba(rgb>>16,rgb>>8,rgb,alpha); }
    }
    bool RoomBuildUI::open(const RoomCatalog& assets,RoomState& state)
    {
        if (!ui.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/ui/room_build.ui.json"))) return false;
        catalog=&assets; draft=&state;
        const auto& r=state.room;
        cells=r.courses.empty()?RoomGrid(r).starter(r):r.courses;
        undo.clear(); redo.clear(); layer=0; wall=false; paint='W'; keys.clear();
        for (const auto& [key,_] : assets.materials) keys+=key;
        keys+='.';
        ui.set("top",r.top);
        ui.set("title",std::to_string(r.floor)+" 楼  ·  "+std::to_string(RoomGrid(r).nx)+" × "+std::to_string(RoomGrid(r).ny)+" 格");
        ui.custom("plan",[this](GameCanvas& c,UIRect rect){ plan(c,rect); });
        ui.custom("materials",[this](GameCanvas& c,UIRect rect){ palette(c,rect); });
        ui.on("choose",[this](int){
            const auto rect=ui.rect("materials");
            const auto p=GameCanvas::pointerPosition()-rect.pos;
            const int i=int(p.x*3/rect.size.x)+3*int(p.y*4/rect.size.y);
            if (i>=0 && i<keys.size()) paint=keys[i];
        });
        ui.on("start",[this](int){ previousX=-1; marked=false; stroke(); });
        ui.on("stroke",[this](int){ stroke(); });
        ui.onDrop("end",[this](const UIDragEvent&){ stroke(); });
        ui.on("down",[this](int){ wall=false; layer=std::max(-1,layer-1); });
        ui.on("up",[this](int){ wall=false; layer=std::min(RoomGrid(draft->room).last,layer+1); });
        ui.on("floor",[this](int){ wall=false; layer=-1; });
        ui.on("roof",[this](int){ wall=false; layer=12; });
        ui.on("wall",[this](int){ wall=!wall; layer=0; });
        ui.on("undo",[this](int){ if (!undo.empty()) {redo.push_back(std::move(cells)); cells=std::move(undo.back()); undo.pop_back();} });
        ui.on("redo",[this](int){ if (!redo.empty()) {undo.push_back(std::move(cells)); cells=std::move(redo.back()); redo.pop_back();} });
        ui.on("shell",[this](int){
            auto shell=RoomGrid(draft->room).starter(draft->room);
            if (cells!=shell) { checkpoint(); cells=std::move(shell); }
        });
        ui.on("clear",[this](int){
            if (cells.find_first_not_of('.')!=std::string::npos) { checkpoint(); cells.assign(cells.size(),'.'); }
        });
        ui.on("cancel",[this](int){ action=Cancel; });
        ui.on("save",[this](int){ action=Save; });
        ui.on("continue",[this](int){ action=Furnish; });
        return true;
    }
    void RoomBuildUI::checkpoint()
    {
        if (undo.size()==64) undo.erase(undo.begin());
        undo.push_back(cells); redo.clear();
    }
    void RoomBuildUI::stroke()
    {
        const auto& r=draft->room;
        const RoomGrid g(r);
        const auto rect=fit(ui.rect("plan"),g);
        const auto mouse=GameCanvas::pointerPosition();
        if (!rect.contains(mouse)) { previousX=-1; return; }
        const auto p=mouse-rect.pos;
        const GridAxis axis{rect.size.x/g.nx};
        const int x=axis.index(p.x),y=g.ny-1-axis.index(p.y);
        if (previousX<0) { previousX=x; previousY=y; }
        gridLine(previousX,previousY,x,y,[&](int u,int v) {
            for (int z=layer;z<=(wall?11:layer);++z)
            {
                if (!g.allowed(r,u,v,z)) continue;
                auto& cell=cells[g.index(u,v,z)];
                if (cell==paint) continue;
                if (!marked) { checkpoint(); marked=true; }
                cell=paint;
            }
        });
        previousX=x; previousY=y;
    }
    void RoomBuildUI::palette(GameCanvas& c,UIRect rect)
    {
        const float w=rect.size.x/3,h=rect.size.y/4,s=h/42;
        for (int i=0;i<keys.size();++i)
        {
            const auto key=keys[i];
            const auto p=rect.pos+Vector2{w*(i%3),h*(i/3)};
            c.fill(p,p+Vector2{w-3*s,h-3*s},key==paint?rgba(101,117,80):rgba(58,76,76),5*s);
            const auto* m=key=='.'?nullptr:&catalog->materials.at(key);
            c.fill(p+Vector2{9,10}*s,p+Vector2{29,30}*s,m?tint(m->color):rgba(26,38,40),3*s);
            c.text(p+Vector2{36,11}*s,rgba(255,240,203),m?m->label:"擦除",0,16*s);
            if (key==paint) c.outline(p,p+Vector2{w-3*s,h-3*s},rgba(255,199,94));
        }
    }
    void RoomBuildUI::plan(GameCanvas& c,UIRect rect)
    {
        const auto& r=draft->room;
        const RoomGrid g(r);
        rect=fit(rect,g);
        const float step=rect.size.x/g.nx;
        const auto origin=rect.pos+Vector2{0,rect.size.y};
        const auto mouse=GameCanvas::pointerPosition();
        c.fill(rect.pos,rect.pos+rect.size,rgba(88,111,105));
        for (int y=0;y<g.ny;++y) for (int x=0;x<g.nx;++x)
        {
            const auto p=origin+Vector2{x*step,-(y+1)*step};
            const int i=g.index(x,y,layer);
            char code=cells[i];
            const bool allowed=g.allowed(r,x,y,layer);
            auto color=allowed?rgba(48,66,65):rgba(26,38,40);
            if (code!='.') color=tint(catalog->materials.at(code).color);
            else if (layer>=0 && (code=cells[i-g.nx*g.ny])!='.') color=tint(catalog->materials.at(code).color,85);
            c.fill(p+Vector2{1,1},p+Vector2{step,step},color);
            if (UIRect{p,{step,step}}.contains(mouse)) c.outline(p,p+Vector2{step,step},allowed?rgba(255,214,120):rgba(237,117,89));
        }
        const float scale=step/cellSize;
        for (const auto& piece : draft->layout.pieces)
        {
            if (!piece.parent.empty()) continue;
            const auto& f=catalog->furniture.at(piece.type);
            const auto center=origin+Vector2{piece.x+r.w/2,-piece.y}*scale;
            const float a=piece.angle*.01745329252f,co=std::abs(std::cos(a)),si=std::abs(std::sin(a));
            const auto half=Vector2{co*f.w+si*f.d,si*f.w+co*f.d}*(scale*.5f);
            c.outline(center-half,center+half,rgba(255,240,203,180));
        }
    }
    RoomBuildUI::Action RoomBuildUI::draw(Vector2 origin,Vector2 size,const std::string& notice)
    {
        action=None;
        ui.set("layer",wall?"整墙高度":layer<0?"地面铺装":layer==12?"顶层屋面":"第 "+std::to_string(layer+1)+" / 12 格高");
        ui.set("brush",wall?"改单格":"整墙画笔");
        ui.set("notice",notice.empty() && draft->room.courses.empty()?"确认后将用拼装外壳替换本层原有外观":notice);
        ui.draw(origin,size,true,std::min({1.f,size.x/768,size.y/624}));
        return action;
    }
}
