#include "building_finish.h"
#include "building_edit.h"
#include <stdexcept>
namespace Narusaka
{
    void finishCases(const RoomCatalog& catalog,const Room& lot)
    {
        auto check=[](bool ok){if(!ok) throw std::runtime_error("invalid finish operation");};
        check(catalog.materials.size()>=2);
        const char a=catalog.materials.begin()->first,b=catalog.materials.rbegin()->first;
        Piece wall;wall.type="build_wall_4";wall.x=lot.w/2+lot.w/4;wall.y=lot.d/2;
        const auto& wf=catalog.furniture.at(wall.type);const int cells=int(std::lround(wf.w/Room::cell));
        // Trim alone, without any finish, is valid, crops and rotates.
        check(validFinish(catalog,wall));
        FinishHit hit{0,1,1};
        check(!finishPaint(catalog,wall,{0,cells,1},FinishLayer::Crown,a) && wall.trim.empty());
        check(!finishPaint(catalog,wall,hit,FinishLayer::Grain,'X') && wall.trim.empty());
        check(finishPaint(catalog,wall,hit,FinishLayer::Crown,a) && validFinish(catalog,wall) && wall.finish.empty());
        check(finishSample(wall,hit,FinishLayer::Skirt)==' ' && finishSample(wall,{0,1,0},FinishLayer::Crown)==' ');
        wall.trim.back()='#';check(!validFinish(catalog,wall));wall.trim.back()=' ';
        rotateFinish(wall,1);check(finishSample(wall,{0,1,0},FinishLayer::Crown)==a);
        cropFinish(wall,cells,1,0,1,1);wall.type="build_wall";check(wall.trim.size()==6 && finishSample(wall,{0,0,0},FinishLayer::Crown)==a);
        wall.locked=true;check(!finishPaint(catalog,wall,{0,0,1},FinishLayer::Skirt,b));wall.locked=false;
        // Erasing keeps other trims on the same cell and face.
        check(finishPaint(catalog,wall,{0,0,0},FinishLayer::Dado,b) && finishPaint(catalog,wall,{0,0,0},FinishLayer::Crown,' '));
        check(finishSample(wall,{0,0,0},FinishLayer::Dado)==b && finishSample(wall,{0,0,0},FinishLayer::Crown)==' ');
        Piece slab;slab.type="build_floor";slab.x=lot.w/2;slab.y=lot.d/2;
        const auto& ff=catalog.furniture.at(slab.type);const int n=int(std::lround(ff.w/Room::cell)),m=int(std::lround(ff.d/Room::cell));
        const int first=m>1?m:0;
        check(finishPaint(catalog,slab,{0,first},FinishLayer::Grain,'X') && finishPaint(catalog,slab,{0,0},FinishLayer::Ceiling,a));
        if(n==m){rotateFinish(slab,1);check(finishSample(slab,{0,n-2},FinishLayer::Grain)=='Y' && finishSample(slab,{0,n-1},FinishLayer::Ceiling)==a);}
        // Replacement touches materials only, never grain.
        RoomState state;state.room=lot;state.layout.pieces={wall,slab};
        check(replaceFinish(catalog,state,0,b,' ')>0);
        check(finishSample(state.layout.pieces[0],{0,0,0},FinishLayer::Dado)==' ' && finishSample(state.layout.pieces[1],{0,n-2},FinishLayer::Grain)!=' ');
        Piece roof{"roof","build_roof","",.125f,.125f};
        state.layout.pieces.push_back(roof);
        auto ceiling=finishHit(catalog,state,0,int(lot.w/Room::cell)/2,0,0,FinishLayer::Ceiling);
        check(ceiling.piece==2 && finishPaint(catalog,state.layout.pieces[2],ceiling,FinishLayer::Ceiling,a));
        check(validFinish(catalog,state.layout.pieces[2]) && state.layout.pieces[2].trim==std::string(1,a));
        Piece door;door.type="build_door";
        check(finishPaint(catalog,door,{},FinishLayer::Frame,a) && door.trim==std::string(1,a) && validFinish(catalog,door));
        check(finishSample(door,{},FinishLayer::Frame)==a);
    }
}
