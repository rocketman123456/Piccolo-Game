#include "person_preview.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numeric>

namespace Narusaka
{
    bool PersonPreview::loadMotion(const Json& result)
    {
        Piccolo::SkeletonData definition {};
        Piccolo::Serializer::read(result["skeleton"], definition);
        const size_t count = definition.bones_map.size();
        if (!count || !definition.is_flat || !definition.in_topological_order ||
            result["clips"].array_items().size() != m_duration.size())
            return false;
        m_rig.buildSkeleton(definition);
        auto map = std::make_shared<Piccolo::AnimSkelMap>();
        map->convert.resize(count);
        std::iota(map->convert.begin(), map->convert.end(), 0);
        auto mask = std::make_shared<Piccolo::BoneBlendMask>();
        mask->enabled.assign(count, 1);
        m_layers.clear();
        for (const auto& item : result["clips"].array_items())
        {
            auto clip = std::make_shared<Piccolo::AnimationClip>();
            Piccolo::Serializer::read(item["clip"], *clip);
            const float duration = float(item["duration"].number_value());
            if (!(duration > 0.f) || clip->node_channels.size() != count || clip->total_frame < 1)
                return false;
            m_duration[m_layers.size()] = duration;
            m_layers.push_back({std::move(clip), map, mask});
        }
        m_matrices.resize(count);
        return true;
    }

    bool PersonPreview::load(const Json& result)
    {
        clear();
        m_vertices.clear();
        if (!result["clips"].is_null() && !loadMotion(result))
            return false;
        m_scale = float(result["scale"].number_value());
        if (!(m_scale > 0.f) || m_layers.size() != m_duration.size())
            return false;
        const auto& faces = result["faces"].array_items();
        m_faces.reserve(faces.size());
        for (const auto& row : faces)
        {
            const auto& data = row.array_items();
            if (data.size() < 14 || data.size() > 53 || (data.size() - 5) % 3 != 0 ||
                size_t(data[1].int_value()) >= m_matrices.size())
            {
                clear();
                return false;
            }
            const auto vector = [&](size_t i) {
                return Piccolo::Vector3 {float(data[i].number_value()), float(data[i + 1].number_value()),
                                         float(data[i + 2].number_value())};
            };
            m_faces.push_back({m_vertices.size(), (data.size() - 5) / 3, size_t(data[1].int_value()),
                               vector(2), unsigned(data[0].int_value())});
            for (size_t i = 5; i < data.size(); i += 3)
                m_vertices.push_back(vector(i));
        }
        m_changed = true;
        return ready();
    }

    void PersonPreview::focusHead(bool close)
    {
        m_changed = true;
        m_close = close;
        if (close)
        {
            m_play = false;
            m_slot = 0;
            m_phase = m_yaw = 0.f;
        }
    }

    void PersonPreview::selectMotion(int slot)
    {
        m_slot = slot;
        m_phase = 0.f;
        m_play = m_changed = true;
        m_close = false;
    }

    void PersonPreview::drawPlayback()
    {
        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float width = (ImGui::GetContentRegionAvail().x - 2 * gap) / 3;
        const char* slots[] = {"待机", "行走", "跑步"};
        for (int i = 0; i < 3; ++i)
        {
            if (i) ImGui::SameLine();
            if (ImGui::Selectable(slots[i], i == m_slot, 0, {width, ImGui::GetFrameHeight()}))
                selectMotion(i);
        }
        if (ImGui::Button(m_play ? "暂停###play" : "播放###play"))
            m_play = !m_play;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::SliderFloat("##phase", &m_phase, 0.f, 1.f, "", ImGuiSliderFlags_NoInput))
        {
            m_play = false;
            m_changed = true;
        }
    }

    // Orthographic projection: depth is linear along each edge and across each scanline.
    // Half-open pixel-center intervals make adjacent triangles share an edge without cracks.
    void PersonPreview::rasterize(Piccolo::Vector3 a, Piccolo::Vector3 b, Piccolo::Vector3 c, unsigned color)
    {
        if ((b.x - a.x) * (c.y - a.y) >= (c.x - a.x) * (b.y - a.y))
            return;
        if (a.y > b.y) std::swap(a, b);
        if (b.y > c.y) std::swap(b, c);
        if (a.y > b.y) std::swap(a, b);

        const auto boundary = [](float v, int limit) {
            return std::clamp(static_cast<int>(std::ceil(v - .5f)), 0, limit);
        };
        const int end = boundary(c.y, m_height);
        for (int y = boundary(a.y, m_height); y < end; ++y)
        {
            const float sample = y + .5f;
            const auto edge = [sample](const auto& p, const auto& q) {
                const float t = (sample - p.y) / (q.y - p.y);
                return ImVec2(p.x + t * (q.x - p.x), p.z + t * (q.z - p.z));
            };
            auto left = edge(a, c);
            auto right = sample < b.y ? edge(a, b) : edge(b, c);
            if (left.x > right.x) std::swap(left, right);
            const int first = boundary(left.x, m_width), last = boundary(right.x, m_width);
            if (first == last) continue;
            const float slope = (right.y - left.y) / (right.x - left.x);
            auto* row = m_pixels.data() + y * m_width;
            for (int x = first; x < last; ++x)
            {
                const float depth = left.y + (x + .5f - left.x) * slope;
                // Keep mesh order for coplanar details within the asset's six-decimal precision.
                if (depth < row[x].depth - 1.e-6f)
                    row[x] = {depth, color};
            }
        }
    }

    void PersonPreview::project(int width, int height, float scale, float baseline)
    {
        m_width = width;
        m_height = height;
        m_pixels.assign(size_t(width) * height, {std::numeric_limits<float>::infinity(), 0});
        // One influence per facet. Sample the same local clip and inverse bind matrices as the game.
        for (size_t i = 0; i < m_layers.size(); ++i)
        {
            m_layers[i].phase = m_phase;
            m_layers[i].gain = int(i) == m_slot ? 1.f : 0.f;
        }
        m_rig.applyAnimation(m_layers);
        m_rig.outputAnimationResult(m_pose);
        for (size_t i = 0; i < m_pose.node.size(); ++i)
            m_matrices[i] = Piccolo::Matrix4x4(m_pose.node[i].transform);

        const float c = std::cos(m_yaw), s = std::sin(m_yaw);
        for (const auto& face : m_faces)
        {
            const auto& bone = m_matrices[face.joint];
            const auto n = bone.transformAffine(face.normal) - bone.getTrans();
            const float facing = n.x * s - n.y * c;
            const float k = .62f + .36f * facing + .25f * n.z - .19f * (n.x * c + n.y * s);
            auto channel = [&](int shift) { return std::clamp(int(((face.pigment >> shift) & 255) * k), 0, 255); };
            const unsigned color = IM_COL32(channel(16), channel(8), channel(0), 255);
            const auto vertex = [&](size_t i) {
                const auto v = bone.transformAffine(m_vertices[face.first + i]);
                return Piccolo::Vector3 {width * .5f + (v.x * c + v.y * s) * scale,
                                         baseline - v.z * scale, v.y * c - v.x * s};
            };
            // Match people.skin(): a tapered quad need not be planar, so cull per triangle.
            const auto first = vertex(0);
            auto previous = vertex(1);
            for (size_t i = 2; i < face.count; ++i)
            {
                const auto next = vertex(i);
                rasterize(first, previous, next, color);
                previous = next;
            }
        }

        // Cache visible flat-color runs. No texture uploads or depth work on stationary frames.
        m_spans.clear();
        for (int y = 0; y < height; ++y)
        {
            const auto* row = m_pixels.data() + y * width;
            for (int x = 0; x < width;)
            {
                const int first = x;
                const unsigned color = row[x++].color;
                while (x < width && row[x].color == color) ++x;
                if (color) m_spans.push_back({first, x, y, color});
            }
        }
        m_changed = false;
    }

    void PersonPreview::draw(const char* name, int height)
    {
        if (!ready())
        {
            ImGui::TextDisabled("预览不可用");
            return;
        }
        if (ImGui::Button(m_close ? "全身###zoom" : "特写###zoom"))
            focusHead(!m_close);
        ImGui::SameLine();
        if (ImGui::Button("正面"))
        {
            m_yaw = 0.f;
            m_changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("背面"))
        {
            m_yaw = 3.14159265f;
            m_changed = true;
        }
        const auto p = ImGui::GetCursorScreenPos();
        auto size = ImGui::GetContentRegionAvail();
        size.y = std::max(60.f, size.y - 2 * ImGui::GetFrameHeightWithSpacing() - ImGui::GetStyle().ItemSpacing.y);
        ImGui::InvisibleButton("##orbit", size);
        if (ImGui::IsItemActive() && ImGui::GetIO().MouseDelta.x != 0.f)
        {
            m_yaw -= ImGui::GetIO().MouseDelta.x * .013f;
            m_changed = true;
        }
        if (m_play)
        {
            m_phase = std::fmod(m_phase + ImGui::GetIO().DeltaTime / m_duration[m_slot], 1.f);
            m_changed = true;
        }

        auto* draw = ImGui::GetWindowDrawList();
        const ImVec2 end {p.x + size.x, p.y + size.y};
        const float x = p.x + size.x * .5f;
        const float unit = std::min(size.y * .403f, size.x * .83f);
        const float scale = m_close ? std::min(size.y * 1.26f, size.x * 1.38f) : unit * m_scale;
        const float y = m_close ? p.y + size.y * .5f + 1.535f * scale : end.y - size.y * .09f;
        draw->PushClipRect(p, end, true);
        draw->AddRectFilledMultiColor(p, end, IM_COL32(34,55,73,255), IM_COL32(34,55,73,255),
                                      IM_COL32(17,29,42,255), IM_COL32(17,29,42,255));
        if (!m_close)
        {
            for (float h = .5f; h < 2.1f; h += .5f)
                draw->AddLine({p.x + 10, y - h * unit}, {end.x - 10, y - h * unit}, IM_COL32(50,72,88,255));
            draw->AddEllipseFilled({x,y}, {scale*.26f,scale*.039f}, IM_COL32(10,18,26,255));
        }
        const float density = ImGui::GetWindowViewport()->FramebufferScale.x;
        const int width = static_cast<int>(std::round(size.x * density));
        const int rows = static_cast<int>(std::round(size.y * density));
        if (m_changed || m_width != width || m_height != rows)
            project(width, rows, scale * density, (y - p.y) * density);
        const float pixel = 1.f / density;
        // PrimRect preserves one physical pixel on Retina. Reserve in 16-bit index batches.
        for (size_t start = 0; start < m_spans.size();)
        {
            const int count = static_cast<int>(std::min<size_t>(8192, m_spans.size() - start));
            draw->PrimReserve(count * 6, count * 4);
            for (int i = 0; i < count; ++i)
            {
                const auto& span = m_spans[start++];
                draw->PrimRect({p.x + span.left * pixel, p.y + span.row * pixel},
                               {p.x + span.right * pixel, p.y + (span.row + 1) * pixel}, span.color);
            }
        }
        char measurement[20];
        std::snprintf(measurement, sizeof(measurement), "%d cm", height);
        const float right = end.x - 10 - ImGui::CalcTextSize(measurement).x;
        draw->PushClipRect(p, {right - 4, end.y}, true);
        draw->AddText({p.x+10,p.y+8}, IM_COL32(135,228,208,255), name);
        draw->PopClipRect();
        draw->AddText({right,p.y+8}, IM_COL32(198,216,226,255), measurement);
        draw->PopClipRect();
        drawPlayback();
    }
} // namespace Narusaka
