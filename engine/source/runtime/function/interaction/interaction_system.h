#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/resource/res_type/common/level.h"
#include <memory>
#include <cstdint>

namespace Piccolo
{
    class GObject;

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
        void requestPassage(const Vector3& foot);
        Json                snapshotDoors() const;
        bool                validateDoors(const Json& doors, std::string& error) const
        {
            return decodeDoors(doors, error, nullptr);
        }
        bool                restoreDoors(const Json& doors, std::string& error);
        bool                references(const std::shared_ptr<GObject>& object) const;
        void                tick(const Vector3& player, bool pressed, float dt, bool alternate);
        bool                isActive(size_t index, bool alternate) const;
        size_t              size() const { return m_triggers.size(); }
        const ProximityRes& config(size_t index) const { return m_triggers.at(index).config; }
        void                beginFrame()
        {
            m_prompt.clear();
            m_events.clear();
        }
        const std::string&                   prompt() const { return m_prompt; }
        const std::vector<InteractionEvent>& events() const { return m_events; }
        void                                 save(LevelRes& res) const;

    private:
        bool decodeDoors(const Json& doors, std::string& error, std::vector<size_t>* drivers) const;
        struct Trigger
        {
            ProximityRes           config;
            std::weak_ptr<GObject> target;
            bool                   active(bool alternate, const std::shared_ptr<GObject>& object) const;
        };
        struct DoorBinding
        {
            std::vector<size_t> triggers;
            size_t              driver;
            bool requested {};
        };
        std::vector<Trigger>          m_triggers;
        std::vector<DoorBinding>      m_doors;
        std::vector<InteractionEvent> m_events;
        std::string                   m_prompt;
        std::uint64_t                 m_session {0};
    };
} // namespace Piccolo
