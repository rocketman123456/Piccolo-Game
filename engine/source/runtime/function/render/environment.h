#pragma once
#include "runtime/core/math/vector4.h"
#include "runtime/function/render/light.h"
#include "runtime/resource/res_type/global/global_rendering.h"

namespace Piccolo
{
    // The caller owns civil time. Wind has an independent animation clock.
    class EnvironmentState
    {
    public:
        bool configure(EnvironmentRes data, float start, bool reverse);
        void sample(float hour, PDirectionalLight& light, AmbientLight& ambient, float sunlight = 1.f, float mist = 1.f);
        void advanceWind(float seconds);
        float startHour() const { return m_start; }

        Vector4 ssao, wind, fog, fog_color;
        Vector4 lighting {0,1,0,0}; // secondary mix, local lights, overlay fade enabled, sun disk
        Vector4 sky_tint {1,1,1,0};

    private:
        std::vector<EnvironmentKey> m_keys;
        float m_start {};
        bool m_reverse {};
        double m_wind_time {};
    };
}
