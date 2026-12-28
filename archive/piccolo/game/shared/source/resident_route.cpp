#include "street_demo.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        Vector3 position(const Json& loc)
        {
            const auto& p=loc["position"];
            return {float(p[0].number_value()),float(p[1].number_value()),float(p[2].number_value())};
        }

        // Keep the route in reverse order so reaching a waypoint is constant time.
        bool route(const Json& locations, Vector3 start, Vector3 goal, std::vector<Vector3>& result)
        {
            using Id=std::string;
            auto nearest=[&](Vector3 p){
                Id best;
                float score=std::numeric_limits<float>::infinity();
                for (const auto& [id,loc]:locations.object_items())
                {
                    const auto delta=position(loc)-p;
                    const float d=delta.squaredLength()+delta.z*delta.z*4;
                    if (d<score) {best=id;score=d;}
                }
                return best;
            };
            const Id from=nearest(start), to=nearest(goal);
            if (from.empty()) return false;
            using Candidate=std::pair<float,Id>;
            std::priority_queue<Candidate,std::vector<Candidate>,std::greater<Candidate>> queue;
            std::map<Id,Id> parent;
            std::map<Id,float> cost {{from,0}};
            queue.emplace(0,from);
            while (!queue.empty())
            {
                auto [d,id]=queue.top();queue.pop();
                if (id==to) break;
                if (cost[id]<d) continue;
                const auto& node=locations[id];
                for (const auto& ref:node["links"].array_items())
                {
                    const auto& next=ref.string_value();
                    const float distance=d+(position(node)-position(locations[next])).length();
                    if (cost.count(next) && cost[next]<=distance) continue;
                    parent[next]=id;
                    cost[next]=distance;
                    queue.emplace(distance,next);
                }
            }
            if (!cost.count(to)) return false;
            result.push_back(goal);
            for (Id id=to;;id=parent.at(id))
            {
                const auto p=position(locations[id]);
                if (p!=result.back()) result.push_back(p);
                if (id==from) break;
            }
            return true;
        }
    }

    void StreetDemo::stopPoses()
    {
        for (auto& person:m_people)
        {
            if (person.posing)
            {
                if (auto obj=person.object.lock())
                    if (auto* anim=obj->tryGetComponent(AnimationComponent)) anim->resetPlayback();
                person.posing=false;
            }
            releaseSeat(person);
        }
    }

    bool StreetDemo::travel(Resident& person,Level& level,size_t index,const Vector3& goal,float distance)
    {
        auto& p=m_positions[index];
        auto scene=m_scene.lock();
        auto& waypoints=person.route;
        if ((goal-p).length()<.04f) {waypoints.clear();return true;}
        if (waypoints.empty() && person.seat)
        {
            const auto& nav=m_seats.navigationFor(*person.seat);
            if (nav.inside(p))
            {
                if (!nav.route(p,&goal,waypoints)) {releaseSeat(person);return false;}
                std::reverse(waypoints.begin(),waypoints.end());
            }
        }
        if (waypoints.empty() && !route(m_story.definition()["locations"],p,goal,waypoints)) return false;
        while (!waypoints.empty() && (waypoints.back()-p).length()<.04f) waypoints.pop_back();
        if (waypoints.empty()) return true;
        const auto target=waypoints.back();
        auto delta=target-p;
        delta.z=0;
        const float length=delta.length();
        if (length<.0001f) return false;
        const auto direction=delta/length;
        level.requestPassage({p, direction, scene.get(), person.body});
        const float stride=std::min({distance,length,.22f});
        // Probe every step rather than assuming the authored floor height. Never step
        // across an unsupported edge or onto a counter. Keep the capsule off the ramp.
        constexpr float clearance=.03f;
        const auto advance=[&](Vector3 heading){
            Vector3 next=p+heading*stride;
            const auto floor=[&](Vector3 at,float& height){
                if (!scene->raycast(at+Vector3(0,0,.17f),-Vector3::UNIT_Z,.4f,m_hits) || m_hits.front().hit_normal.z<.9f)
                    return false;
                height=m_hits.front().hit_position.z+clearance;
                return true;
            };
            if (!floor(next,next.z))
            {
                // A ray exactly on a shared edge can miss both boxes. Require walkable
                // support on both sides before interpolating across a narrow joint.
                float before,after;
                if (!floor(next-heading*.035f,before) || !floor(next+heading*.035f,after) ||
                    std::abs(before-after)>.04f) return false;
                next.z=(before+after)*.5f;
            }
            if (std::abs(next.z-p.z)>.13f || !walker(person).canTraverse(*scene,p,next)) return false;
            for (size_t i=0;i<m_positions.size();++i)
            {
                const float gap=separation(person,i);
                if (i!=index && (m_positions[i]-next).squaredLength()<gap*gap &&
                    (m_positions[i]-next).squaredLength()<(m_positions[i]-p).squaredLength()) return false;
            }
            auto object=person.object.lock();
            auto* pose=object->tryGetComponent(TransformComponent);
            const Quaternion rotation(Radian(std::atan2(heading.x,-heading.y)),Vector3::UNIT_Z);
            if (!turn(person,*scene,*pose,rotation,p,next)) return false;
            object->tryGetComponent(AnimationComponent)->setLocomotionRatio(1);
            p=next;
            return true;
        };
        if (!advance(direction) && length>.85f)
        {
            const Vector3 side(-direction.y,direction.x,0);
            if (!advance(direction*.6f+side*.8f)) advance(direction*.6f-side*.8f);
        }
        return false;
    }

    void StreetDemo::sequence(Resident& person,StoryRuntime::RoutineProgress& progress,const Json& slot,
                              Level& level,size_t index,float dt,float speed)
    {
        const auto& def=m_story.definition();
        const auto& behavior=def["behaviors"][slot["sequence"].string_value()];
        const auto& steps=behavior["steps"].array_items();
        if (size_t(progress.step)>=steps.size())
        {
            if (!behavior["repeat"].bool_value()) return;
            progress.step=0;
        }
        const auto& step=steps[progress.step];
        const auto& op=step["op"];
        auto object=person.object.lock();
        if (op=="move" || op=="face")
        {
            const auto& id=step["target"]=="$location" ? slot["location"] : step["target"];
            const auto goal=position(def["locations"][id.string_value()]);
            if (op=="move")
            {
                if (!travel(person,level,index,goal,speed*dt)) return;
            }
            else
            {
                const auto d=goal-m_positions[index];
                if (d.x*d.x+d.y*d.y>1.e-6f)
                    if (auto scene=m_scene.lock())
                        turn(person,*scene,*object->tryGetComponent(TransformComponent),
                             Quaternion(Radian(std::atan2(d.x,-d.y)),Vector3::UNIT_Z),m_positions[index],m_positions[index]);
            }
        }
        else
        {
            const float duration=float(step["seconds"].number_value());
            if (progress.wait<=0) progress.wait=duration;
            auto* anim=object->tryGetComponent(AnimationComponent);
            if (op=="action")
            {
                anim->poseGesture(m_gestures.at(step["clip"].string_value()),1-progress.wait/duration);
                person.posing=true;
            }
            if (op=="say" && (m_positions[0]-m_positions[index]).squaredLength()<64)
                m_lineText=def["residents"][object->getName()]["label"].string_value()+"："+step["text"].string_value();
            progress.wait-=dt;
            if (progress.wait>0) return;
            if (person.posing) {anim->resetPlayback();person.posing=false;}
        }
        progress.wait=0;
        ++progress.step;
    }
}
