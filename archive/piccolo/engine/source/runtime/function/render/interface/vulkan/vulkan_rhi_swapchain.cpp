#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"
#include "runtime/function/render/interface/vulkan/vulkan_util.h"
#include "runtime/core/base/macro.h"

#include <algorithm>

namespace Piccolo
{
    void VulkanRHI::prepareContext()
    {
        m_vk_current_command_buffer = m_vk_command_buffers[m_current_frame_index];
        ((VulkanCommandBuffer*)m_current_command_buffer)->setResource(m_vk_current_command_buffer);
    }

    void VulkanRHI::waitForFences()
    {
        VkResult res_wait_for_fences =
            _vkWaitForFences(m_device, 1, &m_is_frame_in_flight_fences[m_current_frame_index], VK_TRUE, UINT64_MAX);
        if (VK_SUCCESS != res_wait_for_fences)
        {
            LOG_ERROR("failed to synchronize!");
        }
    }

    void VulkanRHI::resetCommandPool()
    {
        VkResult res_reset_command_pool = _vkResetCommandPool(m_device, m_command_pools[m_current_frame_index], 0);
        if (VK_SUCCESS != res_reset_command_pool)
        {
            LOG_ERROR("failed to synchronize");
        }
    }

    // True tells the frame graph to skip this frame; false means the command buffer is recording.
    bool VulkanRHI::prepareBeforePass(std::function<void()> passUpdateAfterRecreateSwapchain)
    {
        // GLFW updates ImGui's display size immediately. Some surfaces still
        // acquire an image of the previous size with VK_SUBOPTIMAL_KHR.
        int width, height;
        glfwGetFramebufferSize(m_window, &width, &height);
        if (width != m_framebuffer_width || height != m_framebuffer_height)
            m_swapchain_rebuild_pending = true;

        bool rebuilt = false;
        for (;;)
        {
            if (m_swapchain_rebuild_pending)
            {
                recreateSwapchain();
                if (m_swapchain_rebuild_pending) // Closed while minimized or failed to wait for fences.
                    return true;
                passUpdateAfterRecreateSwapchain();
                rebuilt = true;
            }

            const VkResult result = vkAcquireNextImageKHR(m_device,
                                                         m_swapchain,
                                                         UINT64_MAX,
                                                         m_image_available_for_render_semaphores[m_current_frame_index],
                                                         VK_NULL_HANDLE,
                                                         &m_current_swapchain_image_index);
            if (result == VK_ERROR_OUT_OF_DATE_KHR)
            {
                // No image was acquired or semaphore signaled. Retry at most once during live resize.
                m_swapchain_rebuild_pending = true;
                if (rebuilt)
                    return true;
                continue;
            }
            if (result == VK_SUBOPTIMAL_KHR)
            {
                // This image is valid. The normal submission consumes the acquire semaphore.
                m_swapchain_rebuild_pending = true;
            }
            else if (result != VK_SUCCESS)
            {
                LOG_ERROR("vkAcquireNextImageKHR failed ({})", static_cast<int>(result));
                return true;
            }
            break;
        }

        // From here on, submission must consume the acquire semaphore. A recording failure is fatal.
        VkCommandBufferBeginInfo command_buffer_begin_info {};
        command_buffer_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

        VkResult res_begin_command_buffer =
            _vkBeginCommandBuffer(m_vk_command_buffers[m_current_frame_index], &command_buffer_begin_info);

        if (VK_SUCCESS != res_begin_command_buffer)
        {
            LOG_FATAL("vkBeginCommandBuffer failed after acquiring a swapchain image");
            return true;
        }
        return false;
    }

    void VulkanRHI::submitRendering()
    {
        // Frame resources rotate on the CPU. Presentation waits belong to the image acquired by Vulkan.
        const auto frame = m_current_frame_index;
        const auto image = m_current_swapchain_image_index;
        auto& fence = m_is_frame_in_flight_fences[frame];
        auto& present_ready = m_image_finished_for_presentation_semaphores[image];

        // The subsequent texture copy waits on this submission, so failure cannot be treated as a skipped frame.
        VkResult res_end_command_buffer = _vkEndCommandBuffer(m_vk_command_buffers[frame]);
        if (VK_SUCCESS != res_end_command_buffer)
        {
            LOG_FATAL("vkEndCommandBuffer failed ({})", static_cast<int>(res_end_command_buffer));
        }

        auto* copy_ready = static_cast<VulkanSemaphore*>(m_image_available_for_texturescopy_semaphores[frame]);
        const VkSemaphore semaphores[] = {copy_ready->getResource(), present_ready};
        VkPipelineStageFlags wait_stages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
        VkSubmitInfo         submit_info   = {};
        submit_info.sType                  = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit_info.waitSemaphoreCount     = 1;
        submit_info.pWaitSemaphores        = &m_image_available_for_render_semaphores[frame];
        submit_info.pWaitDstStageMask      = wait_stages;
        submit_info.commandBufferCount     = 1;
        submit_info.pCommandBuffers        = &m_vk_command_buffers[frame];
        submit_info.signalSemaphoreCount   = 2;
        submit_info.pSignalSemaphores      = semaphores;

        // Reset only when work is ready to submit. A skipped acquire would leave the fence unsignaled.
        VkResult res_reset_fences = _vkResetFences(m_device, 1, &fence);

        if (VK_SUCCESS != res_reset_fences)
        {
            LOG_FATAL("vkResetFences failed ({})", static_cast<int>(res_reset_fences));
        }
        VkResult res_queue_submit =
            vkQueueSubmit(static_cast<VulkanQueue*>(m_graphics_queue)->getResource(), 1, &submit_info, fence);
        
        if (VK_SUCCESS != res_queue_submit)
        {
            LOG_FATAL("vkQueueSubmit failed ({})", static_cast<int>(res_queue_submit));
        }

        // present swapchain
        VkPresentInfoKHR present_info   = {};
        present_info.sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = 1;
        present_info.pWaitSemaphores    = &present_ready;
        present_info.swapchainCount     = 1;
        present_info.pSwapchains        = &m_swapchain;
        present_info.pImageIndices      = &image;

        VkResult present_result = vkQueuePresentKHR(m_present_queue, &present_info);
#ifdef __APPLE__
        // Allow the initial dock layout to settle before showing the window.
        if ((present_result == VK_SUCCESS || present_result == VK_SUBOPTIMAL_KHR) &&
            m_startup_presents && --m_startup_presents == 0)
        {
            vkQueueWaitIdle(m_present_queue);
            glfwShowWindow(m_window);
        }
#endif
        if (VK_ERROR_OUT_OF_DATE_KHR == present_result || VK_SUBOPTIMAL_KHR == present_result)
        {
            // Platform windows sample the scene and particles copy its depth and normals after present.
            // Keep those images and their descriptors alive until the next frame's acquisition.
            m_swapchain_rebuild_pending = true;
        }
        else if (VK_SUCCESS != present_result)
        {
            LOG_FATAL("vkQueuePresentKHR failed ({})", static_cast<int>(present_result));
        }

        m_current_frame_index = (m_current_frame_index + 1) % k_max_frames_in_flight;
    }

    // Per-image presentation semaphores are allocated by createSwapchain once the image count is known.
    void VulkanRHI::createSyncPrimitives()
    {
        VkSemaphoreCreateInfo semaphore_create_info {};
        semaphore_create_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

        VkFenceCreateInfo fence_create_info {};
        fence_create_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        // The first use of each slot waits before any submission has had a chance to signal it.
        fence_create_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

        for (uint32_t i = 0; i < k_max_frames_in_flight; i++)
        {
            m_image_available_for_texturescopy_semaphores[i] = new VulkanSemaphore();
            if (vkCreateSemaphore(
                    m_device, &semaphore_create_info, nullptr, &m_image_available_for_render_semaphores[i]) !=
                    VK_SUCCESS ||
                vkCreateSemaphore(
                    m_device, &semaphore_create_info, nullptr, &(((VulkanSemaphore*)m_image_available_for_texturescopy_semaphores[i])->getResource())) !=
                    VK_SUCCESS ||
                vkCreateFence(m_device, &fence_create_info, nullptr, &m_is_frame_in_flight_fences[i]) != VK_SUCCESS)
            {
                LOG_ERROR("vk create semaphore & fence");
            }

            m_rhi_is_frame_in_flight_fences[i] = new VulkanFence();
            ((VulkanFence*)m_rhi_is_frame_in_flight_fences[i])->setResource(m_is_frame_in_flight_fences[i]);
        }
    }

    void VulkanRHI::createFramebufferImageAndView()
    {
        VulkanUtil::createImage(m_physical_device,
                                m_device,
                                m_swapchain_extent.width,
                                m_swapchain_extent.height,
                                (VkFormat)m_depth_image_format,
                                VK_IMAGE_TILING_OPTIMAL,
                                VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                    VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                                ((VulkanImage*)m_depth_image)->getResource(),
                                m_depth_image_memory,
                                0,
                                1,
                                1);

        ((VulkanImageView*)m_depth_image_view)->setResource(
            VulkanUtil::createImageView(m_device, ((VulkanImage*)m_depth_image)->getResource(), (VkFormat)m_depth_image_format, VK_IMAGE_ASPECT_DEPTH_BIT, VK_IMAGE_VIEW_TYPE_2D, 1, 1));
    }

    void VulkanRHI::createSwapchain()
    {
        // Compare against the requested size, since the surface can clamp its extent.
        glfwGetFramebufferSize(m_window, &m_framebuffer_width, &m_framebuffer_height);
        // query all supports of this physical device
        SwapChainSupportDetails swapchain_support_details = querySwapChainSupport(m_physical_device);

        // choose the best or fitting format
        VkSurfaceFormatKHR chosen_surface_format =
            chooseSwapchainSurfaceFormatFromDetails(swapchain_support_details.formats);
        // choose the best or fitting present mode
        VkPresentModeKHR chosen_presentMode =
            chooseSwapchainPresentModeFromDetails(swapchain_support_details.presentModes);
        // choose the best or fitting extent
        VkExtent2D chosen_extent = chooseSwapchainExtentFromDetails(swapchain_support_details.capabilities);

        uint32_t image_count = swapchain_support_details.capabilities.minImageCount + 1;
        if (swapchain_support_details.capabilities.maxImageCount > 0 &&
            image_count > swapchain_support_details.capabilities.maxImageCount)
        {
            image_count = swapchain_support_details.capabilities.maxImageCount;
        }

        VkSwapchainCreateInfoKHR createInfo {};
        createInfo.sType   = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        createInfo.surface = m_surface;

        createInfo.minImageCount    = image_count;
        createInfo.imageFormat      = chosen_surface_format.format;
        createInfo.imageColorSpace  = chosen_surface_format.colorSpace;
        createInfo.imageExtent      = chosen_extent;
        createInfo.imageArrayLayers = 1;
        createInfo.imageUsage       = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

        uint32_t queueFamilyIndices[] = {m_queue_indices.graphics_family.value(), m_queue_indices.present_family.value()};

        if (m_queue_indices.graphics_family != m_queue_indices.present_family)
        {
            createInfo.imageSharingMode      = VK_SHARING_MODE_CONCURRENT;
            createInfo.queueFamilyIndexCount = 2;
            createInfo.pQueueFamilyIndices   = queueFamilyIndices;
        }
        else
        {
            createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        }

        createInfo.preTransform   = swapchain_support_details.capabilities.currentTransform;
        createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        createInfo.presentMode    = chosen_presentMode;
        createInfo.clipped        = VK_TRUE;

        createInfo.oldSwapchain = VK_NULL_HANDLE;

        const VkResult result = vkCreateSwapchainKHR(m_device, &createInfo, nullptr, &m_swapchain);
        if (result != VK_SUCCESS)
        {
            LOG_FATAL("vkCreateSwapchainKHR failed ({})", static_cast<int>(result));
        }

        if (vkGetSwapchainImagesKHR(m_device, m_swapchain, &image_count, nullptr) != VK_SUCCESS || image_count == 0)
            LOG_FATAL("Failed to query the swapchain image count");
        if (image_count < 2)
            LOG_FATAL("Vulkan returned only one swapchain image; ImGui requires at least two. Check VK_DRIVER_FILES and VK_ICD_FILENAMES.");
        m_swapchain_images.resize(image_count);
        if (vkGetSwapchainImagesKHR(m_device, m_swapchain, &image_count, m_swapchain_images.data()) != VK_SUCCESS)
            LOG_FATAL("Failed to retrieve swapchain images");

        // A graphics fence does not guarantee that presentation consumed its wait.
        // Reacquiring the same swapchain image does, even on a separate present queue.
        m_image_finished_for_presentation_semaphores.resize(image_count);
        VkSemaphoreCreateInfo info {};
        info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
        for (auto& semaphore : m_image_finished_for_presentation_semaphores)
            if (vkCreateSemaphore(m_device, &info, nullptr, &semaphore) != VK_SUCCESS)
                LOG_FATAL("Failed to create presentation semaphore");

        m_swapchain_image_format = (RHIFormat)chosen_surface_format.format;
        m_swapchain_extent.height = chosen_extent.height;
        m_swapchain_extent.width = chosen_extent.width;

        m_scissor = {{0, 0}, {m_swapchain_extent.width, m_swapchain_extent.height}};
    }

    void VulkanRHI::createSwapchainImageViews()
    {
        m_swapchain_imageviews.resize(m_swapchain_images.size());

        // create imageview (one for each this time) for all swapchain images
        for (size_t i = 0; i < m_swapchain_images.size(); i++)
        {
            VkImageView vk_image_view;
            vk_image_view = VulkanUtil::createImageView(m_device,
                                                                   m_swapchain_images[i],
                                                                   (VkFormat)m_swapchain_image_format,
                                                                   VK_IMAGE_ASPECT_COLOR_BIT,
                                                                   VK_IMAGE_VIEW_TYPE_2D,
                                                                   1,
                                                                   1);
            m_swapchain_imageviews[i] = new VulkanImageView();
            ((VulkanImageView*)m_swapchain_imageviews[i])->setResource(vk_image_view);
        }
    }

    void VulkanRHI::clearSwapchain()
    {
        vkQueueWaitIdle(m_present_queue);
        for (auto semaphore : m_image_finished_for_presentation_semaphores)
            vkDestroySemaphore(m_device, semaphore, nullptr);
        m_image_finished_for_presentation_semaphores.clear();
        for (auto imageview : m_swapchain_imageviews)
        {
            destroyImageView(imageview);
            delete static_cast<VulkanImageView*>(imageview);
        }
        m_swapchain_imageviews.clear();
        m_swapchain_images.clear();
        vkDestroySwapchainKHR(m_device, m_swapchain, nullptr);
        m_swapchain = VK_NULL_HANDLE;
    }

    void VulkanRHI::recreateSwapchain()
    {
        int width  = 0;
        int height = 0;
        glfwGetFramebufferSize(m_window, &width, &height);
        while (width == 0 || height == 0)
        {
            if (glfwWindowShouldClose(m_window))
                return;
            glfwWaitEvents();
            glfwGetFramebufferSize(m_window, &width, &height);
        }

        VkResult res_wait_for_fences =
            _vkWaitForFences(m_device, k_max_frames_in_flight, m_is_frame_in_flight_fences, VK_TRUE, UINT64_MAX);
        if (VK_SUCCESS != res_wait_for_fences)
        {
            LOG_ERROR("_vkWaitForFences failed");
            return;
        }

        destroyImageView(m_depth_image_view);
        vkDestroyImage(m_device, ((VulkanImage*)m_depth_image)->getResource(), NULL);
        vkFreeMemory(m_device, m_depth_image_memory, NULL);

        clearSwapchain();
        createSwapchain();
        createSwapchainImageViews();
        createFramebufferImageAndView();
        m_swapchain_rebuild_pending = false;
    }

    Piccolo::SwapChainSupportDetails VulkanRHI::querySwapChainSupport(VkPhysicalDevice physicalm_device)
    {
        SwapChainSupportDetails details_result;

        // capabilities
        vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalm_device, m_surface, &details_result.capabilities);

        // formats
        uint32_t format_count;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physicalm_device, m_surface, &format_count, nullptr);
        if (format_count != 0)
        {
            details_result.formats.resize(format_count);
            vkGetPhysicalDeviceSurfaceFormatsKHR(
                physicalm_device, m_surface, &format_count, details_result.formats.data());
        }

        // present modes
        uint32_t presentmode_count;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physicalm_device, m_surface, &presentmode_count, nullptr);
        if (presentmode_count != 0)
        {
            details_result.presentModes.resize(presentmode_count);
            vkGetPhysicalDeviceSurfacePresentModesKHR(
                physicalm_device, m_surface, &presentmode_count, details_result.presentModes.data());
        }

        return details_result;
    }

    VkSurfaceFormatKHR
    VulkanRHI::chooseSwapchainSurfaceFormatFromDetails(const std::vector<VkSurfaceFormatKHR>& available_surface_formats)
    {
        for (const auto& surface_format : available_surface_formats)
        {
            // TODO: select the VK_FORMAT_B8G8R8A8_SRGB surface format,
            // there is no need to do gamma correction in the fragment shader
            if (surface_format.format == VK_FORMAT_B8G8R8A8_UNORM &&
                surface_format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            {
                return surface_format;
            }
        }
        return available_surface_formats[0];
    }

    VkPresentModeKHR
    VulkanRHI::chooseSwapchainPresentModeFromDetails(const std::vector<VkPresentModeKHR>& available_present_modes)
    {
        for (VkPresentModeKHR present_mode : available_present_modes)
        {
            if (VK_PRESENT_MODE_MAILBOX_KHR == present_mode)
            {
                return VK_PRESENT_MODE_MAILBOX_KHR;
            }
        }

        return VK_PRESENT_MODE_FIFO_KHR;
    }

    VkExtent2D VulkanRHI::chooseSwapchainExtentFromDetails(const VkSurfaceCapabilitiesKHR& capabilities)
    {
        if (capabilities.currentExtent.width != UINT32_MAX)
        {
            return capabilities.currentExtent;
        }
        else
        {
            int width, height;
            glfwGetFramebufferSize(m_window, &width, &height);

            VkExtent2D actualExtent = {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};

            actualExtent.width =
                std::clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            actualExtent.height =
                std::clamp(actualExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

            return actualExtent;
        }
    }

    RHISemaphore* &VulkanRHI::getTextureCopySemaphore(uint32_t index)
    {
        return m_image_available_for_texturescopy_semaphores[index];
    }

    RHIFence* const* VulkanRHI::getFenceList() const
    {
        return m_rhi_is_frame_in_flight_fences;
    }

    RHISwapChainDesc VulkanRHI::getSwapchainInfo()
    {
        return {m_swapchain_extent, m_swapchain_image_format, &m_viewport, &m_scissor};
    }
    RHIDepthImageDesc VulkanRHI::getDepthImageInfo() const
    {
        RHIDepthImageDesc desc;
        desc.depth_image_format = m_depth_image_format;
        desc.depth_image_view = m_depth_image_view;
        desc.depth_image = m_depth_image;
        return desc;
    }
    uint8_t VulkanRHI::getMaxFramesInFlight() const
    {
        return k_max_frames_in_flight;
    }
    uint8_t VulkanRHI::getCurrentFrameIndex() const
    {
        return m_current_frame_index;
    }
    void VulkanRHI::setCurrentFrameIndex(uint8_t index)
    {
        m_current_frame_index = index;
    }
} // namespace Piccolo
