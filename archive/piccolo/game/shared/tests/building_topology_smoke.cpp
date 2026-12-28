#include "building_topology.h"
#include "room_runtime.h"
#include "test_world.h"
#include <algorithm>
#include <cmath>
#include <iostream>

using namespace Narusaka;
void structureCases(const RoomCatalog&,const Room&);
void snappingCases(const RoomCatalog&,const Room&);
void incrementalCases(const RoomCatalog&,const Room&);
void storeyToolsCases(const RoomCatalog&,const Room&);
void constructionViewCases(const RoomCatalog&,const Room&);
void groupCases(const RoomCatalog&,const Room&);
namespace Narusaka {void finishCases(const RoomCatalog&,const Room&);}
static void require(bool ok,const std::string& why) { if (!ok) throw std::runtime_error(why); }

int main(int argc,char** argv)
{
    if (argc!=2) return 1;
    Tests::TestWorld world(argv[1]);
    RoomCatalog catalog;
    require(catalog.load(world.ctx.m_config_manager->getAssetFolder()),"catalog");
    const RoomState* plot=nullptr;
    RoomRuntime runtime;
    require(runtime.bind(world.level,world.ctx.m_config_manager->getAssetFolder()),"runtime");
    for (const auto& state:runtime.states()) if (state.room.plot) {plot=&state;break;}
    require(plot,"no plot in street scene");
    const auto& lot=plot->room;
    structureCases(catalog,lot);
    snappingCases(catalog,lot);
    incrementalCases(catalog,lot);
    finishCases(catalog,lot);
    storeyToolsCases(catalog,lot);
    constructionViewCases(catalog,lot);
    groupCases(catalog,lot);

    // An empty plot is all outdoors, bounded by nothing.
    {
        RoomState empty{lot,{}};
        BuildingTopology topo(catalog,empty);
        require(topo.storeys()==1 && topo.width()==24 && topo.depth()==40,"plot size");
        require(topo.region(0,12,20)==-1 && topo.kind(0,12,20)==BuildingTopology::Outdoor,"empty plot is outdoors");
        require(topo.count()==0 && !topo.wall(0,0,0),"no regions or walls");
        int x=-1,y=-1;
        require(topo.cell(0,lot.w/2-.1f,lot.d/2,x,y) && x==23 && !topo.cell(0,lot.w,0,x,y),"cell lookup");
    }
    // A single storey residence: the shell, a west room behind two interior walls.
    {
        RoomState house{lot,residence(catalog,lot,false)};
        require(catalog.validate(lot,house.layout).empty(),"blueprint");
        BuildingTopology topo(catalog,house);
        require(topo.storeys()==1,"one storey");
        const int hall=topo.region(0,18,5),west=topo.region(0,6,20);
        require(hall>=0 && west>=0 && hall!=west && topo.count()==2,"hall and west room");
        require(topo.area(hall)==topo.cells(hall).size() && topo.area(hall)+topo.area(west)>400,"room areas");
        require(topo.inside(0,18,5) && !topo.inside(0,12,20),"floor cells inside, wall cells outside");
        require(topo.wall(0,3,39) && topo.wall(0,3,0) && topo.wall(0,0,20) && topo.wall(0,23,20),"perimeter walls");
        require(topo.wall(0,12,20) && topo.wall(0,10,9) && topo.wall(0,10,32),"interior walls");
        require(!topo.wall(0,18,5) && !topo.wall(-1,18,5) && !topo.wall(0,24,20) && !topo.wall(0,18,40),"open air and bounds");
        const auto outer=topo.portals(hall),inner=topo.portals(west);
        require(outer.doors==3 && outer.windows==3,"hall: street door plus two landing doors");
        require(inner.doors==2 && inner.windows==0,"west room: two doors, no glazing");
        require(topo.links(west)==2 && topo.links(hall)==3 && topo.links(-1)==0 && topo.area(-1)==0,"links");
        // Street door in front, glazing at the back.
        const int street=topo.openingAt(0,0,.125f);
        require(street>=0 && !topo.openings()[street].window,"street door");
        const int glass=topo.openingAt(0,0,9.875f);
        require(glass>=0 && topo.openings()[glass].window,"back window");
        require(topo.openingAt(0,-1.5f,2.375f)>=0,"landing door in the cross wall");
        require(topo.openingAt(0,0,2)==-1 && topo.openingAt(1,0,.125f)==-1,"no opening indoors or above");
        // Every opening sits on a wall segment that carries it.
        for (size_t i=0;i<topo.openings().size();++i)
        {
            const auto& o=topo.openings()[i];
            require(o.segment<int(topo.segments().size()) && topo.host(o.piece)==o.segment,"opening host");
            const auto carried=topo.openings(o.segment);
            require(std::find(carried.begin(),carried.end(),int(i))!=carried.end(),"opening listed by host");
        }
        // Wall index: the front wall is found near the door, the open hall is not.
        require(!topo.segments(0,-1,0,1,.25f).empty() && topo.segments(0,2,12,4,16).empty(),"wall segments by box");
        require(topo.segments(1,-1,0,1,2).empty(),"no walls above the house");
        require(!topo.segments(0,0,3.125f,.25f,7.125f).empty(),"interior wall found by box");
        // Neighbours across the interior wall from the hall side.
        int around[4];
        topo.neighbours(0,13,20,around);
        require(around[2]==west && around[3]==hall,"neighbours across the interior wall");
        topo.neighbours(0,18,39,around);
        require(around[1]==-1 && around[0]==hall,"neighbours at the perimeter");
    }
    // Two storeys: a flight joins the rooms; removing it leaves the upper floor isolated.
    {
        RoomState house{lot,residence(catalog,lot,true)};
        require(catalog.validate(lot,house.layout).empty(),"two storey blueprint");
        BuildingTopology topo(catalog,house);
        require(topo.storeys()==2,"two storeys");
        const int lower=topo.region(0,18,5),upper=topo.region(1,18,5),upWest=topo.region(1,6,20);
        require(lower>=0 && upper>=0 && upper!=lower && upWest>=0 && upWest!=upper,"regions per storey");
        require(topo.flights().size()==1,"one flight");
        const auto& flight=topo.flights()[0];
        require(flight.lower==lower && flight.upper==upper,"flight joins the halls");
        require(topo.portals(lower).flights==1 && topo.portals(upper).flights==1 && topo.portals(upWest).flights==0,"flight links");
        require(topo.kind(0,18,20)==BuildingTopology::Stairs && !topo.wall(0,18,20),"stair cells are not walls");
        require(topo.kind(1,18,20)==BuildingTopology::Stairs && topo.region(1,18,20)==-1,"stairwell open above");
        require(topo.region(1,18,5)==upper && topo.region(0,18,5)==lower,"storeys are separate");
        auto sealed=house;
        sealed.layout.pieces.erase(std::remove_if(sealed.layout.pieces.begin(),sealed.layout.pieces.end(),[](const Piece& p){return p.type=="build_stairs";}),sealed.layout.pieces.end());
        BuildingTopology cut(catalog,sealed);
        require(cut.flights().empty() && cut.portals(cut.region(1,18,5)).flights==0,"no flight after removal");
    }
    // Replace the street door with two full-width wall segments.
    {
        RoomState house{lot,residence(catalog,lot,false)};
        for (auto& p:house.layout.pieces) if (p.type=="build_door" && p.y<.2f)
        {
            p.type="build_wall_4";p.x=-.5f;
            Piece right=p;right.x=.5f;right.id+="_right";
            house.layout.pieces.push_back(right);break;
        }
        require(catalog.validate(lot,house.layout).empty(),"sealed door");
        BuildingTopology topo(catalog,house);
        const int hall=topo.region(0,18,5);
        require(topo.portals(hall).doors==2 && topo.links(hall)==2,"street door removed");
        require(topo.openingAt(0,0,.125f)==-1,"door opening gone");
    }
    // Shell rooms: whole footprint floored, modules become walls and openings.
    for (const auto& state:runtime.states())
    {
        const auto& r=state.room;
        if (r.plot) continue;
        BuildingTopology topo(catalog,state);
        require(topo.storeys()>=r.floor && topo.count()>=1,r.id+" has a room");
        bool walls=false,door=false;
        for (const auto& m:r.modules)
        {
            int x=-1,y=-1;
            const float px=m.x;
            if (topo.cell(0,px,m.y,x,y) && topo.wall(0,x,y)) walls=true;
            if (m.kind=="door" && topo.cell(0,px,m.y,x,y))
            {
                int above[4]; topo.neighbours(0,x,y,above);
                door=above[0]==-1 && above[1]>=0;
            }
        }
        require(walls,r.id+" module walls");
        require(door==r.hasDoor(),r.id+" shell door");
        for (int n=0;n<topo.count();++n) require(topo.area(n)>0,"positive area");
    }
    std::cout<<"ok\n";
    return 0;
}
