#pragma once

#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/resource/res_type/common/level.h"
#include <memory>

namespace Piccolo
{
    struct InteractionEvent
    {
        enum class Kind { Opening, Closing, Inspect };
        Kind kind;
        std::string target;
    };

    class InteractionSystem
    {
    public:
        void add(const ProximityRes& config, std::shared_ptr<GObject> target);
        void resetDoors();
        void tick(const Vector3& player, bool pressed, float dt);
        void beginFrame() { m_prompt.clear(); m_events.clear(); }
        const std::string& prompt() const { return m_prompt; }
        const std::vector<InteractionEvent>& events() const { return m_events; }
        void save(LevelRes& res) const;

    private:
        struct Trigger
        {
            ProximityRes config;
            std::weak_ptr<GObject> target;
            // Compatibility for older levels with only a named transform.
            std::unique_ptr<DoorComponent> legacy_door;
        };
        std::vector<Trigger> m_triggers;
        std::vector<InteractionEvent> m_events;
        std::string m_prompt;
    };
}
