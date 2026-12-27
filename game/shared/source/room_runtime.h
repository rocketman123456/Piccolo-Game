#pragma once
#include "room_decor.h"
#include "room_build_ui.h"
#include "runtime/function/ui/ui_document.h"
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
        bool designing() const {return editing && !building;}
        bool decorating() const {return designing() && !decor.browsing();}
        bool canBuild() const {return editable() && !rooms[current].room.plot;}
        bool editable() const {return current!=SIZE_MAX && rooms[current].room.editable;}
        bool hasTarget() const {return target!=SIZE_MAX;}
        bool multipleTargets() const {return reachable.size()>1;}
        bool cycleTarget();
        std::string targetHint() const;
        bool draw(float x,float y,float width,float height);
        const std::vector<RoomState>& states() const {return rooms;}
    private:
        using Objects=std::vector<Piccolo::GObjectID>;
        bool build(Piccolo::Level&,const RoomState&,Objects&,bool preview=false);
        bool buildShell(Piccolo::Level&,const Room&,Objects&);
        void installShell(Piccolo::Level&,const Room&,Objects);
        std::map<std::string,Objects> shells;
        std::set<std::string> conflicts;
        bool apply(RoomState next);
        void showDraft();
        void clearDraft();
        void close();
        void interact();
        std::vector<RoomPose> occupants() const;
        void prepareActions();
        void activate();
        void select(int direction);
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
        std::map<std::string,RoomState> plotDrafts;
        Objects staged;
        int stagedFloor=-1;
        bool staging=false;
        Piccolo::Vector3 entry,pickup;
        RoomBuildUI builder;
        bool building=false;
        RoomDecor decor;
        Piccolo::UIDocument strip,toast;
        struct Option { std::string text, id; bool deposit=false; };
        std::vector<Option> options;
        int selected=0;
        size_t current=SIZE_MAX,target=SIZE_MAX;
        std::vector<size_t> reachable;
        bool manualTarget=false;
        bool editing=false,usingPiece=false,posing=false;
        float timeout=0;
        std::string notice;
    };
}
