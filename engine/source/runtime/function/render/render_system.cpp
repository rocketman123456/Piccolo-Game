#include "runtime/function/render/render_system.h"

#include "runtime/core/base/macro.h"
#include "runtime/engine.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_pass.h"
#include "runtime/function/render/render_pipeline.h"
#include "runtime/function/render/render_resource.h"
#include "runtime/function/render/render_resource_base.h"
#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/debugdraw/debug_draw_manager.h"

#include "runtime/function/render/passes/main_camera_pass.h"
#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/function/render/passes/shadow_pass.h"

#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"

namespace Piccolo
{
    namespace
    {
        LevelResourceDesc describeEnvironment(const GlobalRenderingRes& config)
        {
            return {{config.m_skybox_irradiance_map, config.m_skybox_specular_map, config.m_brdf_map},
                    {config.m_color_grading_map, config.m_color_grading_strength}};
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
        if (!g_runtime_global_context.m_asset_manager->loadAsset(url, profile))
            return false;
        const auto& view = profile.m_camera_config;
        const auto& pose = view.m_pose;
        const auto right = (pose.m_target - pose.m_position).crossProduct(pose.m_up);
        if (!(right.squaredLength() > 1e-10f && std::isfinite(right.squaredLength()) &&
              std::isfinite(view.m_z_far) && view.m_z_far > view.m_z_near && view.m_z_near > 0.f))
            return false;

        if (url != m_rendering_profile)
        {
            auto& resource = static_cast<RenderResource&>(*m_render_resource);
            if (!resource.replaceEnvironment(m_rhi, describeEnvironment(profile)))
                return false;
            static_cast<RenderPipeline&>(*m_render_pipeline).refreshEnvironment(profile.m_enable_fxaa);
            m_rendering_profile = url;
        }
        configureView(profile, *m_render_scene, *m_render_camera);
        return true;
    }

    RenderSystem::~RenderSystem()
    {
        clear();
    }

    void RenderSystem::initialize(RenderSystemInitInfo init_info)
    {
        std::shared_ptr<ConfigManager> config_manager = g_runtime_global_context.m_config_manager;
        ASSERT(config_manager);
        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        // render context initialize
        RHIInitInfo rhi_init_info;
        rhi_init_info.window_system = init_info.window_system;

        m_rhi = std::make_shared<VulkanRHI>();
        m_rhi->initialize(rhi_init_info);

        // global rendering resource
        GlobalRenderingRes global_rendering_res;
        const std::string& global_rendering_res_url = config_manager->getGlobalRenderingResUrl();
        asset_manager->loadAsset(global_rendering_res_url, global_rendering_res);

        m_rendering_profile = global_rendering_res_url;
        m_render_resource = std::make_shared<RenderResource>();
        m_render_resource->uploadGlobalRenderResource(m_rhi, describeEnvironment(global_rendering_res));
        m_render_camera = std::make_shared<RenderCamera>();
        m_render_scene = std::make_shared<RenderScene>();
        configureView(global_rendering_res, *m_render_scene, *m_render_camera);
        const auto& aspect = global_rendering_res.m_camera_config.m_aspect;
        m_render_camera->setAspect(aspect.x / aspect.y);
        m_render_scene->setVisibleNodesReference();

        // initialize render pipeline
        RenderPipelineInitInfo pipeline_init_info;
        pipeline_init_info.dynamic_fxaa    = g_is_editor_mode;
        pipeline_init_info.enable_fxaa     = global_rendering_res.m_enable_fxaa;
        pipeline_init_info.render_resource = m_render_resource;
        pipeline_init_info.scene = m_render_scene;
        pipeline_init_info.camera = m_render_camera;

        m_render_pipeline        = std::make_shared<RenderPipeline>();
        m_render_pipeline->m_rhi = m_rhi;
        m_render_pipeline->initialize(pipeline_init_info);

        // descriptor set layout in main camera pass will be used when uploading resource
        std::static_pointer_cast<RenderResource>(m_render_resource)->m_mesh_descriptor_set_layout =
            &static_cast<RenderPass*>(m_render_pipeline->m_main_camera_pass.get())
                 ->m_descriptor_infos[MainCameraPass::LayoutType::_per_mesh]
                 .layout;
        std::static_pointer_cast<RenderResource>(m_render_resource)->m_material_descriptor_set_layout =
            &static_cast<RenderPass*>(m_render_pipeline->m_main_camera_pass.get())
                 ->m_descriptor_infos[MainCameraPass::LayoutType::_mesh_per_material]
                 .layout;
    }

    void RenderSystem::tick(float delta_time)
    {
        // process swap data between logic and render contexts
        processSwapData();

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

    PointLightStats RenderSystem::pointLightStats() const
    {
        return static_cast<const RenderResource&>(*m_render_resource).m_point_light_stats;
    }

    bool RenderSystem::directionalShadowsEnabled() const { return m_render_scene->m_directional_light.m_cast_shadows; }

    void RenderSystem::setDirectionalShadowsEnabled(bool enabled)
    {
        m_render_scene->m_directional_light.m_cast_shadows = enabled;
    }

    void RenderSystem::updateEngineContentViewport(float offset_x, float offset_y, float width, float height)
    {
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.x        = offset_x;
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.y        = offset_y;
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.width    = width;
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.height   = height;
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.minDepth = 0.0f;
        std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.maxDepth = 1.0f;

        m_render_camera->setAspect(width / height);
    }

    EngineContentViewport RenderSystem::getEngineContentViewport() const
    {
        float x      = std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.x;
        float y      = std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.y;
        float width  = std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.width;
        float height = std::static_pointer_cast<VulkanRHI>(m_rhi)->m_viewport.height;
        return {x, y, width, height};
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
        m_render_scene->m_render_axis = axis;

        if (axis.has_value())
        {
            std::static_pointer_cast<RenderPipeline>(m_render_pipeline)->setAxisVisibleState(true);
        }
        else
        {
            std::static_pointer_cast<RenderPipeline>(m_render_pipeline)->setAxisVisibleState(false);
        }
    }

    void RenderSystem::setSelectedAxis(size_t selected_axis)
    {
        std::static_pointer_cast<RenderPipeline>(m_render_pipeline)->setSelectedAxis(selected_axis);
    }

    GuidAllocator<GameObjectPartId>& RenderSystem::getGOInstanceIdAllocator()
    {
        return m_render_scene->getInstanceIdAllocator();
    }

    GuidAllocator<MeshSourceDesc>& RenderSystem::getMeshAssetIdAllocator()
    {
        return m_render_scene->getMeshAssetIdAllocator();
    }

    void RenderSystem::beginMeshPreparation() { m_candidate_meshes.emplace(); }

    void RenderSystem::finishMeshPreparation(bool loaded)
    {
        if (loaded)
            m_meshes.swap(*m_candidate_meshes);
        m_candidate_meshes.reset();
    }

    const AxisAlignedBox& RenderSystem::prepareMesh(const MeshSourceDesc& source)
    {
        auto& cache = m_candidate_meshes ? *m_candidate_meshes : m_meshes;
        const auto found = cache.find(source);
        if (found != cache.end())
            return found->second.bounds;

        PreparedMesh mesh;
        mesh.data = RenderResourceBase::loadMeshData(source, mesh.bounds);
        return cache.emplace(source, std::move(mesh)).first->second.bounds;
    }

    void RenderSystem::clearForLevelReloading()
    {
        if (m_render_scene)
        {
            m_render_scene->clearForLevelReloading();
            // Replacement meshes can reuse both the caster ID and the old GPU wrapper's address.
            static_cast<ShadowPass&>(*m_render_pipeline->m_point_light_shadow_pass).invalidateCache();
            static_cast<RenderResource&>(*m_render_resource).clearLevelAssets(m_render_scene->m_axis_mesh_ids);
            m_render_scene->m_point_light_list.m_lights.clear();
        }

        // Level activation already queued its new emitters on the logic side.
        // Invalidate only the previous render frame, even if the new level is empty.
        m_swap_context.getRenderSwapData() = {};
        if (m_render_pipeline)
        {
            const auto& pending = m_swap_context.getLogicSwapData().m_particle_submit_request;
            static_cast<ParticlePass&>(*m_render_pipeline->m_particle_pass)
                .clearForLevelReloading(pending ? pending->m_emitter_descs.size() : 0);
        }
    }

    void RenderSystem::setRenderPipelineType(RENDER_PIPELINE_TYPE pipeline_type)
    {
        m_render_pipeline_type = pipeline_type;
    }

    void RenderSystem::initializeUIRenderBackend(WindowUI* window_ui)
    {
        m_render_pipeline->initializeUIRenderBackend(window_ui);
    }

    void RenderSystem::processSwapData()
    {
        RenderSwapData& swap_data = m_swap_context.getRenderSwapData();

        m_render_scene->m_point_light_list.m_lights.swap(swap_data.m_point_lights);
        swap_data.m_point_lights.clear();

        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        if (swap_data.m_level_resource_desc.has_value())
        {
            if (static_cast<RenderResource&>(*m_render_resource).replaceEnvironment(m_rhi, *swap_data.m_level_resource_desc))
            {
                static_cast<RenderPipeline&>(*m_render_pipeline).refreshEnvironment();
                m_rendering_profile.clear();
            }
            m_swap_context.resetLevelRsourceSwapData();
        }

        // update game object if needed
        if (swap_data.m_game_object_resource_desc.has_value())
        {
            while (!swap_data.m_game_object_resource_desc->isEmpty())
            {
                const auto& gobject = swap_data.m_game_object_resource_desc->getNextProcessObject();

                for (size_t part_index = 0; part_index < gobject.getObjectParts().size(); part_index++)
                {
                    const auto&      game_object_part = gobject.getObjectParts()[part_index];
                    GameObjectPartId part_id          = {gobject.getId(), part_index};

                    auto& render_entity = m_render_scene->getOrCreateEntity(part_id);
                    render_entity.m_model_matrix = game_object_part.m_transform_desc.m_transform_matrix;

                    // mesh properties
                    MeshSourceDesc mesh_source    = {game_object_part.m_mesh_desc.m_mesh_file};
                    const bool is_mesh_loaded = m_render_scene->getMeshAssetIdAllocator().getElementGuid(
                        mesh_source, render_entity.m_mesh_asset_id);

                    auto& mesh = m_meshes.at(mesh_source);
                    render_entity.m_bounding_box = mesh.bounds;
                    if (!is_mesh_loaded)
                        render_entity.m_mesh_asset_id = m_render_scene->getMeshAssetIdAllocator().allocGuid(mesh_source);

                    render_entity.m_enable_vertex_blending =
                        game_object_part.m_skeleton_animation_result.m_transforms.size() > 1; // take care
                    render_entity.m_joint_matrices.resize(
                        game_object_part.m_skeleton_animation_result.m_transforms.size());
                    for (size_t i = 0; i < game_object_part.m_skeleton_animation_result.m_transforms.size(); ++i)
                    {
                        render_entity.m_joint_matrices[i] =
                            game_object_part.m_skeleton_animation_result.m_transforms[i].m_matrix;
                    }

                    // material properties
                    MaterialSourceDesc material_source;
                    if (game_object_part.m_material_desc.m_with_texture)
                    {
                        material_source = {game_object_part.m_material_desc.m_base_color_texture_file,
                                           game_object_part.m_material_desc.m_metallic_roughness_texture_file,
                                           game_object_part.m_material_desc.m_normal_texture_file,
                                           game_object_part.m_material_desc.m_occlusion_texture_file,
                                           game_object_part.m_material_desc.m_emissive_texture_file};
                    }
                    else
                    {
                        // TODO: move to default material definition json file
                        material_source = {
                            asset_manager->getFullPath("asset/texture/default/albedo.jpg").generic_string(),
                            asset_manager->getFullPath("asset/texture/default/mr.jpg").generic_string(),
                            asset_manager->getFullPath("asset/texture/default/normal.jpg").generic_string(),
                            "",
                            ""};
                    }
                    const bool is_material_loaded = m_render_scene->getMaterialAssetdAllocator().getElementGuid(
                        material_source, render_entity.m_material_asset_id);

                    RenderMaterialData material_data;
                    if (!is_material_loaded)
                    {
                        material_data = m_render_resource->loadMaterialData(material_source);
                        render_entity.m_material_asset_id =
                            m_render_scene->getMaterialAssetdAllocator().allocGuid(material_source);
                    }

                    // create game object on the graphics api side
                    if (!is_mesh_loaded)
                    {
                        m_render_resource->uploadGameObjectRenderResource(m_rhi, render_entity, std::move(mesh.data));
                    }

                    if (!is_material_loaded)
                    {
                        m_render_resource->uploadGameObjectRenderResource(m_rhi, render_entity, material_data);
                    }
                }
                // after finished processing, pop this game object
                swap_data.m_game_object_resource_desc->pop();
            }

            // reset game object swap data to a clean state
            m_swap_context.resetGameObjectResourceSwapData();
        }

        // remove deleted objects
        if (swap_data.m_game_object_to_delete.has_value())
        {
            std::unordered_set<GObjectID> removed;
            for (const auto& object : swap_data.m_game_object_to_delete->m_game_object_descs)
                removed.insert(object.getId());
            m_render_scene->deleteEntities(removed);
            m_swap_context.resetGameObjectToDelete();
        }

        // process camera swap data
        // Discard the old camera's mask when returning to the editor or switching camera modes.
        m_render_scene->m_occlusion = swap_data.m_camera_swap_data ?
                                          std::move(swap_data.m_camera_swap_data->m_occlusion) : CameraOcclusion {};
        if (swap_data.m_camera_swap_data.has_value())
        {
            if (swap_data.m_camera_swap_data->m_fov_x.has_value())
            {
                m_render_camera->setFOVx(*swap_data.m_camera_swap_data->m_fov_x);
            }

            if (swap_data.m_camera_swap_data->m_view_matrix.has_value())
            {
                m_render_camera->setMainViewMatrix(*swap_data.m_camera_swap_data->m_view_matrix);
            }

            if (swap_data.m_camera_swap_data->m_camera_type.has_value())
            {
                m_render_camera->setCurrentCameraType(*swap_data.m_camera_swap_data->m_camera_type);
            }

            m_swap_context.resetCameraSwapData();
        }

        static_cast<ParticlePass&>(*m_render_pipeline->m_particle_pass).processEmitters(swap_data);
        m_swap_context.resetPartilceBatchSwapData();
        m_swap_context.resetEmitterTickSwapData();
        m_swap_context.resetEmitterTransformSwapData();
    }
} // namespace Piccolo
