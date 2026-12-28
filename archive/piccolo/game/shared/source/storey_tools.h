#pragma once
#include "room.h"
#include <imgui.h>

namespace Narusaka
{
    class StoreyTools
    {
    public:
        enum class Roof { Auto, Draw, Erase };
        enum class Stair { Straight, L, U };
        static std::string roof(const RoomCatalog&,const RoomState&,RoomState&,int level,Roof,int x,int y,int u,int v,const std::vector<RoomPose>& occupants={});
        static std::string stairs(const RoomCatalog&,const RoomState&,RoomState&,int level,Stair,int x,int y,int rotation,bool left,const std::vector<RoomPose>& occupants={});
        static std::string copy(const RoomCatalog&,const RoomState&,RoomState&,int from,int to,const std::vector<RoomPose>& occupants={});
        bool controls(const RoomCatalog&,const RoomState&,RoomState&,int level,const std::vector<RoomPose>& occupants);
        bool canvas(const RoomCatalog&,const RoomState&,RoomState&,int level,int x,int y,bool hovered,bool clicked,ImVec2 origin,float cell,const std::vector<RoomPose>& occupants);
        void cancel(){anchor=-1;feedback.clear();}
    private:
        int mode=0,rotation=0,anchor=-1,anchorY=0,destination=1;
        bool left=false,above=true,below=false;
        std::string feedback;
    };
}
