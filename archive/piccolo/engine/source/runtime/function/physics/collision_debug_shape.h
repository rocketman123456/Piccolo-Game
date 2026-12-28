#pragma once

#include "runtime/core/math/quaternion.h"
#include "runtime/core/math/vector3.h"

namespace Piccolo
{
    // World-space leaf of a collision shape, not its axis-aligned broad-phase bounds.
    // Emitted by PhysicsScene::collectDebugShapes for editor overlays and level debugging.
    struct CollisionDebugShape
    {
        enum class Type { Box, Sphere, Capsule };
        Type       type;
        Vector3    center;
        Quaternion rotation;
        // Box half extents, or (radius, half cylinder length along local Y, 0).
        Vector3    half_extent;
        // True when the leaf came from a resident body: rendered distinct from world geometry.
        bool       resident {false};
    };
} // namespace Piccolo
