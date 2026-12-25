#include "runtime/function/render/render_pipeline.h"
#include "runtime/function/render/graph_snapshot.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"

#include "runtime/function/render/passes/color_grading_pass.h"
#include "runtime/function/render/passes/combine_ui_pass.h"
#include "runtime/function/render/passes/shadow_pass.h"
#include "runtime/function/render/passes/main_camera_pass.h"
#include "runtime/function/render/passes/pick_pass.h"
#include "runtime/function/render/passes/tone_mapping_pass.h"
#include "runtime/function/render/passes/ui_pass.h"
#include "runtime/function/render/passes/particle_pass.h"

#include "runtime/function/render/debugdraw/debug_draw_manager.h"

#include <utility>

namespace Piccolo
{
    void RenderPipeline::initialize(RenderPipelineInitInfo init_info)
    {
        m_rhi = std::move(init_info.rhi);
        createPasses(init_info);
        initializeScenePasses(init_info);
        initializeCameraOutputs(init_info);

        PickPassInitInfo pick {};
        pick.per_mesh_layout = init_info.render_resource->m_mesh_descriptor_set_layout;
        m_pick_pass->initialize(&pick);
        buildGraphs(init_info);
    }

    void RenderPipeline::createPasses(const RenderPipelineInitInfo& init_info)
    {
        m_point_light_shadow_pass = std::make_shared<ShadowPass>(ShadowPass::Light::Point);
        m_directional_light_pass  = std::make_shared<ShadowPass>(ShadowPass::Light::Directional);
        m_main_camera_pass        = std::make_shared<MainCameraPass>(init_info.enable_fxaa || init_info.dynamic_fxaa);
        m_tone_mapping_pass       = std::make_shared<ToneMappingPass>();
        m_color_grading_pass      = std::make_shared<ColorGradingPass>();
        m_ui_pass                 = std::make_shared<UIPass>();
        m_combine_ui_pass         = std::make_shared<CombineUIPass>();
        m_pick_pass               = std::make_shared<PickPass>();
        m_fxaa_pass               = std::make_shared<FXAAPass>();
        m_particle_pass           = std::make_shared<ParticlePass>();

        RenderPassCommonInfo pass_common_info;
        pass_common_info.rhi             = m_rhi;
        pass_common_info.render_resource = init_info.render_resource;

        for (auto* pass : {m_point_light_shadow_pass.get(), m_directional_light_pass.get(), m_main_camera_pass.get(),
                           m_tone_mapping_pass.get(), m_color_grading_pass.get(), m_ui_pass.get(), m_combine_ui_pass.get(),
                           m_pick_pass.get(), m_fxaa_pass.get(), m_particle_pass.get()})
            pass->setCommonInfo(pass_common_info);
    }

    void RenderPipeline::initializeScenePasses(RenderPipelineInitInfo& init_info)
    {
        // Shadow images feed the camera, but shadow pipelines need the camera's mesh layout.
        // Create the images now and finish the pipelines after camera initialization.
        m_point_light_shadow_pass->initialize(nullptr);
        m_directional_light_pass->initialize(nullptr);

        std::shared_ptr<MainCameraPass> main_camera_pass = std::static_pointer_cast<MainCameraPass>(m_main_camera_pass);
        const auto&                     graph            = main_camera_pass->graph();
        std::shared_ptr<ParticlePass>   particle_pass    = std::static_pointer_cast<ParticlePass>(m_particle_pass);

        ParticlePassInitInfo particle_init_info {};
        particle_init_info.subpass            = graph.subpass(_main_camera_subpass_forward_lighting);
        particle_init_info.m_particle_manager = std::move(init_info.particles);
        particle_init_info.camera             = init_info.camera;
        m_particle_pass->initialize(&particle_init_info);

        main_camera_pass->m_point_light_shadow_color_image_view =
            static_cast<ShadowPass&>(*m_point_light_shadow_pass).shadowView();
        main_camera_pass->m_directional_light_shadow_color_image_view =
            static_cast<ShadowPass&>(*m_directional_light_pass).shadowView();

        main_camera_pass->setParticlePass(particle_pass);
        m_main_camera_pass->initialize(nullptr);

        particle_pass->setupParticlePass();

        const auto& descriptors = main_camera_pass->m_descriptor_infos;
        auto* mesh_layout = descriptors[MainCameraPass::_per_mesh].layout;
        init_info.render_resource->m_mesh_descriptor_set_layout = mesh_layout;
        init_info.render_resource->m_material_descriptor_set_layout = descriptors[MainCameraPass::_mesh_per_material].layout;
        static_cast<ShadowPass&>(*m_point_light_shadow_pass).setPerMeshLayout(mesh_layout);
        static_cast<ShadowPass&>(*m_directional_light_pass).setPerMeshLayout(mesh_layout);

        m_point_light_shadow_pass->postInitialize();
        m_directional_light_pass->postInitialize();
    }

    void RenderPipeline::initializeCameraOutputs(const RenderPipelineInitInfo& init_info)
    {
        // Resolve symbolic pass IDs after graph pruning: disabling FXAA shifts later subpass indices.
        auto& main_camera_pass = static_cast<MainCameraPass&>(*m_main_camera_pass);
        const auto& graph = main_camera_pass.graph();
        const auto init_post_process = [&](uint32_t id, auto& info, RenderPassBase& pass) {
            info.render_pass      = main_camera_pass.getRenderPass();
            info.subpass          = graph.subpass(id);
            info.input_attachment = main_camera_pass.inputView(id);
            pass.initialize(&info);
        };
        ToneMappingPassInitInfo tone {};
        init_post_process(_main_camera_subpass_tone_mapping, tone, *m_tone_mapping_pass);
        ColorGradingPassInitInfo grade {};
        init_post_process(_main_camera_subpass_color_grading, grade, *m_color_grading_pass);
        if (graph.contains(_main_camera_subpass_fxaa))
        {
            FXAAPassInitInfo fxaa {};
            fxaa.allow_bypass = init_info.dynamic_fxaa;
            init_post_process(_main_camera_subpass_fxaa, fxaa, *m_fxaa_pass);
            static_cast<FXAAPass&>(*m_fxaa_pass).setEnabled(init_info.enable_fxaa);
        }

        UIPassInitInfo ui {};
        ui.render_pass = main_camera_pass.getRenderPass();
        ui.subpass     = graph.subpass(_main_camera_subpass_ui);
        ui.scene_view  = main_camera_pass.sceneView();
        m_ui_pass->initialize(&ui);

        CombineUIPassInitInfo combine {};
        combine.render_pass            = main_camera_pass.getRenderPass();
        combine.subpass                = graph.subpass(_main_camera_subpass_combine_ui);
        combine.scene_input_attachment = main_camera_pass.sceneView();
        combine.ui_input_attachment    = main_camera_pass.inputView(_main_camera_subpass_combine_ui, 1);
        m_combine_ui_pass->initialize(&combine);
    }

    void RenderPipeline::buildGraphs(const RenderPipelineInitInfo& info)
    {
        using R = FrameResource;
        auto& rhi = static_cast<VulkanRHI&>(*m_rhi);
        auto& ui = static_cast<UIPass&>(*m_ui_pass);
        auto& particles = static_cast<ParticlePass&>(*m_particle_pass);
        auto& pick = static_cast<PickPass&>(*m_pick_pass);
        auto& camera = static_cast<MainCameraPass&>(*m_main_camera_pass);
        auto& directional = static_cast<ShadowPass&>(*m_directional_light_pass);
        auto& point = static_cast<ShadowPass&>(*m_point_light_shadow_pass);
        const auto& resource = info.render_resource;
        const auto& debug = info.debugdraw_manager;

        // A pick is requested between frames. Draw from the last presented
        // visibility set without acquiring or advancing the swapchain.
        m_pick_graph = std::make_unique<FrameGraph>(std::vector<FrameGraph::Pass> {
            {"Pick IDs", {}, {R::PickIds}, [&pick, resource] {
                pick.preparePassData(resource);
                pick.drawIds();
                return true;
            }, [&pick] { pick.recreateFramebuffer(); }},
            {"Read pixel", {R::PickIds}, {R::PickResult}, [this, &pick] {
                m_pick_result = pick.readId(m_pick_uv);
                return true;
            }}
        }, std::vector<R> {R::PickResult});

        std::vector<FrameGraph::Pass> passes {
            {"Acquire", {}, {R::AcquiredImage}, [this, &rhi, resource] {
                rhi.prepareContext();
                rhi.waitForFences();
                // The fence releases this frame's upload region, not a swapchain image index.
                resource->resetRingBufferOffset(rhi.m_current_frame_index);
                rhi.resetCommandPool();
                return !rhi.prepareBeforePass([this] {
                    m_frame_graph->resize();
                    m_pick_graph->resize();
                });
            }},
            {"Layout", {R::AcquiredImage}, {R::Viewport}, [&ui] {
                ui.beginFrame();
                return true;
            }, [&ui] { ui.releaseSceneTexture(); }},
            {"Visibility", {R::Viewport}, {R::VisibleScene}, [resource, scene=info.scene, view=info.camera, &camera] {
                resource->updatePerFrameBuffer(*scene, *view);
                scene->updateVisibleObjects(resource, view);
                camera.preparePassData(resource);
                return true;
            }},
            {"Directional shadow", {R::VisibleScene}, {R::DirectionalShadow}, [&directional, debug] {
                if (!debug->physicsOnly()) directional.draw();
                return true;
            }},
            {"Point shadows", {R::VisibleScene}, {R::PointShadow}, [&point, debug] {
                if (!debug->physicsOnly()) point.draw();
                return true;
            }},
            {"Main camera", {R::DirectionalShadow, R::PointShadow, R::AcquiredImage, R::VisibleScene},
             {R::SceneColor, R::Depth, R::Normals, R::Composite}, [this, &rhi, &camera, &particles, &ui, resource, debug] {
                particles.preparePassData(resource);
                debug->tick(m_delta_time);
                debug->preparePassData(resource);
                camera.drawFrame(rhi.m_current_swapchain_image_index,
                                 m_type == RENDER_PIPELINE_TYPE::DEFERRED_PIPELINE,
                                 static_cast<ToneMappingPass&>(*m_tone_mapping_pass),
                                 static_cast<ColorGradingPass&>(*m_color_grading_pass),
                                 static_cast<FXAAPass&>(*m_fxaa_pass),
                                 ui, static_cast<CombineUIPass&>(*m_combine_ui_pass), *debug);
                return true;
            }, [this] { rebuildCameraTargets(); }},
            {"Debug overlays", {R::Composite, R::Depth}, {R::DebugColor, R::DebugDepth}, [&rhi, debug] {
                if (!debug->physicsOnly()) debug->draw(rhi.m_current_swapchain_image_index);
                return true;
            }, [debug] { debug->updateAfterRecreateSwapchain(); }},
            {"Submit and present", {R::DebugColor}, {R::Submitted}, [&rhi] {
                rhi.submitRendering();
                return true;
            }},
            {"Platform windows", {R::Submitted, R::SceneColor}, {R::PlatformWindows}, [&ui] {
                ui.renderPlatformWindows();
                return true;
            }},
            // The graphics submit always signals the copy semaphore. Consume it
            // even for an empty simulation and wait for secondary scene readers.
            {"Particle collisions", {R::Submitted, R::PlatformWindows, R::DebugDepth, R::Normals},
             {R::CollisionImages}, [&particles] {
                particles.copyNormalAndDepthImage();
                return true;
            }, [&particles] { particles.updateAfterFramebufferRecreate(); }},
            {"Simulate particles", {R::CollisionImages}, {R::NextParticles}, [&particles] {
                if (particles.needsSimulation())
                    particles.simulate();
                return true;
            }}
        };
        m_frame_graph = std::make_unique<FrameGraph>(std::move(passes), std::vector<R> {R::Submitted, R::PlatformWindows, R::NextParticles});
    }

    void RenderPipeline::render(RENDER_PIPELINE_TYPE type, float delta_time)
    {
        m_type = type;
        m_delta_time = delta_time;
        // UI callbacks can request a pick during execution. Reject those requests until
        // a complete frame has established a consistent visibility set and camera.
        m_can_pick = false;
        m_can_pick = m_frame_graph->execute();
    }

    void RenderPipeline::setGraphProfiling(bool enabled)
    {
        m_frame_graph->setProfiling(enabled);
        m_pick_graph->setProfiling(enabled);
    }

    Json RenderPipeline::graphSnapshot(RENDER_PIPELINE_TYPE type, bool directional, bool point) const
    {
        const auto& camera = static_cast<const MainCameraPass&>(*m_main_camera_pass).graph();
        const auto& pick = static_cast<const PickPass&>(*m_pick_pass).graph();
        const bool fxaa = static_cast<const FXAAPass&>(*m_fxaa_pass).enabled();
        return graphSnapshotJson(*m_frame_graph, *m_pick_graph, camera, pick,
                                 {type == RENDER_PIPELINE_TYPE::DEFERRED_PIPELINE, fxaa, directional, point});
    }

    void RenderPipeline::clear()
    {
        // Embedded collision pipelines are owned by the camera, independently of the overlay manager.
        if (m_rhi)
            m_rhi->queueWaitIdle(m_rhi->getGraphicsQueue());
        m_can_pick = false;
        // Graph callbacks borrow passes and hold scene resources. Drop them before pass teardown.
        m_pick_graph.reset();
        m_frame_graph.reset();
        if (m_particle_pass)
            static_cast<ParticlePass&>(*m_particle_pass).clearForLevelReloading(0);
        if (m_ui_pass)
            static_cast<UIPass&>(*m_ui_pass).shutdown();
    }

    void RenderPipeline::clearForLevelReloading(size_t next_emitter_count)
    {
        // A new level can reuse both a caster ID and the old GPU wrapper's address.
        static_cast<ShadowPass&>(*m_point_light_shadow_pass).invalidateCache();
        static_cast<ParticlePass&>(*m_particle_pass).clearForLevelReloading(next_emitter_count);
    }

    void RenderPipeline::processEmitters(const RenderSwapData& frame)
    {
        static_cast<ParticlePass&>(*m_particle_pass).processEmitters(frame);
    }

    void RenderPipeline::refreshEnvironment(std::optional<bool> enable_fxaa)
    {
        auto& camera = static_cast<MainCameraPass&>(*m_main_camera_pass);
        camera.updateEnvironmentDescriptors();
        static_cast<ColorGradingPass&>(*m_color_grading_pass).updateAfterFramebufferRecreate(
            camera.inputView(_main_camera_subpass_color_grading));
        if (enable_fxaa.has_value())
            static_cast<FXAAPass&>(*m_fxaa_pass).setEnabled(*enable_fxaa);
    }

    void RenderPipeline::rebuildCameraTargets()
    {
        auto& camera = static_cast<MainCameraPass&>(*m_main_camera_pass);
        camera.updateAfterFramebufferRecreate();
        static_cast<UIPass&>(*m_ui_pass).setSceneView(camera.sceneView());
        static_cast<ToneMappingPass&>(*m_tone_mapping_pass).updateAfterFramebufferRecreate(
            camera.inputView(_main_camera_subpass_tone_mapping));
        static_cast<ColorGradingPass&>(*m_color_grading_pass).updateAfterFramebufferRecreate(
            camera.inputView(_main_camera_subpass_color_grading));
        if (camera.graph().contains(_main_camera_subpass_fxaa))
            static_cast<FXAAPass&>(*m_fxaa_pass).updateAfterFramebufferRecreate(camera.inputView(_main_camera_subpass_fxaa));
        static_cast<CombineUIPass&>(*m_combine_ui_pass).updateAfterFramebufferRecreate(
            camera.sceneView(), camera.inputView(_main_camera_subpass_combine_ui, 1));
    }

    uint32_t RenderPipeline::getGuidOfPickedMesh(const Vector2& picked_uv)
    {
        if (!m_can_pick || !(picked_uv.x >= 0 && picked_uv.x < 1 && picked_uv.y >= 0 && picked_uv.y < 1))
            return 0;
        m_pick_uv = picked_uv;
        return m_pick_graph->execute() ? m_pick_result : 0;
    }

    void RenderPipeline::setAxisVisibleState(bool state)
    {
        MainCameraPass& main_camera_pass = *(static_cast<MainCameraPass*>(m_main_camera_pass.get()));
        main_camera_pass.m_is_show_axis  = state;
    }

    void RenderPipeline::setSelectedAxis(size_t selected_axis)
    {
        MainCameraPass& main_camera_pass = *(static_cast<MainCameraPass*>(m_main_camera_pass.get()));
        main_camera_pass.m_selected_axis = selected_axis;
    }
} // namespace Piccolo
