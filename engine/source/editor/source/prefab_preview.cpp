#include "prefab_preview.h"
#include "prefab_draft.h"
#include "runtime/function/render/render_resource_base.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/res_type/components/mesh.h"
#include <algorithm>
#include <cmath>
#include <cfloat>

namespace Piccolo
{
    void PrefabPreview::load(const AssetManager& assets)
    {
        m_points.clear();
        m_faces.clear();
        m_error.clear();
        try
        {
            MeshComponentRes mesh;
            Serializer::read(m_meshes, mesh);
            AxisAlignedBox bounds;
            for (const auto& part : mesh.m_sub_meshes)
            {
                AxisAlignedBox box;
                const auto data = RenderResourceBase::loadMeshData(assets, {part.m_obj_file_ref}, box).m_static_mesh_data;
                const auto* verts = static_cast<const MeshVertexDataDefinition*>(data.m_vertex_buffer->m_data);
                const auto* indices = static_cast<const uint16_t*>(data.m_index_buffer->m_data);
                const auto matrix = part.m_transform.getMatrix();
                const size_t offset = m_points.size();
                for (size_t i = 0; i < data.m_vertex_buffer->m_size / sizeof(*verts); ++i)
                {
                    const auto& v = verts[i];
                    const auto point = matrix.transformAffine(Vector3(v.x, v.y, v.z));
                    if (!std::isfinite(point.squaredLength())) throw std::runtime_error("Invalid vertex position");
                    bounds.merge(point);
                    m_points.push_back(point);
                }
                for (size_t i = 0; i + 2 < data.m_index_buffer->m_size / sizeof(*indices); i += 3)
                    m_faces.push_back({offset + indices[i], offset + indices[i+1], offset + indices[i+2]});
            }
            for (auto& point : m_points) point -= bounds.getCenter();
            m_projected.resize(m_points.size());
            m_dirty = true;
        }
        catch (const std::runtime_error& ex) { m_faces.clear(); m_error = ex.what(); }
    }

    void PrefabPreview::rasterize()
    {
        Transform pose;
        if (m_transform.is_object()) Serializer::read(m_transform, pose);
        pose.m_position = Vector3::ZERO; // The preview is framed on the model, not its scene placement.
        const auto transform = pose.getMatrix();
        const float cy = std::cos(m_yaw), sy = std::sin(m_yaw), cp = std::cos(m_pitch), sp = std::sin(m_pitch);
        float extent = 0;
        for (size_t i = 0; i < m_points.size(); ++i)
        {
            const auto p = transform.transformAffine(m_points[i]);
            const float depth = p.x * sy - p.y * cy;
            m_projected[i] = {p.x * cy + p.y * sy, depth * sp - p.z * cp, depth * cp + p.z * sp};
            extent = std::max(extent, p.squaredLength());
        }
        if (!std::isfinite(extent) || extent <= 0) throw SerializationError("Empty or invalid model bounds");
        const float scale = .46f * size / std::sqrt(extent);
        for (auto& p : m_projected) p = p * scale + Vector3(size * .5f, size * .5f, 0);
        m_pixels.assign(size * size, IM_COL32(16, 22, 31, 255));
        m_depth.assign(size * size, -FLT_MAX);
        const auto light = Vector3(-.42f, -.72f, .54f).normalisedCopy();
        for (auto face : m_faces)
        {
            const auto a = m_projected[face.a], b = m_projected[face.b], c = m_projected[face.c];
            const auto ab = b - a, ac = c - a, normal = ab.crossProduct(ac);
            if (std::abs(normal.z) < 1.e-6f) continue;
            const float intensity = .23f + .77f * std::max(0.f, (normal.z < 0 ? -normal : normal).normalisedCopy().dotProduct(light));
            const ImU32 color = IM_COL32(int(163 * intensity), int(214 * intensity), int(236 * intensity), 255);
            const int right = std::min(size - 1, int(std::max({a.x, b.x, c.x})));
            const int bottom = std::min(size - 1, int(std::max({a.y, b.y, c.y})));
            const int left = std::max(0, int(std::min({a.x, b.x, c.x})));
            for (int y = std::max(0, int(std::min({a.y, b.y, c.y}))); y <= bottom; ++y)
                for (int x = left; x <= right; ++x)
                {
                    const float dx = x + .5f - a.x, dy = y + .5f - a.y;
                    const float u = (dx * ac.y - dy * ac.x) / normal.z, v = (ab.x * dy - ab.y * dx) / normal.z;
                    if (u < 0 || v < 0 || u + v > 1) continue;
                    const float z = a.z + u * ab.z + v * ac.z;
                    const int index = y * size + x;
                    if (z <= m_depth[index]) continue;
                    m_depth[index] = z;
                    m_pixels[index] = color;
                }
        }
        m_upload = true;
    }

    void PrefabPreview::draw(const Json& resolved, const AssetManager& assets)
    {
        const auto& mesh = PrefabDraft::component(resolved, "MeshComponent")["$context"]["mesh_res"];
        if (mesh.is_null()) return;
        ImGui::SeparatorText("Geometry / bind pose");
        if (ImGui::SmallButton("Reload geometry") || m_meshes != mesh)
        {
            m_meshes = mesh;
            load(assets);
        }
        const auto& pose = PrefabDraft::component(resolved, "TransformComponent")["$context"]["transform"];
        if (pose != m_transform) { m_transform = pose; m_dirty = true; }
        if (!m_faces.empty())
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("Reset view")) { m_yaw = .45f; m_pitch = .2f; m_dirty = true; }
            if (m_dirty)
            {
                m_dirty = false;
                m_error.clear();
                try { rasterize(); } catch (const SerializationError& ex) { m_error = ex.what(); }
            }
            if (m_error.empty())
            {
                m_image.draw(m_pixels.data(), size, std::max(1.f, std::min(360.f, ImGui::GetContentRegionAvail().x)), m_upload);
                if (ImGui::IsItemHovered() && ImGui::IsMouseDragging(0))
                {
                    const auto delta = ImGui::GetIO().MouseDelta;
                    m_yaw += delta.x * .015f;
                    m_pitch = std::clamp(m_pitch + delta.y * .015f, -1.57f, 1.57f);
                    m_dirty = true;
                }
                ImGui::TextDisabled("%zu triangles   /   Drag to orbit", m_faces.size());
            }
        }
        if (!m_error.empty()) ImGui::TextWrapped("%s", m_error.c_str());
    }
}
