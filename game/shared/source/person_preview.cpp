#include "person_preview.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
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
        if (!result["clips"].is_null() && !loadMotion(result))
            return false;
        m_scale = float(result["scale"].number_value());
        if (!m_animal && result["animal"].bool_value()) m_yaw = .86f;
        m_animal = result["animal"].bool_value();
        if (!(m_scale > 0.f) || m_layers.size() != m_duration.size())
            return false;
        if (!loadFaces(result, m_matrices.size())) return false;
        if (m_animal)
        {
            m_radius = m_top = 0.f;
            for (const auto& v : m_vertices)
            {
                m_radius = std::max(m_radius, v.x * v.x + v.y * v.y);
                m_top = std::max(m_top, v.z);
            }
            m_radius = std::sqrt(m_radius);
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


    void PersonPreview::project(int width, int height, float scale, float baseline)
    {
        beginRaster(width, height);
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

        finishRaster();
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
        const float unit = m_animal ? std::min(size.y * .73f / m_top, size.x * .46f / m_radius) / m_scale :
                                      std::min(size.y * .403f, size.x * .83f);
        const float scale = m_close ? std::min(size.y * 1.26f, size.x * 1.38f) : unit * m_scale;
        const float y = m_close ? p.y + size.y * .5f + (m_animal ? .67f : 1.535f) * scale : end.y - size.y * .09f;
        draw->PushClipRect(p, end, true);
        draw->AddRectFilledMultiColor(p, end, IM_COL32(34,55,73,255), IM_COL32(34,55,73,255),
                                      IM_COL32(17,29,42,255), IM_COL32(17,29,42,255));
        if (!m_close)
        {
            const float step = m_animal ? .1f : .5f;
            for (float h = step; h < (m_animal ? height * .01f : 2.1f); h += step)
                draw->AddLine({p.x + 10, y - h * unit}, {end.x - 10, y - h * unit}, IM_COL32(50,72,88,255));
            draw->AddEllipseFilled({x,y}, {scale*.26f,scale*.039f}, IM_COL32(10,18,26,255));
        }
        const float density = ImGui::GetWindowViewport()->FramebufferScale.x;
        const int width = static_cast<int>(std::round(size.x * density));
        const int rows = static_cast<int>(std::round(size.y * density));
        if (m_changed || m_width != width || m_height != rows)
            project(width, rows, scale * density, (y - p.y) * density);
        paint(p, density);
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
