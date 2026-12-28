#pragma once
#include "runtime/core/math/grid.h"

namespace Narusaka
{
    constexpr float cellSize = .25f;

    constexpr Piccolo::GridAxis constructionAxis{cellSize};
    inline float snapCenter(float coordinate, float extent)
    {
        return constructionAxis.snapCenter(coordinate,extent);
    }
}
