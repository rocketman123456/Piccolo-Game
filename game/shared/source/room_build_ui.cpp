#include "room_build_ui.h"
#include "game_controls.h"
#include <GLFW/glfw3.h>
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
    bool RoomBuildUI::open(const RoomCatalog& assets,RoomState& state,bool grid)
    {
        if (!ui.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/ui/room_build.ui.json"))) return false;
        catalog=&assets; draft=&state; planner=grid; rows_.clear(); cursor=command=0; heading.clear(); action=None;
        ui.on("menuRow",[this](int i){ choose(i); });
        if (!grid) return true;
        const auto& r=state.room;
        cells=r.courses.empty()?RoomGrid(r).starter(r):r.courses;
        initial=cells;
        undo.clear(); redo.clear(); layer=0; wall=false; paint='W'; keys.clear();
        cursorX=RoomGrid(r).nx/2; cursorY=RoomGrid(r).ny/2;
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
        ui.on("undo",[this](int){ undoStep(); });
        ui.on("redo",[this](int){ redoStep(); });
        ui.on("shell",[this](int){ shell(); });
        ui.on("clear",[this](int){ clear(); });
        ui.on("cancel",[this](int){ action=Cancel; });
        ui.on("save",[this](int){ action=Save; });
        ui.on("continue",[this](int){ action=Furnish; });
        ui.on("more",[this](int){ action=More; });
        return true;
    }
    void RoomBuildUI::rows(std::vector<Row> items,const std::string& heading)
    {
        rows_=std::move(items); this->heading=heading; cursor=0; command=0;
        if (rows_.empty()) return;
        while (cursor<int(rows_.size()) && !rows_[cursor].enabled) ++cursor;
        list();
    }
    std::vector<std::string> RoomBuildUI::actionIds() const
    {
        std::vector<std::string> ids;
        for (const auto& row:rows_) ids.push_back(row.id);
        return ids;
    }
    bool RoomBuildUI::selectAction(const std::string& id)
    {
        for (size_t i=0;i<rows_.size();++i)
            if (rows_[i].id==id && rows_[i].enabled) { choose(int(i)); return true; }
        return false;
    }
    int RoomBuildUI::takeCommand()
    {
        // The menu row that was activated; the caller maps it onto its own action.
        return std::exchange(command,0);
    }
    void RoomBuildUI::list()
    {
        Json::array visible;
        for (size_t i=0;i<rows_.size();++i)
            visible.emplace_back(Json::object{{"text",(int(i)==cursor?"> ":"  ")+rows_[i].text},{"enabled",rows_[i].enabled}});
        ui.set("menuRows",std::move(visible));
        ui.set("menuTitle",heading);
        ui.set("menuHeight",88+34*int(rows_.size()));
    }
    void RoomBuildUI::choose(int index)
    {
        if (index<0 || index>=int(rows_.size()) || !rows_[index].enabled || cursor>=int(rows_.size())) return;
        cursor=index;
        if (rows_[cursor].key) command=rows_[cursor].key; else rows_.clear();
    }
    bool RoomBuildUI::menuKey(int key)
    {
        if (rows_.empty()) return false;
        if (key==GLFW_KEY_ESCAPE || key==GLFW_KEY_Q) { rows_.clear(); return true; }
        if (key==GLFW_KEY_UP || key==GLFW_KEY_DOWN || key==GLFW_KEY_TAB)
        {
            const int n=int(rows_.size());
            if (n) { do { cursor=(cursor+(key==GLFW_KEY_UP?-1:1)+n)%n; } while (!rows_[cursor].enabled); list(); }
            return true;
        }
        if (key==GLFW_KEY_E || key==GLFW_KEY_ENTER || key==GLFW_KEY_KP_ENTER) { choose(cursor); return true; }
        if (key>=GLFW_KEY_1 && key<=GLFW_KEY_9) { choose(key-GLFW_KEY_1); return true; }
        return true;
    }
    void RoomBuildUI::undoStep()
    {
        if (!undo.empty()) {redo.push_back(std::move(cells)); cells=std::move(undo.back()); undo.pop_back();}
    }
    void RoomBuildUI::redoStep()
    {
        if (!redo.empty()) {undo.push_back(std::move(cells)); cells=std::move(redo.back()); redo.pop_back();}
    }
    void RoomBuildUI::shell()
    {
        auto shell=RoomGrid(draft->room).starter(draft->room);
        if (cells!=shell) { checkpoint(); cells=std::move(shell); }
    }
    void RoomBuildUI::clear()
    {
        if (cells.find_first_not_of('.')!=std::string::npos) { checkpoint(); cells.assign(cells.size(),'.'); }
    }
    void RoomBuildUI::key(int key)
    {
        const RoomGrid grid(draft->room);
        switch (key)
        {
        case GLFW_KEY_UP: case GLFW_KEY_W: cursorY=std::min(cursorY+1,grid.ny-1); break;
        case GLFW_KEY_DOWN: case GLFW_KEY_S: cursorY=std::max(cursorY-1,0); break;
        case GLFW_KEY_RIGHT: case GLFW_KEY_D: cursorX=std::min(cursorX+1,grid.nx-1); break;
        case GLFW_KEY_LEFT: case GLFW_KEY_A: cursorX=std::max(cursorX-1,0); break;
        case GLFW_KEY_PAGE_UP: case GLFW_KEY_PAGE_DOWN:
            paint=keys[(keys.find(paint)+(key==GLFW_KEY_PAGE_UP?keys.size()-1:1))%keys.size()];
            break;
        case GLFW_KEY_E:
        case GLFW_KEY_SPACE:
            previousX=-1; marked=false; paintTo(cursorX,cursorY);
            break;
        case GLFW_KEY_Z: undoStep(); break;
        case GLFW_KEY_Y: redoStep(); break;
        case GLFW_KEY_O: shell(); break;
        case GLFW_KEY_DELETE: clear(); break;
        }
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
        paintTo(axis.index(p.x),g.ny-1-axis.index(p.y));
    }
    void RoomBuildUI::paintTo(int x,int y)
    {
        const auto& r=draft->room;
        const RoomGrid g(r);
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
            if ((x==cursorX && y==cursorY) || (!Controls::usingPad() && UIRect{p,{step,step}}.contains(mouse)))
                c.outline(p,p+Vector2{step,step},allowed?rgba(255,214,120):rgba(237,117,89));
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
        ui.set("planner",planner && rows_.empty());
        ui.set("moreLabel",Text::get("room.more"));
        ui.set("menuOpen",!rows_.empty());
        ui.set("menuHint",Text::get("quick.help")+" · "+Text::get("room.back"));
        ui.set("instructions",Text::get("room.plan"));
        ui.set("layer",wall?"整墙高度":layer<0?"地面铺装":layer==12?"顶层屋面":"第 "+std::to_string(layer+1)+" / 12 格高");
        ui.set("brush",wall?"改单格":"整墙画笔");
        ui.set("cancelLabel",Text::get("room.cancel"));
        ui.set("notice",notice.empty() && draft->room.courses.empty()?"确认后将用拼装外壳替换本层原有外观":notice);
        ui.draw(origin,size,true,std::min({1.f,size.x/768,size.y/624}));
        return action;
    }
}
