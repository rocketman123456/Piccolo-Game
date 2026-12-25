#pragma once

#include "runtime/core/meta/json.h"
#include "runtime/function/render/render_entity.h"
#include "runtime/function/render/render_guid_allocator.h"
#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_type.h"

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>

namespace Piccolo
{
    class WindowSystem;
    class RHI;
    class AssetManager;
    class ParticleManager;
    class RenderResource;
    class RenderPipeline;
    class RenderScene;
    class RenderCamera;
    class WindowUI;
    class DebugDrawManager;

    struct RenderSystemInitInfo
    {
        std::shared_ptr<WindowSystem>     window_system;
        std::shared_ptr<ParticleManager>  particles;
        std::shared_ptr<DebugDrawManager> debugdraw_manager;
        std::string                       rendering_profile;
        bool                              dynamic_fxaa {false};
    };

    struct EngineContentViewport
    {
        float x { 0.f};
        float y { 0.f};
        float width { 0.f};
        float height { 0.f};
    };

    class RenderSystem
    {
    public:
        explicit RenderSystem(std::shared_ptr<AssetManager> assets);
        ~RenderSystem();

        void initialize(RenderSystemInitInfo init_info);
        void tick(float delta_time);
        void clear();

        void                          swapLogicRenderData();
        RenderSwapContext&            getSwapContext();
        std::shared_ptr<RenderCamera> getRenderCamera() const;
        std::shared_ptr<RHI>          getRHI() const;

        void      setRenderPipelineType(RENDER_PIPELINE_TYPE pipeline_type);
        bool      pointShadowsEnabled() const;
        void      setPointShadowsEnabled(bool enabled);
        PointLightStats pointLightStats() const;
        Json graphSnapshot() const;
        void setGraphProfiling(bool enabled);
        bool exportRenderGraph(const std::filesystem::path& path) const;
        bool      directionalShadowsEnabled() const;
        void      setDirectionalShadowsEnabled(bool enabled);
        void      initializeUIRenderBackend(WindowUI* window_ui);
        void      updateEngineContentViewport(float offset_x, float offset_y, float width, float height);
        uint32_t  getGuidOfPickedMesh(const Vector2& picked_uv);
        GObjectID getGObjectIDByMeshID(uint32_t mesh_id) const;
        std::optional<AxisAlignedBox> getObjectWorldBounds(GObjectID go_id) const;

        EngineContentViewport getEngineContentViewport() const;

        void createAxis(std::array<RenderEntity, 3> axis_entities, std::array<RenderMeshData, 3> mesh_datas);
        void setVisibleAxis(std::optional<RenderEntity> axis);
        void setSelectedAxis(size_t selected_axis);
        GuidAllocator<GameObjectPartId>& getGOInstanceIdAllocator();
        GuidAllocator<MeshSourceDesc>&   getMeshAssetIdAllocator();

        void beginMeshPreparation();
        void finishMeshPreparation(bool loaded);
        const AxisAlignedBox& prepareMesh(const MeshSourceDesc& source);
        bool matchesPalette(const MeshSourceDesc& source, size_t bones) const;
        void refreshSkinnedMesh(const MeshSourceDesc& source, size_t joints);
        void refreshStaticMesh(const MeshSourceDesc& source);
        void refreshTexture(const std::string& path);

        void clearForLevelReloading();
        bool applyRenderingProfile(const std::string& url);
        void setEnvironmentHour(float hour, float sunlight = 1.f, float mist = 1.f);
        void resetEnvironmentHour();

    private:
        void processSwapData();
        void syncObjects(RenderSwapData& frame);
        void syncObjectPart(const GameObjectDesc& object, size_t index);
        void syncCamera(std::optional<CameraSwapData>& camera);

        struct PreparedMesh
        {
            AxisAlignedBox bounds;
            RenderMeshData data;
            // Retained after upload releases the CPU buffers.
            std::optional<size_t> max_joint;
            void inspectBindings();
        };
        using MeshCache = std::unordered_map<MeshSourceDesc, PreparedMesh>;
        void publishMesh(const MeshSourceDesc& source, PreparedMesh mesh);

        RENDER_PIPELINE_TYPE     m_render_pipeline_type {RENDER_PIPELINE_TYPE::DEFERRED_PIPELINE};
        RenderSwapContext        m_swap_context;
        MeshCache                m_meshes;
        std::optional<MeshCache> m_candidate_meshes;

        std::shared_ptr<RHI>            m_rhi;
        std::shared_ptr<RenderCamera>   m_render_camera;
        std::shared_ptr<RenderScene>    m_render_scene;
        std::shared_ptr<AssetManager>   m_assets;
        std::shared_ptr<RenderResource> m_render_resource;
        std::unique_ptr<RenderPipeline> m_render_pipeline;

        std::string        m_rendering_profile;
        MaterialSourceDesc m_default_material;
    };
} // namespace Piccolo
