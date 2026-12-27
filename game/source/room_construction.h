#pragma once
#include "room.h"
#include "construction_grid.h"

namespace Narusaka
{
    // Each floor starts with a finish layer, then twelve courses and an optional roof.
    struct RoomGrid
    {
        explicit RoomGrid(const Room& r) : nx(int(r.w/cellSize)),ny(int(r.d/cellSize)),last(r.top?12:11) {}
        int nx,ny,last;
        int index(int x,int y,int z) const { return ((z+1)*ny+y)*nx+x; }
        int size() const { return index(0,0,last+1); }
        bool allowed(const Room&,int x,int y,int z) const;
        std::string starter(const Room&) const;
        bool compile(const RoomCatalog&,Room&,const std::string&) const;
    };
}
