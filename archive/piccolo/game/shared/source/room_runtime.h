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
        // Semantic entry point: Materials/Furniture/Plan/Interact/Confirm/Cancel/Menu map onto the
        // workspace keys; Action::Local falls through to key(request.key). True when consumed.
        bool command(Controls::Request request);
        // Ids of every reachable furniture piece, nearest first.
        std::vector<std::string> targetIds() const;
        // Pins the target to a reachable id; an empty id restores the nearest-target default.
        bool selectTarget(std::string_view id);
        Piccolo::Vector3 targetPosition(std::string_view id) const;
        HeldItem heldItem() const;
        // True while the open draft differs from the saved room (either stage).
        bool dirty() const;
        bool available(int key) const {return !designing() || decor.available(key,catalog,draft);}
        // Ids (locale keys) of the open action list; selectAction activates one by id.
        std::vector<std::string> actionIds() const {return builder.actionIds();}
        bool selectAction(const std::string& id)
        {
            if (!actionsOpen() || !builder.selectAction(id)) return false;
            applyMenuCommand();
            return true;
        }
        // Explore: aiming at editable furniture opens its action list in the workspace.
        bool openTargetActions();
        bool actionsOpen() const {return editing && builder.menuOpen();}
        bool modal() const {return editing || usingPiece;}
        bool designing() const {return editing && !building;}
        bool decorating() const {return designing() && !decor.browsing();}
        Controls::Mode controlMode() const
        {
            if (actionsOpen()) return Controls::Mode::Quick;
            if (designing()) return decor.controlMode();
            return building?Controls::Mode::Plan:Controls::Mode::Room;
        }
        bool canBuild() const {return editable() && !rooms[current].room.plot;}
        bool editable() const {return current!=SIZE_MAX && rooms[current].room.editable;}
        bool hasTarget() const {return target!=SIZE_MAX;}
        bool multipleTargets() const {return reachable.size()>1;}
        bool cycleTarget();
        std::string targetHint() const;
        Piccolo::Vector3 targetPosition() const;
        const std::string& targetId() const;
        bool draw(float x,float y,float width,float height);
        const std::vector<RoomState>& states() const {return rooms;}
    private:
        using Objects=std::vector<Piccolo::GObjectID>;
        // Builds the objects of a layout into ids. With "keep" (object name -> live id of the
        // previous build) every unchanged piece, lamp and finish strip reuses its object;
        // consumed entries are erased from keep, the rest are stale and left to the caller.
        bool build(Piccolo::Level&,const RoomState&,Objects&,bool preview=false,std::map<std::string,Piccolo::GObjectID>* keep=nullptr);
        // Live objects of a previous build keyed by object name; the input of a retained build.
        std::map<std::string,Piccolo::GObjectID> namesOf(const Objects& ids) const;
        bool buildShell(Piccolo::Level&,const Room&,Objects&);
        void installShell(Piccolo::Level&,const Room&,Objects);
        std::map<std::string,Objects> shells;
        std::set<std::string> conflicts;
        bool apply(RoomState next);
        void showDraft();
        void clearDraft();
        void close(bool stash=true);
        struct Hinge { std::weak_ptr<Piccolo::GObject> object; float phase=0; bool opening=true; };
        std::vector<Hinge> hinges;
        void animateStorage(float dt);
        void interact();
        void openActions(bool exiting);
        void enter(bool grid);
        void discard();
        void savePlan(bool furnish);
        void applyMenuCommand();
        bool resumed=false;
        enum class Menu { None, Actions, Exit };
        Menu menu=Menu::None;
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
        std::map<std::string,Piccolo::GObjectID> stagedByName;
        Room stagedRoom;
        std::vector<Piece> stagedPieces;
        std::set<std::string> liftedIds;
        // Committed objects by name, one per room; an edit that leaves a piece untouched keeps its object.
        std::vector<std::map<std::string,Piccolo::GObjectID>> committed;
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
