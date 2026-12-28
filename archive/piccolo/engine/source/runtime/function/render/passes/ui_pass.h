#pragma once

#include "runtime/function/render/render_pass.h"

namespace Piccolo
{
    class WindowUI;

    struct UIPassInitInfo : RenderPassInitInfo
    {
        RHIRenderPass* render_pass;
        RHIImageView* scene_view;
    };

    class UIPass : public RenderPass
    {
    public:
        void initialize(const RenderPassInitInfo* init_info) override final;
        void initializeUIRenderBackend(WindowUI* window_ui) override final;
        void beginFrame();
        void draw() override final;
        void renderPlatformWindows();
        void releaseSceneTexture();
        void setSceneView(RHIImageView* view) { m_scene_view = view; }
        void shutdown();

    private:
        WindowUI* m_window_ui {nullptr};
        RHIImageView* m_scene_view {nullptr};
        uint64_t m_scene_texture {};
        bool m_platform_frame_ready {false};
    };
} // namespace Piccolo
