#pragma once

#include "runtime/core/math/vector2.h"
#include "runtime/function/render/render_pass_base.h"
#include "runtime/function/render/render_type.h"

#include <memory>
#include <vector>

namespace Piccolo
{
    class RHI;
    class RenderResource;
    class ParticleManager;
    class DebugDrawManager;
    class WindowUI;
    class RenderScene;
    class RenderCamera;

    struct RenderPipelineInitInfo
    {
        bool                              enable_fxaa {false};
        bool                              dynamic_fxaa {false};
        std::shared_ptr<RHI>              rhi;
        std::shared_ptr<RenderResource>   render_resource;
        std::shared_ptr<ParticleManager>  particles;
        std::shared_ptr<DebugDrawManager> debugdraw_manager;
        std::shared_ptr<RenderScene>      scene;
        std::shared_ptr<RenderCamera>     camera;
    };

    class RenderPipelineBase
    {
    public:
        virtual ~RenderPipelineBase() {}

        virtual void clear() {};

        virtual void initialize(RenderPipelineInitInfo init_info) = 0;

        virtual void render(RENDER_PIPELINE_TYPE type, float delta_time) = 0;

        void             initializeUIRenderBackend(WindowUI* window_ui);
        virtual uint32_t getGuidOfPickedMesh(const Vector2& picked_uv) = 0;

    protected:
        std::shared_ptr<RHI> m_rhi;

        std::shared_ptr<RenderPassBase> m_directional_light_pass;
        std::shared_ptr<RenderPassBase> m_point_light_shadow_pass;
        std::shared_ptr<RenderPassBase> m_main_camera_pass;
        std::shared_ptr<RenderPassBase> m_color_grading_pass;
        std::shared_ptr<RenderPassBase> m_fxaa_pass;
        std::shared_ptr<RenderPassBase> m_tone_mapping_pass;
        std::shared_ptr<RenderPassBase> m_ui_pass;
        std::shared_ptr<RenderPassBase> m_combine_ui_pass;
        std::shared_ptr<RenderPassBase> m_pick_pass;
        std::shared_ptr<RenderPassBase> m_particle_pass;
    };
} // namespace Piccolo
