#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Piccolo
{
    // Each resource version has one producer. Completed submissions are also
    // resources: a consumer cannot run before its queue wait has been enqueued.
    enum class FrameResource
    {
        AcquiredImage,
        Viewport,
        VisibleScene,
        DirectionalShadow,
        PointShadow,
        SceneColor,
        Depth,
        Normals,
        Composite,
        DebugColor,
        DebugDepth,
        Submitted,
        PlatformWindows,
        CollisionImages,
        NextParticles,
        PickIds,
        PickResult
    };

    class FrameGraph
    {
    public:
        struct Pass
        {
            std::string                name;
            std::vector<FrameResource> reads;
            std::vector<FrameResource> writes;
            std::function<bool()>      execute;
            std::function<void()>      resize {};
        };

        FrameGraph(std::vector<Pass> passes, std::vector<FrameResource> outputs);

        // Returning false from acquisition skips the frame, including all waits
        // for semaphores which would otherwise be signalled during submission.
        bool                     execute() const;
        void                     resize() const;
        const std::vector<Pass>& passes() const { return m_passes; }
        const std::vector<FrameResource>& outputs() const { return m_outputs; }
        const std::vector<std::string>& pruned() const { return m_pruned; }
        void setProfiling(bool enabled)
        {
            m_profiling = enabled;
            if (!enabled) m_last_ms.clear();
        }
        const std::vector<double>& lastCpuMs() const { return m_last_ms; }

    private:
        std::vector<Pass> m_passes;
        std::vector<FrameResource> m_outputs;
        std::vector<std::string> m_pruned;
        bool m_profiling {};
        mutable std::vector<double> m_last_ms, m_recording_ms;
    };
} // namespace Piccolo
