#include "environment.h"
#include <algorithm>
#include <cmath>

namespace Piccolo
{
    bool EnvironmentState::configure(EnvironmentRes data, float start, bool reverse)
    {
        float previous = -1.f;
        for (auto& key : data.m_keys)
        {
            if (!(key.m_hour >= 0 && key.m_hour < 24 && key.m_hour > previous &&
                  key.m_direction.squaredLength() > 1e-8f && key.m_density >= 0 &&
                  key.m_blend >= 0 && key.m_blend <= 1 && key.m_lamps >= 0 && key.m_lamps <= 1))
                return false;
            previous = key.m_hour;
            key.m_direction.normalise();
        }
        if (!(start >= 0 && start < 24 && data.m_fog_falloff >= 0 && data.m_aerial_density >= 0 &&
              data.m_ao_bias >= 0 && data.m_ao_max_pixels > 0)) return false;
        m_keys = std::move(data.m_keys);
        m_start = start;
        m_reverse = reverse;
        ssao = {data.m_ao_radius, data.m_ao_strength, data.m_ao_bias, data.m_ao_max_pixels};
        const auto& v = data.m_wind;
        const float speed = std::hypot(v.x, v.y);
        wind = speed > 0 ? Vector4(v.x/speed, v.y/speed, speed, 0) : Vector4{};
        fog = {data.m_fog_start, data.m_fog_height, data.m_fog_falloff, data.m_aerial_density};
        lighting.z = data.m_fade_emissive_overlays ? 1.f : 0.f;
        return true;
    }

    void EnvironmentState::sample(float hour, PDirectionalLight& light, AmbientLight& ambient, float sunlight, float mist)
    {
        if (m_keys.empty() || !std::isfinite(hour)) return;
        hour -= 24.f * std::floor(hour / 24.f);
        const auto next = std::upper_bound(m_keys.begin(), m_keys.end(), hour,
                                           [](float h, const EnvironmentKey& key) { return h < key.m_hour; });
        const auto& a = next == m_keys.begin() ? m_keys.back() : *(next - 1);
        const auto& b = next == m_keys.end() ? m_keys.front() : *next;
        const float span = b.m_hour - a.m_hour + (b.m_hour <= a.m_hour ? 24.f : 0.f);
        const float t = (hour - a.m_hour + (hour < a.m_hour ? 24.f : 0.f)) / span;
        const float w = t*t*(3.f-2.f*t);
        const auto mix = [w](auto x, auto y) { return x + (y-x)*w; };
        // Interpolate direction separately from radiance, preserving the editor's shadow toggle.
        auto direction = mix(a.m_direction, b.m_direction);
        if (a.m_direction.dotProduct(b.m_direction) < -.999f)
        {
            const auto axis = std::abs(a.m_direction.z) < .9f ? Vector3::UNIT_Z : Vector3::UNIT_Y;
            direction += a.m_direction.crossProduct(axis).normalisedCopy() * (4.f*w*(1.f-w));
        }
        light.m_direction = direction.normalisedCopy();
        light.m_color = mix(a.m_direct, b.m_direct) * sunlight;
        ambient.m_irradiance = mix(a.m_ambient, b.m_ambient);
        fog_color = {mix(a.m_fog_color,b.m_fog_color),mix(a.m_density,b.m_density) * mist};
        sky_tint = {mix(a.m_sky_tint,b.m_sky_tint),0};
        const float blend = mix(a.m_blend,b.m_blend);
        lighting.x = m_reverse ? 1.f-blend : blend;
        lighting.y = mix(a.m_lamps,b.m_lamps);
        lighting.w = mix(a.m_sun_disk,b.m_sun_disk) * sunlight;
    }

    void EnvironmentState::advanceWind(float seconds)
    {
        if (wind.z == 0 || !(seconds > 0)) return;
        m_wind_time += seconds;
        wind.w = static_cast<float>(m_wind_time);
    }
}
