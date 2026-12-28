#pragma once
#include "room.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Narusaka
{
    // Smart snapping for free-standing furniture: a spatial index over the pieces of one storey,
    // ranked candidates (neighbour edges and centre lines, room walls, the plain cell centre),
    // hysteresis against aim jitter, and guide lines with the measured distance for the UI.
    // Pure logic, no imgui. Coordinates are room-local x/y.
    struct SnapGuide
    {
        RoomPose a{}, b{};          // distance line from the free target to the snapped position
        RoomPose edgeA{}, edgeB{};  // the shared edge or alignment line, when `edge` is set
        bool edge=false;
        float distance=0;           // metres from the free target to the snapped position
        std::string label;          // what was snapped to: a piece name, "前墙"... or "格"
    };
    struct SnapResult
    {
        float x=0, y=0, angle=0;    // pose to use
        bool snapped=false;         // false when only the cell centre applied or nothing was near
        SnapGuide guide;            // valid when snapped
    };
    class SnapEngine
    {
    public:
        static constexpr float reach=0.45f;   // capture radius around the free target
        // Drops all state so a new session starts clean.
        void reset();
        // Clears the held candidate so the nearest target wins again (hand released, snapping toggled).
        void cancel();
        // (Re)indexes the pieces of one storey; call whenever the layout or storey changes.
        void rebuild(const RoomCatalog&, const RoomState&, int storey);
        // True for furniture the engine handles: free-standing pieces, not building parts placed by
        // snapBuilding, wall hangings, windows or pieces that ride on a surface.
        static bool applies(const Furniture&);
        // Ranks the candidates around the free target and returns the pose to use. `ignore` lists the
        // pieces that move together with `moving`. With `enabled` false the target passes through
        // after the plain cell alignment only.
        SnapResult solve(RoomPose free,float angle,const Furniture& moving,const Room& room,
                         bool enabled=true,const std::set<std::string>* ignore=nullptr);
        // Cycles the ranked list (the plain cell centre is the last entry, i.e. snapping off). The
        // chosen key is kept across frames while it stays in the list.
        void next();
        void previous();
        void rank(RoomPose free,float angle,const Furniture& moving,const Room& room,
                 const std::set<std::string>* ignore);
        int index() const {return cursor_;}
        int count() const {return int(candidates_.size());}
        bool snapped() const {return active_;}
        const SnapGuide& guide() const {return guide_;}
        // Label of the candidate the cursor points at, for the cycle hint.
        const std::string& label() const
        {
            static const std::string empty;
            return candidates_.empty()?empty:candidates_[size_t(cursor_)].label;
        }
    private:
        struct Entry {float x,y,hx,hy,angle; std::string id,type;};
        struct Candidate
        {
            float x,y,distance;
            std::string key,label;
            bool grid=false,edge=false;
            RoomPose edgeA{},edgeB{};
        };
        std::vector<Entry> entries_;
        std::vector<int> marks_;
        int stamp_=0;
        std::map<std::pair<int,int>,std::vector<int>> cells_;
        std::vector<Candidate> candidates_;
        std::string held_;        // key of the candidate held on to (hysteresis or a hand cycle)
        bool cycling_=false;
        int cursor_=0;
        bool active_=false;
        SnapGuide guide_{};
    };
}
