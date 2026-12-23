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
        RenderPass::initialize(nullptr);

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
        init_info.PipelineInfoMain.Subpass    = _main_camera_subpass_ui;
        init_info.PipelineInfoMain.RenderPass = ((VulkanRenderPass*)m_framebuffer.render_pass)->getResource();
        init_info.MinImageCount               = 2;
        init_info.ImageCount                  = static_cast<uint32_t>(rhi->m_swapchain_images.size());
        ImGui_ImplVulkan_Init(&init_info);
    }

    void UIPass::draw()
    {
        if (m_window_ui)
        {
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            m_window_ui->preRender();

            float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
            m_rhi->pushEvent(m_rhi->getCurrentCommandBuffer(), "ImGUI", color);

            ImGui::Render();

            ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), std::static_pointer_cast<VulkanRHI>(m_rhi)->m_vk_current_command_buffer);

            m_rhi->popEvent(m_rhi->getCurrentCommandBuffer());
        }
    }
} // namespace Piccolo
