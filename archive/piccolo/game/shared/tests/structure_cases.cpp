#include "building_structure.h"
#include "room_transform.h"
#include "building_command.h"
#include "building_edit.h"
#include "building_topology.h"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace Narusaka;
namespace
{
    void check(bool ok,const std::string& why) {if (!ok) throw std::runtime_error("structure: "+why);}
    void apply(const RoomCatalog& c,RoomState& s,PlanCommand cmd)
    {
        RoomState out;
        const auto why=cmd.preview(c,s,out);
        check(why.empty(),why);s=std::move(out);
    }
}
void structureCases(const RoomCatalog& c,const Room& lot)
{
    using Model=BuildingStructure;
    RoomState house{lot,c.layout(lot)};
    RoomState small=house,placed;
    apply(c,small,{PlanCommand::Enclosure,0,2,2,10,12});
    RoomTransform tool;
    check(tool.select(c,small,0,5,5).empty(),"select enclosed room");
    auto error=tool.place(c,small,placed,0,15,22,1,true);
    check(error.empty(),error);
    BuildingTopology copied(c,placed);
    check(copied.count()==2 && copied.area(copied.region(0,14,22))==63,"rotated room copy");
    error=tool.place(c,small,placed,0,12,20,0,false);
    check(error.empty(),error);
    BuildingTopology shifted(c,placed);
    check(shifted.count()==1 && shifted.region(0,5,5)<0 && shifted.area(shifted.region(0,12,20))==63,"move whole room");
    const auto prior=placed.layout;
    check(!tool.place(c,small,placed,0,0,0,1,false).empty() && sameLayout(prior,placed.layout),"invalid move mutated output");
    auto lockedRoom=small;lockedRoom.layout.pieces.back().locked=true;
    check(!tool.select(c,lockedRoom,0,5,5).empty(),"locked room selected");
    apply(c,small,{PlanCommand::Enclosure,0,10,2,18,12});
    check(tool.select(c,small,0,5,5).empty(),"select shared room");
    check(!tool.place(c,small,placed,0,5,25,0,false).empty(),"detached shared wall");
    error=tool.place(c,small,placed,0,5,25,0,true);
    check(error.empty(),error);
    BuildingTopology joined(c,placed);
    check(joined.count()==3 && joined.area(joined.region(0,5,25))==63,"copy included neighbouring room");
    check(fillFloor(c,house,1),"second floor");
    apply(c,house,{PlanCommand::Enclosure,1,1,5,22,34});
    apply(c,house,{PlanCommand::Door,1,4,5,11,5});
    Piece win{"window",windowType(4,4),"",1,1.375f};win.storey=1;win.sill=4;win.fromBag=true;
    house.layout.pieces.push_back(win);
    Piece clock{"watch","clock"};clock.storey=1;clock.fromBag=true;clock.group="study";
    c.attach(house,clock,{1.9f,1.65f,1.75f,180});
    house.layout.pieces.push_back(clock);
    const auto issue=c.validate(lot,house.layout);check(issue.empty(),issue);
    Model structure(c,house.layout);
    const int id=structure.wallAt(1,0,5);
    check(id>=0 && structure.surfaces.size()==2 && structure.walls.size()==4,"slab rectangles or wall seams");
    const auto& front=structure.walls[id];
    check(front.first==-11 && front.last==10 && front.openings.size()==2 && front.hangers.size()==1,"detached opening or clock");
    RoomState moved;
    check(!PlanCommand{PlanCommand::Wall,1,6,1,6,8}.preview(c,house,moved).empty(),"wall through door");
    auto why=structure.edit(c,house,moved,id,Model::Slide,2);
    check(why.empty(),why);
    auto relocated=[&](int i)->const Piece& {
        for (const auto& p:moved.layout.pieces) if (p.id==house.layout.pieces[i].id) return p;
        throw std::runtime_error("lost attachment "+house.layout.pieces[i].id);
    };
    const auto& watch=relocated(front.hangers.front());
    check(std::abs(watch.y-clock.y-.5f)<.0001f && watch.wallHeight==clock.wallHeight && watch.group==clock.group &&
          localPose(c,lot,moved.layout,watch).z==lot.height+clock.wallHeight,"upper clock anchor");
    for (int i:front.openings) check(relocated(i).y==1.875f && relocated(i).sill==house.layout.pieces[i].sill,"door or sill");
    BuildingTopology topology(c,moved);
    check(topology.area(topology.region(1,10,14))==20*26,"corners not rejoined");
    BuildingEdit undo(house,moved);undo.apply(moved,false);check(sameLayout(moved.layout,house.layout),"resize undo");
    undo.apply(moved,true);
    auto original=moved;
    check(!structure.edit(c,house,moved,id,Model::Slide,-6).empty() && sameLayout(original.layout,moved.layout),"off-lot mutation");
    check(!structure.edit(c,house,moved,id,Model::Start,5).empty(),"cut through door");
    auto locked=house;locked.layout.pieces[front.hangers.front()].locked=true;
    check(!structure.edit(c,locked,moved,id,Model::Slide,1).empty(),"moved locked hanger");
    const int door=front.openings.front();
    why=structure.edit(c,house,moved,id,Model::MoveOpening,1,{},door);
    check(why.empty() && relocated(door).x==house.layout.pieces[door].x+.25f,"slide opening: "+why);
    check(!structure.edit(c,house,moved,id,Model::MoveOpening,9,{},door).empty(),"door crossed window");
    RoomState cross{lot,c.layout(lot)};
    apply(c,cross,{PlanCommand::Wall,0,6,10,18,10});
    cross.layout.pieces.back().finish="W  ";
    Model line(c,cross.layout);
    check(line.edit(c,cross,moved,0,Model::End,2).empty() && Model(c,moved.layout).wallAt(0,8,10)>=0,"extend endpoint");
    check(moved.layout.pieces.back().finish=="W  W  ","extension lost end face");
    check(line.edit(c,cross,moved,0,Model::Rotate,0).empty() && Model(c,moved.layout).wallAt(0,-6,22)>=0,"rotate around first cell");
    check(line.edit(c,cross,moved,0,Model::Remove,0).empty() && Model(c,moved.layout).walls.empty(),"remove wall");
    apply(c,cross,{PlanCommand::Wall,0,12,6,12,14});
    check(Model(c,cross.layout).walls.size()==3 && c.validate(lot,cross.layout).empty(),"crossing shares one cell");

    // Full-height lot: exercise every cell, including the top level and repeated storey coordinates.
    RoomState tower{lot,{}};
    for (int n=0;n<Room::maxStoreys;++n)
    {
        check(fillFloor(c,tower,n),"tower slab");
        apply(c,tower,{PlanCommand::Enclosure,n,1,1,22,38});
    }
    using namespace std::chrono;
    const auto started=steady_clock::now();
    Model all(c,tower.layout);
    const int upper=all.wallAt(15,0,38);
    check(all.surfaces.size()==16 && all.walls.size()==64 && upper>=0,"lost top storey");
    why=all.edit(c,tower,moved,upper,Model::Slide,-1);
    check(why.empty(),why);
    BuildingTopology changed(c,moved);
    check(changed.area(changed.region(15,10,10))==20*35 && changed.area(changed.region(14,10,10))==20*36,"edit leaked between floors");
    const auto ms=duration_cast<milliseconds>(steady_clock::now()-started).count();
    std::cout<<"16 storeys, "<<tower.layout.pieces.size()<<" parts, index + resize + validate + topology: "<<ms<<" ms\n";
    check(ms<1000,"single-wall edit exceeded one second");
}
