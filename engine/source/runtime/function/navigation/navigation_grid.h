#pragma once
#include "runtime/core/math/vector3.h"
#include <functional>
#include <utility>
#include <vector>

namespace Piccolo
{
    // Horizontal grid of supported ground. The caller tests swept segments against
    // current scene geometry and agent footprints. Paths exclude the start.
    class NavigationGrid
    {
    public:
        NavigationGrid(Vector3 origin, int columns, int rows, float spacing) :
            origin(origin), columns(columns), rows(rows), spacing(spacing) {}
        using Clear = std::function<bool(Vector3, Vector3)>;
        // Reuse storage across sequential queries, never clearance results: doors and agents move.
        void findPath(Vector3 start, Vector3 goal, const Clear& clear, std::vector<Vector3>& path);

    private:
        Vector3 origin;
        int     columns, rows;
        float   spacing;
        using Entry = std::pair<float, int>;
        std::vector<Entry>   open;
        std::vector<float>   cost;
        std::vector<int>     previous;
        std::vector<bool>    closed;
        std::vector<Vector3> reverse;
    };
} // namespace Piccolo
