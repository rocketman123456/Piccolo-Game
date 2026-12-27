#pragma once
#include "room.h"
#include <vector>

namespace Narusaka
{
    // Cell snapshot of a committed room, for editors and navigation.
    // Cells are indexed from the room's lower-left corner; cell (x,y) is
    // centred at ((x+.5)*cell-r.w/2,(y+.5)*cell) in room-local metres.
    class BuildingTopology
    {
    public:
        // Gap: a door or window cell. Doors join the regions on either side.
        enum Kind { Empty, Floor, Outdoor, Wall, Stairs, Gap };
        explicit BuildingTopology(const RoomCatalog&,const RoomState&);
        // Enclosed room >= 0; -1 for walls, openings, stair ramps, air and the outdoors.
        int region(int storey,int x,int y) const;
        int area(int region) const;
        // Doors, windows and flights joining a region to another region or the outside.
        // Windows only count for shell rooms.
        int links(int region) const;
        bool wall(int storey,int x,int y) const;
        Kind kind(int storey,int x,int y) const;
        bool inside(int storey,int x,int y) const;
        int storeys() const { return levels; }
        int width() const { return nx; }
        int depth() const { return ny; }
        int count() const { return int(sizes.size()); }
        // Walkable: floor or a door.
        bool walkable(int storey,int x,int y) const;
        // Cells of a region in reading order (y, then x).
        std::vector<int> cells(int region) const;
        // Cell centre in room-local metres.
        void center(int x,int y,float& px,float& py) const;
        // Cell containing a room-local point; false when outside the footprint.
        bool cell(int storey,float px,float py,int& x,int& y) const;
        struct Segment { int storey; float x0,y0,x1,y1; int piece; }; // piece<0: room shell
        struct Opening { int storey,piece,segment; float x,y,width; bool window; }; // piece<0: room shell
        struct Flight { int piece,lower,upper; }; // regions at the foot and head
        struct Portals { int doors=0,windows=0,flights=0; };
        const std::vector<Segment>& segments() const { return lines; }
        const std::vector<Opening>& openings() const { return holes; }
        const std::vector<Flight>& flights() const { return stairs; }
        Portals portals(int region) const;
        // Solid wall centre lines crossing a room-local axis-aligned box.
        std::vector<int> segments(int storey,float x0,float y0,float x1,float y1) const;
        // Doors and windows carried by a wall segment.
        std::vector<int> openings(int segment) const;
        int openingAt(int storey,float px,float py) const;
        // Wall segment carrying an edge piece, or -1.
        int host(int piece) const;
        // Regions sharing a wall with this cell (-1 for the outdoors), one per side: -y,+y,-x,+x.
        void neighbours(int storey,int x,int y,int out[4]) const;
    private:
        struct Bucket { std::vector<int> walls,holes; };
        int nx{},ny{},levels{},plane{};
        std::vector<unsigned char> kinds;    // Kind per cell
        std::vector<int> ids;                // region per cell
        std::vector<int> sizes;              // cells per region
        std::vector<Portals> counts;         // per region
        std::vector<Segment> lines;
        std::vector<Opening> holes;
        std::vector<Flight> stairs;
        std::vector<int> hosts;              // per layout piece
        std::vector<std::vector<int>> carried; // openings per segment
        std::vector<Bucket> buckets;         // 1m grid over the footprint
        int bx{},by{};
        static constexpr float tile=1.f;
        int index(int storey,int x,int y) const { return (storey*ny+y)*nx+x; }
        int bucketIndex(float px,float py) const;
    };
}
