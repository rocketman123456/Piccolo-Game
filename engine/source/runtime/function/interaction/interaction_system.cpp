#include "runtime/function/interaction/interaction_system.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/lua/lua_component.h"
#include "runtime/function/framework/component/rigidbody/rigidbody_component.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Piccolo
{
    void InteractionSystem::add(const ProximityRes& config, std::shared_ptr<GObject> target)
    {
        const size_t index = m_triggers.size();
        auto id = config.m_id;
        if (id.empty()) id = config.m_target + ":" + Json(Json::array{config.m_center.x,config.m_center.y,config.m_center.z}).dump();
        while (std::any_of(m_triggers.begin(),m_triggers.end(),[&](const Trigger& t){return t.id==id;}))
            id += "#" + std::to_string(index);
        m_triggers.push_back({config, target, std::move(id)});
        if (!target)
            return;
        auto* door      = target->tryGetComponent(DoorComponent);
        auto* transform = target->tryGetComponent(TransformComponent);
        if (!door || !transform)
            return;
        for (auto& binding : m_doors)
        {
            if (m_triggers[binding.driver].target.lock() == target)
            {
                binding.triggers.push_back(index);
                return;
            }
        }
        m_doors.push_back({{index}, index});
        door->bind(transform->getPosition());
    }

    bool InteractionSystem::references(const std::shared_ptr<GObject>& object) const
    {
        return std::any_of(m_triggers.begin(), m_triggers.end(), [&](const Trigger& trigger) {
            return trigger.target.lock() == object;
        });
    }

    void InteractionSystem::resetDoors()
    {
        ++m_session;
        m_selected = SIZE_MAX;
        for (auto& binding : m_doors)
        {
            binding.requested = SIZE_MAX;
            binding.occupied = false;
            binding.driver = binding.triggers.front();
            if (auto target = m_triggers[binding.driver].target.lock())
            {
                auto* door      = target->tryGetComponent(DoorComponent);
                auto* transform = target->tryGetComponent(TransformComponent);
                if (door && transform)
                    door->bind(transform->getTransform().m_position);
            }
        }
    }

    namespace
    {
        // Trigger order can change between edits. Legacy triggers often have no ID.
        Json doorSide(const ProximityRes& config)
        {
            const auto& c = config.m_center;
            return config.m_id.empty() ? Json(Json::array {c.x, c.y, c.z}) : Json(config.m_id);
        }
    }

    Json InteractionSystem::snapshotDoors() const
    {
        Json::object doors;
        for (const auto& binding : m_doors)
        {
            const auto& trigger = m_triggers[binding.driver];
            const auto target = trigger.target.lock();
            const auto* door = target ? target->tryGetComponentConst(DoorComponent) : nullptr;
            if (!door || !std::isfinite(door->m_idle_seconds) || !std::isfinite(door->m_progress))
                return {};
            doors.emplace(trigger.config.m_target, Json::object {{"side", doorSide(trigger.config)},
                {"open", door->m_open}, {"blocked", door->m_blocked}, {"progress", door->m_progress},
                {"idle", door->m_idle_seconds}});
        }
        return doors;
    }

    bool InteractionSystem::decodeDoors(const Json& doors, std::string& error, std::vector<size_t>* drivers) const
    {
        if (!doors.is_object() || doors.object_items().size() != m_doors.size())
        {
            error = "门的数量与关卡不符，请检查关卡版本";
            return false;
        }
        for (const auto& binding : m_doors)
        {
            const auto& name = m_triggers[binding.driver].config.m_target;
            const auto& state = doors[name];
            const auto& progress = state["progress"];
            const auto& idle = state["idle"];
            const auto side = std::find_if(binding.triggers.begin(), binding.triggers.end(), [&](size_t i) {
                return doorSide(m_triggers[i].config) == state["side"];
            });
            if (side == binding.triggers.end() || m_triggers[*side].target.expired() ||
                !state["open"].is_bool() || !state["blocked"].is_bool() ||
                (state["blocked"].bool_value() && !state["open"].bool_value()) ||
                !progress.is_number() || !(progress.number_value() >= 0 && progress.number_value() <= 1) ||
                !idle.is_number() || !(idle.number_value() >= 0 && idle.number_value() <= std::numeric_limits<float>::max()))
            {
                error = "门的存档数据无效或触发器已变更：" + name;
                return false;
            }
            if (drivers)
                drivers->push_back(*side);
        }
        return true;
    }

    bool InteractionSystem::restoreDoors(const Json& doors, std::string& error)
    {
        std::vector<size_t> drivers;
        drivers.reserve(m_doors.size());
        if (!decodeDoors(doors, error, &drivers))
            return false;
        beginFrame();
        m_selected = SIZE_MAX;
        for (size_t i = 0; i < m_doors.size(); ++i)
        {
            m_doors[i].requested = SIZE_MAX;
            m_doors[i].occupied = false;
            m_doors[i].driver = drivers[i];
            const auto& trigger = m_triggers[drivers[i]];
            const auto& state = doors[trigger.config.m_target];
            const auto target = trigger.target.lock();
            auto* door = target->tryGetComponent(DoorComponent);
            auto* transform = target->tryGetComponent(TransformComponent);
            door->m_open = state["open"].bool_value();
            door->m_blocked = state["blocked"].bool_value();
            door->m_idle_seconds = static_cast<float>(state["idle"].number_value());
            const float t = door->m_progress = static_cast<float>(state["progress"].number_value());
            transform->getTransform().m_position = door->m_origin + trigger.config.m_offset * (t * t * (3.f - 2.f * t));
            transform->tick(0.f);
            // Restore occurs after Render; the next Transform phase must still publish a dirty pose.
            transform->getTransform();
        }
        error.clear();
        return true;
    }

    bool InteractionSystem::Trigger::active(bool alternate, const std::shared_ptr<GObject>& object) const
    {
        if (config.m_alternate_only && !alternate)
            return false;
        if (config.m_target.empty())
            return true;
        if (!object)
            return false;
        const auto* layer = object->tryGetComponent(WorldLayerComponent);
        if (layer && layer->m_alternate != alternate)
            return false;
        if (object->tryGetComponent(DoorComponent))
            return true;
        const auto* script = object->tryGetComponent(LuaComponent);
        return script && script->hasInteraction();
    }

    bool InteractionSystem::isActive(size_t index, bool alternate) const
    {
        const auto& trigger = m_triggers.at(index);
        return trigger.active(alternate, trigger.target.lock());
    }

    bool InteractionView::faces(const Vector3& point) const
    {
        const auto d = point - foot;
        // Horizontal 90-degree cone, independent of pitch or floor elevation.
        const float ahead = forward.x * d.x + forward.y * d.y;
        return ahead > 0.f && ahead >= std::abs(forward.x * d.y - forward.y * d.x);
    }

    bool InteractionView::visible(const Vector3& point, uint32_t target) const
    {
        return !scene || !scene->obstructed(foot + Vector3::UNIT_Z, point - foot, body, target);
    }

    bool InteractionSystem::Trigger::reachable(const InteractionView& actor, bool alternate) const
    {
        const auto object = target.lock();
        if (!active(alternate, object) || !actor.faces(config.m_center)) return false;
        const auto* rigid = object ? object->tryGetComponent(RigidBodyComponent) : nullptr;
        return actor.visible(config.m_center, rigid ? rigid->getBodyID() : s_invalid_rigidbody_id);
    }

    void InteractionSystem::requestPassage(const InteractionView& actor, bool alternate)
    {
        for (auto& binding : m_doors)
            for (size_t index : binding.triggers)
            {
                const auto& trigger = m_triggers[index];
                const auto& config = trigger.config;
                binding.occupied |= DoorComponent::occupied(config, actor.foot);
                if (binding.requested == SIZE_MAX && (actor.foot - config.m_center).squaredLength() < config.m_radius * config.m_radius &&
                    trigger.reachable(actor, alternate))
                    binding.requested = index;
            }
    }

    bool InteractionSystem::selectTarget(std::string_view id)
    {
        size_t selected = SIZE_MAX;
        if (!id.empty())
        {
            const auto it = std::find_if(m_targets.begin(),m_targets.end(),[&](size_t i){return targetId(i)==id;});
            if (it==m_targets.end()) return false;
            selected = *it;
        }
        m_selected = selected;
        const auto focus = selected==SIZE_MAX ? m_nearest : selected;
        if (focus!=m_focus) { m_focus=focus; updatePrompt(); }
        return true;
    }

    void InteractionSystem::updatePrompt()
    {
        if (m_focus==SIZE_MAX) { m_prompt.clear(); return; }
        const auto& trigger=m_triggers[m_focus];
        const auto& config=trigger.config;
        const auto& text=m_alternate && !config.m_alternate_prompt.empty()?config.m_alternate_prompt:config.m_prompt;
        if (config.m_target.empty()) { m_prompt=text; return; }
        auto target=trigger.target.lock();
        auto* door=target?target->tryGetComponent(DoorComponent):nullptr;
        m_prompt=door && door->blocked()?config.m_blocked_prompt:"[E]  "+(door && door->open()?config.m_reverse_prompt:text);
    }

    void InteractionSystem::tick(const InteractionView& player, bool pressed, float dt, bool alternate)
    {
        m_targets.clear();
        m_alternate=alternate;
        m_nearest=SIZE_MAX;
        float best=std::numeric_limits<float>::max();
        for (size_t i=0;i<m_triggers.size();++i)
        {
            const auto& trigger=m_triggers[i];
            const auto& config=trigger.config;
            const float distance=(player.foot-config.m_center).squaredLength();
            if (distance>config.m_radius*config.m_radius || !trigger.reachable(player,alternate)) continue;
            m_targets.push_back(i);
            if (distance<best) { m_nearest=i; best=distance; }
        }
        if (m_selected!=SIZE_MAX && std::find(m_targets.begin(),m_targets.end(),m_selected)==m_targets.end())
        {
            // Never redirect a press intended for a target that just left reach.
            pressed=false;
            m_selected=SIZE_MAX;
        }
        m_focus=m_selected==SIZE_MAX?m_nearest:m_selected;
        auto* nearest=m_focus==SIZE_MAX?nullptr:&m_triggers[m_focus];
        if (!nearest || nearest->config.m_target.empty()) updatePrompt();
        if (nearest)
        {
            const auto& config = nearest->config;
            if (config.m_target.empty())
            {
                if (pressed)
                    m_events.push_back({InteractionEvent::Kind::Inspect, m_prompt, config.m_id});
            }
            else if (auto target = nearest->target.lock(); target && !target->tryGetComponent(DoorComponent))
            {
                updatePrompt();
                if (auto* script = target->tryGetComponent(LuaComponent); pressed && script)
                {
                    script->interact(config.m_id, false);
                    m_events.push_back({InteractionEvent::Kind::Inspect, config.m_target, config.m_id});
                }
            }
        }

        for (auto& binding : m_doors)
        {
            const auto target = m_triggers[binding.driver].target.lock();
            if (!target)
                continue;
            // All active sides guard the doorway. Keep the opening side's travel
            // and timing even when the player closes the door from the other side.
            const auto requested = binding.requested;
            binding.requested = SIZE_MAX;
            const bool passage = requested != SIZE_MAX && m_triggers[requested].active(alternate, target);
            bool   occupied = passage || binding.occupied;
            binding.occupied = false;
            size_t focus    = m_triggers.size();
            bool   active   = false;
            for (size_t index : binding.triggers)
            {
                const auto& trigger = m_triggers[index];
                if (!trigger.active(alternate, target))
                    continue;
                active = true;
                if (&trigger == nearest)
                    focus = index;
                occupied = occupied || DoorComponent::occupied(trigger.config, player.foot);
            }
            if (!active)
                continue;
            auto* door      = target->tryGetComponent(DoorComponent);
            auto* transform = target->tryGetComponent(TransformComponent);
            if (!door || !transform)
                continue;
            const bool focused = focus != m_triggers.size();
            bool activate = pressed && focused;
            if (activate)
            {
                if (auto* script = target->tryGetComponent(LuaComponent); script && script->hasInteraction())
                    activate = script->interact(nearest->config.m_id, door->open()) != door->open();
                if (activate && !door->open())
                    binding.driver = focus;
            }
            if (passage && !activate && !door->open()) binding.driver = requested;
            const auto& motion = m_triggers[binding.driver].config;
            if (door->update(motion, *transform, occupied, activate || (passage && !door->open()), dt))
            {
                const auto& source = activate ? nearest->config : motion;
                m_events.push_back({door->open() ? InteractionEvent::Kind::Opening : InteractionEvent::Kind::Closing,
                                    source.m_target,
                                    source.m_id});
                if (auto* script = target->tryGetComponent(LuaComponent))
                    script->doorMotion(door->open());
            }
            if (focused) updatePrompt();
        }
    }
} // namespace Piccolo
