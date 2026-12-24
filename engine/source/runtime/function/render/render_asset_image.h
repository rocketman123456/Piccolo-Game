#pragma once

#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"

namespace Piccolo
{
    // The view wrapper is owned by the asset; VMA owns the underlying image allocation.
    inline void destroyAssetImage(VulkanRHI& rhi, RHIImage* image, RHIImageView* view, VmaAllocation allocation)
    {
        if (view)
        {
            rhi.destroyImageView(view);
            delete static_cast<VulkanImageView*>(view);
        }
        if (image)
        {
            auto* texture = static_cast<VulkanImage*>(image);
            vmaDestroyImage(rhi.m_assets_allocator, texture->getResource(), allocation);
            delete texture;
        }
    }
} // namespace Piccolo
