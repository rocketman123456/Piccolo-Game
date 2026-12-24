#include "runtime/function/render/frame_graph.h"
#include "runtime/function/render/passes/main_camera_graph.h"
#include "runtime/function/render/passes/particle_pass.h"
#include "runtime/function/render/passes/pick_pass.h"
#include "runtime/function/render/passes/shadow_pass.h"
#include "runtime/function/render/render_graph.h"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace Piccolo;
using Read = RenderGraph::Read;

static void check(bool ok, const char* message)
{
    if (!ok)
        throw std::runtime_error(message);
}

static const RHISubpassDependency& edge(const RenderGraph& graph, uint32_t from, uint32_t to)
{
    const auto src = from == RHI_SUBPASS_EXTERNAL ? from : graph.subpass(from);
    const auto dst = to == RHI_SUBPASS_EXTERNAL ? to : graph.subpass(to);
    for (const auto& dependency : graph.dependencies())
        if (dependency.srcSubpass == src && dependency.dstSubpass == dst)
            return dependency;
    throw std::runtime_error("Missing render graph dependency");
}

static void checkCamera(bool fxaa)
{
    const auto     graph   = makeMainCameraGraph(fxaa);
    const auto     desc    = graph.descriptions();
    const auto     scene   = fxaa ? _main_camera_pass_backup_buffer_odd : _main_camera_pass_post_process_buffer_odd;
    constexpr auto combine = _main_camera_subpass_combine_ui;
    check(desc.size() == (fxaa ? 8u : 7u) && graph.contains(_main_camera_subpass_fxaa) == fxaa &&
              graph.subpass(combine) + 1 == desc.size(),
          "Disabled FXAA must be culled and subpass indices compacted");
    check(graph.input(combine) == scene && graph.input(combine, 1) == _main_camera_pass_post_process_buffer_even,
          "Composite inputs must be the final scene followed by the UI");
    check(graph.stored(scene) && (graph.usage(scene) & RHI_IMAGE_USAGE_SAMPLED_BIT) &&
              !(graph.usage(scene) & RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT) &&
              graph.stored(_main_camera_pass_swap_chain_image),
          "Presentation and detached scene views must survive the camera pass");
    for (auto slot : {_main_camera_pass_gbuffer_a, _main_camera_pass_depth})
        check(graph.stored(slot) && (graph.usage(slot) & RHI_IMAGE_USAGE_TRANSFER_SRC_BIT) &&
                  !(graph.usage(slot) & RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT),
              "Particles need stored normals and depth for transfer");
    for (auto slot :
         {_main_camera_pass_gbuffer_b, _main_camera_pass_gbuffer_c, _main_camera_pass_post_process_buffer_even})
        check(!graph.stored(slot) && (graph.usage(slot) & RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT),
              "Pixel-local intermediate attachments should be transient");
    const auto& ui = desc.at(graph.subpass(_main_camera_subpass_ui));
    check(ui.preserveAttachmentCount == 1 && ui.pPreserveAttachments && ui.pPreserveAttachments[0] == scene,
          "UI pass did not preserve the final scene");
    const auto& composite = edge(graph, fxaa ? _main_camera_subpass_fxaa : _main_camera_subpass_color_grading, combine);
    check((composite.dstAccessMask & RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT) &&
              (composite.dstAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT) &&
              (composite.dstStageMask & RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT) &&
              (composite.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT),
          "Composite must order both the pixel-local read and the implicit scene store");
    check((edge(graph, combine, RHI_SUBPASS_EXTERNAL).dstAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              (edge(graph, RHI_SUBPASS_EXTERNAL, combine).dstAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT),
          "Camera graph lost the swapchain or detached window dependency after subpass compaction");

    if (fxaa)
    {
        const auto& sample = edge(graph, _main_camera_subpass_color_grading, _main_camera_subpass_fxaa);
        check(graph.input(_main_camera_subpass_fxaa) == _main_camera_pass_post_process_buffer_odd &&
                  (sample.srcStageMask & RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT) &&
                  (sample.srcAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT) &&
                  (sample.dstStageMask & RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT) &&
                  (sample.dstAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
                  !(sample.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT),
              "FXAA must sample the graded image across pixels");
    }

    constexpr auto base     = _main_camera_subpass_basepass;
    constexpr auto deferred = _main_camera_subpass_deferred_lighting;
    constexpr auto forward  = _main_camera_subpass_forward_lighting;
    check((edge(graph, deferred, RHI_SUBPASS_EXTERNAL).dstAccessMask & RHI_ACCESS_TRANSFER_READ_BIT) &&
              (edge(graph, forward, RHI_SUBPASS_EXTERNAL).dstAccessMask & RHI_ACCESS_TRANSFER_READ_BIT),
          "Particle transfers must follow the final normal and depth accesses");
    const auto* z = desc.at(graph.subpass(base)).pDepthStencilAttachment;
    check(z && z->attachment == _main_camera_pass_depth && graph.input(deferred, 3) == z->attachment &&
              (edge(graph, base, deferred).srcAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT),
          "Deferred lighting must read depth from the base pass");
    const auto& depth    = edge(graph, base, forward);
    const auto& lighting = desc.at(graph.subpass(forward));
    check((edge(graph, deferred, forward).srcAccessMask & RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT) &&
              (depth.srcAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT) &&
              (depth.dstAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT) &&
              (depth.dstAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT) &&
              lighting.pDepthStencilAttachment && lighting.pDepthStencilAttachment->attachment == z->attachment &&
              lighting.inputAttachmentCount == 0,
          "Forward lighting must load and update depth after deferred lighting");
}

static void reject(std::vector<RenderGraph::Pass>   passes,
                   const char*                      message,
                   std::vector<RenderGraph::Export> exports = {},
                   std::vector<RenderGraph::Import> imports = {})
{
    try
    {
        RenderGraph graph(std::move(passes), 1, 3, std::move(exports), std::move(imports));
    }
    catch (const std::invalid_argument&)
    {
        return;
    }
    throw std::runtime_error(message);
}

static void rejectFrame(std::vector<FrameGraph::Pass> passes, const char* message)
{
    try
    {
        FrameGraph graph(std::move(passes), {FrameResource::Submitted});
    }
    catch (const std::invalid_argument&)
    {
        return;
    }
    throw std::runtime_error(message);
}

static void checkFrame()
{
    using R     = FrameResource;
    using Trace = std::vector<std::string>;
    Trace       executed, resized;
    std::string fail;
    auto        pass = [&](std::string name, std::vector<R> reads, std::vector<R> writes, bool resize = false) {
        auto execute = [&, name] {
            executed.push_back(name);
            return name != fail;
        };
        FrameGraph::Pass node {name, std::move(reads), std::move(writes), execute};
        if (resize)
            node.resize = [&, name] { resized.push_back(name); };
        return node;
    };

    // The display and simulation outputs share submission. Picking runs on demand.
    const std::vector<FrameGraph::Pass> passes {
        pass("particles", {R::CollisionImages}, {R::NextParticles}, true),
        pass("present", {R::DebugColor}, {R::Submitted}),
        pass("readback", {R::PickIds}, {R::PickResult}),
        pass("debug", {R::Composite, R::Depth}, {R::DebugColor, R::DebugDepth}, true),
        pass("windows", {R::Submitted}, {R::PlatformWindows}),
        pass("point", {R::VisibleScene}, {R::PointShadow}),
        pass("camera", {R::DirectionalShadow, R::PointShadow}, {R::SceneColor, R::Depth, R::Normals}, true),
        pass("ui", {R::AcquiredImage}, {R::Viewport}, true),
        pass("pick", {}, {R::PickIds}, true),
        pass("composite", {R::SceneColor, R::Viewport}, {R::Composite}),
        pass("copy", {R::Submitted, R::DebugDepth, R::Normals}, {R::CollisionImages}),
        pass("directional", {R::VisibleScene}, {R::DirectionalShadow}),
        pass("cull", {R::Viewport}, {R::VisibleScene}),
        pass("acquire", {}, {R::AcquiredImage})};

    const FrameGraph frame(passes, {R::PlatformWindows, R::NextParticles});
    check(executed.empty() && resized.empty(), "Compiling a frame executed callbacks");
    frame.resize();
    check(executed.empty() && resized == Trace {"ui", "camera", "debug", "particles"},
          "Resize must visit only reachable callbacks in dependency order");
    fail = "acquire";
    check(!frame.execute() && executed == Trace {"acquire"}, "Failed acquisition did not skip the frame");
    executed.clear();
    fail = "present";
    Trace expected {"acquire", "ui", "cull", "directional", "point", "camera", "composite", "debug", "present"};
    check(!frame.execute() && executed == expected, "Submission failure did not stop dependent work");
    executed.clear();
    fail.clear();
    expected.insert(expected.end(), {"windows", "copy", "particles"});
    check(frame.execute() && executed == expected, "Frame did not execute each reachable pass exactly once in order");

    executed.clear();
    resized.clear();
    const FrameGraph pick(passes, {R::PickResult});
    pick.resize();
    check(resized == Trace {"pick"} && pick.execute() && executed == Trace {"pick", "readback"},
          "Picking unexpectedly depends on the display frame");

    rejectFrame({pass("unused", {}, {R::Depth})}, "Accepted a missing frame output");
    rejectFrame({pass("present", {R::Composite}, {R::Submitted})}, "Accepted a missing frame input");
    rejectFrame({pass("a", {}, {R::Submitted}), pass("b", {}, {R::Submitted})}, "Accepted multiple frame writers");
    rejectFrame({pass("a", {R::Depth}, {R::Submitted}), pass("b", {R::Submitted}, {R::Depth})},
                "Accepted a frame dependency cycle");
    rejectFrame({{"present", {}, {R::Submitted}, {}}}, "Accepted a missing frame callback");
}

static void checkParticles()
{
    RenderSwapData changes;
    changes.addNewParticleEmitter(0, {});
    changes.addNewParticleEmitter(1, {});
    changes.removeParticleEmitter(0);
    const auto& request = *changes.m_particle_submit_request;
    check(request.m_removed.empty() && request.m_emitter_descs.size() == 1 && request.m_emitter_descs.front().id == 1,
          "A canceled creation allocated a batch or renumbered a surviving emitter");

    ParticleEmitterPool pool;
    ParticleEmitterDesc first {}, second {};
    pool.acquire(1).m_emitter_desc_mapped = &first;
    pool.acquire(2).m_emitter_desc_mapped = &second;
    pool.batches[0].m_num_particle = 42;
    pool.batches[1].m_num_particle = 7;
    // The first movement arrives on a skipped frame. Only the other emitter
    // moves on the next frame, and the last movement for that ID wins.
    pool.applyTransforms({{1, {3, 0, 0, 0}, Matrix4x4::IDENTITY}});
    pool.applyTransforms({{2, {4, 0, 0, 0}, Matrix4x4::IDENTITY}, {2, {5, 0, 0, 0}, Matrix4x4::IDENTITY}});
    check(first.m_position.x == 3 && second.m_position.x == 5,
          "Skipped frame lost an emitter movement or replayed an older transform");

    size_t slot;
    ParticleEmitterID old = 1;
    for (ParticleEmitterID id = 3; id < 100; ++id)
    {
        pool.remove(old);
        check(!pool.find(old, slot) && pool.batches[0].m_num_particle == 0,
              "Deleted emitter can still simulate or draw");
        auto& replacement = pool.acquire(id);
        check(&replacement == &pool.batches[0] && replacement.m_emitter_desc_mapped == &first &&
                  pool.find(2, slot) && slot == 1 && pool.batches[1].m_num_particle == 7,
              "Emitter churn allocated another batch or restarted a neighbor");
        pool.applyTransforms({{old, {9, 0, 0, 0}, Matrix4x4::IDENTITY}});
        check(first.m_position.x == 3, "A late movement targeted a recycled slot");
        replacement.m_num_particle = 42;
        old = id;
    }
    pool.clear();
    check(!pool.find(2, slot) && !pool.find(old, slot) && !pool.batches[0].m_num_particle &&
              !pool.batches[1].m_num_particle && &pool.acquire(0) == &pool.batches[0],
          "Level reload retained an emitter or did not recycle the first slot");
}

int main()
{
    checkFrame();
    checkParticles();
    checkCamera(false);
    checkCamera(true);
    const auto pick = PickPass::makeGraph();
    const auto targets =
        pick.describeTargets({{RHI_FORMAT_R32_UINT, RHI_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL},
                              {RHI_FORMAT_D32_SFLOAT, RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}});
    check(targets[0].storeOp == RHI_ATTACHMENT_STORE_OP_STORE &&
              targets[1].storeOp == RHI_ATTACHMENT_STORE_OP_DONT_CARE &&
              targets[1].loadOp == RHI_ATTACHMENT_LOAD_OP_CLEAR && (pick.usage(0) & RHI_IMAGE_USAGE_TRANSFER_SRC_BIT) &&
              (edge(pick, 0, RHI_SUBPASS_EXTERNAL).dstAccessMask & RHI_ACCESS_TRANSFER_READ_BIT),
          "Picking should export only the IDs for readback");
    const RenderGraph overlay({{0, {}, {0}, 1}}, 0, 2, {{0, 0}, {1, 0}});
    constexpr auto    present      = RHI_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    constexpr auto    depth_layout = RHI_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    for (const auto& desc : overlay.describeTargets(
             {{RHI_FORMAT_R8G8B8A8_UNORM, present, present}, {RHI_FORMAT_D32_SFLOAT, depth_layout, depth_layout}}))
        check(desc.loadOp == RHI_ATTACHMENT_LOAD_OP_LOAD && desc.storeOp == RHI_ATTACHMENT_STORE_OP_STORE &&
                  desc.initialLayout == desc.finalLayout,
              "Debug overlays must preserve the imported scene and depth");
    const auto shadow = ShadowPass::makeGraph();
    check(shadow.stored(0) && (shadow.usage(0) & RHI_IMAGE_USAGE_SAMPLED_BIT) && !shadow.stored(1) &&
              (shadow.usage(1) & RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT) &&
              (edge(shadow, RHI_SUBPASS_EXTERNAL, 0).dstAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_READ_BIT) &&
              (edge(shadow, RHI_SUBPASS_EXTERNAL, 0).srcAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              (edge(shadow, 0, RHI_SUBPASS_EXTERNAL).dstAccessMask & RHI_ACCESS_SHADER_READ_BIT),
          "Shadow target must be readable by the camera and safe to overwrite on the next frame");

    // Slots 0 and 2 belong only to a disabled branch. Input lookup must still
    // return logical slots even though the RHI sees compact attachment indices.
    const RenderGraph compact(
        {{1, {{2, 1}, {3, 3}}, {5}}, {2, {}, {1}, 4}, {3, {}, {3}}, {4, {}, {0, 2}}},
        1,
        6,
        {{1, RHI_IMAGE_USAGE_SAMPLED_BIT, RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, RHI_ACCESS_SHADER_READ_BIT}});
    const auto desc = compact.descriptions();
    check(compact.attachments() == std::vector<uint32_t> {1, 3, 4, 5} && !compact.usage(0) && !compact.usage(2) &&
              compact.input(1, 1) == 3 && desc[0].pDepthStencilAttachment->attachment == 2 &&
              desc[1].preserveAttachmentCount == 1 && desc[1].pPreserveAttachments[0] == 0 &&
              desc[2].pInputAttachments[1].attachment == 1 && desc[2].pColorAttachments[0].attachment == 3 &&
              (edge(compact, 1, RHI_SUBPASS_EXTERNAL).srcAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT),
          "Dead attachments must be removed consistently from framebuffer bindings and dependencies");

    // Declare the consumer first. Pass 50 reuses a sampled image after its last reader.
    const RenderGraph graph(
        {{50, {{40, 2}}, {0}}, {90, {}, {1}}, {40, {{10, 0, Read::Sample}, {10, 1}}, {2}}, {10, {}, {0, 1}}}, 50, 3);
    check(graph.subpass(10) == 0 && graph.subpass(40) == 1 && graph.subpass(50) == 2 && !graph.contains(90),
          "Graph ignored producer order or retained dead work");
    const auto& reads = edge(graph, 10, 40);
    const auto& reuse = edge(graph, 40, 50);
    check((reads.dstAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              (reads.dstAccessMask & RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT) &&
              !(reads.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT) &&
              (reuse.srcAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              (reuse.dstAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT) &&
              !(reuse.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT),
          "Merged dependencies lost cross-pixel reads or allowed early attachment reuse");

    reject({{1, {{2, 0}}, {1}}}, "Accepted a missing producer");
    reject({{1, {{2, 0}}, {1}}, {2, {{1, 1}}, {0}}}, "Accepted a cycle");
    reject({{1, {}, {0}}, {1, {}, {1}}}, "Accepted duplicate pass IDs");
    reject({{1, {}, {3}}}, "Accepted an out-of-bounds write");
    reject({{1, {}, {1}}}, "Accepted an unwritten export", {{2, 0}});
    reject({{1, {}, {1}}}, "Accepted an export without a stage", {{1, 0, 0, RHI_ACCESS_SHADER_READ_BIT}});
    reject({{1, {}, {1}}},
           "Accepted an import without a consumer",
           {},
           {{2,
             RHI_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
             RHI_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
             RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
             RHI_ACCESS_SHADER_READ_BIT}});
    reject({{1, {{2, 3}}, {1}}, {2, {}, {0}}}, "Accepted an out-of-bounds read");
    reject({{1, {{2, 0}, {2, 0}}, {1}}, {2, {}, {0}}}, "Accepted duplicate inputs");
    reject({{1, {}, {0}, 0}}, "Accepted one attachment as both color and depth");
    reject({{1, {{2, 1}}, {2}}, {2, {}, {0}}}, "Accepted an unwritten input");
    reject({{1, {{2, 0}}, {0}}, {2, {}, {0}}}, "Accepted a feedback loop");
    reject({{1, {{2, 0, Read::Load}}, {1}}, {2, {}, {0}}}, "Accepted a load without an output");
    reject({{1, {{2, 1}, {3, 0}}, {2}}, {2, {{3, 0, Read::Load}}, {0, 1}}, {3, {}, {0}}},
           "Accepted a read after its image was overwritten");
}
