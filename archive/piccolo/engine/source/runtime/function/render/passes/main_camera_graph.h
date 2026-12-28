#pragma once

#include "runtime/function/render/render_graph.h"

namespace Piccolo
{
    enum
    {
        _main_camera_pass_gbuffer_a                     = 0,
        _main_camera_pass_gbuffer_b                     = 1,
        _main_camera_pass_gbuffer_c                     = 2,
        _main_camera_pass_backup_buffer_odd             = 3,
        _main_camera_pass_backup_buffer_even            = 4,
        _main_camera_pass_post_process_buffer_odd       = 5,
        _main_camera_pass_post_process_buffer_even      = 6,
        _main_camera_pass_collision_depth               = 7,
        _main_camera_pass_depth                         = 8,
        _main_camera_pass_swap_chain_image              = 9,
        _main_camera_pass_custom_attachment_count       = 5,
        _main_camera_pass_post_process_attachment_count = 2,
        _main_camera_pass_attachment_count              = 10,
    };

    // Symbolic pass IDs. The graph assigns Vulkan subpass indices after pruning.
    enum
    {
        _main_camera_subpass_basepass = 0,
        _main_camera_subpass_deferred_lighting,
        _main_camera_subpass_forward_lighting,
        _main_camera_subpass_tone_mapping,
        _main_camera_subpass_color_grading,
        _main_camera_subpass_fxaa,
        _main_camera_subpass_ui,
        _main_camera_subpass_combine_ui,
        _main_camera_subpass_count
    };

    RenderGraph makeMainCameraGraph(bool enable_fxaa);

    // The composite's first input is also the texture sampled by detached Scene windows.
    inline uint32_t sceneColorSubpass(const RenderGraph& graph)
    {
        const auto& combine = graph.passes().at(graph.subpass(_main_camera_subpass_combine_ui));
        return graph.subpass(combine.inputs.front().writer);
    }
} // namespace Piccolo
