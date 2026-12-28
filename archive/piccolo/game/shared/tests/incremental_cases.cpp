#include "room_navigation.h"
#include "room_actor.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace Narusaka;
namespace
{
    void check(bool ok,const std::string& why) {if (!ok) throw std::runtime_error("incremental: "+why);}
    std::vector<char> grid(const RoomNavigation& nav,const Room& r)
    {
        std::vector<char> out;
        for (float z=0;z<r.height*(nav.storeys());z+=r.height)
            for (float y=Room::cell/2;y<r.d;y+=Room::cell)
                for (float x=-r.w/2+Room::cell/2;x<r.w/2;x+=Room::cell)
                {
                    const auto p=worldPose(r,{x,y,z,0});
                    out.push_back(nav.walkable({p.x,p.y,p.z+.03f})?'#':'.');
                }
        return out;
    }
}
void incrementalCases(const RoomCatalog& c,const Room& lot)
{
    RoomState s{lot,c.layout(lot)};
    RoomNavigation nav;
    nav.build(c,s);
    check(nav.rasterized()>0,"initial build rasterizes");
    // Nothing changed: no piece is touched and no cell flips.
    nav.update(c,s);
    check(nav.rasterized()==0 && nav.changedCells()==0,"unchanged layout re-rasterizes nothing");
    // Paint/switch edits are not geometry.
    if (!s.layout.pieces.empty()) s.layout.pieces.front().on=!s.layout.pieces.front().on;
    nav.update(c,s);
    check(nav.rasterized()==0 && nav.changedCells()==0,"cosmetic edit re-rasterizes nothing");

    // Move the first slab one cell sideways: only it is re-rasterized, the grid follows, undo restores it.
    const auto before=grid(nav,lot);
    size_t slab=0;
    while (slab<s.layout.pieces.size() && c.furniture.at(s.layout.pieces[slab].type).mount!="slab") ++slab;
    check(slab<s.layout.pieces.size(),"lot has a slab");
    const float ox=s.layout.pieces[slab].x;
    s.layout.pieces[slab].x+=Room::cell;
    nav.update(c,s);
    check(nav.rasterized()==1,"moved slab is the only rasterized piece");
    RoomNavigation fresh; fresh.build(c,s);
    check(grid(nav,lot)==grid(fresh,lot),"update equals build after move");
    s.layout.pieces[slab].x=ox;
    nav.update(c,s);
    check(grid(nav,lot)==before,"undo restores the grid");

    // A solid body blocks cells near it and nowhere else; removing it restores them.
    {
        Piece box{"incremental_box","chair"};box.fromBag=true;
        box.x=0;box.y=lot.d/2;
        s.layout.pieces.push_back(box);
        nav.update(c,s);
        check(nav.rasterized()==1 && nav.changedCells()>0,"solid piece blocks cells");
        fresh.build(c,s);
        check(grid(nav,lot)==grid(fresh,lot),"update equals build with blocker");
        const auto blocked=grid(nav,lot);
        size_t diff=0;
        for (size_t i=0;i<blocked.size();++i) diff+=blocked[i]!=before[i];
        check(diff>0 && diff<before.size()/4,"blocker changes few cells");
        s.layout.pieces.pop_back();
        nav.update(c,s);
        check(grid(nav,lot)==before,"removing the blocker restores the grid");
        s.room.blocks.push_back({0,lot.d/2,1,1,1,2});
        nav.update(c,s);fresh.build(c,s);
        check(grid(nav,lot)!=before && grid(nav,lot)==grid(fresh,lot),"in-place shell edit missed blocker");
    }
}
