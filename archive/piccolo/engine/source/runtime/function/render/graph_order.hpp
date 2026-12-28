#pragma once

#include <cstddef>
#include <stdexcept>
#include <vector>

namespace Piccolo
{
    // Both the frame and its graphics subpasses use the same stable traversal.
    // Resolving inputs in declaration order also gives reproducible GPU captures.
    template<typename Dependencies>
    std::vector<size_t> graphOrder(size_t count, const std::vector<size_t>& roots, Dependencies dependencies)
    {
        enum class State
        {
            New,
            Visiting,
            Done
        };
        std::vector<State>  state(count);
        std::vector<size_t> order;
        auto                visit = [&](auto& self, size_t index) -> void {
            if (state.at(index) == State::Visiting)
                throw std::invalid_argument("Cycle in render graph");
            if (state[index] == State::Done)
                return;
            state[index] = State::Visiting;
            dependencies(index, [&](size_t parent) { self(self, parent); });
            order.push_back(index);
            state[index] = State::Done;
        };
        for (auto root : roots)
            visit(visit, root);
        return order;
    }
} // namespace Piccolo
