#pragma once
#include "room.h"
#include "runtime/core/math/vector3.h"
#include "runtime/resource/res_type/data/animation_clip.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Piccolo
{
    class Level;
}

namespace Narusaka
{

    // Runtime seating layer shared by the player and residents: a seat registry
    // over the live room catalog, procedurally generated sit/sleep clips on the
    // shared flat 13-bone skeleton, the player's modal pose lifecycle, and NPC
    // seat claims for the resident tick loop. StreetDemo owns one instance,
    // forwards the public room API onto it, and drives resident travel itself.
    class RoomActor
    {
    public:
        struct Claim // handed to the resident loop; valid until released
        {
            const RoomState* state {};
            const Piece*     piece {};
            const Furniture* def {};
            RoomPose         stand; // free-space approach point in front of the seat
        };

        void setRooms(const RoomCatalog* catalog, const std::vector<RoomState>* rooms);
        bool seatBusy(const std::string& room, const std::string& piece) const;
        void refresh(const RoomState& state);

        // Player pose lifecycle (RoomRuntime calls these through StreetDemo).
        bool beginPlayerPose(const std::shared_ptr<Piccolo::Level>& level, const RoomState& state, const Piece& piece);
        void tickPlayerPose(float dt);
        void endPlayerPose();
        bool posing() const { return m_player != nullptr; }

        // Resident seat lifecycle. claim() finds and reserves the closest free
        // npc-usable sit/sleep seat to "from" (null result = none within reach);
        // release() frees it. seated() reports whether a claim is held.
        const Claim* claim(size_t person, Piccolo::Vector3 from);
        void         release(size_t person);
        bool         seated(size_t person) const;

        // Runtime-generated clips for the shared flat skeleton.
        const std::shared_ptr<const Piccolo::AnimationClip>& sitClip() const { return m_sit; }
        const std::shared_ptr<const Piccolo::AnimationClip>& sleepClip() const { return m_sleep; }
        const RoomCatalog* catalog() const { return m_catalog; }

    private:
        struct Seat : Claim
        {
            bool accessible {};
            size_t           person {}; // resident index + 1; 0 = free
            bool             player {}; // player sits or holds a reservation
        };
        const RoomCatalog*            m_catalog {};
        const std::vector<RoomState>* m_rooms {};
        std::map<std::string, Seat>   m_seats; // key: room id + '\n' + piece id
        std::shared_ptr<const Piccolo::AnimationClip> m_sit, m_sleep;
        std::weak_ptr<Piccolo::Level> m_level;
        Piccolo::Vector3 m_return, m_rest;
        Seat*                         m_player {};
        float                         m_posePhase {};
        void   addSeats(const RoomState& state);
        Seat*  findSeat(const RoomState& state, const Piece& piece);
        void   buildClips();
    };
}
