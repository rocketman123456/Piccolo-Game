#pragma once
#include "room_construction.h"
#include "runtime/function/ui/ui_document.h"

namespace Narusaka
{
    class RoomBuildUI
    {
    public:
        enum Action { None, Cancel, Save, Furnish };
        bool open(const RoomCatalog&,RoomState&);
        bool compile() { return RoomGrid(draft->room).compile(*catalog,draft->room,cells); }
        Action draw(Piccolo::Vector2 origin,Piccolo::Vector2 size,const std::string& notice);
    private:
        Piccolo::UIDocument ui;
        const RoomCatalog* catalog=nullptr;
        RoomState* draft=nullptr;
        std::string cells,keys;
        std::vector<std::string> undo,redo;
        int layer=0,previousX=-1,previousY=-1;
        bool wall=false,marked=false;
        char paint='W';
        Action action=None;
        void checkpoint();
        void stroke();
        void plan(Piccolo::GameCanvas&,Piccolo::UIRect);
        void palette(Piccolo::GameCanvas&,Piccolo::UIRect);
    };
}
