#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/resource/res_type/common/level.h"
#include <memory>
#include <cstdint>
#include <string_view>

namespace Piccolo
{
    class GObject;
    class PhysicsScene;

    struct InteractionView
    {
        Vector3 foot;
        Vector3 forward;
        const PhysicsScene* scene;
        uint32_t body {UINT32_MAX};

        bool faces(const Vector3& point) const;
        bool visible(const Vector3& point, uint32_t target = UINT32_MAX) const;
        bool canReach(const Vector3& point, uint32_t target = UINT32_MAX) const
        {
            return faces(point) && visible(point, target);
        }
    };

    struct InteractionEvent
    {
        enum class Kind
        {
            Opening,
            Closing,
            Inspect
        };
        Kind        kind;
        std::string target;
        std::string id;
    };

    class InteractionSystem
    {
    public:
        void                add(const ProximityRes& config, std::shared_ptr<GObject> target);
        void                resetDoors();
        std::uint64_t        session() const { return m_session; }
        void                requestPassage(const InteractionView& actor, bool alternate);
        Json                snapshotDoors() const;
        bool                validateDoors(const Json& doors, std::string& error) const
        {
            return decodeDoors(doors, error, nullptr);
        }
        bool                restoreDoors(const Json& doors, std::string& error);
        bool                references(const std::shared_ptr<GObject>& object) const;
        void                tick(const InteractionView& player, bool pressed, float dt, bool alternate);
        bool                isActive(size_t index, bool alternate) const;
        size_t              size() const { return m_triggers.size(); }
        const ProximityRes& config(size_t index) const { return m_triggers.at(index).config; }
        void                beginFrame()
        {
            m_prompt.clear();
            m_targets.clear();
            m_nearest = m_focus = SIZE_MAX;
            m_events.clear();
        }
        const std::vector<size_t>& targets() const { return m_targets; }
        const std::string& targetId(size_t index) const { return m_triggers.at(index).id; }
        bool selectTarget(std::string_view id);
        const std::string& targetPrompt() const { return m_prompt; }
        const std::string&                   prompt() const { return m_prompt; }
        const ProximityRes* focus() const { return m_focus == SIZE_MAX ? nullptr : &m_triggers[m_focus].config; }
        const std::vector<InteractionEvent>& events() const { return m_events; }

    private:
        bool decodeDoors(const Json& doors, std::string& error, std::vector<size_t>* drivers) const;
        struct Trigger
        {
            ProximityRes           config;
            std::weak_ptr<GObject> target;
            std::string            id;
            bool                   active(bool alternate, const std::shared_ptr<GObject>& object) const;
            bool                   reachable(const InteractionView& actor, bool alternate) const;
        };
        struct DoorBinding
        {
            std::vector<size_t> triggers;
            size_t              driver;
            size_t              requested {SIZE_MAX};
            bool                occupied {};
        };
        std::vector<Trigger>          m_triggers;
        std::vector<size_t>           m_targets;
        size_t                        m_selected {SIZE_MAX};
        size_t                        m_nearest {SIZE_MAX};
        bool                          m_alternate {};
        void updatePrompt();
        std::vector<DoorBinding>      m_doors;
        std::vector<InteractionEvent> m_events;
        std::string                   m_prompt;
        size_t                        m_focus {SIZE_MAX};
        std::uint64_t                 m_session {0};
    };
} // namespace Piccolo
