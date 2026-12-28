#pragma once

#include "runtime/core/math/vector2.h"
#include "runtime/function/render/mesh_draw_list.h"
#include "runtime/function/render/render_graph.h"
#include "runtime/function/render/render_pass.h"

namespace Piccolo
{
    class RenderResourceBase;

    struct PickPassInitInfo : RenderPassInitInfo
    {
        RHIDescriptorSetLayout* per_mesh_layout;
    };

    class PickPass : public RenderPass
    {
    public:
        PickPass() : RenderPass(), m_graph(makeGraph()) {}
        static RenderGraph makeGraph();
        const RenderGraph& graph() const { return m_graph; }
        ~PickPass();
        PickPass(const PickPass&)            = delete;
        PickPass& operator=(const PickPass&) = delete;

        void initialize(const RenderPassInitInfo* init_info) override final;
        void preparePassData(std::shared_ptr<RenderResourceBase> render_resource) override final;
        void draw() override final { drawIds(); }

        // Both nodes finish on the graphics queue before returning. UVs are relative to the drawn viewport.
        void     drawIds();
        uint32_t readId(const Vector2& picked_uv);
        void     recreateFramebuffer();

    private:
        void setupAttachments();
        void releaseFramebuffer();
        void setupRenderPass();
        void setupFramebuffer();
        void setupDescriptorSetLayout();
        void setupPipelines();
        void ensureUploadBuffer(uint32_t bytes, uint32_t joint_range);
        void beginCommands();
        void submitAndWait();

        MeshDrawList                                   m_draws;
        const RenderGraph                              m_graph;
        MeshInefficientPickPerframeStorageBufferObject m_camera {};
        RHIViewport                                    m_drawn_viewport {};
        bool                                           m_ids_valid {false};
        RHIDescriptorSetLayout*                        m_per_mesh_layout {nullptr};
        RHICommandBuffer*                              m_commands {nullptr};
        RHIFence*                                      m_fence {nullptr};

        RHIBuffer*       m_upload {nullptr};
        RHIDeviceMemory* m_upload_memory {nullptr};
        void*            m_mapped_upload {nullptr};
        uint32_t         m_upload_capacity {0};
        uint32_t         m_joint_range {0};
        RHIBuffer*       m_readback {nullptr};
        RHIDeviceMemory* m_readback_memory {nullptr};
        void*            m_mapped_readback {nullptr};
    };
} // namespace Piccolo
