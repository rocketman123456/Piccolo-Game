#include "room_construction.h"

namespace Narusaka
{
    bool RoomGrid::allowed(const Room& r,int x,int y,int z) const
    {
        if (x<0 || x>=nx || y<0 || y>=ny || z< -1 || z>last) return false;
        if (z==12) return true;
        const float depth=(y+.5f)*cellSize;
        const bool stair=r.stairs && (r.stairs<0?x:nx-1-x)*cellSize<r.shell.stairWidth &&
                         depth>=r.stairStart() && depth<r.stairEnd();
        if (z<0) return !stair;
        if (r.floor==1 && y==0 && z<10 && std::abs((x+.5f-nx*.5f)*cellSize-r.door)<1.f) return false;
        return x==0 || x==nx-1 || y==0 || y==ny-1 || (!stair && z*cellSize<r.ceilingZ());
    }

    std::string RoomGrid::starter(const Room& r) const
    {
        std::string cells(size(),'.');
        for (int z=0;z<=last;++z) for (int y=0;y<ny;++y) for (int x=0;x<nx;++x)
        {
            if (z==12) cells[index(x,y,z)]='T';
            else if ((!x || !y || x==nx-1 || y==ny-1) && allowed(r,x,y,z))
            {
                const int u=(!y || y==ny-1)?x:y;
                cells[index(x,y,z)]=(z>=4 && z<9 && u%12>=3 && u%12<9)?'G':'W';
            }
        }
        return cells;
    }

    bool RoomGrid::compile(const RoomCatalog& catalog,Room& room,const std::string& cells) const
    {
        if (cells.size()!=size()) return false;
        auto remaining=cells;
        std::vector<Block> blocks;
        auto merge=[&](int base,int layers) {
            return Piccolo::mergeGridBoxes(remaining.data()+index(0,0,base),nx,ny,layers,'.',
                [&](int x,int y,int z,int a,int b,int c,char code) {
                    auto material=catalog.materials.find(code);
                    if (material==catalog.materials.end()) return false;
                    for (int k=z;k<c;++k) for (int j=y;j<b;++j) for (int i=x;i<a;++i)
                        if (!allowed(room,i,j,k+base)) return false;
                    const float h=base<0?0:(c-z)*cellSize;
                    const float bottom=base==12?room.height:z*cellSize;
                    blocks.push_back({(x+a-nx)*cellSize/2,(y+b)*cellSize/2,bottom+h/2,
                                      (a-x)*cellSize,(b-y)*cellSize,h,material->second.color,code});
                    return true;
                });
        };
        if (!merge(-1,1) || !merge(0,12) || (last==12 && !merge(12,1))) return false;
        room.blocks=std::move(blocks);
        room.courses=cells;
        room.custom=true;
        return true;
    }
}
