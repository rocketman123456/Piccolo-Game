#pragma once

#include "runtime/function/render/render_pipeline_base.h"
#include "runtime/function/render/frame_graph.h"
#include "runtime/core/meta/json.h"

#include <optional>

namespace Piccolo
{
    struct RenderSwapData;

    class RenderPipeline : public RenderPipelineBase
    {
    public:
        virtual void initialize(RenderPipelineInitInfo init_info) override final;

        void render(RENDER_PIPELINE_TYPE type, float delta_time) override;

        void clear() override;
        void clearForLevelReloading(size_t next_emitter_count);
        void processEmitters(const RenderSwapData& frame);
        void refreshEnvironment(std::optional<bool> enable_fxaa = std::nullopt);

        virtual uint32_t getGuidOfPickedMesh(const Vector2& picked_uv) override final;

        Json graphSnapshot(RENDER_PIPELINE_TYPE type, bool directional, bool point) const;
        void setGraphProfiling(bool enabled);

        void setAxisVisibleState(bool state);

        void setSelectedAxis(size_t selected_axis);

    private:
        void createPasses(const RenderPipelineInitInfo& info);
        void initializeScenePasses(RenderPipelineInitInfo& info);
        void initializeCameraOutputs(const RenderPipelineInitInfo& info);
        void buildGraphs(const RenderPipelineInitInfo& info);
        void rebuildCameraTargets();

        std::unique_ptr<FrameGraph> m_frame_graph;
        std::unique_ptr<FrameGraph> m_pick_graph;
        RENDER_PIPELINE_TYPE        m_type {RENDER_PIPELINE_TYPE::DEFERRED_PIPELINE};
        float                       m_delta_time {};
        bool                        m_can_pick {};
        Vector2                     m_pick_uv {};
        uint32_t                    m_pick_result {};
    };
} // namespace Piccolo
