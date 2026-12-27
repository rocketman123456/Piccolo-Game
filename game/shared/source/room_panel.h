#pragma once
#include "room.h"
#include "house_panel.h"
#include <set>
#include "building_edit.h"
#include "room_snapping.h"

namespace Narusaka
{
    class RoomPanel
    {
    public:
        bool draw(const RoomCatalog&, RoomState&);
        void reset();

    private:
        bool commit(const RoomCatalog&, RoomState&, RoomState, unsigned gesture = 0);
        void library(const RoomCatalog&, RoomState&);
        void viewport(const RoomCatalog&, RoomState&);
        void properties(const RoomCatalog&, RoomState&);
        void historyStep(RoomState&, bool redo);
        BuildingHistory history;
        std::string selected, armed, message, preset, style;
        std::set<std::string> group;
        bool person=false;
        HousePanel house;
        void transformGroup(const RoomCatalog&,Layout&,const Piece&,const Piece&) const;
        char query[80]{};
        int mount = 0;
        bool firstTab = true;
        bool showGrid = true, collision = false, clearance = true, interaction = true, iso = false;
        bool grabbing = false, moved = false;
        float grabX = 0, grabY = 0, armedAngle = 0;
        SnapEngine snap;          // smart snapping for placing and dragging furniture
        bool snapOff = false;     // Shift during the gesture: pass the pointer through untouched
    };
}
