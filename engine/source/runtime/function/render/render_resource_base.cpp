#include "runtime/function/render/render_resource_base.h"

#include "runtime/core/base/macro.h"

#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/res_type/data/mesh_data.h"

#include "runtime/function/global/global_context.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdexcept>

namespace Piccolo
{
    std::shared_ptr<TextureData> RenderResourceBase::loadTextureHDR(std::string file, int desired_channels)
    {
        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        std::shared_ptr<TextureData> texture = std::make_shared<TextureData>();

        int iw, ih, n;
        texture->m_pixels =
            stbi_loadf(asset_manager->getFullPath(file).generic_string().c_str(), &iw, &ih, &n, desired_channels);

        if (!texture->m_pixels)
            return nullptr;

        texture->m_width  = iw;
        texture->m_height = ih;
        switch (desired_channels)
        {
            case 2:
                texture->m_format = RHIFormat::RHI_FORMAT_R32G32_SFLOAT;
                break;
            case 4:
                texture->m_format = RHIFormat::RHI_FORMAT_R32G32B32A32_SFLOAT;
                break;
            default:
                // three component format is not supported in some vulkan driver implementations
                throw std::runtime_error("unsupported channels number");
                break;
        }
        texture->m_depth        = 1;
        texture->m_array_layers = 1;
        texture->m_mip_levels   = 1;
        texture->m_type         = PICCOLO_IMAGE_TYPE::PICCOLO_IMAGE_TYPE_2D;

        return texture;
    }

    std::shared_ptr<TextureData> RenderResourceBase::loadTexture(std::string file, bool is_srgb)
    {
        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        std::shared_ptr<TextureData> texture = std::make_shared<TextureData>();

        int iw, ih, n;
        texture->m_pixels = stbi_load(asset_manager->getFullPath(file).generic_string().c_str(), &iw, &ih, &n, 4);

        if (!texture->m_pixels)
            return nullptr;

        texture->m_width        = iw;
        texture->m_height       = ih;
        texture->m_format       = (is_srgb) ? RHIFormat::RHI_FORMAT_R8G8B8A8_SRGB :
                                              RHIFormat::RHI_FORMAT_R8G8B8A8_UNORM;
        texture->m_depth        = 1;
        texture->m_array_layers = 1;
        texture->m_mip_levels   = 1;
        texture->m_type         = PICCOLO_IMAGE_TYPE::PICCOLO_IMAGE_TYPE_2D;

        return texture;
    }

    RenderMeshData RenderResourceBase::loadMeshData(const MeshSourceDesc& source, AxisAlignedBox& bounding_box)
    {
        std::shared_ptr<AssetManager> asset_manager = g_runtime_global_context.m_asset_manager;
        ASSERT(asset_manager);

        RenderMeshData ret;
        bounding_box = {};
        const auto path = asset_manager->getFullPath(source.m_mesh_file);
        const auto ext  = path.extension();
        if (ext == ".obj")
        {
            ret.m_static_mesh_data = loadStaticMesh(path.generic_string(), bounding_box);
        }
        else if (ext == ".json" || ext == ".mesh" || ext == ".mesh_bind")
        {
            MeshData mesh;
            if (!asset_manager->loadAsset(source.m_mesh_file, mesh) || mesh.vertex_buffer.empty() ||
                mesh.vertex_buffer.size() > UINT16_MAX + 1u || mesh.index_buffer.empty() ||
                mesh.index_buffer.size() > UINT32_MAX || mesh.index_buffer.size() % 3 != 0 ||
                (!mesh.bind.empty() && mesh.bind.size() != mesh.vertex_buffer.size()) ||
                (mesh.bind.empty() && (ext == ".mesh_bind" || path.stem().extension() == ".mesh_bind")))
                throw std::runtime_error("Invalid mesh or vertex binding count in " + source.m_mesh_file);

            for (int index : mesh.index_buffer)
                if (index < 0 || index > UINT16_MAX || static_cast<size_t>(index) >= mesh.vertex_buffer.size())
                    throw std::runtime_error("Invalid 16-bit vertex index in " + source.m_mesh_file);

            auto& data = ret.m_static_mesh_data;
            data.m_vertex_buffer =
                std::make_shared<BufferData>(mesh.vertex_buffer.size() * sizeof(MeshVertexDataDefinition));
            auto* vertices = static_cast<MeshVertexDataDefinition*>(data.m_vertex_buffer->m_data);
            for (size_t i = 0; i < mesh.vertex_buffer.size(); ++i)
            {
                const auto& v = mesh.vertex_buffer[i];
                vertices[i]   = {v.px, v.py, v.pz, v.nx, v.ny, v.nz, v.tx, v.ty, v.tz, v.u, v.v};
                bounding_box.merge({v.px, v.py, v.pz});
            }

            data.m_index_buffer = std::make_shared<BufferData>(mesh.index_buffer.size() * sizeof(uint16_t));
            auto* indices       = static_cast<uint16_t*>(data.m_index_buffer->m_data);
            std::copy(mesh.index_buffer.begin(), mesh.index_buffer.end(), indices);

            // All mesh shaders address bindings by gl_VertexIndex, even for indexed draws.
            // Normalize once in vertex order so the resulting array can be copied as-is.
            if (!mesh.bind.empty())
            {
                using Binding = MeshVertexBindingDataDefinition;
                static_assert(sizeof(Binding) == 32 && offsetof(Binding, m_weight0) == 16);
                ret.m_skeleton_binding_buffer = std::make_shared<BufferData>(mesh.bind.size() * sizeof(Binding));
                auto* bindings                = static_cast<Binding*>(ret.m_skeleton_binding_buffer->m_data);
                for (size_t i = 0; i < mesh.bind.size(); ++i)
                {
                    const auto& b     = mesh.bind[i];
                    const float total = b.weight0 + b.weight1 + b.weight2 + b.weight3;
                    const auto valid = [](int index, float weight) {
                        return weight >= 0.f && (weight == 0.f ||
                               (index >= 0 && static_cast<unsigned>(index) < s_mesh_vertex_blending_max_joint_count));
                    };
                    if (!std::isfinite(total) || !valid(b.index0, b.weight0) || !valid(b.index1, b.weight1) ||
                        !valid(b.index2, b.weight2) || !valid(b.index3, b.weight3))
                        throw std::runtime_error("Invalid joint binding in " + source.m_mesh_file);
                    const float scale = total != 0.f ? 1.f / total : 1.f;
                    bindings[i]       = {b.index0,
                                         b.index1,
                                         b.index2,
                                         b.index3,
                                         b.weight0 * scale,
                                         b.weight1 * scale,
                                         b.weight2 * scale,
                                         b.weight3 * scale};
                }
            }
        }
        else
            throw std::runtime_error("Unsupported mesh format: " + source.m_mesh_file);

        return ret;
    }

    RenderMaterialData RenderResourceBase::loadMaterialData(const MaterialSourceDesc& source)
    {
        RenderMaterialData ret;
        ret.m_base_color_texture         = loadTexture(source.m_base_color_file, true);
        ret.m_metallic_roughness_texture = loadTexture(source.m_metallic_roughness_file);
        ret.m_normal_texture             = loadTexture(source.m_normal_file);
        if (!source.m_occlusion_file.empty())
            ret.m_occlusion_texture = source.m_occlusion_file == source.m_metallic_roughness_file ?
                                          ret.m_metallic_roughness_texture : loadTexture(source.m_occlusion_file);
        if (!source.m_emissive_file.empty())
            ret.m_emissive_texture = loadTexture(source.m_emissive_file);
        return ret;
    }

    StaticMeshData RenderResourceBase::loadStaticMesh(const std::string& filename, AxisAlignedBox& bounding_box)
    {
        StaticMeshData mesh_data;

        tinyobj::ObjReader       reader;
        tinyobj::ObjReaderConfig reader_config;
        reader_config.vertex_color = false;
        if (!reader.ParseFromFile(filename, reader_config))
            throw std::runtime_error("Cannot load OBJ " + filename + ": " + reader.Error());

        if (!reader.Warning().empty())
        {
            LOG_WARN("loadMesh {} warning, warning: {}", filename, reader.Warning());
        }

        auto& attrib = reader.GetAttrib();
        auto& shapes = reader.GetShapes();

        size_t count = 0;
        for (const auto& shape : shapes)
            count += shape.mesh.indices.size();
        if (count == 0 || count > UINT16_MAX)
            throw std::runtime_error("Empty or oversized OBJ: " + filename);

        mesh_data.m_vertex_buffer = std::make_shared<BufferData>(count * sizeof(MeshVertexDataDefinition));
        mesh_data.m_index_buffer  = std::make_shared<BufferData>(count * sizeof(uint16_t));
        auto* vertices = static_cast<MeshVertexDataDefinition*>(mesh_data.m_vertex_buffer->m_data);
        auto* indices  = static_cast<uint16_t*>(mesh_data.m_index_buffer->m_data);
        size_t next = 0;

        for (size_t s = 0; s < shapes.size(); s++)
        {
            size_t index_offset = 0;
            for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++)
            {
                size_t fv = size_t(shapes[s].mesh.num_face_vertices[f]);

                bool with_normal   = true;
                bool with_texcoord = true;

                Vector3 vertex[3];
                Vector3 normal[3];
                Vector2 uv[3];

                if (fv != 3)
                    throw std::runtime_error("Non-triangular face in " + filename);
                for (size_t v = 0; v < fv; v++)
                {
                    auto idx = shapes[s].mesh.indices[index_offset + v];
                    if (size_t(idx.vertex_index) >= attrib.vertices.size() / 3 ||
                        (idx.normal_index != -1 && size_t(idx.normal_index) >= attrib.normals.size() / 3) ||
                        (idx.texcoord_index != -1 && size_t(idx.texcoord_index) >= attrib.texcoords.size() / 2))
                        throw std::runtime_error("Invalid OBJ face index in " + filename);
                    auto vx  = attrib.vertices[3 * size_t(idx.vertex_index) + 0];
                    auto vy  = attrib.vertices[3 * size_t(idx.vertex_index) + 1];
                    auto vz  = attrib.vertices[3 * size_t(idx.vertex_index) + 2];

                    vertex[v].x = static_cast<float>(vx);
                    vertex[v].y = static_cast<float>(vy);
                    vertex[v].z = static_cast<float>(vz);

                    bounding_box.merge(Vector3(vertex[v].x, vertex[v].y, vertex[v].z));

                    if (idx.normal_index >= 0)
                    {
                        auto nx = attrib.normals[3 * size_t(idx.normal_index) + 0];
                        auto ny = attrib.normals[3 * size_t(idx.normal_index) + 1];
                        auto nz = attrib.normals[3 * size_t(idx.normal_index) + 2];

                        normal[v].x = static_cast<float>(nx);
                        normal[v].y = static_cast<float>(ny);
                        normal[v].z = static_cast<float>(nz);
                    }
                    else
                    {
                        with_normal = false;
                    }

                    if (idx.texcoord_index >= 0)
                    {
                        auto tx = attrib.texcoords[2 * size_t(idx.texcoord_index) + 0];
                        auto ty = attrib.texcoords[2 * size_t(idx.texcoord_index) + 1];

                        uv[v].x = static_cast<float>(tx);
                        uv[v].y = static_cast<float>(ty);
                    }
                    else
                    {
                        with_texcoord = false;
                    }
                }
                index_offset += fv;

                if (!with_normal)
                {
                    Vector3 v0 = vertex[1] - vertex[0];
                    Vector3 v1 = vertex[2] - vertex[1];
                    normal[0]  = v0.crossProduct(v1).normalisedCopy();
                    normal[1]  = normal[0];
                    normal[2]  = normal[0];
                }

                if (!with_texcoord)
                {
                    uv[0] = Vector2(0.5f, 0.5f);
                    uv[1] = Vector2(0.5f, 0.5f);
                    uv[2] = Vector2(0.5f, 0.5f);
                }

                Vector3 tangent {1, 0, 0};
                {
                    Vector3 edge1    = vertex[1] - vertex[0];
                    Vector3 edge2    = vertex[2] - vertex[1];
                    Vector2 deltaUV1 = uv[1] - uv[0];
                    Vector2 deltaUV2 = uv[2] - uv[1];

                    auto divide = deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y;
                    if (divide >= 0.0f && divide < 0.000001f)
                        divide = 0.000001f;
                    else if (divide < 0.0f && divide > -0.000001f)
                        divide = -0.000001f;

                    float df  = 1.0f / divide;
                    tangent.x = df * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
                    tangent.y = df * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
                    tangent.z = df * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);
                    tangent   = (tangent).normalisedCopy();
                }

                for (size_t i = 0; i < 3; i++)
                {
                    MeshVertexDataDefinition mesh_vert {};

                    mesh_vert.x = vertex[i].x;
                    mesh_vert.y = vertex[i].y;
                    mesh_vert.z = vertex[i].z;

                    mesh_vert.nx = normal[i].x;
                    mesh_vert.ny = normal[i].y;
                    mesh_vert.nz = normal[i].z;

                    mesh_vert.u = uv[i].x;
                    mesh_vert.v = uv[i].y;

                    mesh_vert.tx = tangent.x;
                    mesh_vert.ty = tangent.y;
                    mesh_vert.tz = tangent.z;

                    if (!std::isfinite(vertex[i].squaredLength()) || !std::isfinite(normal[i].squaredLength()) ||
                        !std::isfinite(tangent.squaredLength()) || !std::isfinite(uv[i].x) || !std::isfinite(uv[i].y))
                        throw std::runtime_error("Invalid OBJ vertex in " + filename);
                    vertices[next] = mesh_vert;
                    indices[next]  = static_cast<uint16_t>(next);
                    ++next;
                }
            }
        }

        return mesh_data;
    }
} // namespace Piccolo
