#include "street_demo.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/render_helper.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/navigation/resident_area.h"
#include "runtime/function/story/story_asset.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace Narusaka
{
    using namespace Piccolo;

    StreetSettings StreetSettings::fromLevel(const Level& level)
    {
        if (!level.getStoryUrl().empty() || !level.getTimeOfDay().empty())
            return {level.getStoryUrl(), level.getTimeOfDay() == "night"};

        // Pre-metadata street saves (including renamed copies) have the story piano trigger.
        const auto& interactions = level.interactions();
        for (size_t i = 0; i < interactions.size(); ++i)
        {
            const auto& trigger = interactions.config(i);
            if (trigger.m_id != "piano_main" || trigger.m_target != "Piano")
                continue;
            const auto objects = level.getAllGObjects();
            const bool night = std::any_of(objects.begin(), objects.end(), [](const auto& record) {
                return record.second->getName() == "NightWindows";
            });
            return {"asset/scripts/street_story.json", night};
        }
        return {};
    }

    StreetDemo::StreetDemo(const Level& level, const std::string& story_url, unsigned seed) : m_rng(seed)
    {
        Json data;
        if (loadStoryAsset(story_url,data,m_error)) bind(level,std::move(data));
    }

    void StreetDemo::bind(const Level& level,Json data)
    {
        if (!m_story.load(std::move(data), m_error))
            return;
        const auto& definition = m_story.definition();
        if (!m_stage.bind(level, definition, m_error)) return;
        for (const auto& [id,path] : definition["gestures"].object_items())
        {
            auto clip=AnimationManager::tryLoadAnimation(path.string_value());
            if (!clip) {m_error="无法读取动作："+id;return;}
            m_gestures.emplace(id,std::move(clip));
        }
        if (definition["minimap"].is_string())
            m_map.load(level, definition["minimap"].string_value());
        for (const auto& [id, object] : level.getAllGObjects())
        {
            const auto& config = definition["residents"][object->getName()];
            auto* anim = object->tryGetComponent(AnimationComponent);
            if (!anim) continue;
            const bool animal = anim->resource().skeleton_file_path == "asset/objects/narusaka/Quadruped.skeleton.json";
            if (!animal && !config.is_object()) continue;
            auto* pose = object->tryGetComponent(TransformComponent);
            if (pose)
            {
                const auto home = pose->getAuthoredTransform().m_position;
                const ResidentArea area(home, config);
                if (!area.valid())
                {
                    m_error = "居民活动区域过大，请检查 range、width 和 center_y：" + object->getName();
                    return;
                }
                const auto& name = object->getName();
                for (const auto& entry : config["routine"].array_items())
                    for (const auto& pt : entry["points"].array_items())
                        if (std::abs(pt["x"].number_value()-home.x)>area.range+.001 ||
                            std::abs(pt["y"].number_value()-area.center.y)>area.width+.001)
                        {
                            m_error = name + " / " + entry["id"].string_value() + "：路点超出活动范围，请调整范围或路点";
                            return;
                        }
                auto& progress = m_story.progress(name);
                progress.id = m_story.routine(name)["id"].string_value();
                progress.wait = m_story.routine(name)["behavior"]=="sequence" ? 0.f : float(config["wait"].number_value());
                m_people.push_back({object, area.center, home,
                                    area.range, area.width, config["speed"].number_value(), area.grid(), {}, id});
                if (animal)
                {
                    auto& person = m_people.back();
                    const auto* mesh = object->tryGetComponent(MeshComponent);
                    if (!mesh || mesh->resource().m_sub_meshes.empty())
                    {
                        m_error = "动物缺少模型：" + name;
                        return;
                    }
                    BoundingBox local;
                    const auto scale = Transform(Vector3::ZERO, Quaternion::IDENTITY, pose->getScale()).getMatrix();
                    for (const auto& part : mesh->resource().m_sub_meshes)
                    {
                        const auto path = g_runtime_global_context.m_asset_manager->getFullPath(part.m_obj_file_ref);
                        const auto& bounds = g_runtime_global_context.m_render_system->prepareMesh({path.generic_string()});
                        local.merge(BoundingBoxTransform({bounds.getMinCorner(), bounds.getMaxCorner()},
                                                         scale * part.m_transform.getMatrix()));
                    }
                    const auto center = (local.min_bound + local.max_bound) * .5f;
                    const auto extent = local.max_bound - center;
                    // Only crowd spacing needs a conservative radius through turns.
                    person.radius = std::hypot(extent.x + std::abs(center.x), extent.y + std::abs(center.y));
                    person.animal = std::make_unique<CharacterController>(AxisAlignedBox(center, extent));
                    person.animal->orientBox(pose->getRotation());
                }
            }
        }
        const auto& chatter = definition["chatter"].array_items();
        if (!chatter.empty())
        {
            // Slot zero belongs to the player in m_positions.
            std::unordered_map<std::string_view,size_t> slots;
            for (size_t i = 0; i < m_people.size(); ++i)
                slots.emplace(m_people[i].object.lock()->getName(), i+1);
            m_exchanges.reserve(chatter.size());
            for (const auto& chat : chatter)
            {
                const auto a = slots.find(chat["a"].string_value()), b = slots.find(chat["b"].string_value());
                if (a != slots.end() && b != slots.end())
                    m_exchanges.push_back({a->second,b->second,chat["lines"]});
            }
        }
        m_positions.reserve(m_people.size() + 1);
        m_radii.reserve(m_people.size() + 1);
        m_scene = level.getPhysicsScene();
        if (auto scene = m_scene.lock())
            for (auto& person : m_people)
            {
                auto* pose = person.object.lock()->tryGetComponent(TransformComponent);
                auto foot = pose->getPosition();
                if (person.animal)
                {
                    auto clear = [&](Vector3 p) { return person.animal->canTraverse(*scene,p,p); };
                    if (!clear(person.spawn))
                    {
                        // Search outward only for an obstructed authored spawn.
                        bool found = false;
                        for (int ring=1; ring<=20 && !found; ++ring)
                            for (int y=-ring; y<=ring && !found; ++y)
                                for (int x=-ring; x<=ring; ++x)
                                {
                                    if (std::max(std::abs(x),std::abs(y))!=ring) continue;
                                    auto candidate = person.spawn + Vector3(.2f*x,.2f*y,0);
                                    if (!clear(candidate)) continue;
                                    person.spawn = candidate;
                                    found = true;
                                    break;
                                }
                        if (!found) { m_error="动物出生点被建筑阻挡：" + person.object.lock()->getName(); return; }
                    }
                    if (!clear(foot))
                    {
                        foot = person.spawn;
                        pose->setPosition(foot);
                        pose->tick(0);
                    }
                }
                person.body = scene->acquireResident(person.actor, walker(person).collisionShape(), foot);
                if (person.body == s_invalid_rigidbody_id)
                {
                    m_error = "无法创建居民碰撞体";
                    releaseBodies();
                    return;
                }
            }
    }

    void StreetDemo::releaseSeat(Resident& resident)
    {
        if (!resident.seat) return;
        const auto person = size_t(&resident - m_people.data()) + 1;
        if (resident.seatSeated)
            if (auto object=resident.object.lock())
            {
                const auto& stand=resident.seat->stand;
                const Vector3 foot(stand.x,stand.y,stand.z);
                auto* pose=object->tryGetComponent(TransformComponent);
                pose->setPosition(foot);
                pose->tick(0);
                object->tryGetComponent(AnimationComponent)->resetPlayback();
                if (auto scene=m_scene.lock()) scene->moveResident(resident.body,walker(resident).collisionShape(),foot);
                if (person<m_positions.size()) m_positions[person]=foot;
                resident.posing=false;
            }
        resident.route.clear();
        resident.seatTime=-8.f;
        m_seats.release(person);
        resident.seat = nullptr;
        resident.seatSeated = false;
    }

    void StreetDemo::seatResidents(Level& level, size_t index, Resident& resident, float dt, float speed)
    {
        // Claim a nearby npc seat, walk to it, then sit and idle there.
        auto object = resident.object.lock();
        if (!object) return;
        auto& p = m_positions[index];
        resident.seatTime+=dt;
        if (resident.seatTime>(resident.seatSeated?18.f:10.f)) { releaseSeat(resident); return; }
        if (resident.seat && !resident.seatSeated)
        {
            // Walk to the approach point; sit on arrival.
            const Vector3 goal {resident.seat->stand.x, resident.seat->stand.y, resident.seat->stand.z};
            const Vector3 delta = goal - p;
            if (delta.squaredLength() < .12f * .12f)
            {
                resident.seatSeated = true;
                resident.seatTime=0;
                resident.posing = false;
            }
            else
            {
                travel(resident, level, index, goal, dt * (speed > 0 ? speed : 1.2f));
                return;
            }
        }
        if (!resident.seatSeated) return;
        // Sit: hold position and orientation at the seat, play the sit clip.
        auto* anim = object->tryGetComponent(AnimationComponent);
        auto* pose = object->tryGetComponent(TransformComponent);
        if (!anim || !pose) return;
        const float scale=object->tryGetComponent(MeshComponent)->skinHeightScale();
        const auto world=m_seats.restPose(*resident.seat,scale);
        const Vector3 rest {world.x,world.y,world.z};
        pose->setPosition(rest);
        pose->setRotation(Quaternion(Radian(world.angle * .01745329252f), Vector3::UNIT_Z));
        pose->tick(0);
        anim->setLocomotionRatio(0);
        anim->poseGesture(m_seats.restClip(*resident.seat,scale),std::fmod(resident.seatTime*.25f,1.f));
        resident.posing = true;
        if (auto scene = m_scene.lock())
            scene->moveResident(resident.body, walker(resident).collisionShape(), rest);
    }

    bool StreetDemo::reload(const Level& level, Json data, std::string& error)
    {
        if (talking()) { error="请先结束交谈或演出";return false; }
        StreetDemo next;
        next.bind(level,std::move(data));
        if (!next.m_error.empty()) {error=next.m_error;return false;}
        auto saved=m_story.snapshot().object_items();
        auto progress=saved["routines"].object_items();
        const bool changedBehaviors=next.m_story.definition()["behaviors"]!=m_story.definition()["behaviors"];
        for (auto it=progress.begin();it!=progress.end();)
        {
            const auto& name=it->first;
            if (next.m_story.definition()["residents"][name]["routine"]!=m_story.definition()["residents"][name]["routine"] ||
                changedBehaviors) it=progress.erase(it);
            else ++it;
        }
        saved["routines"]=std::move(progress);
        if (!next.m_story.restore(saved,error)) return false;
        stopWalkers();
        stopPoses();
        if (m_map.overview()) next.m_map.toggle();
        m_story=std::move(next.m_story);
        m_people.swap(next.m_people);
        m_gestures.swap(next.m_gestures);
        m_exchanges.swap(next.m_exchanges);
        m_map=std::move(next.m_map);
        m_stage.bind(level,m_story.definition(),error);
        m_positions.clear();
        m_chat=nullptr;
        m_next_chat=0;
        m_candidates={};
        m_lineText.clear();
        syncBodies();
        return true;
    }

    StreetDemo::~StreetDemo() { stopPoses(); endPlayerPose(); releaseBodies(); }

    void StreetDemo::releaseBodies()
    {
        if (auto scene = m_scene.lock())
            for (auto& person : m_people)
                if (person.body != s_invalid_rigidbody_id)
                    scene->releaseResident(person.actor);
        m_scene.reset();
    }

    void StreetDemo::syncBodies()
    {
        if (auto scene = m_scene.lock())
            for (auto& person : m_people)
                if (auto object = person.object.lock())
                {
                    auto* pose = object->tryGetComponent(TransformComponent);
                    auto foot = pose->getPosition();
                    const auto& controller = walker(person);
                    if (person.animal) person.animal->orientBox(pose->getRotation());
                    // Older saves can place stationary animals inside the market gate posts.
                    if (person.animal && !controller.canTraverse(*scene,foot,foot))
                    {
                        foot = person.spawn;
                        const auto rotation = pose->getAuthoredTransform().m_rotation;
                        person.animal->orientBox(rotation);
                        pose->setRotation(rotation);
                        pose->setPosition(foot);
                        pose->tick(0);
                    }
                    scene->moveResident(person.body, controller.collisionShape(), foot);
                }
    }

    bool StreetDemo::turn(Resident& person, PhysicsScene& scene, TransformComponent& pose,
                          const Quaternion& rotation, Vector3 from, Vector3 to)
    {
        if (person.animal && rotation != pose.getRotation())
        {
            person.animal->orientBox(rotation);
            if (!person.animal->canTraverse(scene, from, from) ||
                (from != to && !person.animal->canTraverse(scene, from, to)))
            {
                person.animal->orientBox(pose.getRotation());
                return false;
            }
        }
        pose.setRotation(rotation);
        if (from != to) pose.setPosition(to);
        // Commit before the next motor sweep, while the visual pose is still buffered.
        if (from != to || person.animal) scene.moveResident(person.body, walker(person).collisionShape(), to);
        return true;
    }

    void StreetDemo::stopWalkers()
    {
        for (auto& person : m_people)
            if (auto actor = person.object.lock())
                actor->tryGetComponent(AnimationComponent)->setLocomotionRatio(0);
    }

    void StreetDemo::holdCamera() const
    {
        if (m_story.timeline().active()) m_stage.camera(m_story.timeline());
    }

    void StreetDemo::resetAfterLoad(const Level& level)
    {
        m_chat = nullptr;
        m_chat_timer = .7f;
        stopPoses();
        for (auto& person : m_people) releaseSeat(person);
        m_inside.clear();
        m_stage.reset();
        if (m_story.timeline().active()) m_stage.apply(level, m_story);
        syncBodies();
        m_lineText.clear();
        for (auto& person : m_people) {person.path.clear(); person.route.clear();}
        m_candidates={};
        m_choice = nextChoice(-1, 1);
        m_scroll = 0;
    }

    int StreetDemo::nextChoice(int from, int step) const
    {
        const int count = int(m_story.dialogue()["choices"].array_items().size());
        for (int i = 0; i < count; ++i)
        {
            from = (from + step + count) % count;
            if (m_story.available(from)) return from;
        }
        return -1;
    }

    void StreetDemo::updateChatter(float dt, const Vector3& facing)
    {
        if (m_exchanges.empty()) return;
        if (talking() || m_map.overview() || m_positions.size() != m_people.size()+1)
        {
            m_chat = nullptr;
            m_chat_timer = 2.f;
            return;
        }
        const auto scene = m_scene.lock();
        const auto participant = [&](size_t index) {
            const auto& person = m_people[index-1];
            const auto* pose = person.object.lock()->tryGetComponent(TransformComponent);
            return InteractionView {m_positions[index], pose->getRotation() * Vector3::NEGATIVE_UNIT_Y, scene.get(), person.body};
        };
        const auto nearby = [&](const Exchange& chat) {
            const auto& a = m_positions[chat.a];
            const auto& b = m_positions[chat.b];
            const auto delta = (a+b)*.5f - m_positions.front();
            return delta.squaredLength() < 100.f && delta.dotProduct(facing) > 0.f &&
                   (a-b).squaredLength() < 4.2f*4.2f && participant(chat.a).visible(b, m_people[chat.b-1].body);
        };
        m_chat_timer -= dt;
        if (m_chat && !nearby(*m_chat))
        {
            m_chat = nullptr;
            m_chat_timer = 1.f;
        }
        // Reserve the pair while they turn; don't display or time a line until they face each other.
        if (m_chat && !m_chat_ready)
        {
            m_chat_ready = participant(m_chat->a).faces(m_positions[m_chat->b]) &&
                           participant(m_chat->b).faces(m_positions[m_chat->a]);
            if (m_chat_ready) m_chat_timer = 2.6f;
            else if (m_chat_timer <= 0) m_chat = nullptr;
            return;
        }
        if (m_chat_timer > 0) return;
        if (m_chat)
        {
            if (++m_line == m_chat->lines.array_items().size())
            {
                m_chat = nullptr;
                m_chat_timer = 7.f;
                return;
            }
        }
        else
        {
            // Only one pair speaks at once, even in a crowded market.
            for (size_t i = 0; i < m_exchanges.size(); ++i)
            {
                const auto& chat = m_exchanges[m_next_chat];
                m_next_chat = (m_next_chat+1) % m_exchanges.size();
                if (!nearby(chat)) continue;
                m_chat = &chat;
                m_chat_ready = false;
                m_line = 0;
                break;
            }
        }
        m_chat_timer = m_chat ? 2.6f : .6f;
    }

    void StreetDemo::scroll(int direction)
    {
        m_scroll = std::clamp(m_scroll + direction * 4, 0, 1000000);
    }

    void StreetDemo::respond(Action action)
    {
        if (action == Action::None || action == Action::Skip) return;
        if (!talking())
        {
            if (action != Action::Talk || !m_story.talk(nearby())) return;
        }
        else if (action == Action::Previous || action == Action::Next)
        {
            m_choice = nextChoice(m_choice, action == Action::Previous ? -1 : 1);
            m_scroll = -1;
            return;
        }
        else
        {
            const int choice = action == Action::Talk ? -1 : action == Action::Confirm ? m_choice :
                               int(action) - int(Action::First);
            if (!m_story.choose(choice)) return;
        }
        m_scroll = 0;
        m_choice = nextChoice(-1, 1);
    }

    float StreetDemo::separation(const Resident& person, size_t other) const
    {
        return std::max(.74f, person.radius + m_radii[other] + .04f);
    }

    void StreetDemo::cycleDestination()
    {
        const auto& stops = m_story.definition()["navigation"].array_items();
        m_destination = (m_destination + 1) % (stops.size() + 1);
    }

    void NearbyTargets::add(const std::string& id,const Vector3& point,bool closer)
    {
        if (closer) nearest=entries.size();
        entries.emplace_back(id,point);
    }

    bool NearbyTargets::selectTarget(std::string_view id)
    {
        if (id.empty()) { selected.clear(); focus=nearest; return true; }
        const auto it=std::find_if(entries.begin(),entries.end(),[&](const Entry& entry){return entry.first==id;});
        if (it==entries.end()) return false;
        focus=size_t(it-entries.begin());
        if (selected!=id) selected=id;
        return true;
    }

    bool NearbyTargets::finish()
    {
        if (selectTarget(selected)) return true;
        selectTarget({});
        return false;
    }

    const std::string& NearbyTargets::id() const
    {
        static const std::string empty;
        return entries.empty()?empty:entries[focus].first;
    }

    const Vector3& NearbyTargets::position() const
    {
        return entries.empty()?Vector3::ZERO:entries[focus].second;
    }

    void StreetDemo::tick(Level& level, float dt, Action action)
    {
        const auto scene  = m_scene.lock();
        const auto player = level.getCurrentActiveCharacter().lock();
        if (!scene || !player || !m_error.empty())
            return;
        const auto hero = player->getPosition();
        dt              = std::clamp(dt, 0.f, .1f);
        if (m_clickedChoice)
        {
            if (action == Action::None && talking())
            {
                m_choice = *m_clickedChoice;
                action = Action::Confirm;
            }
            m_clickedChoice.reset();
        }
        if (m_story.timeline().active())
        {
            if (action == Action::Skip)
            {
                m_story.skipTimeline();
                m_stage.reset();
                m_scroll = 0;
            }
            else
            {
                if (action == Action::Talk || action == Action::Confirm)
                {
                    m_story.confirmTimeline();
                    m_scroll = 0;
                }
                if (m_story.timeline().active()) m_story.tick(dt);
            }
            m_stage.apply(level, m_story);
            syncBodies();
            if (!m_story.timeline().active())
            {
                m_choice = nextChoice(-1,1);
                m_scroll = 0;
            }
            return;
        }
        m_story.tick(dt);
        m_lineText.clear();
        if (!talking())
            for (const auto& [id,loc] : m_story.definition()["locations"].object_items())
            {
                const auto& p=loc["position"];
                const Vector3 center {float(p[0].number_value()),float(p[1].number_value()),float(p[2].number_value())};
                if ((center-hero).squaredLength()>2.25f) m_inside.erase(id);
                else if (m_inside.insert(id).second) m_story.signal("enter",id);
                if (talking()) break;
            }
        const auto& stops = m_story.definition()["navigation"].array_items();
        if (m_readTime > 0.f) m_readTime -= dt;
        for (const auto& event : level.getInteractionEvents())
            if (event.kind == InteractionEvent::Kind::Inspect && !talking())
            {
                m_story.inspect(event.id);
                if (!stops.empty() && m_story.hasClue(event.id))
                {
                    m_observation = m_story.definition()["clues"][event.id].string_value();
                    m_readTime = 7.f;
                }
            }

        auto& positions = m_positions;
        positions.clear();
        positions.push_back(hero);
        m_radii.clear();
        m_radii.push_back(.3f);
        m_candidates.begin();
        const InteractionView view {hero, player->getRotation() * Vector3::NEGATIVE_UNIT_Y, scene.get()};
        float nearest_squared = 2.35f * 2.35f;
        for (auto& resident : m_people)
        {
            auto object = resident.object.lock();
            if (!object)
            {
                if (resident.body != s_invalid_rigidbody_id)
                {
                    scene->releaseResident(resident.actor);
                    resident.body = s_invalid_rigidbody_id;
                }
                continue;
            }
            auto p = object->tryGetComponent(TransformComponent)->getPosition();
            positions.push_back(p);
            m_radii.push_back(resident.radius);
            const float squared = (p - hero).squaredLength();
            if (squared < 2.35f*2.35f && m_story.canTalk(object->getName()) && view.canReach(p, resident.body))
            {
                m_candidates.add(object->getName(),p,squared<nearest_squared);
                nearest_squared=std::min(nearest_squared,squared);
            }
        }
        if (!m_candidates.finish() && !talking() && action==Action::Talk) action=Action::None;
        if (!m_story.timeline().active()) respond(action);
        updateChatter(dt, view.forward);
        if (m_story.timeline().active())
        {
            stopPoses();
            stopWalkers();
            for (auto& resident : m_people) resident.path.clear();
            m_story.tick(0.f);
            m_stage.apply(level, m_story);
            syncBodies();
            return;
        }
        const auto& state  = m_story.current();
        const auto& target = state["target"].string_value();
        const auto& stop = m_story.definition()["navigation"][int(m_destination)];
        m_map.track(hero, view.forward,
                    (stops.empty() ? state["map_trigger"] : stop[0]).string_value(), m_story.isNight());

        // Earlier walkers reserve their next positions for the remainder of this tick.
        size_t index = 0;
        for (auto& resident : m_people)
        {
            auto object = resident.object.lock();
            if (!object)
                continue;
            auto* pose = object->tryGetComponent(TransformComponent);
            auto* anim = object->tryGetComponent(AnimationComponent);
            anim->setLocomotionRatio(0);
            auto&       p      = positions[++index];
            const auto& name   = object->getName();
            if (name == target) m_distance = (p - hero).length();
            if (stops.empty() ? name == target : stop[0] == name) m_map.target(p);
            auto face = [&](Vector3 d, Vector3 next) {
                if (d.x * d.x + d.y * d.y < .00001f)
                    return turn(resident, *scene, *pose, pose->getRotation(), p, next);
                Quaternion q(Radian(std::atan2(d.x, -d.y)), Vector3::UNIT_Z);
                return turn(resident, *scene, *pose, Quaternion::sLerp(1.f - std::exp(-12.f * dt),
                                                                     pose->getRotation(), q, true), p, next);
            };
            if ((resident.posing || resident.seat) && (name==m_story.speaker() || (m_chat && (index==m_chat->a || index==m_chat->b))))
            {
                anim->resetPlayback();
                resident.posing=false;
                if (resident.seat) releaseSeat(resident);
            }
            if (name == m_story.speaker() || (!m_chat && state["wait_nearby"].bool_value() && name == target && name == nearby()))
            {
                face(hero - p, p);
                continue;
            }
            if (m_chat && (index == m_chat->a || index == m_chat->b))
            {
                face(positions[index == m_chat->a ? m_chat->b : m_chat->a] - p, p);
                continue;
            }
            const auto& slot = m_story.routine(name);
            auto& progress = m_story.progress(name);
            if (progress.id != slot["id"].string_value())
            {
                progress = {slot["id"].string_value()};
                resident.path.clear();
                resident.route.clear();
                if (resident.posing) {anim->resetPlayback();resident.posing=false;}
                if (resident.seat) releaseSeat(resident);
            }
            const auto& mode = slot["behavior"].string_value();
            const bool patrol = mode == "patrol";
            const bool roam = mode.empty() || mode == "wander";
            const auto& point = slot["points"][progress.nextPoint];
            const float speed = patrol && point["speed"].is_number() ? float(point["speed"].number_value()) :
                                slot["speed"].is_number() ? float(slot["speed"].number_value()) :
                                resident.speed > 0 ? float(resident.speed) : roam ? 0.f : 1.2f;
            if (dt<=0) continue;
            if (mode=="sequence")
            {
                sequence(resident,progress,slot,level,index,dt,speed);
                continue;
            }
            // Idle roam/stay residents gravitate to seats and sit in them.
            if ((mode=="stay" || roam) && !resident.animal)
            {
                if (resident.seatTime<0) resident.seatTime=std::min(0.f,resident.seatTime+dt);
                else if (!resident.seat && !resident.posing)
                {
                    resident.seat=m_seats.claim(size_t(&resident-m_people.data())+1,p);
                    if (resident.seat) resident.route.clear();
                    else resident.seatTime=-1.f;
                }
                if (resident.seat) { seatResidents(level,index,resident,dt,speed); continue; }
            }
            if (mode == "stay") continue;
            if (std::abs(p.z-resident.spawn.z)>.001f || std::abs(p.x-resident.home.x)>resident.range+.4f ||
                std::abs(p.y-resident.home.y)>resident.width+.4f)
            {
                travel(resident,level,index,resident.spawn,dt*(speed>0 ? speed : 1.2f));
                continue;
            }
            resident.route.clear();
            if (speed <= 0) continue;
            progress.wait = std::max(0.f, progress.wait - dt);
            if (progress.wait > 0) continue;
            auto clear = [&](Vector3 a, Vector3 b) {
                auto d = b - a;
                const float length_squared = std::max(d.squaredLength(), 1e-8f);
                for (size_t j = 0; j < positions.size(); ++j)
                {
                    if (j == index)
                        continue;
                    auto  offset = positions[j] - a;
                    float t      = std::clamp(offset.dotProduct(d) / length_squared, 0.f, 1.f);
                    const float gap = separation(resident,j);
                    if (t > 0 && (offset - d * t).squaredLength() < gap * gap)
                        return false;
                }
                return walker(resident).canTraverse(*scene, a, b);
            };
            auto random = [&](float low, float high) {
                return std::uniform_real_distribution<float>(low, high)(m_rng);
            };
            const auto& points = slot["points"].array_items();
            auto arrive = [&] {
                if (patrol) progress.nextPoint = (progress.nextPoint+1) % int(points.size());
                if (patrol) progress.wait = float((point["pause"].is_number() ? point : slot)["pause"].number_value());
                else if (roam) progress.wait = random(.8f,3.f);
            };
            auto& path = resident.path;
            if (path.empty())
            {
                Vector3 goal = resident.spawn;
                if (roam)
                    goal = resident.home + Vector3(random(-resident.range,resident.range),random(-resident.width,resident.width),0);
                else if (patrol || mode == "goto")
                {
                    goal = {float(point["x"].number_value()),float(point["y"].number_value()),resident.spawn.z};
                }
                const float distance2 = (goal-p).squaredLength();
                if (!roam && distance2 < .0001f)
                {
                    arrive();
                    continue;
                }
                bool occupied = false;
                for (size_t j=0; j<positions.size(); ++j)
                {
                    const float gap = std::max(.8f,separation(resident,j));
                    if (j != index && (goal-positions[j]).squaredLength() < gap*gap)
                    {
                        occupied = true;
                        break;
                    }
                }
                if (occupied || (roam && distance2 < 1.5f * 1.5f) ||
                    !walker(resident).canTraverse(*scene, goal, goal))
                {
                    progress.wait = .25f;
                    continue;
                }
                resident.grid.findPath(p, goal, std::ref(clear), path);
                if (path.empty())
                {
                    progress.wait = .5f;
                    continue;
                }
            }
            auto  delta    = path.front() - p;
            float distance = delta.length();
            float step     = dt * speed;
            auto  next     = distance <= step ? path.front() : p + delta * (step / distance);
            if (!clear(p, next) || !face(delta, next))
            {
                path.clear();
                progress.wait = random(.15f, .5f);
                continue;
            }
            anim->setLocomotionRatio(speed > (resident.animal ? 1.5f : 2.f) ? 2.f : 1.f);
            p = next;
            if (distance <= step)
            {
                path.erase(path.begin());
                if (path.empty()) arrive();
            }
        }
        if (!stops.empty()) m_map.navigate(hero, *scene, m_walker,m_seats);
    }
} // namespace Narusaka

