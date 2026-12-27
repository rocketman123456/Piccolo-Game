#pragma once
#include "room.h"
namespace Narusaka
{
    class HousePanel
    {
    public:
        int storey=0;
        bool selectFloor(const RoomCatalog&,const RoomState&,RoomState&);
        bool draw(const RoomCatalog&,const RoomState&,RoomState&);
    private:
        std::string tool;
        int rotation=0,confirm=0;
        struct Cell { bool remove; std::string reason; };
        std::vector<Cell> cells;
        Layout cached;
        std::string roomId,cachedTool;
        int cachedStorey=-1,cachedRotation=-1;
        bool cachedEditable=false;
    };
}
