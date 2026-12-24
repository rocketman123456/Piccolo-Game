#pragma once

#include "runtime/core/math/quaternion.h"
#include "runtime/core/math/vector3.h"

namespace Piccolo
{
    // World-space leaf of a collision shape, not its axis-aligned broad-phase bounds.
    struct CollisionDebugShape
    {
        enum class Type { Box, Sphere, Capsule };
        Type       type;
        Vector3    center;
        Quaternion rotation;
        // Box half extents, or (radius, half cylinder length along local Y, 0).
        Vector3    half_extent;
        bool       resident {false};
    };
} // namespace Piccolo
