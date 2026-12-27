#include "runtime/function/render/render_graph.h"
#include "runtime/function/render/graph_order.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_map>

namespace Piccolo
{
    namespace
    {
        struct Access
        {
            uint32_t              pass;
            RHIPipelineStageFlags stages;
            RHIAccessFlags        mask;
            bool                  local {true};
        };

        struct Lifetime
        {
            Access              writer {RenderGraph::unused, 0, 0};
            std::vector<Access> readers;
            uint32_t            last_use {};
        };
    } // namespace

    RenderGraph::RenderGraph(std::vector<Pass>   passes,
                             uint32_t            output,
                             uint32_t            attachment_count,
                             std::vector<Export> exports,
                             std::vector<Import> imports) : m_usage(attachment_count), m_stored(attachment_count)
    {
        // Traverse only the dependencies of the requested output. Input order is
        // significant for shader bindings and provides a deterministic tie break.
        std::unordered_map<uint32_t, size_t> nodes;
        for (size_t i = 0; i < passes.size(); ++i)
            if (passes[i].id == unused || !nodes.emplace(passes[i].id, i).second)
                throw std::invalid_argument("Invalid or duplicate render pass ID");

        auto producer = [&](uint32_t id) {
            const auto found = nodes.find(id);
            if (found == nodes.end())
                throw std::invalid_argument("Missing render pass producer");
            return found->second;
        };
        const auto order = graphOrder(passes.size(), {producer(output)}, [&](size_t i, auto visit) {
            for (const auto& input : passes[i].inputs)
                visit(producer(input.writer));
        });
        for (auto i : order)
            m_passes.push_back(std::move(passes[i]));
        if (order.size() != passes.size())
            for (const auto& pass : passes)
                if (!contains(pass.id)) m_pruned.push_back(pass.id);

        auto depend = [&](Access from, Access to) {
            const RHIDependencyFlags flags = from.local && to.local ? RHI_DEPENDENCY_BY_REGION_BIT : 0;
            for (auto& edge : m_dependencies)
            {
                if (edge.srcSubpass == from.pass && edge.dstSubpass == to.pass)
                {
                    edge.srcStageMask |= from.stages;
                    edge.dstStageMask |= to.stages;
                    edge.srcAccessMask |= from.mask;
                    edge.dstAccessMask |= to.mask;
                    // A merged edge is region-local only if every access pair is local.
                    edge.dependencyFlags &= flags;
                    return;
                }
            }
            m_dependencies.push_back({from.pass, to.pass, from.stages, to.stages, from.mask, to.mask, flags});
        };

        for (const auto& source : imports)
        {
            if (!nodes.count(source.consumer) || !source.src_stages || !source.dst_stages)
                throw std::invalid_argument("Invalid external render dependency");
            if (contains(source.consumer))
                depend({RHI_SUBPASS_EXTERNAL, source.src_stages, source.src_access, false},
                       {subpass(source.consumer), source.dst_stages, source.dst_access});
        }

        std::vector<Lifetime> images(attachment_count);
        m_bindings.resize(m_passes.size());
        for (uint32_t i = 0; i < m_passes.size(); ++i)
        {
            const auto&       pass     = m_passes[i];
            auto&             bindings = m_bindings[i];
            std::vector<bool> read(attachment_count), load(attachment_count);
            for (const auto& in : pass.inputs)
            {
                const auto slot = in.attachment;
                if (slot >= attachment_count || read[slot])
                    throw std::invalid_argument("Invalid or duplicate input attachment");
                auto& image = images[slot];
                if (image.writer.pass == unused || m_passes[image.writer.pass].id != in.writer)
                    throw std::invalid_argument("Render pass reads an unwritten or overwritten image");

                // Subpasses that skip a live attachment must still preserve its pixels.
                for (uint32_t j = image.last_use + 1; j < i; ++j)
                {
                    m_bindings[j].preserve.push_back(slot);
                    // A preserve needs an incoming dependency even though it performs no memory access.
                    depend(image.writer, {j, image.writer.stages, 0});
                }
                image.last_use = i;
                read[slot]     = true;
                if (in.access == Read::Load)
                {
                    load[slot] = true;
                    continue;
                }

                // Both forms need a shader-readable layout. Sampling across pixels
                // requires a full dependency even when the other inputs are local.
                bindings.inputs.push_back({slot, RHI_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL});
                const bool local = in.access == Read::Input;
                m_usage[slot] |= RHI_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
                if (!local)
                    m_usage[slot] |= RHI_IMAGE_USAGE_SAMPLED_BIT;
                Access access {i,
                               RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                               local ? RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT : RHI_ACCESS_SHADER_READ_BIT,
                               local};
                // The final input use can also perform an attachment store, even
                // for DONT_CARE. Order it after the shader-read layout transition.
                access.stages |= image.writer.stages;
                access.mask |= image.writer.mask &
                               (RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
                depend(image.writer, access);
                image.readers.push_back(access);
            }

            auto write = [&](uint32_t slot, bool depth) {
                if (slot >= attachment_count || images[slot].writer.pass == i || (read[slot] && !load[slot]))
                    throw std::invalid_argument("Invalid render attachment write or feedback loop");
                auto&      image = images[slot];
                const auto role =
                    depth ? RHI_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : RHI_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
                if (image.writer.pass != unused && !(m_usage[slot] & role))
                    throw std::invalid_argument("Image changed between color and depth roles");
                m_usage[slot] |= role;
                Access access {
                    i, RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
                if (depth)
                {
                    access.stages =
                        RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
                    access.mask    = RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
                    bindings.depth = {slot, RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
                }
                else
                    bindings.colors.push_back({slot, RHI_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL});

                if (load[slot])
                    access.mask |=
                        depth ? RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT : RHI_ACCESS_COLOR_ATTACHMENT_READ_BIT;
                load[slot] = false;
                if (image.writer.pass != unused)
                    depend(image.writer, access);
                // Reusing the slot must wait for every reader of the old version, not just its writer.
                for (const auto& reader : image.readers)
                    depend(reader, access);
                image.writer = access;
                image.readers.clear();
                image.last_use = i;
            };
            for (auto slot : pass.colors)
                write(slot, false);
            if (pass.depth != unused)
                write(pass.depth, true);
            if (std::find(load.begin(), load.end(), true) != load.end())
                throw std::invalid_argument("Loaded attachment must be bound as an output");
        }
        for (const auto& target : exports)
        {
            if (target.attachment >= attachment_count || images[target.attachment].writer.pass == unused)
                throw std::invalid_argument("Cannot export an unwritten image");
            if (target.dst_access && !target.dst_stages)
                throw std::invalid_argument("Missing pipeline stage for exported attachment");
            if (target.dst_stages)
            {
                const auto& image = images[target.attachment];
                const auto& last  = image.readers.empty() ? image.writer : image.readers.back();
                depend(last, {RHI_SUBPASS_EXTERNAL, target.dst_stages, target.dst_access, false});
            }
            m_usage[target.attachment] |= target.usage;
            m_stored[target.attachment] = true;
        }

        compactAttachments();
    }

    void RenderGraph::compactAttachments()
    {
        // Keep usage and store policy keyed by logical slot. Only Vulkan bindings need dense indices.
        const auto attachment_count = m_usage.size();
        std::vector<uint32_t> index(attachment_count, unused);
        for (uint32_t slot = 0; slot < attachment_count; ++slot)
        {
            if (!m_usage[slot])
                continue;
            index[slot] = static_cast<uint32_t>(m_attachments.size());
            m_attachments.push_back(slot);
            if (!m_stored[slot] && !(m_usage[slot] & RHI_IMAGE_USAGE_SAMPLED_BIT))
                m_usage[slot] |= RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
        }
        for (auto& bindings : m_bindings)
        {
            for (auto& input : bindings.inputs)
                input.attachment = index[input.attachment];
            for (auto& color : bindings.colors)
                color.attachment = index[color.attachment];
            if (bindings.depth.attachment != unused)
                bindings.depth.attachment = index[bindings.depth.attachment];
            for (auto& slot : bindings.preserve)
                slot = index[slot];
        }
    }

    bool RenderGraph::contains(uint32_t id) const
    {
        return std::any_of(m_passes.begin(), m_passes.end(), [id](const Pass& pass) { return pass.id == id; });
    }

    uint32_t RenderGraph::subpass(uint32_t id) const
    {
        for (uint32_t i = 0; i < m_passes.size(); ++i)
            if (m_passes[i].id == id)
                return i;
        throw std::out_of_range("Render pass is not part of the compiled graph");
    }

    uint32_t RenderGraph::input(uint32_t id, size_t slot) const
    {
        return m_attachments.at(m_bindings[subpass(id)].inputs.at(slot).attachment);
    }

    std::vector<RHIAttachmentDescription> RenderGraph::describeTargets(const std::vector<Target>& targets) const
    {
        if (targets.size() != m_usage.size())
            throw std::invalid_argument("Expected one target description per logical attachment");
        std::vector<RHIAttachmentDescription> descriptions;
        descriptions.reserve(m_attachments.size());
        for (auto slot : m_attachments)
        {
            const auto& target = targets[slot];
            if (target.format == RHI_FORMAT_UNDEFINED || target.final_layout == RHI_IMAGE_LAYOUT_UNDEFINED)
                throw std::invalid_argument("Live render target has no format or final layout");
            auto& desc          = descriptions.emplace_back();
            desc.format         = target.format;
            desc.samples        = RHI_SAMPLE_COUNT_1_BIT;
            desc.initialLayout  = target.initial_layout;
            desc.finalLayout    = target.final_layout;
            desc.loadOp         = target.initial_layout == RHI_IMAGE_LAYOUT_UNDEFINED ? RHI_ATTACHMENT_LOAD_OP_CLEAR :
                                                                                        RHI_ATTACHMENT_LOAD_OP_LOAD;
            desc.storeOp        = stored(slot) ? RHI_ATTACHMENT_STORE_OP_STORE : RHI_ATTACHMENT_STORE_OP_DONT_CARE;
            desc.stencilLoadOp  = RHI_ATTACHMENT_LOAD_OP_DONT_CARE;
            desc.stencilStoreOp = RHI_ATTACHMENT_STORE_OP_DONT_CARE;
        }
        return descriptions;
    }

    RHIRenderPass* RenderGraph::createRenderPass(RHI& rhi, const std::vector<Target>& targets) const
    {
        const auto              attachments = describeTargets(targets);
        const auto              subpasses   = descriptions();
        RHIRenderPassCreateInfo info {};
        info.sType           = RHI_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = static_cast<uint32_t>(attachments.size());
        info.pAttachments    = attachments.data();
        info.subpassCount    = static_cast<uint32_t>(subpasses.size());
        info.pSubpasses      = subpasses.data();
        info.dependencyCount = static_cast<uint32_t>(m_dependencies.size());
        info.pDependencies   = m_dependencies.data();
        RHIRenderPass* pass  = nullptr;
        if (!rhi.createRenderPass(&info, pass))
            throw std::runtime_error("Failed to create render pass from graph");
        return pass;
    }

    std::vector<RHISubpassDescription> RenderGraph::descriptions() const&
    {
        std::vector<RHISubpassDescription> result(m_bindings.size());
        for (size_t i = 0; i < m_bindings.size(); ++i)
        {
            const auto& bindings         = m_bindings[i];
            auto&       desc             = result[i];
            desc.pipelineBindPoint       = RHI_PIPELINE_BIND_POINT_GRAPHICS;
            desc.inputAttachmentCount    = static_cast<uint32_t>(bindings.inputs.size());
            desc.pInputAttachments       = bindings.inputs.data();
            desc.colorAttachmentCount    = static_cast<uint32_t>(bindings.colors.size());
            desc.pColorAttachments       = bindings.colors.data();
            desc.pDepthStencilAttachment = bindings.depth.attachment == unused ? nullptr : &bindings.depth;
            desc.preserveAttachmentCount = static_cast<uint32_t>(bindings.preserve.size());
            desc.pPreserveAttachments    = bindings.preserve.data();
        }
        return result;
    }
} // namespace Piccolo
