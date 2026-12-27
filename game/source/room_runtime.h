#pragma once
#include "room_panel.h"
#include "room_build_ui.h"
#include "runtime/function/framework/object/object_id_allocator.h"
#include <memory>
#include <set>
#include "runtime/core/math/vector3.h"

namespace Piccolo { class Level; class GObject; }
namespace Narusaka
{
    class StreetDemo;
    class RoomRuntime
    {
    public:
        bool bind(const std::shared_ptr<Piccolo::Level>& level,const std::filesystem::path& directory,const RoomState* preview=nullptr);
        void attach(StreetDemo& demo);
        void detach();
        void tick(float dt);
        bool key(int key);
        bool modal() const {return editing || usingPiece;}
        bool draw(float x,float y,float width,float height);
        const std::vector<RoomState>& states() const {return rooms;}
    private:
        using Objects=std::vector<Piccolo::GObjectID>;
        bool build(Piccolo::Level&,const RoomState&,Objects&);
        bool buildShell(Piccolo::Level&,const Room&,Objects&);
        void installShell(Piccolo::Level&,const Room&,Objects);
        std::map<std::string,Objects> shells;
        std::set<std::string> conflicts;
        bool apply(RoomState next);
        void close();
        void interact();
        void actions();
        void notify(std::string text);
        RoomCatalog catalog;
        std::vector<RoomState> rooms;
        std::vector<Objects> objects;
        struct Hidden { std::weak_ptr<Piccolo::GObject> object; bool mesh,body; };
        std::vector<Hidden> hidden;
        std::vector<std::pair<std::weak_ptr<Piccolo::GObject>,Piccolo::Vector3>> lights;
        std::weak_ptr<Piccolo::Level> world;
        StreetDemo* actors=nullptr;
        std::filesystem::path folder;
        RoomState draft;
        RoomPanel panel;
        RoomBuildUI builder;
        Piccolo::UIDocument prompt;
        bool building=false;
        size_t current=SIZE_MAX,target=SIZE_MAX;
        std::vector<size_t> reachable;
        bool manualTarget=false;
        bool editing=false,usingPiece=false,posing=false;
        float timeout=0;
        std::string notice;
    };
}
