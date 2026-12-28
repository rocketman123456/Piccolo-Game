#pragma once

#include "runtime/core/base/hash.h"
#include "runtime/function/render/interface/rhi_format.h"
#include "runtime/resource/res_type/data/material.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>

namespace Piccolo
{
    enum class PICCOLO_IMAGE_TYPE : uint8_t
    {
        PICCOLO_IMAGE_TYPE_UNKNOWM = 0,
        PICCOLO_IMAGE_TYPE_2D
    };

    enum class RENDER_PIPELINE_TYPE : uint8_t
    {
        FORWARD_PIPELINE = 0,
        DEFERRED_PIPELINE,
        PIPELINE_TYPE_COUNT
    };

    class BufferData
    {
    public:
        size_t m_size {0};
        void*  m_data {nullptr};

        BufferData() = delete;
        BufferData(size_t size)
        {
            m_size = size;
            m_data = std::malloc(size);
        }
        ~BufferData()
        {
            if (m_data)
            {
                std::free(m_data);
            }
        }
        bool isValid() const { return m_data != nullptr; }
    };

    class TextureData
    {
    public:
        uint32_t m_width {0};
        uint32_t m_height {0};
        uint32_t m_depth {0};
        uint32_t m_mip_levels {0};
        uint32_t m_array_layers {0};
        void*    m_pixels {nullptr};

        RHIFormat m_format = RHI_FORMAT_MAX_ENUM;
        PICCOLO_IMAGE_TYPE   m_type { PICCOLO_IMAGE_TYPE::PICCOLO_IMAGE_TYPE_UNKNOWM};

        TextureData() = default;
        ~TextureData()
        {
            if (m_pixels)
            {
                std::free(m_pixels);
            }
        }
        bool isValid() const { return m_pixels != nullptr; }
    };

    struct MeshVertexDataDefinition
    {
        float x, y, z;    // position
        float nx, ny, nz; // normal
        float tx, ty, tz; // tangent
        float u, v;       // UV coordinates
        float wind {0.f}; // Signed maximum local displacement; positive sway, negative flutter
    };

    struct MeshVertexBindingDataDefinition
    {
        int m_index0 {0};
        int m_index1 {0};
        int m_index2 {0};
        int m_index3 {0};

        float m_weight0 {0.f};
        float m_weight1 {0.f};
        float m_weight2 {0.f};
        float m_weight3 {0.f};
    };

    struct MeshSourceDesc
    {
        std::string m_mesh_file;

        bool   operator==(const MeshSourceDesc& rhs) const { return m_mesh_file == rhs.m_mesh_file; }
        size_t getHashValue() const { return std::hash<std::string> {}(m_mesh_file); }
    };

    struct MaterialSourceDesc
    {
        std::string m_base_color_file;
        std::string m_metallic_roughness_file;
        std::string m_normal_file;
        std::string m_occlusion_file;
        std::string m_emissive_file;
        MaterialFactors m_factors;
        bool m_blend {false};

        bool operator==(const MaterialSourceDesc& rhs) const
        {
            return m_base_color_file == rhs.m_base_color_file &&
                   m_metallic_roughness_file == rhs.m_metallic_roughness_file &&
                   m_normal_file == rhs.m_normal_file &&
                   m_occlusion_file == rhs.m_occlusion_file &&
                   m_emissive_file == rhs.m_emissive_file && m_factors == rhs.m_factors && m_blend == rhs.m_blend;
        }

        size_t getHashValue() const
        {
            size_t hash = 0;
            hash_combine(hash, m_base_color_file);
            hash_combine(hash, m_metallic_roughness_file);
            hash_combine(hash, m_normal_file);
            hash_combine(hash, m_occlusion_file);
            hash_combine(hash, m_emissive_file);
            const auto& c = m_factors.m_base_color_factor;
            const auto& e = m_factors.m_emissive_factor;
            hash_combine(hash, c.x, c.y, c.z, c.w, e.x, e.y, e.z, m_blend, m_factors.m_normal_scale,
                         m_factors.m_occlusion_strength, m_factors.m_metallic_factor, m_factors.m_roughness_factor);
            return hash;
        }
    };

    struct StaticMeshData
    {
        std::shared_ptr<BufferData> m_vertex_buffer;
        std::shared_ptr<BufferData> m_index_buffer;
    };

    struct RenderMeshData
    {
        StaticMeshData              m_static_mesh_data;
        std::shared_ptr<BufferData> m_skeleton_binding_buffer;
    };

    template<typename Texture>
    struct MaterialTextures
    {
        Texture m_base_color_texture;
        Texture m_metallic_roughness_texture;
        Texture m_normal_texture;
        Texture m_occlusion_texture;
        Texture m_emissive_texture;
    };

    template<typename Load>
    auto resolveMaterialTextures(const MaterialSourceDesc& source, Load load)
    {
        using Texture = decltype(load(source.m_base_color_file, true));
        MaterialTextures<Texture> result {};
        result.m_base_color_texture = load(source.m_base_color_file, true);
        result.m_metallic_roughness_texture = load(source.m_metallic_roughness_file, false);
        result.m_normal_texture = load(source.m_normal_file, false);
        if (!source.m_occlusion_file.empty())
            result.m_occlusion_texture = source.m_occlusion_file == source.m_metallic_roughness_file ?
                result.m_metallic_roughness_texture : load(source.m_occlusion_file, false);
        if (!source.m_emissive_file.empty())
            result.m_emissive_texture = load(source.m_emissive_file, false);
        return result;
    }
} // namespace Piccolo

template<>
struct std::hash<Piccolo::MeshSourceDesc>
{
    size_t operator()(const Piccolo::MeshSourceDesc& rhs) const noexcept { return rhs.getHashValue(); }
};
template<>
struct std::hash<Piccolo::MaterialSourceDesc>
{
    size_t operator()(const Piccolo::MaterialSourceDesc& rhs) const noexcept { return rhs.getHashValue(); }
};
