#pragma once
#include "room.h"
#include "house_panel.h"
#include <set>
#include "editor/include/editor_history.h"

namespace Narusaka
{
    class RoomPanel
    {
    public:
        bool draw(const RoomCatalog&, RoomState&);
        void reset();

    private:
        struct Edit
        {
            RoomState before, after;
            bool empty() const;
            bool merge(const Edit& edit) { after = edit.after; return true; }
        };
        bool commit(const RoomCatalog&, RoomState&, RoomState, unsigned gesture = 0);
        void library(const RoomCatalog&, RoomState&);
        void viewport(const RoomCatalog&, RoomState&);
        void properties(const RoomCatalog&, RoomState&);
        void historyStep(RoomState&, bool redo);
        Piccolo::EditHistory<Edit> history;
        std::string selected, armed, message, preset, style;
        std::set<std::string> group;
        bool person=false;
        HousePanel house;
        void transformGroup(Layout&,const Piece&,const Piece&) const;
        char query[80]{};
        int mount = 0, grid = 0;
        bool firstTab = true;
        bool showGrid = true, collision = false, clearance = true, interaction = true, iso = false;
        bool grabbing = false, moved = false;
        float grabX = 0, grabY = 0, armedAngle = 0;
    };
}
