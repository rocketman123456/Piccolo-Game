#pragma once
#include "runtime/core/meta/reflection/reflection.h"

#include "runtime/core/color/color.h"
#include "runtime/core/math/vector3.h"

#include "runtime/resource/res_type/data/camera_config.h"
#include <vector>

namespace Piccolo
{
    REFLECTION_TYPE(SkyBoxIrradianceMap)
    CLASS(SkyBoxIrradianceMap, Fields)
    {
        REFLECTION_BODY(SkyBoxIrradianceMap);

    public:
        std::string m_negative_x_map;
        std::string m_positive_x_map;
        std::string m_negative_y_map;
        std::string m_positive_y_map;
        std::string m_negative_z_map;
        std::string m_positive_z_map;
    };

    REFLECTION_TYPE(SkyBoxSpecularMap)
    CLASS(SkyBoxSpecularMap, Fields)
    {
        REFLECTION_BODY(SkyBoxSpecularMap);

    public:
        std::string m_negative_x_map;
        std::string m_positive_x_map;
        std::string m_negative_y_map;
        std::string m_positive_y_map;
        std::string m_negative_z_map;
        std::string m_positive_z_map;
    };

    REFLECTION_TYPE(DirectionalLight)
    CLASS(DirectionalLight, Fields)
    {
        REFLECTION_BODY(DirectionalLight);

    public:
        Vector3 m_direction;
        Color   m_color;
        bool    m_cast_shadows {true};
    };

    REFLECTION_TYPE(EnvironmentKey)
    CLASS(EnvironmentKey, Fields)
    {
        REFLECTION_BODY(EnvironmentKey);
    public:
        float m_hour {0.f};
        Vector3 m_direction {0.f, 0.f, 1.f};
        Vector3 m_direct;
        Vector3 m_ambient;
        Vector3 m_sky_tint {1.f, 1.f, 1.f};
        Vector3 m_fog_color;
        float m_density {0.f};
        float m_blend {0.f};
        float m_lamps {1.f};
        float m_sun_disk {0.f};
    };

    REFLECTION_TYPE(EnvironmentRes)
    CLASS(EnvironmentRes, Fields)
    {
        REFLECTION_BODY(EnvironmentRes);
    public:
        float m_ao_radius {0.f};
        float m_ao_strength {1.f};
        float m_ao_bias {0.02f};
        float m_ao_max_pixels {32.f};
        Vector3 m_wind;
        float m_fog_start {0.f};
        float m_fog_height {0.f};
        float m_fog_falloff {0.f};
        float m_aerial_density {0.f};
        bool m_fade_emissive_overlays {false};
        std::vector<EnvironmentKey> m_keys;
    };

    REFLECTION_TYPE(GlobalRenderingRes)
    CLASS(GlobalRenderingRes, Fields)
    {
        REFLECTION_BODY(GlobalRenderingRes);

    public:
        bool                m_enable_fxaa {false};
        std::string         m_environment_url;
        std::string         m_secondary_profile;
        bool                m_reverse_blend {false};
        float               m_start_hour {0.f};
        SkyBoxIrradianceMap m_skybox_irradiance_map;
        SkyBoxSpecularMap   m_skybox_specular_map;
        std::string         m_brdf_map;
        std::string         m_color_grading_map;
        float m_color_grading_strength {0.f};

        Color            m_sky_color;
        Color            m_ambient_light;
        CameraConfig     m_camera_config;
        DirectionalLight m_directional_light;
    };
} // namespace Piccolo
