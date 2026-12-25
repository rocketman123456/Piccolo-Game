#include "runtime/function/render/render_system.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_pipeline.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace Piccolo
{
    namespace
    {
        LevelResourceDesc describeEnvironment(const GlobalRenderingRes& config)
        {
            return {{config.m_skybox_irradiance_map, config.m_skybox_specular_map, config.m_brdf_map,
                     config.m_secondary_profile},
                    {config.m_color_grading_map, config.m_color_grading_strength}};
        }

        bool loadEnvironment(const AssetManager& assets, const GlobalRenderingRes& profile, EnvironmentState& environment)
        {
            if (profile.m_environment_url.empty()) return true;
            EnvironmentRes data;
            return assets.loadAsset(profile.m_environment_url, data) &&
                   environment.configure(std::move(data), profile.m_start_hour, profile.m_reverse_blend);
        }

        void configureView(const GlobalRenderingRes& config, RenderScene& scene, RenderCamera& camera)
        {
            const auto& view = config.m_camera_config;
            camera.lookAt(view.m_pose.m_position, view.m_pose.m_target, view.m_pose.m_up);
            camera.m_zfar = view.m_z_far;
            camera.m_znear = view.m_z_near;
            scene.m_ambient_light = {config.m_ambient_light.toVector3()};
            const auto& sun = config.m_directional_light;
            scene.m_directional_light = {sun.m_direction.squaredLength() > 1e-10f ? sun.m_direction.normalisedCopy() :
                                                                                  Vector3::UNIT_Z,
                                         sun.m_color.toVector3(), sun.m_cast_shadows};
        }
    } // namespace

    bool RenderSystem::applyRenderingProfile(const std::string& url)
    {
        if (!m_render_resource || !m_render_pipeline || !m_render_camera || !m_render_scene)
            return false;
        GlobalRenderingRes profile {};
        if (!m_assets->loadAsset(url, profile))
            return false;
        const auto& view = profile.m_camera_config;
        const auto& pose = view.m_pose;
        const auto right = (pose.m_target - pose.m_position).crossProduct(pose.m_up);
        if (!(right.squaredLength() > 1e-10f && std::isfinite(right.squaredLength()) &&
              std::isfinite(view.m_z_far) && view.m_z_far > view.m_z_near && view.m_z_near > 0.f))
            return false;

        EnvironmentState next;
        if (!loadEnvironment(*m_assets, profile, next)) return false;
        if (url != m_rendering_profile)
        {
            if (!m_render_resource->replaceEnvironment(m_rhi, describeEnvironment(profile)))
                return false;
            m_render_pipeline->refreshEnvironment(profile.m_enable_fxaa);
            m_rendering_profile = url;
        }
        configureView(profile, *m_render_scene, *m_render_camera);
        m_render_scene->m_environment = std::move(next);
        resetEnvironmentHour();
        return true;
    }

    RenderSystem::RenderSystem(std::shared_ptr<AssetManager> assets) : m_assets(std::move(assets)) {}
    RenderSystem::~RenderSystem() { clear(); }

    void RenderSystem::initialize(RenderSystemInitInfo init_info)
    {
        m_rendering_profile = std::move(init_info.rendering_profile);
        m_default_material = {m_assets->getFullPath("asset/texture/default/albedo.jpg").generic_string(),
                              m_assets->getFullPath("asset/texture/default/mr.jpg").generic_string(),
                              m_assets->getFullPath("asset/texture/default/normal.jpg").generic_string(),
                              "", ""};

        m_rhi = std::make_shared<VulkanRHI>();
        m_rhi->initialize({std::move(init_info.window_system)});

        GlobalRenderingRes global_rendering_res {};
        if (!m_assets->loadAsset(m_rendering_profile, global_rendering_res))
            throw std::runtime_error("Invalid rendering profile: " + m_rendering_profile);
        m_render_resource = std::make_shared<RenderResource>(*m_assets);
        m_render_resource->uploadGlobalRenderResource(m_rhi, describeEnvironment(global_rendering_res));
        m_render_camera = std::make_shared<RenderCamera>();
        m_render_scene = std::make_shared<RenderScene>();
        configureView(global_rendering_res, *m_render_scene, *m_render_camera);
        if (!loadEnvironment(*m_assets, global_rendering_res, m_render_scene->m_environment))
            throw std::runtime_error("Invalid environment: " + global_rendering_res.m_environment_url);
        resetEnvironmentHour();
        const auto& aspect = global_rendering_res.m_camera_config.m_aspect;
        m_render_camera->setAspect(aspect.x / aspect.y);
        m_render_scene->setVisibleNodesReference();

        RenderPipelineInitInfo pipeline {};
        pipeline.rhi               = m_rhi;
        pipeline.dynamic_fxaa      = init_info.dynamic_fxaa;
        pipeline.enable_fxaa       = global_rendering_res.m_enable_fxaa;
        pipeline.render_resource   = m_render_resource;
        pipeline.scene             = m_render_scene;
        pipeline.camera            = m_render_camera;
        pipeline.particles         = std::move(init_info.particles);
        pipeline.debugdraw_manager = std::move(init_info.debugdraw_manager);
        m_render_pipeline = std::make_unique<RenderPipeline>();
        m_render_pipeline->initialize(std::move(pipeline));
    }

    void RenderSystem::setEnvironmentHour(float hour, float sunlight, float mist)
    {
        if (m_render_scene)
            m_render_scene->m_environment.sample(hour, m_render_scene->m_directional_light, m_render_scene->m_ambient_light,
                                                  sunlight, mist);
    }

    void RenderSystem::resetEnvironmentHour()
    {
        if (m_render_scene) setEnvironmentHour(m_render_scene->m_environment.startHour());
    }

    void RenderSystem::tick(float delta_time)
    {
        // process swap data between logic and render contexts
        processSwapData();

        m_render_scene->m_environment.advanceWind(delta_time);
        m_render_pipeline->render(m_render_pipeline_type, delta_time);
    }

    void RenderSystem::clear()
    {
        if (m_render_pipeline)
            m_render_pipeline->clear();
        m_render_pipeline.reset();
        if (m_render_scene)
            m_render_scene->clear();
        m_render_scene.reset();
        if (m_render_resource)
            m_render_resource->clear();
        m_render_resource.reset();
        m_meshes.clear();
        m_candidate_meshes.reset();
        m_render_camera.reset();
        m_rendering_profile.clear();
        if (m_rhi)
            m_rhi->clear();
        m_rhi.reset();
    }

    void RenderSystem::swapLogicRenderData() { m_swap_context.swapLogicRenderData(); }

    RenderSwapContext& RenderSystem::getSwapContext() { return m_swap_context; }

    std::shared_ptr<RenderCamera> RenderSystem::getRenderCamera() const { return m_render_camera; }

    std::shared_ptr<RHI>          RenderSystem::getRHI() const { return m_rhi; }

    bool RenderSystem::pointShadowsEnabled() const { return m_render_scene->m_point_light_list.m_shadows_enabled; }

    void RenderSystem::setPointShadowsEnabled(bool enabled)
    {
        m_render_scene->m_point_light_list.m_shadows_enabled = enabled;
    }

    Json RenderSystem::graphSnapshot() const
    {
        if (!m_render_pipeline) return {};
        return m_render_pipeline->graphSnapshot(m_render_pipeline_type, directionalShadowsEnabled(), pointShadowsEnabled());
    }

    void RenderSystem::setGraphProfiling(bool enabled)
    {
        if (m_render_pipeline) m_render_pipeline->setGraphProfiling(enabled);
    }

    bool RenderSystem::exportRenderGraph(const std::filesystem::path& path) const
    {
        return m_render_pipeline && AssetManager::writeJson(path, graphSnapshot().dump());
    }

    PointLightStats RenderSystem::pointLightStats() const
    {
        return m_render_resource->m_point_light_stats;
    }

    bool RenderSystem::directionalShadowsEnabled() const { return m_render_scene->m_directional_light.m_cast_shadows; }

    void RenderSystem::setDirectionalShadowsEnabled(bool enabled)
    {
        m_render_scene->m_directional_light.m_cast_shadows = enabled;
    }

    void RenderSystem::updateEngineContentViewport(float offset_x, float offset_y, float width, float height)
    {
        *m_rhi->getSwapchainInfo().viewport = {offset_x, offset_y, width, height, 0.f, 1.f};
        m_render_camera->setAspect(width / height);
    }

    EngineContentViewport RenderSystem::getEngineContentViewport() const
    {
        const auto& viewport = *m_rhi->getSwapchainInfo().viewport;
        return {viewport.x, viewport.y, viewport.width, viewport.height};
    }

    uint32_t RenderSystem::getGuidOfPickedMesh(const Vector2& picked_uv)
    {
        return m_render_pipeline->getGuidOfPickedMesh(picked_uv);
    }

    GObjectID RenderSystem::getGObjectIDByMeshID(uint32_t mesh_id) const
    {
        return m_render_scene->getGObjectIDByMeshID(mesh_id);
    }

    std::optional<AxisAlignedBox> RenderSystem::getObjectWorldBounds(GObjectID go_id) const
    {
        return m_render_scene->getObjectWorldBounds(go_id);
    }

    void RenderSystem::createAxis(std::array<RenderEntity, 3> axis_entities, std::array<RenderMeshData, 3> mesh_datas)
    {
        for (int i = 0; i < axis_entities.size(); i++)
        {
            m_render_resource->uploadGameObjectRenderResource(m_rhi, axis_entities[i], mesh_datas[i]);
            m_render_scene->m_axis_mesh_ids[i] = axis_entities[i].m_mesh_asset_id;
        }
    }

    void RenderSystem::setVisibleAxis(std::optional<RenderEntity> axis)
    {
        m_render_scene->m_render_axis = std::move(axis);
        m_render_pipeline->setAxisVisibleState(m_render_scene->m_render_axis.has_value());
    }

    void RenderSystem::setSelectedAxis(size_t selected_axis)
    {
        m_render_pipeline->setSelectedAxis(selected_axis);
    }

    GuidAllocator<GameObjectPartId>& RenderSystem::getGOInstanceIdAllocator()
    {
        return m_render_scene->getInstanceIdAllocator();
    }

    GuidAllocator<MeshSourceDesc>& RenderSystem::getMeshAssetIdAllocator()
    {
        return m_render_scene->getMeshAssetIdAllocator();
    }

    void RenderSystem::setRenderPipelineType(RENDER_PIPELINE_TYPE pipeline_type)
    {
        m_render_pipeline_type = pipeline_type;
    }

    void RenderSystem::initializeUIRenderBackend(WindowUI* window_ui)
    {
        m_render_pipeline->initializeUIRenderBackend(window_ui);
    }
} // namespace Piccolo
