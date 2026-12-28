#pragma once
#include "room.h"
#include "game_controls.h"
#include "gameplay.h"
#include <memory>

namespace Narusaka
{
    class RoomDecor
    {
    public:
        RoomDecor();
        ~RoomDecor();
        void reset();
        void setBlueprintDirectory(const std::filesystem::path&);
        void setOccupants(std::vector<RoomPose> positions);
        // Horizontal room heading in x/y, camera elevation in radians in z.
        void aim(RoomPose foot,RoomPose forward);
        const RoomState& scene(const RoomState& draft) const;
        bool moving(const Piece&) const;
        bool validPreview() const;
        int storey() const;
        bool takeRebuild();
        void key(int key);
        bool draw(float x,float y,float width,float height,const RoomCatalog&,RoomState& draft,const std::string& notice);
        bool cancelled() const;
        bool browsing() const;
        bool holding() const;
        bool canUndo() const;
        bool canRedo() const;
        // True while the draft differs from what was loaded or last saved.
        bool modified() const;
        // With the guard on, Esc at the top level asks for confirmation instead of exiting;
        // takeLeave() reports and clears that request.
        void guardExit(bool on);
        bool takeLeave();
        // Selects one piece (by id) as the aim target and opens its action list.
        void focus(const std::string& pieceId);
        Controls::Mode controlMode() const;
        bool canRotate(const RoomCatalog&,const RoomState&) const;
        bool canStore(const RoomState&) const;
        bool resizing() const;
        bool available(int key,const RoomCatalog&,const RoomState&) const;
        HeldItem heldItem(const RoomCatalog&) const;
        // Records an edit made outside this workspace (the grid planner) so undo crosses stages.
        void seedHistory(const RoomState& before,const RoomState& after);
    private:
        struct State;
        std::unique_ptr<State> state;
    };
}
