// Smart snapping edge cases for BuildingTopologySmoke: spatial index lookups, ranked candidates,
// hysteresis against aim jitter, pass-through, cycling off onto the cell centre, and `applies`.
#include "room.h"
#include "room_snapping.h"
#include <cmath>
#include <stdexcept>
#include <string>

using namespace Narusaka;

void snappingCases(const RoomCatalog& catalog,const Room& lot)
{
    auto require=[&](bool ok,const char* why) {if (!ok) throw std::runtime_error(why);};

    // An empty plot: nothing to snap against but the cell centre, and walls do not exist outdoors.
    {
        RoomState state{lot,{}};
        SnapEngine snap;
        snap.rebuild(catalog,state,0);
        const auto& f=catalog.furniture.at("chair");
        const auto hit=snap.solve({lot.w/4,lot.d/4,0,0},0,f,lot);
        require(!hit.snapped,"empty plot has nothing to snap to");
        require(hit.x==lot.w/4 && hit.y==lot.d/4,"free target passes through at its own centre");
    }
    // A closed room: the shell gives four wall targets and the index still holds every piece.
    {
        Room room=lot;room.plot=false;room.w=6;room.d=5;room.height=2.8f;room.shell.wall=.125f;
        RoomState state{room,{}};
        state.layout.pieces.push_back(Piece{"bed","bed","",0,1});
        SnapEngine snap;
        snap.rebuild(catalog,state,0);

        // Aim near the left wall: flush against it, within reach only.
        const auto& f=catalog.furniture.at("chair");
        auto hit=snap.solve({-room.w/2+.5f,2.5f,0,0},0,f,room);
        require(hit.snapped,"aim within reach of the left wall snaps");
        require(std::abs(hit.x+room.w/2-room.shell.wall-f.w/2)<.001f,"flush against the inner wall line");
        // Far from every wall and the neighbour: only the cell centre applies.
        hit=snap.solve({1.55f,room.d/2,0,0},0,f,room);
        require(!hit.snapped,"a target far from walls and pieces does not snap");
        // Ignore set: the neighbour is not a target while it moves together.
        std::set<std::string> ignore{"bed"};
        hit=snap.solve({.85f,1,0,0},0,f,room);
        require(hit.snapped && hit.x==.75f && hit.guide.edge,"neighbour edge not indexed");
        hit=snap.solve({.85f,1,0,0},0,f,room,true,&ignore);
        require(!hit.snapped,"ignored pieces hold no candidates");
    }
    // Hysteresis: small jitter around a snapped target keeps the same result.
    {
        Room room=lot;room.plot=false;room.w=6;room.d=5;room.height=2.8f;room.shell.wall=.125f;
        RoomState state{room,{}};
        SnapEngine snap;
        snap.rebuild(catalog,state,0);
        const auto& f=catalog.furniture.at("chair");
        const auto first=snap.solve({-room.w/2+.4f,2.5f,0,0},0,f,room);
        const auto jitter=snap.solve({-room.w/2+.4f+.08f,2.5f-.08f,0,0},0,f,room);
        require(first.snapped && jitter.snapped && std::abs(first.x-jitter.x)<.001f,"jitter keeps the held target");
    }
    // Cycling: `next` walks the list and the last entry, the cell centre, means snapping off.
    {
        Room room=lot;room.plot=false;room.w=6;room.d=5;room.height=2.8f;room.shell.wall=.125f;
        RoomState state{room,{}};
        SnapEngine snap;
        snap.rebuild(catalog,state,0);
        const auto& f=catalog.furniture.at("chair");
        const auto& near=snap.solve({-room.w/2+.4f,2.5f,0,0},0,f,room);
        require(near.snapped && snap.count()>=2,"list has a wall target and the cell centre");
        for (int i=1;i<snap.count();++i) snap.next();
        const auto off=snap.solve({-room.w/2+.4f,2.5f,0,0},0,f,room);
        require(!off.snapped && !snap.snapped(),"cycling onto the last entry turns snapping off");
        snap.next();
        require(snap.solve({-room.w/2+.4f,2.5f,0,0},0,f,room).snapped,"cycling wraps back onto a real target");
    }
    // Pass-through: with snapping disabled only the plain cell alignment applies.
    {
        Room room=lot;room.plot=false;room.w=6;room.d=5;room.height=2.8f;room.shell.wall=.125f;
        RoomState state{room,{}};
        SnapEngine snap;
        snap.rebuild(catalog,state,0);
        const auto& f=catalog.furniture.at("chair");
        const auto hit=snap.solve({-room.w/2+.4f,2.5f,0,0},0,f,room,false);
        require(!hit.snapped,"disabled snapping passes the target through");
    }
    // `applies`: building parts, wall hangings and windows are out of scope; free furniture is in.
    {
        const auto& f=catalog.furniture;
        require(!SnapEngine::applies(f.at("build_wall")),"building parts are not snapped");
        for (const auto& [id,def]:f)
            if (def.mount=="wall" || def.windowHeight)
                require(!SnapEngine::applies(def),"wall hangings and windows are not snapped");
    }
}
