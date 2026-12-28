#pragma once
#include "room.h"

namespace Narusaka
{
    struct PlanCommand
    {
        enum Kind { Wall, Enclosure, Floor, Door } kind;
        int level,x,y,endX,endY; // inclusive cell centres, measured from the front left
        void snap();
        std::string preview(const RoomCatalog&,const RoomState&,RoomState&,const std::vector<RoomPose>& occupants={}) const;
    };
}
