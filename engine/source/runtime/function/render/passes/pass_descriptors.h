#pragma once

#include "runtime/function/render/interface/rhi.h"

#include <array>
#include <stdexcept>

namespace Piccolo::PassDescriptors
{
    template<size_t N>
    void createLayout(RHI& rhi, RHIDescriptorSetLayout*& layout,
                      const RHIDescriptorSetLayoutBinding (&bindings)[N], const char* error)
    {
        RHIDescriptorSetLayoutCreateInfo info {};
        info.sType        = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        info.bindingCount = N;
        info.pBindings    = bindings;
        if (!rhi.createDescriptorSetLayout(&info, layout))
            throw std::runtime_error(error);
    }

    inline void allocate(RHI& rhi, RHIDescriptorSetLayout* layout, RHIDescriptorSet*& set, const char* error)
    {
        RHIDescriptorSetAllocateInfo info {};
        info.sType              = RHI_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        info.descriptorPool     = rhi.getDescriptorPoor();
        info.descriptorSetCount = 1;
        info.pSetLayouts        = &layout;
        if (!rhi.allocateDescriptorSets(&info, set))
            throw std::runtime_error(error);
    }

    // These sets have one resource per binding, buffers first and images last.
    // Use the layout itself for the destination binding and type, including after a resize.
    template<size_t N, size_t B, size_t I>
    void update(RHI& rhi, RHIDescriptorSet* set, const RHIDescriptorSetLayoutBinding (&bindings)[N],
                std::array<RHIDescriptorBufferInfo, B>& buffers, std::array<RHIDescriptorImageInfo, I>& images)
    {
        static_assert(B + I == N);
        RHIWriteDescriptorSet writes[N] {};
        for (size_t i = 0; i < N; ++i)
        {
            auto& write           = writes[i];
            write.sType           = RHI_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet          = set;
            write.dstBinding      = bindings[i].binding;
            write.descriptorType  = bindings[i].descriptorType;
            write.descriptorCount = bindings[i].descriptorCount;
            if (i < B)
                write.pBufferInfo = &buffers[i];
            else
                write.pImageInfo = &images[i - B];
        }
        rhi.updateDescriptorSets(N, writes, 0, nullptr);
    }
} // namespace Piccolo::PassDescriptors
