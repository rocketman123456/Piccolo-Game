#pragma once

#include <atomic>
#include <limits>

namespace Piccolo
{
    using ParticleEmitterID = std::size_t;

    constexpr ParticleEmitterID k_invalid_particke_emmiter_id = std::numeric_limits<std::size_t>::max();

    class ParticleEmitterIDAllocator
    {
    public:
        static ParticleEmitterID alloc();
        static ParticleEmitterID nextID() { return m_next_id.load(); }
        static void reset(ParticleEmitterID next = 0);

    private:
        static std::atomic<ParticleEmitterID> m_next_id;
    };
} // namespace Piccolo
