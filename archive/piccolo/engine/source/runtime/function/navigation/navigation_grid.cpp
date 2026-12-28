#include "navigation_grid.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace Piccolo
{
    void NavigationGrid::findPath(Vector3 start, Vector3 goal, const Clear& clear, std::vector<Vector3>& path)
    {
        path.clear();
        auto inside = [&](Vector3 p) {
            auto d = p - origin;
            return std::abs(d.z) < .001f && d.x >= 0 && d.y >= 0 && d.x <= (columns - 1) * spacing &&
                   d.y <= (rows - 1) * spacing;
        };
        if (columns < 1 || rows < 1 || spacing <= 0 || !inside(start) || !inside(goal) || start == goal)
            return;
        if (clear(start, goal))
        {
            path.push_back(goal);
            return;
        }

        if (columns > (std::numeric_limits<int>::max() - 1) / rows)
            return;
        const int count = columns * rows;
        auto      point = [&](int i) {
            return i == count ? start : origin + Vector3(i % columns * spacing, i / columns * spacing, 0);
        };
        open.clear();
        cost.assign(count + 1, std::numeric_limits<float>::infinity());
        previous.resize(count + 1);
        closed.assign(count + 1, false);
        // Start is a virtual node so rounding never teleports an agent through a wall.
        cost[count] = 0;
        open.emplace_back(0, count);
        while (!open.empty())
        {
            std::pop_heap(open.begin(), open.end(), std::greater<Entry> {});
            int i = open.back().second;
            open.pop_back();
            if (closed[i])
                continue;
            closed[i] = true;
            auto p    = point(i);
            if ((goal - p).length() <= spacing * 1.5f && (goal == p || clear(p, goal)))
            {
                reverse.clear();
                reverse.push_back(goal);
                for (; i != count; i = previous[i])
                    if (point(i) != reverse.back() && point(i) != start)
                        reverse.push_back(point(i));
                // Pull the path taut using the same clearance as the search.
                for (int k = int(reverse.size()) - 1; k >= 0; --k)
                {
                    while (k > 0 && clear(start, reverse[k - 1]))
                        --k;
                    path.push_back(start = reverse[k]);
                }
                return;
            }
            int cx = std::lround((p.x - origin.x) / spacing);
            int cy = std::lround((p.y - origin.y) / spacing);
            for (int y = std::max(0, cy - 1); y <= std::min(rows - 1, cy + 1); ++y)
                for (int x = std::max(0, cx - 1); x <= std::min(columns - 1, cx + 1); ++x)
                {
                    int j = y * columns + x;
                    if (closed[j])
                        continue;
                    auto  q    = point(j);
                    float next = cost[i] + (q - p).length();
                    if (next >= cost[j] || q == p || !clear(p, q))
                        continue;
                    previous[j] = i;
                    cost[j]     = next;
                    open.emplace_back(next + (goal - q).length(), j);
                    std::push_heap(open.begin(), open.end(), std::greater<Entry> {});
                }
        }
    }
} // namespace Piccolo
