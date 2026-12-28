#pragma once
#include "room.h"
#include <optional>
#include "runtime/core/math/vector3.h"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Narusaka
{
    bool obstructs(const Furniture&,RoomPose,RoomPose,float);
    // Snapshot of a committed layout. Each cell links only to supported neighbours
    // on its own floor and, at a landing, the other end of the same flight.
    // Cells remember the pieces holding them, so update() re-rasterizes only the
    // pieces that were added, removed or moved since the previous build.
    class RoomNavigation
    {
    public:
        using Point=Piccolo::Vector3;
        void build(const RoomCatalog&,const RoomState&);
        // Applies the layout difference to the grid: pieces whose placement is
        // unchanged keep their cells. A changed shell, footprint or storey count
        // falls back to a full build.
        void update(const RoomCatalog&,const RoomState&);
        // World-space waypoints. A null destination seeks the nearest ground exit.
        bool route(Point from,const Point* to,std::vector<Point>& path) const;
        bool inside(Point p) const;
        // Diagnostics for the last build()/update(): cells whose walkability
        // changed and pieces that were rasterized.
        size_t changedCells() const {return changed;}
        size_t rasterized() const {return touched;}
        int storeys() const {return floors;}
        bool walkable(Point world) const;
    private:
        std::optional<Room> room;
        int width{},depth{},plane{},floors{};
        struct Cell
        {
            // Blocking piece records, slab records supporting the cell, stair landings.
            std::vector<int32_t> blockers,slabs;
            int landings=0;
            int up=-1,down=-1;
                // Supported by a slab or landing, or by the floor of a non-plot room.
            bool open() const {return (slabs.size() || landings || !plot) && blockers.empty();}
            bool plot=false;
        };
        std::vector<Cell> cells;
        std::vector<int> ramps;
        // A piece as last rasterized, its local pose and the cells it holds.
        struct Trace { Piece piece; RoomPose pose; Furniture def; std::vector<int32_t> held; std::vector<int> bottoms; int32_t id=0; };
        std::map<std::string,Trace> traces;
        int32_t nextId=1;
        size_t changed=0,touched=0;
        int index(RoomPose p) const;
        RoomPose center(int i) const;
        void block(int cell,Trace&);
        void rasterize(const RoomCatalog&,Trace&);
        void release(const Trace&);
        void refreshRamps();
    };
}
