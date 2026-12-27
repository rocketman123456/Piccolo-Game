#pragma once
#include "building_blueprint.h"
#include <imgui.h>
namespace Narusaka
{
    class RoomTransform
    {
    public:
        std::string select(const RoomCatalog&,const RoomState&,int level,int x,int y);
        std::string place(const RoomCatalog&,const RoomState&,RoomState&,int level,int x,int y,int turns,bool copy,const std::vector<RoomPose>& occupants={}) const;
        bool controls(const RoomCatalog&,const RoomState&,RoomState&,int,const std::filesystem::path&,const std::vector<RoomPose>&);
        bool canvas(const RoomCatalog&,const RoomState&,RoomState&,int,int,int,bool,bool,ImVec2,float,const std::vector<RoomPose>&);
        void cancel(){plan.parts={};message.clear();turns=0;shared=false;}
    private:
        BuildingBlueprint plan;
        int turns=0,slot=1;
        bool copy=false,shared=false;
        std::string message;
    };
}
