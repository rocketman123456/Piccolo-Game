#pragma once

#include <json11.hpp>

namespace Piccolo
{
    class FrameGraph;
    class RenderGraph;

    struct GraphSettings
    {
        bool deferred;
        bool fxaa;
        bool directional_shadows;
        bool point_shadows;
    };

    // Inspect compiled graphs without executing callbacks or accessing the GPU.
    json11::Json graphSnapshotJson(const FrameGraph& frame, const FrameGraph& picking,
                                   const RenderGraph& camera, const RenderGraph& ids, GraphSettings settings);
} // namespace Piccolo
