#include "room_actor.h"
#include "room.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/motor/motor_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    using namespace Piccolo;

    namespace
    {
        const Piece* find(const Layout& layout,const std::string& id)
        {
            for (const auto& p:layout.pieces) if (p.id==id) return &p;
            return nullptr;
        }
        // The district's shared flat skeleton, in topological order.
        const char* BONES[13] = {"hips","chest","head","RArm","RElbow","RThigh","RKnee","RShoe",
                                 "LArm","LElbow","LThigh","LKnee","LShoe"};
        constexpr float DEGREES = .01745329252f;

        // Quaternion from pitch (X), roll (Y), yaw (Z); the same half-angle
        // convention the motions.py clip baker uses.
        Quaternion jointRotation(float pitch, float roll, float yaw)
        {
            const float x = pitch * .5f, y = roll * .5f, z = yaw * .5f;
            const float a = std::cos(x), b = std::cos(y), c = std::cos(z);
            const float i = std::sin(x), j = std::sin(y), k = std::sin(z);
            return {a*b*c + i*j*k, i*b*c - a*j*k, a*j*c + i*b*k, a*b*k - i*j*c};
        }

        // One clip of 25 looping frames sampling pose(t), t = (frame%24)*pi/12.
        // pose rows are {pitch,roll,yaw} per bone, dz rides only on hips.
        std::shared_ptr<const AnimationClip> makeClip(const float pose[13][3])
        {
            auto clip = std::make_shared<AnimationClip>();
            clip->total_frame = 25;
            clip->node_count  = 13;
            clip->node_channels.resize(13);
            for (int bone = 0; bone < 13; ++bone)
            {
                auto& channel = clip->node_channels[bone];
                channel.name = BONES[bone];
                channel.rotation_keys.resize(25);
                channel.position_keys.resize(25);
                channel.scaling_keys.resize(25, Vector3(1, 1, 1));
            }
            for (int frame = 0; frame < 25; ++frame)
            {
                const float t = (frame % 24) * Math_PI / 12.f;
                const float breath = std::sin(t);
                for (int bone = 0; bone < 13; ++bone)
                {
                    auto& channel = clip->node_channels[bone];
                    float pitch = pose[bone][0], roll = pose[bone][1], yaw = pose[bone][2];
                    // A touch of life on the upper body, like the idle clip.
                    if (bone == 1)  pitch += .014f * breath;
                    if (bone == 2)  pitch -= .012f * breath;
                    channel.rotation_keys[frame] = jointRotation(pitch, roll, yaw);
                    channel.position_keys[frame] = Vector3::ZERO;
                }
            }
            return clip;
        }

    }

    void RoomActor::buildClips()
    {
        if (m_sleep) return;
        const float sleep[13][3] = {
            {-Math_PI/2}, {.025f}, {.18f},
            {-.045f,.13f}, {-.12f}, {-.09f,.045f}, {.16f}, {-.04f},
            {-.045f,-.13f}, {-.12f}, {-.09f,-.045f}, {.16f}, {-.04f}
        };
        m_sleep=makeClip(sleep);
    }

    const std::shared_ptr<const AnimationClip>& RoomActor::restClip(const Claim& seat,float scale)
    {
        if (seat.def->action=="sleep") return m_sleep;
        // Cache by seat height in rig millimetres. Both leg segments are .392 m;
        // the thigh pivot is .016 m below the hips and the ankle .10 m above the sole.
        const int height=std::lround(1000*seat.def->seat/scale);
        auto& clip=m_seatedClips[height];
        if (clip) return clip;
        const float drop=(height*.001f-.016f)/.392f;
        const float thigh=-std::acos(std::clamp(drop-1.f,-.32f,.16f));
        const float shin=-std::acos(std::clamp(drop-std::cos(thigh),0.f,1.f));
        const float sit[13][3] = {
            {0}, {.075f}, {-.05f},
            {-.26f,.055f}, {-1.08f}, {thigh}, {shin-thigh}, {-shin},
            {-.26f,-.055f}, {-1.08f}, {thigh}, {shin-thigh}, {-shin}
        };
        clip=makeClip(sit);
        return clip;
    }

    RoomPose RoomActor::restPose(const Claim& seat,float scale) const
    {
        const auto& state=*seat.state;
        const auto& f=*seat.def;
        auto p=worldPose(state.room,localPose(*m_catalog,state.room,state.layout,*seat.piece));
        const float a=p.angle*DEGREES;
        // Bed anchors locate the pillow, not the pelvis. Leave room for the crown.
        float y=f.seatY;
        if (f.action=="sleep") y=std::min(0.f,std::max(y+.72f*scale,.90f*scale-f.d/2));
        p.x+=f.seatX*std::cos(a)-y*std::sin(a);
        p.y+=f.seatX*std::sin(a)+y*std::cos(a);
        p.z+=f.seat+((f.action=="sleep"?.13f:.10f)-.9f)*scale;
        p.angle+=f.seatYaw;
        return p;
    }

    void RoomActor::setRooms(const RoomCatalog* catalog, const std::vector<RoomState>* rooms)
    {
        m_catalog = catalog;
        m_rooms   = rooms;
        m_seats.clear();
        navigation.clear();
        m_player  = nullptr;
        m_level.reset();
        if (catalog && rooms)
        {
            buildClips();
            for (const auto& state : *rooms) addSeats(state);
        }
    }

    const RoomNavigation* RoomActor::interior(Vector3 p) const
    {
        for (const auto& [state,nav]:navigation) if (state->room.plot && nav.inside(p)) return &nav;
        return nullptr;
    }

    void RoomActor::addSeats(const RoomState& state)
    {
        // Only pieces added, removed or moved are re-rasterized; the grid is kept otherwise.
        navigation[&state].update(*m_catalog,state);
        for (const auto& piece : state.layout.pieces)
        {
            const auto found = m_catalog->furniture.find(piece.type);
            if (found == m_catalog->furniture.end()) continue;
            const auto& def = found->second;
            if (def.action != "sit" && def.action != "sleep") continue;
            const auto key=state.room.id + '\n' + piece.id;
            RoomPose world = worldPose(state.room, localPose(*m_catalog, state.room, state.layout, piece));
            Seat seat;
            seat.state = &state;
            seat.piece = &piece;
            seat.def   = &def;
            for (int side : {0,1,-1,2})
            {
                const float angle=(world.angle+90*side)*DEGREES;
                const float reach=.45f+(side%2 ? def.w : def.d)*.5f;
                seat.stand={world.x+std::sin(angle)*reach,world.y-std::cos(angle)*reach,world.z+.03f,world.angle};
                const auto point=roomLocal(state.room,seat.stand);
                if (std::abs(point.x)<state.room.w*.5f-.5f && point.y>.5f && point.y<state.room.d-.5f &&
                    !m_catalog->blocked(state,point,.32f)) { seat.accessible=true; break; }
            }
            m_seats.insert_or_assign(key,seat);
        }
        // Seats whose piece left the layout or lost its action go; holders are released by the caller.
        const RoomState* owner=&state;
        for (auto it=m_seats.begin();it!=m_seats.end();)
            if (it->second.state==owner && !find(state.layout,it->first.substr(it->first.find('\n')+1))) it=m_seats.erase(it); else ++it;
    }

    auto RoomActor::findSeat(const RoomState& state, const Piece& piece) -> Seat*
    {
        const auto it = m_seats.find(state.room.id + '\n' + piece.id);
        return it == m_seats.end() ? nullptr : &it->second;
    }

    bool RoomActor::seatBusy(const std::string& room, const std::string& piece) const
    {
        const auto it = m_seats.find(room + '\n' + piece);
        return it != m_seats.end() && (it->second.person || it->second.player);
    }

    void RoomActor::refresh(const RoomState& state)
    {
        // The piece vector was replaced: every seat pointer of this room is stale. Claims held
        // on it are dropped first (StreetDemo releases the resident through refreshRoom).
        if (m_player && m_player->state==&state) { m_player=nullptr; m_level.reset(); }
        for (auto it=m_seats.begin();it!=m_seats.end();)
            if (it->second.state==&state) it=m_seats.erase(it); else ++it;
        navigation.erase(&state);
        addSeats(state);
    }

    bool RoomActor::beginPlayerPose(const std::shared_ptr<Level>& level, const RoomState& state, const Piece& piece)
    {
        auto* seat = findSeat(state, piece);
        if (!seat || seat->person || seat->player) return false;
        buildClips();
        auto player = level->getCurrentActiveCharacter().lock();
        if (!player) return false;
        auto object = player->getObject().lock();
        if (!object) return false;
        auto* anim  = object->tryGetComponent(AnimationComponent);
        auto* pose  = object->tryGetComponent(TransformComponent);
        if (!anim || !pose) return false;
        auto* motor = object->tryGetComponent(MotorComponent);

        seat->player = true;
        m_player     = seat;
        m_level      = level;
        m_return     = player->getPosition();
        m_posePhase  = 0.f;

        const float scale=object->tryGetComponent(MeshComponent)->skinHeightScale();
        const auto world=restPose(*seat,scale);
        m_playerClip=restClip(*seat,scale);
        m_returnRotation=pose->getRotation();
        m_restRotation=Quaternion(Radian(world.angle * DEGREES), Vector3::UNIT_Z);
        anim->setLocomotionRatio(0);
        anim->poseGesture(m_playerClip,0.f);
        m_rest={world.x,world.y,world.z};
        pose->setPosition(m_rest);
        pose->setRotation(m_restRotation);
        player->setPosition(m_rest);
        pose->tick(0);
        if (motor) motor->resetMotion(m_rest);
        return true;
    }

    void RoomActor::tickPlayerPose(float dt)
    {
        auto level=m_level.lock();
        auto player=level ? level->getCurrentActiveCharacter().lock() : nullptr;
        auto object=player ? player->getObject().lock() : nullptr;
        if (!object || !m_player) return;
        m_posePhase=std::fmod(m_posePhase+dt*.25f,1.f);
        object->tryGetComponent(AnimationComponent)->poseGesture(m_playerClip,m_posePhase);
        auto* pose=object->tryGetComponent(TransformComponent);
        pose->setPosition(m_rest);
        pose->setRotation(m_restRotation);
        pose->tick(0);
        player->setPosition(m_rest);
    }

    void RoomActor::endPlayerPose()
    {
        if (!m_player) return;
        const auto seat  = m_player;
        m_player         = nullptr;
        seat->player     = false;
        const auto level = m_level.lock();
        m_level.reset();
        if (!level) return;
        auto player = level->getCurrentActiveCharacter().lock();
        if (!player) return;
        auto object = player->getObject().lock();
        if (!object) return;
        if (auto* anim = object->tryGetComponent(AnimationComponent)) anim->resetPlayback();
        auto* pose = object->tryGetComponent(TransformComponent);
        if (pose)
        {
            pose->setPosition(m_return);
            pose->setRotation(m_returnRotation);
            player->setPosition(m_return);
            pose->tick(0);
        }
        if (auto* motor = object->tryGetComponent(MotorComponent))
            motor->resetMotion(pose ? pose->getPosition() : Vector3::ZERO);
    }

    const RoomActor::Claim* RoomActor::claim(size_t person, Vector3 from)
    {
        if (!m_catalog || !m_rooms) return nullptr;
        Seat* best = nullptr;
        float bestSquared = 4.2f * 4.2f; // stay within a short walk of where they stand
        for (auto& [_, seat] : m_seats)
        {
            if (seat.person || seat.player || !seat.accessible || std::abs(seat.stand.z-from.z)>.45f) continue;
            if (!seat.piece->npc || seat.piece->locked) continue;
            const auto delta = Vector3(seat.stand.x, seat.stand.y, 0) - Vector3(from.x, from.y, 0);
            const float squared = delta.squaredLength();
            if (squared < bestSquared) { best = &seat; bestSquared = squared; }
        }
        if (!best) return nullptr;
        best->person = person;
        return best;
    }

    void RoomActor::release(size_t person)
    {
        for (auto& [_, seat] : m_seats)
            if (seat.person == person) seat.person = 0;
    }

    bool RoomActor::seated(size_t person) const
    {
        for (const auto& [_, seat] : m_seats)
            if (seat.person == person) return true;
        return false;
    }
}
