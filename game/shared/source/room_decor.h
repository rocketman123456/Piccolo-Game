#pragma once
#include "room.h"
#include <memory>

namespace Narusaka
{
    class RoomDecor
    {
    public:
        RoomDecor();
        ~RoomDecor();
        void reset();
        void setOccupants(std::vector<RoomPose> positions);
        void aim(RoomPose foot,RoomPose forward);
        const RoomState& scene(const RoomState& draft) const;
        bool moving(const Piece&) const;
        int storey() const;
        bool takeRebuild();
        void key(int key);
        bool draw(float x,float y,float width,float height,const RoomCatalog&,RoomState& draft,const std::string& notice);
        bool cancelled() const;
        bool browsing() const;
    private:
        struct State;
        std::unique_ptr<State> state;
    };
}
