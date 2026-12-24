#pragma once

#include "runtime/function/render/render_scene.h"
#include "runtime/function/render/render_swap_context.h"
#include "runtime/function/render/render_type.h"

#include <memory>
#include <string>

namespace Piccolo
{
    class RHI;
    class RenderScene;
    class RenderCamera;

    class RenderResourceBase
    {
    public:
        virtual ~RenderResourceBase() {}

        virtual void clear() = 0;

        virtual void uploadGlobalRenderResource(std::shared_ptr<RHI> rhi, LevelResourceDesc level_resource_desc) = 0;

        virtual void uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                    const RenderEntity&  render_entity,
                                                    RenderMeshData       mesh_data,
                                                    RenderMaterialData   material_data) = 0;

        virtual void uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                    const RenderEntity&  render_entity,
                                                    RenderMeshData       mesh_data) = 0;

        virtual void uploadGameObjectRenderResource(std::shared_ptr<RHI> rhi,
                                                    const RenderEntity&  render_entity,
                                                    RenderMaterialData   material_data) = 0;

        virtual void updatePerFrameBuffer(std::shared_ptr<RenderScene>  render_scene,
                                          std::shared_ptr<RenderCamera> camera) = 0;

        std::shared_ptr<TextureData> loadTextureHDR(std::string file, int desired_channels = 4);
        std::shared_ptr<TextureData> loadTexture(std::string file, bool is_srgb = false);
        static RenderMeshData        loadMeshData(const MeshSourceDesc& source, AxisAlignedBox& bounding_box);
        RenderMaterialData           loadMaterialData(const MaterialSourceDesc& source);

    private:
        static StaticMeshData loadStaticMesh(const std::string& mesh_file, AxisAlignedBox& bounding_box);
    };
} // namespace Piccolo
