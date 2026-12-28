#pragma once
#include "building_finish.h"
#include "imgui.h"
#include <optional>
namespace Narusaka
{
    class FinishTools
    {
    public:
        bool controls(const RoomCatalog&,const RoomState&,RoomState&,int,const std::vector<RoomPose>&);
        bool canvas(const RoomCatalog&,const RoomState&,RoomState&,int level,int x,int y,bool hovered,bool clicked,ImVec2 origin,float cell,const std::vector<RoomPose>&);
        void cancel(){draft.reset();changed=false;feedback.clear();}
    private:
        int mode=0,layer=0,face=0,direction=0,lastX=0,lastY=0;
        char material='W',source=' ';
        std::optional<RoomState> draft;
        bool changed=false;
        std::string feedback;
    };
}
