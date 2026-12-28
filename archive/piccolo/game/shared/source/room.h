#pragma once
#include "construction_grid.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Narusaka
{
    struct Furniture
    {
        std::string id, name, model, action, mount;
        float w, d, h, seat, surface;
        bool solid;
        int stock;
        float seatX=0, seatY=0, seatYaw=0;
        bool structure=false;
        float inset=0;
        struct Collider {float x,y,z,w,d,h,pitch;};
        std::vector<Collider> colliders;
        bool stackable=false;
        int windowHeight=0;
    };
    struct Piece
    {
        std::string id, type, parent;
        float x = 0, y = 0, angle = 0;
        bool on = false;
        std::map<std::string,int> contents;
        std::string event;
        bool locked = false;
        bool npc = true;
        bool fromBag = false;
        float wallHeight = 1.55f;
        int storey = 0;
        int sill = 2; // Window bottom in wall-grid cells above this storey.
        // Surface finish of a build_wall/build_floor piece: 3 bytes per wall-width or floor cell, row-major.
        // Horizontal pieces list -Y/+Y/floor, vertical ones -X/+X/floor; a space keeps the built material.
        std::string finish;
        std::string trim,group;
    };
    inline void alignFurniture(Piece& p,const Furniture& f,const Furniture* support=nullptr)
    {
        const float a=p.angle*.01745329252f,c=std::abs(std::cos(a)),s=std::abs(std::sin(a));
        auto axis=[](float v,float extent,float length,float inset) {
            if (length==0) return snapCenter(v,extent);
            const float half=std::ceil(extent/cellSize-.0001f)*cellSize/2;
            const float limit=length/2-half-std::ceil(inset/cellSize-.0001f)*cellSize;
            if (limit<=0) return 0.f;
            return std::clamp(snapCenter(v+length/2,extent)-length/2,-limit,limit);
        };
        const float inset=support?support->inset:0;
        p.x=axis(p.x,c*f.w+s*f.d,support?support->w:0,inset);
        p.y=axis(p.y,c*f.d+s*f.w,support?support->d:0,inset);
    }
    struct Block
    {
        float x = 0, y = 0, z = 0, w = 0, d = 0, h = 0;
        unsigned color = 0;
        char material = 0;
    };
    struct Room
    {
        std::string id, building, scene, preset, style;
        int floor = 1, stairs = 0;
        float x = 0, y = 0, z = 0, yaw = 0, w = 0, d = 0, height = 0, door = 0;
        bool editable = false;
        std::string source;
        std::vector<Block> blocks;
        bool top=false, custom=false;
        std::string courses;
        struct Geometry
        {
            float wall, ceiling, doorWidth, doorDepth, doorHeight, stairWidth, flight, landing;
        } shell{};
        float ceilingZ() const { return height-shell.ceiling; }
        float stairStart() const { return std::floor((d-shell.flight)*2)*cellSize; }
        float stairEnd() const { return stairStart()+shell.flight; }
        bool plot=false;
        struct Module {std::string kind;float x,y,w,d;};
        std::vector<Module> modules;
        bool hasDoor() const { return !plot && floor==1; }
        static constexpr int maxStoreys=16;
        static constexpr float playerRadius=.30f;
        static constexpr float cell=cellSize;
        float hang(float z,float h) const
        {
            constexpr float step=cell,low=cell;
            const float high=std::floor((ceilingZ()-h)/step+.0001f)*step;
            return std::max(low,std::min(high,std::round(z/cell)*cell));
        }
    };
    inline int maxSill(const Furniture& f) {return int(std::lround(f.h/Room::cell))-f.windowHeight-1;}
    inline float wallLevel(const Room& r,const Furniture& f,float z)
    {
        if (f.windowHeight) return std::clamp(int(std::round(z/Room::cell)),1,maxSill(f))*Room::cell;
        return r.hang(z,f.h);
    }
    // Degrees, positive looking up. Keep sub-cell motion, but never bank travel past a stop.
    inline float pitchedHeight(const Room& room,const Furniture& f,float height,float pitch,float& anchor)
    {
        constexpr float step=6.f;
        const float cells=(pitch-anchor)/step;
        const int n=std::abs(cells)>.65f?int(std::round(cells)):0;
        const float next=n?wallLevel(room,f,height+n*Room::cell):height;
        anchor+=n*step;
        if (next!=height+n*Room::cell || (pitch>anchor && next==wallLevel(room,f,next+Room::cell)) ||
            (pitch<anchor && next==Room::cell)) anchor=pitch;
        return next;
    }
    struct Layout
    {
        std::vector<Piece> pieces;
        std::map<std::string,int> stock;
    };
    struct RoomState { Room room; Layout layout; };
    struct RoomPose { float x, y, z, angle; };
    struct RoomCatalog
    {
        std::map<std::string,Furniture> furniture;
        struct Material { std::string label; unsigned color; };
        std::map<char,Material> materials;
        std::vector<Room> rooms;
        std::map<std::string,std::string> styles, presets;
        std::map<std::string,std::map<std::string,std::string>> variants;
        std::map<std::string,Layout> templates;
        std::map<std::string,Room> templateRooms;
        std::filesystem::path root;
        bool load(const std::filesystem::path& assetRoot);
        Layout layout(const Room&) const;
        Layout generate(const Room&, const std::string& preset, const std::string& style) const;
        void attach(const RoomState&, Piece&, RoomPose target, bool snapEdges=true) const;
        std::string validate(const Room&, const Layout&, const std::vector<RoomPose>& occupants = {}) const;
        bool read(const std::filesystem::path&, RoomState&) const;
        bool save(const std::filesystem::path&, const RoomState&) const;
        // Layout-only fragments use the same format, without shell checks.
        bool readBlueprint(const std::filesystem::path&, Layout&) const;
        bool saveBlueprint(const std::filesystem::path&, const Layout&) const;
        bool blocked(const RoomState&, RoomPose local, float radius) const;
    };
    inline bool isWindow(const std::string& type) {return type.rfind("build_window",0)==0;}
    inline std::string windowType(int width,int height)
    {
        if (width==8 && height==6) return "build_window";
        return "build_window_"+std::to_string(width)+"_"+std::to_string(height);
    }
    inline constexpr const char* materials[]={"build_wall","build_window","build_door","build_floor","build_roof","build_stairs"};
    inline constexpr const char* floorTiles[]={"build_floor_1","build_floor_2","build_floor_3","build_floor"};
    inline constexpr const char* wallWidths[]={"build_wall","build_wall_2","build_wall_3","build_wall_4"};
    inline const char* const* buildingSizes(const std::string& type)
    {
        if (type.rfind("build_floor",0)==0) return floorTiles;
        if (type.rfind("build_wall",0)==0) return wallWidths;
        return nullptr;
    }
    bool buildingPart(const Furniture&);
    // Borrows edge and stair pieces from a stable layout for the duration of a placement pass.
    struct HouseGrid
    {
        explicit HouseGrid(const Room&);
        int nx,ny;
        bool previewStairs=false;
        bool stairBlocked(const RoomCatalog&,const Room&,const Layout&,const Piece&,int i,int j) const;
        std::vector<unsigned char> cells;
        std::vector<const Piece*> structures;
        std::string add(const Room&,const Furniture&,const Piece&);
        std::string check(const RoomCatalog&,const Room&,const Layout&) const;
    };
    std::string validatePlacement(const RoomCatalog&,const Room&,const Layout&,const std::vector<RoomPose>&,const HouseGrid* fixed=nullptr);
    bool coversCell(RoomPose,const Furniture&,RoomPose cell,float step);
    bool fillFloor(const RoomCatalog&,RoomState&,int storey);
    void openStairwell(const RoomCatalog&,Layout&,const Piece&);
    void snapBuilding(const Room&,const Furniture&,Piece&);
    Layout residence(const RoomCatalog&,const Room&,bool twoStoreys);
    RoomPose localPose(const RoomCatalog&, const Room&, const Layout&, const Piece&);
    RoomPose worldPose(const Room&, RoomPose local);
    RoomPose roomLocal(const Room&, RoomPose world);
    bool samePiece(const Piece&, const Piece&);
    bool sameLayout(const Layout&, const Layout&);
    bool mayEdit(const RoomState& before, const RoomState& after);
    bool mayRestore(const RoomState& before, const RoomState& after);
}
