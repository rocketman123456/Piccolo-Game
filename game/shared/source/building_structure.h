#pragma once
#include "room.h"

namespace Narusaka
{
    // Integer cells in room-local coordinates (x=0 is the centre axis of the lot).
    // Endpoints are inclusive. Runtime mesh spans are not wall boundaries.
    struct BuildingStructure
    {
        struct Axis
        {
            int level,fixed,first,last;
            bool vertical;
            std::vector<int> spans,openings,hangers;
            bool contains(int x,int y) const
            {
                const int u=vertical?y:x;
                return (vertical?x:y)==fixed && u>=first && u<=last;
            }
        };
        struct Region
        {
            int level,left,bottom,right,top;
            bool roof;
            std::vector<int> tiles;
        };
        bool valid=true;
        std::vector<Axis> walls;
        std::vector<Region> surfaces;
        std::vector<int> stairs,furnishings;
        BuildingStructure(const RoomCatalog&,const Layout&);
        int wallAt(int level,int x,int y) const;
        enum Action {Slide,Start,End,Rotate,Remove,MoveOpening};
        std::string edit(const RoomCatalog&,const RoomState&,RoomState&,int wall,Action,int distance,
                         const std::vector<RoomPose>& occupants={},int opening=-1) const;
    };
}
