#pragma once

#include "runtime/core/math/vector3.h"

#include "runtime/function/render/render_type.h"

#include <cmath>
#include <vector>

namespace Piccolo
{
    struct PointLight
    {
        Vector3 m_position;
        // radiant flux in W
        Vector3 m_flux;
        bool    m_cast_shadows {true};

        static bool isValidFlux(const Vector3& flux)
        {
            return flux.x >= 0.f && flux.y >= 0.f && flux.z >= 0.f && std::isfinite(flux.x) && std::isfinite(flux.y) &&
                   std::isfinite(flux.z);
        }

        // calculate an appropriate radius for light culling
        // a windowing function in the shader will perform a smooth transition to zero
        // this is not physically based and usually artist controlled
        float calculateRadius() const
        {
            if (!isValidFlux(m_flux))
                return 0.f;
            // radius = where attenuation would lead to an intensity of 1W/m^2
            const float INTENSITY_CUTOFF    = 1.0f;
            const float ATTENTUATION_CUTOFF = 0.05f;
            const float max_intensity       = Vector3::getMaxElement(m_flux) / (4.0f * Math_PI);
            return std::sqrt(max_intensity / Math::max(INTENSITY_CUTOFF, ATTENTUATION_CUTOFF * max_intensity));
        }
    };

    struct AmbientLight
    {
        Vector3 m_irradiance;
    };

    struct PDirectionalLight
    {
        Vector3 m_direction;
        Vector3 m_color;
        bool    m_cast_shadows {true};
    };

    struct PointLightList
    {
        std::vector<PointLight> m_lights;
        bool                    m_shadows_enabled {true};
    };

    struct PointLightStats
    {
        size_t visible {};
        size_t requested {};
        size_t allocated {};
        size_t redrawn {};
        bool   clustered {};
    };
} // namespace Piccolo
