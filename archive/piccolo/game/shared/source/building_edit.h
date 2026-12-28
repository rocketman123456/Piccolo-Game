#pragma once
#include "room.h"
#include "editor/include/editor_history.h"

namespace Narusaka
{
    // Ordinary moves keep only changed pieces. Only a planner transition retains shell geometry.
    class BuildingEdit
    {
        struct Side
        {
            std::vector<Piece> pieces;
            std::map<std::string,int> stock;
            std::string preset,style;
            bool editable;
            explicit Side(const RoomState& s):stock(s.layout.stock),preset(s.room.preset),style(s.room.style),editable(s.room.editable) {}
        };
        struct Shell { std::string courses; std::vector<Block> blocks; bool custom; };
        std::optional<std::pair<Shell,Shell>> shell;
        size_t first=0;
        Side before,after;
    public:
        BuildingEdit(const RoomState&,const RoomState&);
        bool empty() const;
        bool merge(const BuildingEdit&);
        void apply(RoomState&,bool redo) const;
    };
    using BuildingHistory=Piccolo::EditHistory<BuildingEdit>;
    std::string checkBuildingEdit(const RoomCatalog&,const RoomState&,const RoomState&,const std::vector<RoomPose>& occupants={});
}
