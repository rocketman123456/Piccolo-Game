#pragma once
#include "room_navigation.h"
#include "runtime/core/math/quaternion.h"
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
        const RoomNavigation* interior(Piccolo::Vector3 p) const;
        const RoomNavigation& navigationFor(const Claim& claim) const {return navigation.at(claim.state);}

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

        RoomPose restPose(const Claim&,float scale) const;
        const std::shared_ptr<const Piccolo::AnimationClip>& restClip(const Claim&,float scale);

    private:
        std::map<const RoomState*,RoomNavigation> navigation;
        struct Seat : Claim
        {
            bool accessible {};
            size_t           person {}; // resident index + 1; 0 = free
            bool             player {}; // player sits or holds a reservation
        };
        const RoomCatalog*            m_catalog {};
        const std::vector<RoomState>* m_rooms {};
        std::map<std::string, Seat>   m_seats; // key: room id + '\n' + piece id
        std::shared_ptr<const Piccolo::AnimationClip> m_sleep, m_playerClip;
        std::map<int,std::shared_ptr<const Piccolo::AnimationClip>> m_seatedClips;
        Piccolo::Quaternion m_returnRotation, m_restRotation;
        std::weak_ptr<Piccolo::Level> m_level;
        Piccolo::Vector3 m_return, m_rest;
        Seat*                         m_player {};
        float                         m_posePhase {};
        void   addSeats(const RoomState& state);
        Seat*  findSeat(const RoomState& state, const Piece& piece);
        void   buildClips();
    };
}
