#pragma once

#include <cstdint>

#include "core/math/vector3.h"

namespace Piccolo
{
    // Tuning knobs shared by every PhysicsScene; values are engine defaults, not serialized data.
    class PhysicsConfig
    {
    public:
        // Jolt PhysicsSystem::Init budget. m_body_mutex_count 0 lets Jolt pick the default.
        // scene setting
        uint32_t m_max_body_count {10240};
        uint32_t m_body_mutex_count {0} ;
        uint32_t m_max_body_pairs {65536};
        uint32_t m_max_contact_constraints {10240};

        // JobSystemThreadPool sizing; jobs back the parallel collision solver.
        // job setting
        uint32_t m_max_job_count {1024};
        uint32_t m_max_barrier_count {8};
        uint32_t m_max_concurrent_job_count {4};

        Vector3 m_gravity {0.f, 0.f, -9.8f};

        // Fixed simulation rate; tick() steps by 1 / m_update_frequency regardless of frame time.
        float m_update_frequency {60.f};
    };
} // namespace Piccolo
