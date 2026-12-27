#pragma once
#include "runtime/function/story/story.h"
#include "runtime/function/story/story_stage.h"
#include "runtime/function/animation/animation_system.h"
#include "street_map.h"
#include "room.h"
#include "room_actor.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/navigation/navigation_grid.h"
#include "runtime/function/physics/physics_scene.h"
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace Piccolo
{
    class Level;
    class GObject;
    class RenderCamera;
    class TransformComponent;
} // namespace Piccolo

namespace Narusaka
{
    struct StreetSettings
    {
        std::string story_url;
        bool        can_switch_layer {};
        static StreetSettings fromLevel(const Piccolo::Level& level);
    };

    class NearbyTargets
    {
    public:
        using Entry=std::pair<std::string,Piccolo::Vector3>;
        const std::vector<Entry>& targets() const { return entries; }
        bool selectTarget(std::string_view id);
        void begin() { entries.clear(); nearest=focus=0; }
        void add(const std::string& id,const Piccolo::Vector3& point,bool closer);
        bool finish();
        const std::string& id() const;
        const Piccolo::Vector3& position() const;
    private:
        std::vector<Entry> entries;
        std::string selected;
        size_t nearest=0,focus=0;
    };

    class StreetDemo
    {
    public:
        enum class Action
        {
            None,
            Talk,
            Previous,
            Next,
            Confirm,
            First,
            Second,
            Third,
            Fourth,
            Fifth,
            Sixth,
            Seventh,
            Eighth,
            Ninth,
            Skip
        };
        StreetDemo(const Piccolo::Level& level, const std::string& story_url, unsigned seed = std::random_device {}());
        ~StreetDemo();
        StreetDemo(const StreetDemo&) = delete;
        StreetDemo& operator=(const StreetDemo&) = delete;
        void               tick(Piccolo::Level& level, float dt, Action action);
        void               draw(float x, float y, float width, float height) const;
        void drawChatter(Piccolo::RenderCamera& camera, Piccolo::Vector2 origin, Piccolo::Vector2 size) const;
        void               toggleMap() { m_map.toggle(); }
        void cycleDestination();
        const StreetMap& map() const { return m_map; }
        bool               talking() const { return m_story.timeline().active() || !m_story.speaker().empty(); }
        const std::string& state() const { return m_story.state(); }
        Piccolo::StoryRuntime& story() { return m_story; }
        const Piccolo::StoryRuntime& story() const { return m_story; }
        std::shared_ptr<Piccolo::StoryRuntime> gameState() const { return m_error.empty() ? m_state : nullptr; }
        const std::string& error() const { return m_error; }
        void resetAfterLoad(const Piccolo::Level& level);
        void holdCamera() const;
        void stopWalkers();
        void scroll(int direction);
        const std::string& nearby() const { return m_candidates.id(); }
        const Piccolo::Vector3& nearbyPosition() const { return m_candidates.position(); }
        const auto& targets() const { return m_candidates.targets(); }
        bool selectTarget(std::string_view id) { return m_candidates.selectTarget(id); }
        const std::string& residentLine() const { return m_lineText; }
        bool reload(const Piccolo::Level& level, Json definition, std::string& error);

        // Interior seating bridge for RoomRuntime (see room_actor.h).
        void setRooms(const RoomCatalog* catalog, const std::vector<RoomState>* rooms)
        {
            endPlayerPose();
            for (auto& resident : m_people) releaseSeat(resident);
            m_seats.setRooms(catalog, rooms);
            invalidateRoutes();
        }
        bool seatBusy(const std::string& room, const std::string& piece) const
        {
            return m_seats.seatBusy(room, piece);
        }
        void refreshRoom(const RoomState& state)
        {
            for (auto& resident:m_people)
                if (resident.seat && resident.seat->state==&state) releaseSeat(resident);
            m_seats.refresh(state);
            invalidateRoutes();
        }
        const RoomNavigation* interior(Piccolo::Vector3 p) const {return m_seats.interior(p);}
        bool beginPlayerPose(const std::shared_ptr<Piccolo::Level>& level,const RoomState& state,const Piece& piece)
        { return level && m_seats.beginPlayerPose(level,state,piece); }
        void endPlayerPose() { m_seats.endPlayerPose(); }
        void tickPlayerPose(float dt) { m_seats.tickPlayerPose(dt); }
        bool playerPosing() const { return m_seats.posing(); }

    private:
        struct Resident
        {
            std::weak_ptr<Piccolo::GObject> object;
            Piccolo::Vector3                home, spawn;
            float                           range, width;
            double                          speed;
            Piccolo::NavigationGrid         grid;
            std::vector<Piccolo::Vector3>   path;
            size_t                          actor;
            uint32_t                        body {Piccolo::s_invalid_rigidbody_id};
            std::vector<Piccolo::Vector3>   route;
            bool                            posing {};
            std::unique_ptr<Piccolo::CharacterController> animal;
            float                           radius {.3f};
            // Seating claim from RoomActor, plus the stand point while walking there.
            const RoomActor::Claim*         seat {};
            bool                            seatSeated {};
            float                           seatTime {};
        };
        const Piccolo::CharacterController& walker(const Resident& person) const
        {
            return person.animal ? *person.animal : m_walker;
        }
        bool turn(Resident& person, Piccolo::PhysicsScene& scene, Piccolo::TransformComponent& pose,
                  const Piccolo::Quaternion& rotation, Piccolo::Vector3 from, Piccolo::Vector3 to);
        float separation(const Resident& person, size_t other) const;
        struct Exchange
        {
            size_t a, b;
            Json lines;
        };
        StreetDemo() = default;
        void bind(const Piccolo::Level& level, Json definition);
        void sequence(Resident& resident, Piccolo::StoryRuntime::RoutineProgress& progress, const Json& slot,
                      Piccolo::Level& level, size_t index, float dt, float speed);
        bool travel(Resident& resident, Piccolo::Level& level, size_t index, const Piccolo::Vector3& goal,
                    float distance);
        void stopPoses();
        // Resident seating, driven from the tick loop: claim a nearby npc-usable
        // seat for idle roam/stay residents, walk to it, sit, and release on any
        // routine change or interruption.
        void seatResidents(Piccolo::Level& level, size_t index, Resident& resident, float dt, float speed);
        void releaseSeat(Resident& resident);
        std::string m_lineText;
        std::set<std::string> m_inside;
        std::map<std::string,std::shared_ptr<const Piccolo::AnimationClip>> m_gestures;
        void updateChatter(float dt, const Piccolo::Vector3& facing);
        std::vector<Exchange> m_exchanges;
        const Exchange* m_chat {};
        bool m_chat_ready {};
        size_t m_line {}, m_next_chat {};
        float m_chat_timer {.7f};
        void                         releaseBodies();
        void                         syncBodies();
        std::weak_ptr<Piccolo::PhysicsScene> m_scene;
        int                          nextChoice(int from, int step) const;
        void                         respond(Action action);
        std::mt19937                 m_rng;
        Piccolo::CharacterController m_walker {Piccolo::Capsule {}};
        std::vector<Resident>        m_people;
        std::vector<Piccolo::Vector3> m_positions;
        std::vector<float> m_radii;
        std::vector<Piccolo::PhysicsHitInfo> m_hits;
        RoomActor                     m_seats;
        StreetMap                    m_map;
        void invalidateRoutes()
        {
            m_map.invalidate();
            for (auto& resident:m_people) {resident.route.clear(); resident.path.clear();}
        }
        size_t                       m_destination {};
        std::string                  m_observation;
        float                        m_readTime {};
        std::shared_ptr<Piccolo::StoryRuntime> m_state = std::make_shared<Piccolo::StoryRuntime>();
        Piccolo::StoryRuntime&       m_story {*m_state};
        Piccolo::StoryStage          m_stage;
        NearbyTargets m_candidates;
        std::string m_error;
        int                          m_choice {-1};
        mutable Json m_choiceSource,m_choiceRows;
        mutable int m_choiceIndex=-2;
        mutable std::uint64_t m_choiceVersion{};
        mutable int                  m_scroll {};
        mutable std::optional<int>   m_clickedChoice;
        float                        m_distance {};
    };
} // namespace Narusaka
