#include "runtime/function/render/graph_snapshot.h"
#include "runtime/function/render/debugdraw/debug_draw_pipeline.h"
#include "runtime/function/render/frame_graph.h"
#include "runtime/function/render/passes/main_camera_graph.h"
#include "runtime/function/render/passes/shadow_pass.h"

#include <stdexcept>
#include <unordered_map>

namespace Piccolo
{
    namespace
    {
        using json11::Json;
        using R = FrameResource;

        const char* resourceName(R resource)
        {
            switch (resource)
            {
                case R::AcquiredImage: return "AcquiredImage";
                case R::Viewport: return "Viewport";
                case R::VisibleScene: return "VisibleScene";
                case R::DirectionalShadow: return "DirectionalShadow";
                case R::PointShadow: return "PointShadow";
                case R::SceneColor: return "SceneColor";
                case R::Depth: return "Depth";
                case R::Normals: return "Normals";
                case R::Composite: return "Composite";
                case R::DebugColor: return "DebugColor";
                case R::DebugDepth: return "DebugDepth";
                case R::Submitted: return "Submitted";
                case R::PlatformWindows: return "PlatformWindows";
                case R::CollisionImages: return "CollisionImages";
                case R::NextParticles: return "NextParticles";
                case R::PickIds: return "PickIds";
                case R::PickResult: return "PickResult";
            }
            throw std::logic_error("Unknown frame resource");
        }

        Json frameJson(const FrameGraph& graph)
        {
            Json::array passes, edges, outputs;
            std::unordered_map<R, int> writers;
            for (const auto& pass : graph.passes())
            {
                const int index = static_cast<int>(passes.size());
                Json::array writes;
                for (auto resource : pass.reads)
                    edges.emplace_back(Json::object {{"from", writers.at(resource)}, {"to", index},
                                                     {"resource", resourceName(resource)}});
                for (auto resource : pass.writes)
                {
                    writers.emplace(resource, index);
                    writes.emplace_back(resourceName(resource));
                }
                Json::object node {{"index", index}, {"name", pass.name},
                                   {"writes", std::move(writes)}, {"resize", bool(pass.resize)}};
                if (!graph.lastCpuMs().empty()) node["cpuMs"] = graph.lastCpuMs()[index];
                passes.emplace_back(std::move(node));
            }
            for (auto output : graph.outputs())
                outputs.emplace_back(resourceName(output));
            return Json::object {{"passes", std::move(passes)}, {"edges", std::move(edges)},
                                 {"pruned", graph.pruned()}, {"outputs", std::move(outputs)}};
        }

        // json11's int constructor is signed. A double preserves all uint32_t flag bits.
        Json number(uint32_t value) { return static_cast<double>(value); }
        Json endpoint(uint32_t index) { return index == RHI_SUBPASS_EXTERNAL ? Json("external") : number(index); }

        Json renderJson(const RenderGraph& graph, const std::vector<const char*>& names,
                        const std::vector<const char*>& slots, Json::object exports)
        {
            Json::array attachments, passes, edges, dependencies;
            for (auto slot : graph.attachments())
                attachments.emplace_back(Json::object {{"slot", number(slot)}, {"name", slots.at(slot)},
                    {"index", static_cast<int>(attachments.size())}, {"stored", graph.stored(slot)},
                    {"usage", number(graph.usage(slot))}});

            const auto bindings = graph.descriptions();
            for (const auto& pass : graph.passes())
            {
                const auto index = graph.subpass(pass.id);
                for (const auto& input : pass.inputs)
                {
                    const char* mode = input.access == RenderGraph::Read::Sample ? "sample" :
                                       input.access == RenderGraph::Read::Load ? "load" : "input";
                    edges.emplace_back(Json::object {{"from", number(graph.subpass(input.writer))}, {"to", number(index)},
                                                     {"slot", number(input.attachment)}, {"access", mode}});
                }
                Json::array colors, preserve;
                for (auto slot : pass.colors)
                    colors.emplace_back(number(slot));
                const auto& binding = bindings[index];
                for (uint32_t i = 0; i < binding.preserveAttachmentCount; ++i)
                    preserve.emplace_back(number(graph.attachments().at(binding.pPreserveAttachments[i])));
                passes.emplace_back(Json::object {{"index", number(index)}, {"id", number(pass.id)},
                    {"name", names.at(pass.id)}, {"colors", std::move(colors)}, {"preserve", std::move(preserve)},
                    {"depth", pass.depth == RenderGraph::unused ? Json() : number(pass.depth)}});
            }
            for (const auto& dep : graph.dependencies())
                dependencies.emplace_back(Json::object {{"from", endpoint(dep.srcSubpass)}, {"to", endpoint(dep.dstSubpass)},
                    {"srcStages", number(dep.srcStageMask)}, {"dstStages", number(dep.dstStageMask)},
                    {"srcAccess", number(dep.srcAccessMask)}, {"dstAccess", number(dep.dstAccessMask)},
                    {"flags", number(dep.dependencyFlags)}});
            Json::array pruned;
            for (auto id : graph.pruned()) pruned.emplace_back(names.at(id));
            return Json::object {{"passes", std::move(passes)}, {"edges", std::move(edges)},
                {"attachments", std::move(attachments)}, {"dependencies", std::move(dependencies)},
                {"pruned", std::move(pruned)}, {"exports", std::move(exports)}};
        }
    } // namespace

    json11::Json graphSnapshotJson(const FrameGraph& frame, const FrameGraph& picking,
                                   const RenderGraph& camera, const RenderGraph& ids, GraphSettings settings)
    {
        const bool has_fxaa = camera.contains(_main_camera_subpass_fxaa);
        Json::object config {{"pipeline", settings.deferred ? "deferred" : "forward"},
            {"fxaa", !has_fxaa ? "pruned" : settings.fxaa ? "enabled" : "bypass"},
            {"directionalShadows", settings.directional_shadows}, {"pointShadows", settings.point_shadows}};
        // Exports map frame resource names to logical slots, independent of framebuffer compaction.
        Json::object graphs;
        graphs["camera"] = renderJson(camera,
            {"Base pass", "Deferred lighting", "Forward lighting", "Tone mapping", "Color grading", "FXAA", "UI", "Combine UI"},
            {"GBuffer A", "GBuffer B", "GBuffer C", "HDR / FXAA", "Tone mapped", "Graded", "UI", "Collision depth", "Depth", "Swapchain"},
            {{resourceName(R::SceneColor), number(camera.input(_main_camera_subpass_combine_ui))},
             {resourceName(R::Depth), _main_camera_pass_depth}, {resourceName(R::Normals), _main_camera_pass_gbuffer_a},
             {resourceName(R::Composite), _main_camera_pass_swap_chain_image}});
        const auto shadow = ShadowPass::makeGraph();
        for (auto resource : {R::DirectionalShadow, R::PointShadow})
            graphs[resourceName(resource)] = renderJson(shadow, {"Shadow map"}, {"Shadow", "Depth"}, {{resourceName(resource), 0}});
        graphs["overlay"] = renderJson(DebugDrawPipeline::graph(), {"Overlay"}, {"Color", "Depth"},
                                        {{resourceName(R::DebugColor), 0}, {resourceName(R::DebugDepth), 1}});
        graphs["ids"] = renderJson(ids, {"Pick IDs"}, {"Object ID", "Depth"}, {{resourceName(R::PickIds), 0}});
        return Json::object {{"version", 1}, {"settings", std::move(config)},
            {"frames", Json::object {{"display", frameJson(frame)}, {"picking", frameJson(picking)}}},
            {"renderGraphs", std::move(graphs)}};
    }
} // namespace Piccolo
