#pragma once
#include "runtime/core/math/vector4.h"

namespace Piccolo
{
    REFLECTION_TYPE(MaterialFactors)
    STRUCT(MaterialFactors, Fields)
    {
        REFLECTION_BODY(MaterialFactors);
        Vector4 m_base_color_factor {1, 1, 1, 1};
        float m_metallic_factor {1.f};
        float m_roughness_factor {1.f};
        float m_normal_scale {1.f};
        float m_occlusion_strength {1.f};
        Vector3 m_emissive_factor {1, 1, 1};

        bool operator==(const MaterialFactors& other) const
        {
            return m_base_color_factor == other.m_base_color_factor && m_metallic_factor == other.m_metallic_factor &&
                m_roughness_factor == other.m_roughness_factor && m_normal_scale == other.m_normal_scale &&
                m_occlusion_strength == other.m_occlusion_strength && m_emissive_factor == other.m_emissive_factor;
        }
    };

    REFLECTION_TYPE(MaterialRes)
    CLASS(MaterialRes : public MaterialFactors, Fields)
    {
        REFLECTION_BODY(MaterialRes);

    public:
        std::string m_base_colour_texture_file;
        std::string m_metallic_roughness_texture_file;
        std::string m_normal_texture_file;
        std::string m_occlusion_texture_file;
        std::string m_emissive_texture_file;
        // Non-black texels supply self-lit color instead of reflected light.
        bool m_self_lit {false};
        bool m_unlit_blend {false};
    };
} // namespace Piccolo