#include "runtime/function/render/passes/main_camera_graph.h"

namespace Piccolo
{
    RenderGraph makeMainCameraGraph(bool enable_fxaa)
    {
        using Read              = RenderGraph::Read;
        constexpr auto base     = _main_camera_subpass_basepass;
        constexpr auto deferred = _main_camera_subpass_deferred_lighting;
        constexpr auto forward  = _main_camera_subpass_forward_lighting;
        constexpr auto tone     = _main_camera_subpass_tone_mapping;
        constexpr auto grade    = _main_camera_subpass_color_grading;
        constexpr auto fxaa     = _main_camera_subpass_fxaa;
        constexpr auto ui       = _main_camera_subpass_ui;
        constexpr auto compose  = _main_camera_subpass_combine_ui;

        constexpr auto depth   = _main_camera_pass_depth;
        constexpr auto hdr     = _main_camera_pass_backup_buffer_odd;
        constexpr auto mapped  = _main_camera_pass_backup_buffer_even;
        constexpr auto graded  = _main_camera_pass_post_process_buffer_odd;
        constexpr auto overlay = _main_camera_pass_post_process_buffer_even;

        constexpr auto color    = RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        constexpr auto fragment = RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        constexpr auto depth_stages =
            RHI_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | RHI_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto transfer      = RHI_PIPELINE_STAGE_TRANSFER_BIT;
        constexpr auto color_write   = RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        constexpr auto depth_write   = RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        constexpr auto shader_read   = RHI_ACCESS_SHADER_READ_BIT;
        constexpr auto transfer_read = RHI_ACCESS_TRANSFER_READ_BIT;

        // Tone mapping is the last reader of HDR, so FXAA can reuse that target.
        // Bypassing FXAA removes the pass and exposes the graded image directly.
        const RenderGraph::Input scene =
            enable_fxaa ? RenderGraph::Input {fxaa, hdr} : RenderGraph::Input {grade, graded};
        return RenderGraph(
            {
                {compose, {scene, {ui, overlay}}, {_main_camera_pass_swap_chain_image}},
                {ui, {}, {overlay}},
                {fxaa, {{grade, graded, Read::Sample}}, {hdr}, _main_camera_pass_collision_depth},
                {grade, {{tone, mapped}}, {graded}, enable_fxaa ? RenderGraph::unused : _main_camera_pass_collision_depth},
                {tone, {{forward, hdr}}, {mapped}},
                {forward, {{deferred, hdr, Read::Load}, {base, depth, Read::Load}}, {hdr}, depth},
                {deferred,
                 {{base, _main_camera_pass_gbuffer_a},
                  {base, _main_camera_pass_gbuffer_b},
                  {base, _main_camera_pass_gbuffer_c},
                  {base, depth, Read::Sample}},
                 {hdr}},
                {base,
                 {},
                 {_main_camera_pass_gbuffer_a, _main_camera_pass_gbuffer_b, _main_camera_pass_gbuffer_c},
                 depth},
            },
            compose,
            _main_camera_pass_attachment_count,
            // Particle copies, debug overlays, detached windows and presentation.
            {{_main_camera_pass_gbuffer_a, RHI_IMAGE_USAGE_TRANSFER_SRC_BIT, transfer, transfer_read},
             {depth,
              RHI_IMAGE_USAGE_TRANSFER_SRC_BIT,
              depth_stages | transfer,
              RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | depth_write | transfer_read},
             {scene.attachment, RHI_IMAGE_USAGE_SAMPLED_BIT, fragment, shader_read},
             {_main_camera_pass_swap_chain_image, 0}},
            // Previous frame, shadow maps and acquired swapchain image.
            {{base,
              color | fragment | depth_stages,
              color | depth_stages,
              color_write | depth_write,
              color_write | depth_write},
             {deferred, color | fragment, fragment | color, color_write, shader_read | color_write},
             {forward, color, fragment, color_write, shader_read},
             {compose, color, color, 0, color_write}});
    }
} // namespace Piccolo
