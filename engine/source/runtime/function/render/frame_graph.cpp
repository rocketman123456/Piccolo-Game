#include "runtime/function/render/frame_graph.h"
#include "runtime/function/render/graph_order.hpp"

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

        std::vector<size_t> roots;
        for (const auto output : m_outputs)
            roots.push_back(producer(output));
        const auto order = graphOrder(passes.size(), roots, [&](size_t i, auto visit) {
            for (auto input : passes[i].reads)
                visit(producer(input));
        });
        for (auto index : order)
            m_passes.push_back(std::move(passes[index]));
    }

    bool FrameGraph::execute() const
    {
        for (const auto& pass : m_passes)
            if (!pass.execute())
                return false;
        return true;
    }

    void FrameGraph::resize() const
    {
        for (const auto& pass : m_passes)
            if (pass.resize)
                pass.resize();
    }
} // namespace Piccolo
