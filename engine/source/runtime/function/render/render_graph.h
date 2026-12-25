#pragma once

#include "runtime/function/render/interface/rhi.h"

#include <cstdint>
#include <vector>

namespace Piccolo
{
    // A graph of graphics subpasses sharing one framebuffer. An image version is
    // identified by its writer and physical attachment, so a later pass can
    // reuse storage only after all readers of the previous version are done.
    class RenderGraph
    {
    public:
        static constexpr uint32_t unused = ~0u;

        enum class Read
        {
            Input,  // subpassLoad, same pixel
            Sample, // sampler, potentially neighbouring pixels
            Load    // keep and update a color/depth attachment in place
        };

        struct Input
        {
            uint32_t writer;
            uint32_t attachment;
            Read     access {Read::Input};
        };

        struct Pass
        {
            uint32_t              id;
            std::vector<Input>    inputs;
            std::vector<uint32_t> colors;
            uint32_t              depth {unused};
        };

        // Synchronize external producers (such as shadow maps) with a symbolic pass.
        struct Import
        {
            uint32_t              consumer;
            RHIPipelineStageFlags src_stages, dst_stages;
            RHIAccessFlags        src_access, dst_access;
        };

        // Exported images survive the render pass. The last use is synchronized
        // with the declared external consumer. Presentation uses a semaphore.
        struct Export
        {
            uint32_t              attachment;
            RHIImageUsageFlags    usage;
            RHIPipelineStageFlags dst_stages {};
            RHIAccessFlags        dst_access {};
        };

        // An initial layout imports existing pixels. A new target starts cleared.
        struct Target
        {
            RHIFormat      format;
            RHIImageLayout final_layout;
            RHIImageLayout initial_layout {RHI_IMAGE_LAYOUT_UNDEFINED};
        };

        RenderGraph(std::vector<Pass>   passes,
                    uint32_t            output,
                    uint32_t            attachment_count,
                    std::vector<Export> exports = {},
                    std::vector<Import> imports = {});

        // Framebuffer index -> logical attachment slot. Pruned slots have no GPU allocation.
        const std::vector<uint32_t>& attachments() const { return m_attachments; }
        RHIImageUsageFlags           usage(uint32_t slot) const { return m_usage.at(slot); }
        bool                         stored(uint32_t slot) const { return m_stored.at(slot); }

        const std::vector<Pass>&                 passes() const { return m_passes; }
        const std::vector<uint32_t>&             pruned() const { return m_pruned; }
        bool                                     contains(uint32_t id) const;
        uint32_t                                 subpass(uint32_t id) const;
        uint32_t                                 input(uint32_t id, size_t slot = 0) const;
        const std::vector<RHISubpassDependency>& dependencies() const { return m_dependencies; }

        std::vector<RHIAttachmentDescription> describeTargets(const std::vector<Target>& targets) const;
        RHIRenderPass*                        createRenderPass(RHI& rhi, const std::vector<Target>& targets) const;

        // Reference arrays belong to this graph. Bind pointers only at render pass creation.
        std::vector<RHISubpassDescription> descriptions() const&;
        std::vector<RHISubpassDescription> descriptions() const&& = delete;

    private:
        void compactAttachments();

        struct Bindings
        {
            std::vector<RHIAttachmentReference> inputs, colors;
            RHIAttachmentReference              depth {unused, RHI_IMAGE_LAYOUT_UNDEFINED};
            std::vector<uint32_t>               preserve;
        };

        std::vector<RHIImageUsageFlags>   m_usage;
        std::vector<bool>                 m_stored;
        std::vector<uint32_t>             m_attachments;
        std::vector<Pass>                 m_passes;
        std::vector<uint32_t>             m_pruned;
        std::vector<Bindings>             m_bindings;
        std::vector<RHISubpassDependency> m_dependencies;
    };
} // namespace Piccolo
