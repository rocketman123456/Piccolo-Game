#include "runtime/function/render/frame_graph.h"
#include "runtime/function/render/graph_order.hpp"

#include <chrono>
#include <stdexcept>
#include <unordered_map>

namespace Piccolo
{
    FrameGraph::FrameGraph(std::vector<Pass> passes, std::vector<FrameResource> outputs)
        : m_outputs(std::move(outputs))
    {
        std::unordered_map<FrameResource, size_t> writers;
        for (size_t i = 0; i < passes.size(); ++i)
        {
            if (!passes[i].execute)
                throw std::invalid_argument("Missing render callback for " + passes[i].name);
            for (const auto output : passes[i].writes)
                if (!writers.emplace(output, i).second)
                    throw std::invalid_argument("Multiple writers for frame resource in " + passes[i].name);
        }
        auto producer = [&](FrameResource image) {
            const auto it = writers.find(image);
            if (it == writers.end())
                throw std::invalid_argument("Frame graph input has no producer");
            return it->second;
        };

        // Only work reachable from a requested output runs. Side effects such as presentation
        // must therefore be represented by an output or a dependency of one.
        std::vector<size_t> roots;
        for (const auto output : m_outputs)
            roots.push_back(producer(output));
        const auto order = graphOrder(passes.size(), roots, [&](size_t i, auto visit) {
            for (auto input : passes[i].reads)
                visit(producer(input));
        });
        for (auto index : order)
            m_passes.push_back(std::move(passes[index]));
        // A moved std::function need not be empty. Use the actual reachability set.
        if (order.size() != passes.size())
        {
            std::vector<bool> live(passes.size());
            for (auto index : order) live[index] = true;
            for (size_t i = 0; i < passes.size(); ++i)
                if (!live[i]) m_pruned.push_back(std::move(passes[i].name));
        }
    }

    bool FrameGraph::execute() const
    {
        // A skipped acquire invalidates every downstream pass. Stop before touching its targets.
        if (!m_profiling)
        {
            for (const auto& pass : m_passes)
                if (!pass.execute()) return false;
            return true;
        }
        // Layout itself can read the snapshot. Only publish timings after the whole frame succeeds.
        using Clock = std::chrono::steady_clock;
        m_recording_ms.resize(m_passes.size());
        for (size_t i = 0; i < m_passes.size(); ++i)
        {
            const auto begin = Clock::now();
            if (!m_passes[i].execute()) return false;
            m_recording_ms[i] = std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
        }
        if (m_profiling) m_last_ms.swap(m_recording_ms);
        return true;
    }

    void FrameGraph::resize() const
    {
        for (const auto& pass : m_passes)
            if (pass.resize)
                pass.resize();
    }
} // namespace Piccolo
