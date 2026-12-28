#include "editor/include/render_graph_viewer.h"
#include "runtime/function/render/render_system.h"
#include <chrono>
#include <fstream>
#include <imgui_internal.h>
#include "runtime/function/render/frame_graph.h"
#include "runtime/function/render/debugdraw/debug_draw_pipeline.h"
#include "runtime/function/render/graph_snapshot.h"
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
    const auto overlays = sceneColorSubpass(graph);
    check(overlays < graph.subpass(_main_camera_subpass_ui) &&
              graph.passes()[overlays].colors.at(0) == scene && desc[overlays].pDepthStencilAttachment &&
              desc[overlays].pDepthStencilAttachment->attachment == _main_camera_pass_collision_depth &&
              !graph.stored(_main_camera_pass_collision_depth) &&
              (graph.usage(_main_camera_pass_collision_depth) & RHI_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT),
          "Collision rendering needs private depth without overwriting the particle depth image");
    const auto& ui = desc.at(graph.subpass(_main_camera_subpass_ui));
    const auto& preserve = edge(graph, fxaa ? _main_camera_subpass_fxaa : _main_camera_subpass_color_grading,
                                _main_camera_subpass_ui);
    check(ui.preserveAttachmentCount == 1 && ui.pPreserveAttachments && ui.pPreserveAttachments[0] == scene &&
              (preserve.srcAccessMask & RHI_ACCESS_COLOR_ATTACHMENT_WRITE_BIT),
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
    const auto& sample_depth = edge(graph, base, deferred);
    check(z && z->attachment == _main_camera_pass_depth && graph.input(deferred, 3) == z->attachment &&
              (graph.usage(_main_camera_pass_depth) & RHI_IMAGE_USAGE_SAMPLED_BIT) &&
              !desc.at(graph.subpass(deferred)).pDepthStencilAttachment &&
              (sample_depth.srcAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT) &&
              (sample_depth.dstAccessMask & RHI_ACCESS_INPUT_ATTACHMENT_READ_BIT) &&
              (sample_depth.dstAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              !(sample_depth.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT),
          "Deferred lighting must sample neighboring depths after base writes without depth feedback");
    const auto& depth    = edge(graph, base, forward);
    const auto& lighting = desc.at(graph.subpass(forward));
    const auto& resume_depth = edge(graph, deferred, forward);
    check((resume_depth.srcAccessMask & RHI_ACCESS_SHADER_READ_BIT) &&
              (resume_depth.dstAccessMask & RHI_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT) &&
              !(resume_depth.dependencyFlags & RHI_DEPENDENCY_BY_REGION_BIT) &&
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

static void checkViewer(const Json& snapshot)
{
    namespace fs = std::filesystem;
    const auto folder = fs::temp_directory_path() /
        ("piccolo-render-graph-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(folder);
    const auto path = folder / "render-graph.json";
    std::ofstream(path) << snapshot.dump();
    RenderGraphViewer viewer;
    viewer.visible = true;
    check(viewer.load(path), "Cannot inspect an exported render graph");
    auto invalid = snapshot.object_items();
    auto graphs = snapshot["renderGraphs"].object_items();
    auto camera = graphs["camera"].object_items();
    camera["edges"] = Json::array {Json::object {{"from", 0}, {"to", 900}, {"slot", 1}}};
    graphs["camera"] = camera;
    invalid["renderGraphs"] = graphs;
    std::ofstream(path) << Json(invalid).dump();
    check(!viewer.load(path), "Accepted an edge with an invalid subpass endpoint");
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DisplaySize = {1200, 800};
    io.Fonts->AddFontDefault();
    RenderSystem render(nullptr);
    auto frame = [&] {
        ImGui::NewFrame();
        ImGui::LogToBuffer();
        viewer.draw(render, 0, folder);
        const std::string text = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish();
        ImGui::Render();
        return text;
    };
    frame();
    const auto text = frame();
    check(text.find("Base pass") != std::string::npos && text.find("GBuffer A") != std::string::npos &&
              text.find("Pruned: FXAA") != std::string::npos && !viewer.profiling(),
          "A bad import displaced the previous plan or resumed live capture");
    ImGui::ActivateItemByID(ImGui::FindWindowByName("Render Graph Viewer")->GetID("Export"));
    frame();
    std::ifstream input(path);
    std::string error;
    const auto restored = Json::parse(std::string(std::istreambuf_iterator<char>(input), {}), error);
    check(error.empty() && restored == snapshot, "Export did not preserve the frozen graph");
    ImGui::DestroyContext();
    input.close();
    fs::remove_all(folder);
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

    FrameGraph frame(passes, {R::PlatformWindows, R::NextParticles});
    check(frame.pruned() == Trace {"readback", "pick"}, "Display graph omitted or misidentified pruned picking work");
    frame.setProfiling(true);
    check(executed.empty() && resized.empty(), "Compiling a frame executed callbacks");
    frame.resize();
    check(executed.empty() && resized == Trace {"ui", "camera", "debug", "particles"},
          "Resize must visit only reachable callbacks in dependency order");
    fail = "acquire";
    check(!frame.execute() && executed == Trace {"acquire"}, "Failed acquisition did not skip the frame");
    check(frame.lastCpuMs().empty(), "Acquisition failure published partial frame measurements");
    executed.clear();
    fail = "present";
    Trace expected {"acquire", "ui", "cull", "directional", "point", "camera", "composite", "debug", "present"};
    check(!frame.execute() && executed == expected, "Submission failure did not stop dependent work");
    executed.clear();
    fail.clear();
    expected.insert(expected.end(), {"windows", "copy", "particles"});
    check(frame.execute() && executed == expected, "Frame did not execute each reachable pass exactly once in order");
    const auto last = frame.lastCpuMs();
    check(last.size() == expected.size(), "Incomplete CPU measurements for the last successful frame");
    fail = "present";
    check(!frame.execute() && frame.lastCpuMs() == last, "Skipped frame replaced the last complete timing sample");
    fail.clear();

    executed.clear();
    resized.clear();
    const FrameGraph pick(passes, {R::PickResult});
    const auto ids = PickPass::makeGraph();
    for (bool compiled : {false, true})
    {
        const auto camera = makeMainCameraGraph(compiled);
        for (bool enabled : {false, true})
        {
            const auto text = graphSnapshotJson(frame, pick, camera, ids, {true, enabled, false, true}).dump();
            std::string error;
            const auto snapshot = json11::Json::parse(text, error);
            const auto& display = snapshot["frames"]["display"];
            const auto& picking = snapshot["frames"]["picking"];
            check(error.empty() && display["outputs"][1] == "NextParticles" &&
                      display["passes"][0]["name"] == "acquire" && display["passes"][1]["resize"].bool_value() &&
                      display["edges"][0]["resource"] == "AcquiredImage" &&
                      picking["passes"].array_items().size() == 2 && picking["edges"][0]["from"] == 0 &&
                      picking["edges"][0]["to"] == 1 && picking["edges"][0]["resource"] == "PickIds",
                  "Snapshot lost frame ordering or mixed picking with presentation");
            const auto& graph = snapshot["renderGraphs"]["camera"];
            check(display["passes"][0]["cpuMs"].is_number() && picking["passes"][0]["cpuMs"].is_null() &&
                      (compiled ? graph["pruned"].array_items().empty() : graph["pruned"][0] == "FXAA"),
                  "Confused a bypassed subpass with a culled one, or invented pick timings");
            if (!compiled && !enabled) checkViewer(snapshot);
            check(snapshot["settings"]["fxaa"] == (!compiled ? "pruned" : enabled ? "enabled" : "bypass") &&
                      graph["exports"]["SceneColor"] == (compiled ? 3 : 5) &&
                      graph["passes"][compiled ? 6 : 5]["name"] == "UI" &&
                      graph["dependencies"].array_items().size() == camera.dependencies().size(),
                  "Snapshot confused dynamic bypass with pruning or lost the exported color slot");
            bool loaded = false, sampled = false, external = false;
            for (const auto& input : graph["edges"].array_items())
            {
                loaded |= input["access"] == "load" && input["slot"] == 3 && input["from"] == 1;
                sampled |= input["access"] == "sample" && input["slot"] == 5 && input["to"] == 5;
            }
            for (const auto& dep : graph["dependencies"].array_items())
                external |= dep["to"] == "external" && dep["dstAccess"].int_value() & RHI_ACCESS_TRANSFER_READ_BIT;
            check(loaded && sampled == compiled && external, "Lost an image version or an external transfer");
        }
    }
    check(executed.empty() && resized.empty(), "Snapshot ran frame callbacks");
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
    const auto docked = collisionScissor({119.5f, 40, 540, 360, 0, 1}, {800, 600});
    const auto clipped = collisionScissor({-8, 512, 512, 256, 0, 1}, {800, 600});
    const auto hidden = collisionScissor({850, 0, 50, 200, 0, 1}, {800, 600});
    check(docked.offset.x == 120 && docked.offset.y == 40 && docked.extent.width == 539 && docked.extent.height == 360 &&
              clipped.offset.x == 0 && clipped.extent.width == 504 && clipped.extent.height == 88 && !hidden.extent.width,
          "Collision scissor escaped the scene viewport or framebuffer");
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
