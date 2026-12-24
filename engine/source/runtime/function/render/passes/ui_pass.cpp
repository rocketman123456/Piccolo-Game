#include "runtime/function/render/passes/ui_pass.h"

#include "runtime/function/render/interface/vulkan/vulkan_rhi.h"

#include "runtime/resource/config_manager/config_manager.h"

#include "runtime/function/ui/window_ui.h"

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>

namespace Piccolo
{
    void UIPass::initialize(const RenderPassInitInfo* init_info)
    {
        RenderPass::initialize(init_info);
        m_scene_view = static_cast<const UIPassInitInfo*>(init_info)->scene_view;

        m_framebuffer.render_pass = static_cast<const UIPassInitInfo*>(init_info)->render_pass;
    }

    void UIPass::initializeUIRenderBackend(WindowUI* window_ui)
    {
        m_window_ui = window_ui;

        const auto rhi = std::static_pointer_cast<VulkanRHI>(m_rhi);
        ImGui_ImplGlfw_InitForVulkan(rhi->m_window, true);
        ImGui_ImplVulkan_InitInfo init_info {};
        init_info.Instance                    = rhi->m_instance;
        init_info.PhysicalDevice              = rhi->m_physical_device;
        init_info.Device                      = rhi->m_device;
        init_info.QueueFamily                 = rhi->getQueueFamilyIndices().graphics_family.value();
        init_info.Queue                       = ((VulkanQueue*)rhi->getGraphicsQueue())->getResource();
        init_info.ApiVersion                  = VK_API_VERSION_1_0;
        init_info.DescriptorPoolSize          = 64;
        init_info.PipelineInfoMain.Subpass    = m_subpass;
        init_info.PipelineInfoMain.RenderPass = ((VulkanRenderPass*)m_framebuffer.render_pass)->getResource();
        init_info.MinImageCount               = 2;
        init_info.ImageCount                  = static_cast<uint32_t>(rhi->m_swapchain_images.size());
        ImGui_ImplVulkan_Init(&init_info);
    }

    void UIPass::beginFrame()
    {
        if (m_window_ui)
        {
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            // GLFW can start with no monitor modes while the display is asleep.
            // Use the main window until the backend reports real monitor bounds.
            auto& monitors = ImGui::GetPlatformIO().Monitors;
            if ((ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) && monitors.empty())
            {
                int x, y;
                glfwGetWindowPos(static_cast<VulkanRHI&>(*m_rhi).m_window, &x, &y);
                ImGuiPlatformMonitor fallback;
                fallback.MainPos = fallback.WorkPos = ImVec2(static_cast<float>(x), static_cast<float>(y));
                fallback.MainSize = fallback.WorkSize = ImGui::GetIO().DisplaySize;
                monitors.push_back(fallback);
            }
            ImGui::NewFrame();

            auto rhi = std::static_pointer_cast<VulkanRHI>(m_rhi);
            if (!m_scene_texture)
            {
                const auto view = static_cast<VulkanImageView*>(m_scene_view)->getResource();
                m_scene_texture = (ImTextureID)ImGui_ImplVulkan_AddTexture(view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            }
            m_window_ui->setSceneTexture({m_scene_texture, rhi->m_swapchain_extent.width, rhi->m_swapchain_extent.height});
            m_window_ui->preRender();
        }
    }

    void UIPass::draw()
    {
        if (m_window_ui)
        {
            float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
            m_rhi->pushEvent(m_rhi->getCurrentCommandBuffer(), "ImGUI", color);

            ImGui::Render();

            ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), std::static_pointer_cast<VulkanRHI>(m_rhi)->m_vk_current_command_buffer);

            m_rhi->popEvent(m_rhi->getCurrentCommandBuffer());
            if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
            {
                ImGui::UpdatePlatformWindows();
                m_platform_frame_ready = true;
            }
        }
    }

    void UIPass::renderPlatformWindows()
    {
        // A swapchain rebuild during present invalidates this frame's texture IDs.
        if (m_platform_frame_ready)
        {
            ImGui::RenderPlatformWindowsDefault();
            m_platform_frame_ready = false;
        }
    }

    void UIPass::releaseSceneTexture()
    {
        m_platform_frame_ready = false;
        if (m_scene_texture)
        {
            // The main window fences do not cover platform window submissions.
            vkDeviceWaitIdle(std::static_pointer_cast<VulkanRHI>(m_rhi)->m_device);
            ImGui_ImplVulkan_RemoveTexture((VkDescriptorSet)m_scene_texture);
            m_scene_texture = 0;
        }
    }

    void UIPass::shutdown()
    {
        if (!m_window_ui)
            return;
        releaseSceneTexture();
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        m_window_ui = nullptr;
    }
} // namespace Piccolo
