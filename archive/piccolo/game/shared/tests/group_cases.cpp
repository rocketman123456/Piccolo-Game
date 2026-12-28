#include "group_tools.h"
#include <chrono>
#include <stdexcept>

using namespace Narusaka;
namespace
{
    void need(bool ok,const char* message) {if (!ok) throw std::runtime_error(message);}
    struct LibraryDir
    {
        std::filesystem::path path;
        LibraryDir()
        {
            const auto prefix="narusaka-blueprint-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-";
            for (unsigned i=0;;++i) {path=std::filesystem::temp_directory_path()/(prefix+std::to_string(i));if (std::filesystem::create_directory(path)) break;}
        }
        ~LibraryDir(){std::error_code ec;std::filesystem::remove_all(path,ec);}
    };
}
void groupCases(const RoomCatalog& c,const Room& lot)
{
    RoomState s{lot,{}};fillFloor(c,s,0);
    const size_t base=s.layout.pieces.size();
    s.layout.pieces.push_back({"a","chair","",-1,2});
    s.layout.pieces.push_back({"b","chair","",0,2});
    const std::set<std::string> ids{"a","b"};
    RoomState grouped,moved,ungrouped;
    need(GroupTools::regroup(c,s,grouped,ids,"座椅").empty(),"create furniture group");
    need(GroupTools::transform(c,grouped,moved,ids,2,4,1).empty(),"rigid group transform");
    const auto& a=moved.layout.pieces[base];const auto& b=moved.layout.pieces[base+1];
    need(a.x==0 && a.y==2.5f && b.x==0 && b.y==3.5f && a.angle==90 && b.group=="座椅","rigid rotation about common centre");
    need(GroupTools::regroup(c,moved,ungrouped,ids,"").empty() && ungrouped.layout.pieces[base].group.empty() && ungrouped.layout.pieces.back().group.empty(),"ungroup kept membership");
    BuildingBlueprint bp;
    need(bp.capturePieces(c,grouped,0,{"a","b"}).empty(),"group fragment");
    RoomState array;
    need(GroupTools::placeCopies(c,grouped,array,bp,0,2,17,2,1,1,1).empty(),"place two copies");
    const auto& pieces=array.layout.pieces;const auto n=base+2;
    need(pieces.size()==n+4 && pieces[n].group!=pieces[base].group && pieces[n].group==pieces[n+1].group && pieces[n+2].group!=pieces[n].group && pieces[n+2].group==pieces[n+3].group,"copy merged independent groups");
    need(!GroupTools::placeCopies(c,grouped,array,bp,0,17,17,2,1,1,1).empty() && array.layout.pieces.size()==n+4,"partial array committed");
    RoomState shelf=s;
    shelf.layout.pieces.push_back({"desk","desk","",-1.625f,3.125f});
    shelf.layout.pieces.push_back({"book","book","desk",.25f,0,90});
    need(bp.capturePieces(c,shelf,0,{"desk"}).empty(),"capture supported furniture");
    bp.mirror=true;RoomState mirrored;
    need(GroupTools::placeCopies(c,shelf,mirrored,bp,0,12,22,1,1,0,0).empty(),"mirror supported furniture");
    const auto& book=mirrored.layout.pieces.back();const auto& desk=mirrored.layout.pieces[mirrored.layout.pieces.size()-2];
    need(book.parent==desk.id && desk.id!="desk" && book.x==-.25f && book.angle==-90 && localPose(c,lot,mirrored.layout,book).x==desk.x-.25f,"mirror child local pose");
    LibraryDir dir;
    need(saveBlueprintCard(c,dir.path,"会客区","客厅",bp.parts) && saveBlueprintCard(c,dir.path,"阅读区","客厅",bp.parts),"save named blueprints");
    need(!saveBlueprintCard(c,dir.path,"../outside","客厅",bp.parts),"blueprint path escaped library");
    auto cards=blueprintLibrary(c,dir.path);
    need(cards.size()==2 && cards[0].name!=cards[1].name && cards[0].category=="客厅" && cards[0].items.at(c.furniture.at("book").name)==1 && cards[0].rects.size()==2,"library lost names or attached furniture");
}
