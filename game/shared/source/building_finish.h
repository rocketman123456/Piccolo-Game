#pragma once
#include "room.h"
#include <tuple>
#include "runtime/function/framework/object/object_id_allocator.h"
namespace Piccolo {class Level;}
namespace Narusaka
{
    enum class Brush {Negative,Positive,Floor,RoomWalls,RoomFloor};
    std::string paintSurface(const RoomCatalog&,RoomState&,int storey,int x,int y,Brush,char material);
    bool validFinish(const RoomCatalog&,const Piece&);
    bool validTrim(const RoomCatalog&,const Piece&);
    void rotateFinish(Piece&,int turns);
    void cropFinish(Piece&,int originalWidth,int x,int y,int width,int height);
    // Wall trim: skirt/crown/dado per face (6 bytes/cell). Slabs: ceiling and grain (2 bytes/cell).
    // Roofs carry a ceiling per cell; openings carry one material for their whole frame.
    enum class FinishLayer {Wall,Floor,Skirt,Crown,Dado,Ceiling,Grain,Frame};
    struct FinishHit {int piece=-1,cell=0,face=0;};
    FinishHit finishHit(const RoomCatalog&,const RoomState&,int level,int x,int y,int face,FinishLayer);
    char finishSample(const Piece&,FinishHit,FinishLayer);
    bool finishPaint(const RoomCatalog&,Piece&,FinishHit,FinishLayer,char);
    int replaceFinish(const RoomCatalog&,RoomState&,int level,char from,char to);
    using WindowCells=std::map<std::tuple<int,float,float,bool>,const Piece*>;
    bool buildFinish(Piccolo::Level&,const RoomCatalog&,const RoomState&,const WindowCells&,std::vector<Piccolo::GObjectID>&);
}
