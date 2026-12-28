#pragma once

#include <cstddef>
#include <limits>

namespace Piccolo
{
    // Level-local, versioned EnTT entity value at the render/editor boundary.
    using GObjectID = std::size_t;
    constexpr GObjectID k_invalid_gobject_id = std::numeric_limits<GObjectID>::max();
} // namespace Piccolo
