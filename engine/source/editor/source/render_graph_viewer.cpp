#include "editor/include/render_graph_viewer.h"
#include "editor/include/editor_widgets.h"
#include "runtime/function/render/render_system.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <misc/cpp/imgui_stdlib.h>

namespace Piccolo
{
    using namespace EditorWidgets;
    namespace
    {
        const Json& lookup(const Json& snapshot, const std::string& name)
        {
            const auto& frame = snapshot["frames"][name];
            return frame.is_null() ? snapshot["renderGraphs"][name] : frame;
        }

        const Json& attachment(const Json& graph, int slot)
        {
            for (const auto& item : graph["attachments"].array_items())
                if (item["slot"] == slot) return item;
            static const Json empty;
            return empty;
        }

        bool validGraph(const Json& graph, bool frame)
        {
            const auto& passes = graph["passes"].array_items();
            const auto integer = [](const Json& v) {
                const double n = v.number_value();
                return v.is_number() && n >= 0 && n <= 0x7fffffff && n == std::floor(n);
            };
            const auto index = [&](const Json& v) { return integer(v) && v.number_value() < passes.size(); };
            const auto slot = [&](const Json& v) { return integer(v) && !attachment(graph, v.int_value()).is_null(); };
            if (passes.empty() || !graph["edges"].is_array()) return false;
            for (const auto& item : graph["attachments"].array_items())
            {
                const double usage = item["usage"].number_value();
                if (!integer(item["slot"]) || !integer(item["index"]) || !item["name"].is_string() ||
                    usage < 0 || usage > UINT32_MAX || usage != std::floor(usage)) return false;
            }
            for (size_t i = 0; i < passes.size(); ++i)
            {
                const auto& node = passes[i];
                if (node["index"] != static_cast<int>(i) || node["name"].string_value().empty()) return false;
                if (!node["depth"].is_null() && !slot(node["depth"])) return false;
                for (auto key : {"colors", "preserve"})
                    for (const auto& target : node[key].array_items()) if (!slot(target)) return false;
            }
            for (const auto& edge : graph["edges"].array_items())
                if (!index(edge["from"]) || !index(edge["to"]) || edge["from"].int_value() >= edge["to"].int_value() ||
                    (frame ? !edge["resource"].is_string() : !slot(edge["slot"]))) return false;
            for (const auto& dep : graph["dependencies"].array_items())
            {
                for (auto key : {"from", "to"})
                    if (dep[key] != "external" && !index(dep[key])) return false;
                for (auto key : {"srcStages", "dstStages", "srcAccess", "dstAccess", "flags"})
                {
                    const double mask = dep[key].number_value();
                    if (!dep[key].is_number() || mask < 0 || mask > UINT32_MAX || mask != std::floor(mask)) return false;
                }
            }
            return true;
        }

        const char* resource(const Json& graph, const Json& edge)
        {
            return edge["resource"].is_string() ? edge["resource"].string_value().c_str() :
                attachment(graph, edge["slot"].int_value())["name"].string_value().c_str();
        }

        bool hasSlot(const Json& slots, int slot)
        {
            const auto& items = slots.array_items();
            return std::find(items.begin(), items.end(), slot) != items.end();
        }

        const char* access(const Json& graph, const Json& node, int slot)
        {
            for (const auto& edge : graph["edges"].array_items())
                if (edge["to"] == node["index"] && edge["slot"] == slot)
                    return edge["access"] == "load" ? "RW" : edge["access"] == "sample" ? "S" : "R";
            if (node["depth"] == slot || hasSlot(node["colors"], slot)) return "W";
            return hasSlot(node["preserve"], slot) ? "P" : "";
        }

        const char* endpoint(const Json& graph, const Json& value)
        {
            return value == "external" ? "External" : graph["passes"][value.int_value()]["name"].string_value().c_str();
        }
    }

    bool RenderGraphViewer::load(const std::filesystem::path& path)
    {
        std::ifstream stream(path, std::ios::binary);
        if (!stream) { m_message = "Cannot open " + path.string(); return false; }
        std::string error;
        auto snapshot = Json::parse(std::string(std::istreambuf_iterator<char>(stream), {}), error);
        if (!error.empty() || snapshot["version"] != 1 || !snapshot["frames"]["display"].is_object() ||
            !snapshot["renderGraphs"]["camera"].is_object())
        {
            m_message = "Not a version 1 render graph snapshot";
            return false;
        }
        for (bool frame : {true, false})
            for (const auto& [name, graph] : snapshot[frame ? "frames" : "renderGraphs"].object_items())
                if (!validGraph(graph, frame)) { m_message = "Invalid graph: " + name; return false; }
        m_snapshot = std::move(snapshot);
        m_live = false;
        m_message.clear();
        selectGraph(lookup(m_snapshot, m_key).is_object() ? m_key : "camera");
        return true;
    }

    void RenderGraphViewer::selectGraph(const std::string& key)
    {
        m_key = key;
        m_pass = 0;
        m_slot = -1;
        m_fit = true;
    }

    void RenderGraphViewer::draw(RenderSystem& render, unsigned dock, const std::filesystem::path& root)
    {
        m_active = m_focused = false;
        if (!visible) return;
        if (dock) ImGui::SetNextWindowDockID(dock, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({920, 640}, ImGuiCond_FirstUseEver);
        m_active = ImGui::Begin("Render Graph Viewer", &visible);
        m_focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (!m_active) { ImGui::End(); return; }
        if (ImGui::Checkbox("Live", &m_live)) { m_next_capture = 0; m_message.clear(); }
        ImGui::SameLine();
        const bool refresh = ImGui::Button("Capture");
        ImGui::SetItemTooltip("Inspect the current pipeline without executing it");
        if (refresh || (m_live && ImGui::GetTime() >= m_next_capture))
        {
            auto snapshot = render.graphSnapshot();
            if (snapshot.is_object())
            {
                m_snapshot = std::move(snapshot);
                if (lookup(m_snapshot, m_key).is_null()) selectGraph("camera");
                m_message.clear();
            }
            else m_message = "No active pipeline";
            m_next_capture = ImGui::GetTime() + 0.5;
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(std::max(60.f, ImGui::GetContentRegionAvail().x - 133.f));
        ImGui::InputText("##snapshot", &m_file);
        ImGui::SetItemTooltip("Absolute path or relative to the runtime directory");
        ImGui::SameLine();
        if (ImGui::Button("Load")) load(root / m_file);
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_snapshot.is_object());
        if (ImGui::Button("Export"))
        {
            const auto path = root / "render-graph.json";
            const bool saved = AssetManager::writeJson(path, m_snapshot.dump());
            m_message = (saved ? "Exported " : "Cannot write ") + path.string();
        }
        ImGui::SetItemTooltip("Save the displayed snapshot to render-graph.json in the runtime directory");
        ImGui::EndDisabled();
        if (!m_message.empty()) ImGui::TextWrapped("%s", m_message.c_str());
        if (m_snapshot.is_object()) drawInfo();
        ImGui::End();
    }

    void RenderGraphViewer::drawInfo()
    {
        ImGui::SetNextItemWidth(165);
        if (ImGui::BeginCombo("##graph", m_key.c_str()))
        {
            for (auto group : {"frames", "renderGraphs"})
            {
                ImGui::SeparatorText(group);
                for (const auto& [name, graph] : m_snapshot[group].object_items())
                    if (ImGui::Selectable(name.c_str(), name == m_key)) selectGraph(name);
            }
            ImGui::EndCombo();
        }
        const auto& graph = lookup(m_snapshot, m_key);
        const auto& plan = graph["passes"].array_items();
        if (m_pass >= static_cast<int>(plan.size())) m_pass = 0;
        ImGui::SameLine();
        if (ImGui::Button("Fit")) m_fit = true;
        if (graph["dependencies"].is_array()) { ImGui::SameLine(); ImGui::Checkbox("Sync", &m_sync); }
        const auto& settings = m_snapshot["settings"];
        if (ImGui::GetContentRegionAvail().x > 590) ImGui::SameLine();
        ImGui::TextDisabled("%s   /   FXAA %s   /   %zu passes   /   %zu links",
            settings["pipeline"].string_value().c_str(), settings["fxaa"].string_value().c_str(),
            plan.size(), graph["edges"].array_items().size());
        const auto width = ImGui::GetContentRegionAvail().x;
        const bool stacked = width < 530;
        ImGui::BeginChild("Plan", stacked ? ImVec2(0, ImGui::GetContentRegionAvail().y * .45f) : ImVec2(width * .46f, 0),
                          ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        drawPlan(graph);
        ImGui::EndChild();
        if (!stacked) ImGui::SameLine();
        ImGui::BeginChild("Inspector", {0, 0}, ImGuiChildFlags_Borders);
        if (ImGui::BeginTabBar("Details"))
        {
            if (ImGui::BeginTabItem("Pass")) { drawPass(graph); ImGui::EndTabItem(); }
            if (graph["attachments"].is_array() && ImGui::BeginTabItem("Images"))
            {
                drawAttachments(graph);
                ImGui::EndTabItem();
            }
            if (graph["dependencies"].is_array() && ImGui::BeginTabItem("Barriers"))
            {
                drawBarriers(graph);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::SeparatorText("Pipeline");
        ImGui::TextDisabled("Shadows    Directional: %s    Point: %s", settings["directionalShadows"].bool_value() ? "on" : "off",
                            settings["pointShadows"].bool_value() ? "on" : "off");
        for (const auto& name : graph["pruned"].array_items()) ImGui::BulletText("Pruned: %s", name.string_value().c_str());
        if (graph["outputs"].is_array())
        {
            ImGui::SeparatorText("Frame outputs");
            for (const auto& output : graph["outputs"].array_items()) ImGui::BulletText("%s", output.string_value().c_str());
        }
        ImGui::EndChild();
    }

    void RenderGraphViewer::drawPlan(const Json& graph)
    {
        const auto& nodes = graph["passes"].array_items();
        auto* draw = ImGui::GetWindowDrawList();
        const auto origin = ImGui::GetCursorScreenPos();
        const auto size = ImGui::GetContentRegionAvail();
        if (size.x < 1 || size.y < 1) return;
        const float font = ImGui::GetFontSize();
        const float row = font * 4.1f;
        const float height = row * nodes.size();
        if (m_fit)
        {
            m_zoom = std::clamp(std::min(size.y / height, size.x / (font * 24)), .55f, 1.1f);
            m_pan = {};
            m_fit = false;
        }
        ImGui::InvisibleButton("##canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
        const auto& io = ImGui::GetIO();
        const float cx = origin.x + size.x * .5f;
        const bool hover = ImGui::IsItemHovered();
        if (hover && io.MouseWheel != 0)
        {
            const float old = m_zoom;
            m_zoom = std::clamp(old * std::pow(1.12f, io.MouseWheel), .5f, 2.f);
            m_pan.x += (io.MousePos.x - cx - m_pan.x) * (1 - m_zoom / old);
            m_pan.y += (io.MousePos.y - origin.y - m_pan.y) * (1 - m_zoom / old);
        }
        if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(0) || ImGui::IsMouseDragging(2)))
        {
            m_pan.x += io.MouseDelta.x;
            m_pan.y += io.MouseDelta.y;
        }
        const float unit = font * m_zoom;
        const float mid = cx + m_pan.x;
        const float half = unit * 7.2f;
        const auto y = [&](int i) { return origin.y + m_pan.y + (i + .5f) * row * m_zoom; };
        const auto link = [&](const Json& edge, bool sync, int lane) {
            const int from = edge["from"] == "external" ? -1 : edge["from"].int_value();
            const int to = edge["to"] == "external" ? static_cast<int>(nodes.size()) : edge["to"].int_value();
            const bool selected = from == m_pass || to == m_pass;
            const float sign = sync ? -1 : 1;
            const float x = mid + half * sign;
            const float track = x + sign * unit * (1.f + .58f * (lane % 9));
            const float top = from < 0 ? y(0) - unit * 1.9f : y(from) + unit * .55f;
            const float bottom = to >= static_cast<int>(nodes.size()) ? y(to - 1) + unit * 1.9f : y(to) - unit * .55f;
            const auto ink = selected ? (sync ? warm : accent) : IM_COL32(78, 100, 124, 180);
            const float line = selected ? 2.f : 1.f;
            draw->AddBezierCubic({x, top}, {track, top}, {track, bottom}, {x, bottom}, ink, line);
            draw->AddTriangleFilled({x, bottom}, {x + sign * 6, bottom - 3}, {x + sign * 6, bottom + 3}, ink);
        };
        for (bool front : {false, true})
            for (bool sync : {false, true})
            {
                if (sync && !m_sync) continue;
                int lane = 0;
                for (const auto& edge : graph[sync ? "dependencies" : "edges"].array_items())
                {
                    if ((edge["from"] == m_pass || edge["to"] == m_pass) == front) link(edge, sync, lane);
                    ++lane;
                }
            }
        for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
        {
            const auto& node = nodes[i];
            const ImVec2 a {mid - half, y(i) - unit * 1.55f}, b {mid + half, y(i) + unit * 1.55f};
            const bool over = hover && ImGui::IsMouseHoveringRect(a, b);
            if (over && ImGui::IsMouseClicked(0)) m_pass = i;
            const bool selected = m_pass == i;
            const bool hit = m_slot >= 0 && *access(graph, node, m_slot);
            const auto ink = selected ? accent : hit ? warm : over ? blue : muted;
            draw->AddRectFilled(a, b, selected ? IM_COL32(28, 65, 69, 255) : IM_COL32(32, 43, 60, 255), 5);
            draw->AddRect(a, b, ink, 5, selected ? 2.f : 1.f);
            if (over) ImGui::SetTooltip("%s\nClick to inspect  /  Drag to pan  /  Wheel to zoom", node["name"].string_value().c_str());
            char title[160], sub[96];
            std::snprintf(title, sizeof title, "%02d   %s", i, node["name"].string_value().c_str());
            if (node["cpuMs"].is_number()) std::snprintf(sub, sizeof sub, "CPU  %.3f ms", node["cpuMs"].number_value());
            else if (node["writes"].is_array()) std::snprintf(sub, sizeof sub, "%zu outputs", node["writes"].array_items().size());
            else std::snprintf(sub, sizeof sub, "%zu color%s", node["colors"].array_items().size(), node["depth"].is_number() ? "   + depth" : "");
            draw->PushClipRect(a, b, true);
            draw->AddText(nullptr, unit, {a.x + unit * .55f, a.y + unit * .34f}, ImGui::GetColorU32(ImGuiCol_Text), title);
            draw->AddText(nullptr, unit * .9f, {a.x + unit * .55f, a.y + unit * 1.75f}, ink, sub);
            draw->PopClipRect();
        }
    }

    void RenderGraphViewer::drawPass(const Json& graph)
    {
        const auto& node = graph["passes"][m_pass];
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "%02d   %s", m_pass, node["name"].string_value().c_str());
        if (node["id"].is_number()) ImGui::TextDisabled("Symbol ID: %.0f", node["id"].number_value());
        if (node["resize"].bool_value()) ImGui::TextDisabled("Rebuilds on resize");
        if (node["cpuMs"].is_number())
        {
            ImGui::Text("CPU callback: %.3f ms", node["cpuMs"].number_value());
            ImGui::SetItemTooltip("Last completed execution, including waits. Not a GPU timestamp.");
        }
        for (bool input : {true, false})
        {
            ImGui::SeparatorText(input ? "Reads" : "Consumers");
            int i = 0;
            for (const auto& edge : graph["edges"].array_items())
            {
                if (edge[input ? "to" : "from"] != m_pass) continue;
                const auto& next = edge[input ? "from" : "to"];
                ImGui::PushID(input ? ++i : -(++i));
                char label[256];
                std::snprintf(label, sizeof label, "%s   %s  /  %s", resource(graph, edge), edge["access"].string_value().c_str(), endpoint(graph, next));
                if (ImGui::Selectable(label)) m_pass = next.int_value();
                ImGui::PopID();
            }
            if (!i) ImGui::TextDisabled("None");
        }
        ImGui::SeparatorText("Writes");
        for (const auto& out : node["writes"].array_items()) ImGui::BulletText("%s", out.string_value().c_str());
        for (const auto& item : graph["attachments"].array_items())
        {
            const auto slot = item["slot"].int_value();
            const bool depth = node["depth"] == slot;
            if (depth || hasSlot(node["colors"], slot) || hasSlot(node["preserve"], slot))
                ImGui::BulletText("%s   %s", item["name"].string_value().c_str(), depth ? "depth" :
                                  hasSlot(node["preserve"], slot) ? "preserve only" : "color");
        }
    }

    void RenderGraphViewer::drawAttachments(const Json& graph)
    {
        const auto& nodes = graph["passes"].array_items();
        ImGui::TextWrapped("W write    R input    S sample    RW load    P preserve");
        if (nodes.size() >= 512)
        {
            ImGui::TextDisabled("Too many passes for the image matrix. Inspect individual passes instead.");
            return;
        }
        if (ImGui::BeginTable("lifetime", static_cast<int>(nodes.size()) + 1,
                              ImGuiTableFlags_ScrollX | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit,
                              {0, ImGui::GetTextLineHeightWithSpacing() * (graph["attachments"].array_items().size() + 2) + 24}))
        {
            ImGui::TableSetupScrollFreeze(1, 0);
            ImGui::TableNextColumn(); ImGui::TextDisabled("Slot / Image");
            for (size_t i = 0; i < nodes.size(); ++i) { ImGui::TableNextColumn(); ImGui::TextDisabled("%zu", i); }
            for (const auto& image : graph["attachments"].array_items())
            {
                const int slot = image["slot"].int_value();
                ImGui::TableNextColumn();
                ImGui::PushID(slot);
                char name[144];
                std::snprintf(name, sizeof name, "%d  %s", slot, image["name"].string_value().c_str());
                if (ImGui::Selectable(name, slot == m_slot)) m_slot = m_slot == slot ? -1 : slot;
                for (const auto& pass : nodes)
                {
                    ImGui::TableNextColumn();
                    const auto* op = access(graph, pass, slot);
                    if (!*op) continue;
                    ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(*op == 'W' ? accent : *op == 'P' ? muted : blue), "%s", op);
                    ImGui::SetItemTooltip("%s", pass["name"].string_value().c_str());
                    if (ImGui::IsItemClicked()) { m_pass = pass["index"].int_value(); m_slot = slot; }
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        const auto& selected = attachment(graph, m_slot);
        if (!selected.is_null())
        {
            ImGui::Text("Framebuffer #%d   /   %s", selected["index"].int_value(), selected["stored"].bool_value() ? "stored" : "discarded");
            ImGui::Text("Usage: 0x%08X", static_cast<unsigned>(selected["usage"].number_value()));
        }
        for (const auto& [name, slot] : graph["exports"].object_items())
            ImGui::BulletText("%s  <-  slot %.0f", name.c_str(), slot.number_value());
    }

    void RenderGraphViewer::drawBarriers(const Json& graph)
    {
        ImGui::TextDisabled("Selected pass / stage and access masks");
        for (const auto& dep : graph["dependencies"].array_items())
        {
            if (dep["from"] != m_pass && dep["to"] != m_pass) continue;
            ImGui::TextWrapped("%s -> %s", endpoint(graph, dep["from"]), endpoint(graph, dep["to"]));
            const auto mask = [&](const char* key) { return static_cast<unsigned>(dep[key].number_value()); };
            ImGui::TextDisabled("Stage   %08X -> %08X", mask("srcStages"), mask("dstStages"));
            ImGui::TextDisabled("Access  %08X -> %08X", mask("srcAccess"), mask("dstAccess"));
            ImGui::TextDisabled("Flags   %08X", mask("flags"));
            ImGui::Separator();
        }
    }
}
