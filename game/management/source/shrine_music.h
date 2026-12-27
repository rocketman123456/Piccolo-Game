#pragma once

#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include <algorithm>
#include <cmath>

namespace Narusaka
{
    class ShrineMusic
    {
    public:
        void bind(Piccolo::Level& level, bool night)
        {
            for (const auto& [id, object] : level.getAllGObjects())
            {
                if (object->getDefinition() == "asset/objects/narusaka/KitayamaRuin.object.json") m_day = object;
                if (object->getDefinition() == "asset/objects/narusaka/KitayamaGrove.object.json") m_night = object;
            }
            m_mix = night ? 1.f : 0.f;
            // Select before the first component tick, including a nighttime return from the inner world.
            auto* day = source(m_day);
            auto* moon = source(m_night);
            if (day && moon)
            {
                (night ? day : moon)->stop();
                (night ? moon : day)->setVolume(volume);
                (night ? moon : day)->play();
            }
        }

        void tick(bool night, float dt)
        {
            const float next = std::clamp(m_mix + (night ? dt : -dt) / 2.f, 0.f, 1.f);
            if (next == m_mix) return;
            auto* day = source(m_day);
            auto* moon = source(m_night);
            if (!day || !moon) return;
            day->setVolume(volume * std::sqrt(1.f - next));
            moon->setVolume(volume * std::sqrt(next));
            if (m_mix == 0.f) moon->play();
            if (m_mix == 1.f) day->play();
            if (next == 0.f) moon->stop();
            if (next == 1.f) day->stop();
            m_mix = next;
        }

    private:
        static constexpr float volume = .28f;
        static Piccolo::AudioSourceComponent* source(const std::weak_ptr<Piccolo::GObject>& object)
        {
            auto owner = object.lock();
            return owner ? owner->tryGetComponent(Piccolo::AudioSourceComponent) : nullptr;
        }
        std::weak_ptr<Piccolo::GObject> m_day, m_night;
        float m_mix {};
    };
}
