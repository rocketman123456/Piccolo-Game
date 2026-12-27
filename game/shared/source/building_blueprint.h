#pragma once
#include "room.h"

namespace Narusaka
{
    // Coordinates relative to a grid vertex. Descendants keep their parent-local pose.
    struct BuildingBlueprint
    {
        Layout parts;
        bool mirror=false; // Applied before pasting: reflects X about the origin.
        std::string capture(const RoomCatalog&,const RoomState&,int storey,int x,int y,int u,int v);
        // Copies the given root pieces (ids) with their descendants; coordinates become relative to the lowest left corner.
        std::string capturePieces(const RoomCatalog&,const RoomState&,int storey,const std::vector<std::string>& roots);
        std::string paste(const RoomCatalog&,const RoomState&,RoomState&,int storey,int x,int y,int turns,
                          const std::vector<RoomPose>& occupants={}) const;
    };

    // A saved blueprint with its library card: name, category, thumbnail geometry and material counts.
    struct BlueprintCard
    {
        struct Rect { float x,y,w,d,angle; bool structure; };
        std::string file, name, category;
        size_t count=0;
        float width=0,height=0;
        std::vector<Rect> rects;
        std::map<char,int> materials;            // finish characters -> cell faces
        std::map<std::string,int> items;         // furniture name -> pieces
    };
    // Includes uncategorized layouts at the library root and named layouts in category subdirectories.
    std::vector<BlueprintCard> blueprintLibrary(const RoomCatalog&,const std::filesystem::path& directory);
    // Writes the layout with its library name and category; name must not be blank.
    bool saveBlueprintCard(const RoomCatalog&,const std::filesystem::path& directory,const std::string& name,
                           const std::string& category,const Layout&);
}
