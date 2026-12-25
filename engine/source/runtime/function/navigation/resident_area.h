#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/navigation/navigation_grid.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    // Wandering targets stay inside the rectangle. A* has an extra cell for detours
    // and must also cover a spawn outside the configured center line.
    struct ResidentArea
    {
        static constexpr float spacing = .4f;
        Vector3 center;
        float range, width, half;

        ResidentArea(Vector3 spawn, const Json& config) :
            center(spawn.x, config["center_y"].is_number() ? float(config["center_y"].number_value()) : spawn.y, spawn.z),
            range(float(config["range"].number_value())),
            width(config["width"].is_number() ? float(config["width"].number_value()) : 2.8f),
            half(std::max(width, std::abs(spawn.y - center.y)) + spacing)
        {}

        bool valid() const
        {
            return range >= 0 && width >= 0 &&
                   (std::ceil(5.0 * range) + 3) * (std::ceil(5.0 * half) + 3) <= 1'000'000;
        }
        Vector3 origin() const { return {center.x - range - spacing, center.y - half, center.z}; }
        int columns() const { return int(std::ceil(5 * range)) + 3; }
        int rows() const { return int(std::ceil(5 * half)) + 1; }
        NavigationGrid grid() const { return {origin(), columns(), rows(), spacing}; }
    };
} // namespace Piccolo
