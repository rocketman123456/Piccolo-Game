#pragma once
#include "building_blueprint.h"
#include "building_topology.h"
#include "building_structure.h"
#include <optional>
#include "room_transform.h"
#include "storey_tools.h"
#include "finish_tools.h"
#include "group_tools.h"
#include "construction_view.h"
namespace Narusaka
{
    class HousePanel
    {
    public:
        int storey=0;
        std::filesystem::path directory;
        static void windowSize(const RoomCatalog&,std::string& type);
        bool selectFloor(const RoomCatalog&,const RoomState&,RoomState&,const std::vector<RoomPose>& occupants={});
        bool draw(const RoomCatalog&,const RoomState&,RoomState&,const std::vector<RoomPose>& occupants={});
        void cancel();
    private:
        std::string tool;
        int rotation=0,confirm=0;
        int mode=0,startX=0,startY=0,sill=2;
        bool drag=false,magnet=true;
        int candidate=0,anchorX=-1,anchorY=-1;
        std::optional<BuildingTopology> topology;
        std::string courses;
        struct Preview
        {
            int x,y;
            std::string error;
            RoomState result;
            std::vector<RoomPose> occupants;
        };
        std::optional<Preview> preview;
        std::optional<BuildingStructure> structure;
        std::string activeRoom;
        int wallAction=0;
        RoomTransform rooms;
        StoreyTools storeys;
        FinishTools finishes;
        GroupTools groups;
        ConstructionView view;
        int brush=0;
        char material='W';
        BuildingBlueprint blueprint;
        int turns=0,slot=1;
        bool paste=false;
        std::string feedback;
        struct Cell { bool remove; std::string reason; };
        std::vector<Cell> cells;
        Layout cached;
        std::string roomId,cachedTool;
        int cachedStorey=-1,cachedRotation=-1;
        bool cachedEditable=false;
    };
}
