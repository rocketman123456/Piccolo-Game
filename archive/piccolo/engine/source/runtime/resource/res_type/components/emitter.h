#pragma once
#include "runtime/core/math/matrix4.h"
#include "runtime/core/math/vector2.h"
#include "runtime/core/math/vector4.h"
#include "runtime/core/meta/reflection/reflection.h"

namespace Piccolo
{
    REFLECTION_TYPE(ParticleComponentRes)
        CLASS(ParticleComponentRes, Fields)
    {
        REFLECTION_BODY(ParticleComponentRes);

    public:
        Vector3    m_local_translation; // local translation
        Quaternion m_local_rotation;    // local rotation
        Vector4    m_velocity;          // velocity base & variance
        Vector4    m_acceleration;      // acceleration base & variance
        Vector3    m_size;              // size base & variance
        META(Min=0, Max=1, Options="Point|Mesh")
        int        m_emitter_type {0};
        Vector2    m_life;  // life base & variance
        META(Widget=Color)
        Vector4    m_color; // color rgba
    };
} // namespace Piccolo