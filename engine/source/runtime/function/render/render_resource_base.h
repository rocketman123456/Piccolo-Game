#pragma once

#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_type.h"

#include <memory>
#include <string>

namespace Piccolo
{
    class AssetManager;
    class RHI;
    class RenderScene;
    class RenderCamera;

    class RenderResourceBase
    {
    public:
        explicit RenderResourceBase(const AssetManager& assets) : m_assets(assets) {}
        virtual ~RenderResourceBase() = default;

        virtual void clear() = 0;

        virtual void uploadGlobalRenderResource(std::shared_ptr<RHI> rhi, LevelResourceDesc level_resource_desc) = 0;


        virtual void uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                    const RenderEntity&  render_entity,
                                                    RenderMeshData       mesh_data) = 0;


        virtual void updatePerFrameBuffer(const RenderScene& scene, RenderCamera& camera) = 0;

        std::shared_ptr<TextureData> loadTextureHDR(const std::string& file, int desired_channels = 4);
        std::shared_ptr<TextureData> loadTexture(const std::string& file, bool is_srgb = false);
        static RenderMeshData loadMeshData(const AssetManager& assets, const MeshSourceDesc& source, AxisAlignedBox& bounding_box);

    private:
        const AssetManager& m_assets;
        static StaticMeshData loadStaticMesh(const std::string& mesh_file, AxisAlignedBox& bounding_box);
    };
} // namespace Piccolo
