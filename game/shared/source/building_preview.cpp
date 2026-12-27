#include "building_preview.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace Narusaka
{
    bool BuildingPreview::load(const Json& result)
    {
        m_floors = result["floors"].int_value();
        m_floor = std::min(m_floor, m_floors);
        m_storey = float(result["storey"].number_value());
        return loadFaces(result, 1);
    }

    void BuildingPreview::project(int width, int height)
    {
        using Piccolo::Vector3;
        beginRaster(width, height);
        const float c = std::cos(m_yaw), s = std::sin(m_yaw);
        const float cs = m_floor ? 0.f : std::cos(m_pitch), sn = m_floor ? 1.f : std::sin(m_pitch);
        const auto rotate = [&](const Vector3& p) {
            const float d = p.y*c - p.x*s;
            return Vector3(p.x*c + p.y*s, -p.z*cs - d*sn, d*cs - p.z*sn);
        };
        Vector3 lo = rotate(m_vertices.front()), hi = lo;
        for (const auto& v : m_vertices)
        {
            const auto p = rotate(v);
            lo.x = std::min(lo.x,p.x); lo.y = std::min(lo.y,p.y);
            hi.x = std::max(hi.x,p.x); hi.y = std::max(hi.y,p.y);
        }
        const float scale = .94f * std::min(width/(hi.x-lo.x), height/(hi.y-lo.y));
        const auto screen = [&](const Vector3& v) {
            auto p = rotate(v);
            p.x = (width + (2*p.x-lo.x-hi.x)*scale)*.5f;
            p.y = (height + (2*p.y-lo.y-hi.y)*scale)*.5f;
            return p;
        };
        const float cut = m_floor*m_storey - .25f;
        for (const auto& f : m_faces)
        {
            const auto n = rotate(f.normal);
            const float light = .66f - .25f*n.z - .19f*n.x + .18f*f.normal.z;
            const auto channel = [&](int shift) { return std::clamp(int(((f.pigment >> shift) & 255)*light),0,255); };
            const unsigned color = IM_COL32(channel(16),channel(8),channel(0),255);
            // Clip each convex facet at the ceiling, including sloping rails crossing the cut.
            Vector3 first, previous;
            int count = 0;
            const auto add = [&](const Vector3& v) {
                const auto next = screen(v);
                if (!count) first = next;
                if (count >= 2) rasterize(first,previous,next,color);
                previous = next;
                ++count;
            };
            const auto* points = m_vertices.data()+f.first;
            for (size_t i=0, j=f.count-1; i<f.count; j=i++)
            {
                const auto& a = points[j];
                const auto& b = points[i];
                if (m_floor && (a.z<cut)!=(b.z<cut)) add(a + (b-a)*((cut-a.z)/(b.z-a.z)));
                if (!m_floor || b.z<cut) add(b);
            }
        }
        finishRaster();
    }

    void BuildingPreview::draw()
    {
        if (!ready()) { ImGui::TextDisabled("预览不可用"); return; }
        if (ImGui::Button("正面")) { m_floor = 0; m_pitch = m_yaw = 0; m_changed = true; }
        ImGui::SameLine();
        if (ImGui::Button("全景")) { m_floor = 0; m_yaw = .48f; m_pitch = .32f; m_changed = true; }
        if (m_floors)
        {
            ImGui::TextUnformatted("剖视");
            for (int i=1; i<=m_floors; ++i)
            {
                ImGui::SameLine();
                if (i==m_floor) ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(39,122,119,255));
                const bool clicked = ImGui::Button((std::to_string(i)+"F").c_str());
                if (i==m_floor) ImGui::PopStyleColor();
                if (clicked) { m_floor = i; m_yaw = 0; m_changed = true; }
            }
        }
        const auto p = ImGui::GetCursorScreenPos();
        const auto size = ImGui::GetContentRegionAvail();
        if (size.x<1 || size.y<1) return;
        ImGui::InvisibleButton("##orbit", size);
        const auto delta = ImGui::GetIO().MouseDelta;
        if (ImGui::IsItemActive() && (delta.x || delta.y))
        {
            m_yaw -= delta.x*.013f;
            if (!m_floor) m_pitch = std::clamp(m_pitch+delta.y*.01f,0.f,1.55f);
            m_changed = true;
        }
        ImGui::GetWindowDrawList()->AddRectFilled(p,{p.x+size.x,p.y+size.y},IM_COL32(25,42,55,255));
        const float density = ImGui::GetWindowViewport()->FramebufferScale.x;
        const int w = int(std::round(size.x*density)), h = int(std::round(size.y*density));
        if (m_changed || w!=m_width || h!=m_height) project(w,h);
        paint(p,density);
    }
}
