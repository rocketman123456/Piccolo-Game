#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>

namespace Piccolo
{
    // Uniform grid relative to a caller-defined origin. Cell intervals are half-open.
    struct GridAxis
    {
        float pitch;
        int index(float coordinate) const { return int(std::floor(coordinate / pitch)); }
        float center(int i) const { return (i + .5f) * pitch; }
        float snapCenter(float coordinate, float extent) const
        {
            const float half = std::ceil(extent / pitch - .0001f) * .5f;
            return (std::round(coordinate / pitch - half) + half) * pitch;
        }
    };

    template<class Visit>
    void gridLine(int x, int y, int endX, int endY, Visit visit)
    {
        const int dx = std::abs(endX - x), dy = -std::abs(endY - y);
        const int sx = x < endX ? 1 : -1, sy = y < endY ? 1 : -1;
        int error = dx + dy;
        for (;;)
        {
            visit(x, y);
            if (x == endX && y == endY) return;
            const int twice = error * 2;
            if (twice >= dy) { error += dy; x += sx; }
            if (twice <= dx) { error += dx; y += sy; }
        }
    }

    // Consume a dense x-major volume, emitting disjoint half-open boxes of equal values.
    // Call separately for layers that cannot merge (e.g. different physical properties).
    template<class Emit>
    bool mergeGridBoxes(char* cells, int nx, int ny, int nz, char empty, Emit emit)
    {
        assert(nx > 0 && ny > 0 && nz > 0);
        auto row = [&](int y, int z) { return cells + (z * ny + y) * nx; };
        for (int z = 0; z < nz; ++z) for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x)
        {
            const char value = row(y, z)[x];
            if (value == empty) continue;
            int a = x + 1, b = y + 1, c = z + 1;
            while (a < nx && row(y, z)[a] == value) ++a;
            auto matches = [&](int j, int k) {
                return std::all_of(row(j, k) + x, row(j, k) + a, [=](char v) { return v == value; });
            };
            while (b < ny && matches(b, z)) ++b;
            while (c < nz)
            {
                int j = y;
                while (j < b && matches(j, c)) ++j;
                if (j != b) break;
                ++c;
            }
            if (!emit(x, y, z, a, b, c, value)) return false;
            for (int k = z; k < c; ++k) for (int j = y; j < b; ++j)
                std::fill(row(j, k) + x, row(j, k) + a, empty);
        }
        return true;
    }
}
