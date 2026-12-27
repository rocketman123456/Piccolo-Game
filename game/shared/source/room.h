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
    };
    inline void alignFurniture(Piece& p,const Furniture& f)
    {
        const float a=p.angle*.01745329252f,c=std::abs(std::cos(a)),s=std::abs(std::sin(a));
        p.x=snapCenter(p.x,c*f.w+s*f.d);
        p.y=snapCenter(p.y,c*f.d+s*f.w);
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
        static constexpr float spacing(int grid) { return cell/(2<<grid); }
        static float snap(float value,int grid) { return std::round(value/spacing(grid))*spacing(grid); }
        float hang(float z,float h,int grid) const
        {
            const float step=spacing(grid),low=std::ceil(.1f/step)*step;
            const float high=std::floor((ceilingZ()-h)/step+.0001f)*step;
            return std::max(low,std::min(high,snap(z,grid)));
        }
    };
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
        void attach(const RoomState&, Piece&, RoomPose target, bool snapEdges=true, int grid=0) const;
        std::string validate(const Room&, const Layout&, const std::vector<RoomPose>& occupants = {}) const;
        bool read(const std::filesystem::path&, RoomState&) const;
        bool save(const std::filesystem::path&, const RoomState&) const;
        bool blocked(const RoomState&, RoomPose local, float radius) const;
    };
    inline constexpr const char* materials[]={"build_wall","build_window","build_door","build_floor","build_roof","build_stairs"};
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
    Layout housePlan(const Room&,bool twoStoreys);
    RoomPose localPose(const RoomCatalog&, const Room&, const Layout&, const Piece&);
    RoomPose worldPose(const Room&, RoomPose local);
    RoomPose roomLocal(const Room&, RoomPose world);
    bool sameLayout(const Layout&, const Layout&);
    bool mayEdit(const RoomState& before, const RoomState& after);
    bool mayRestore(const RoomState& before, const RoomState& after);
}
