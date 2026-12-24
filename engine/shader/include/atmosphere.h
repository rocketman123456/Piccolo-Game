// Linear radiance, world metres, +Z up. Fog is integrated only along the visible ray.
highp vec3 aerialPerspective(highp vec3 radiance, highp vec3 position)
{
    if (fog_params.w <= 0.0 && fog_color.w <= 0.0)
        return radiance;
    highp vec3 ray = position - camera_position;
    highp float distanceToSurface = length(ray);
    highp float start = max(fog_params.x, 0.0);
    if (distanceToSurface <= start)
        return radiance;
    highp float span = distanceToSurface - start;
    highp float z0 = camera_position.z + ray.z * (start / distanceToSurface);
    highp float dz = abs(position.z - z0) * fog_params.z;
    // Evaluate from the lower endpoint to avoid overflow on downward rays.
    highp float density = fog_color.w * exp(clamp((fog_params.y - min(z0,position.z))*fog_params.z,-30.0,6.0));
    highp float integral = dz < 0.001 ? 1.0 - 0.5*dz : (1.0-exp(-dz))/dz;
    highp float opacity = 1.0 - exp(-span*(fog_params.w + density*integral));
    highp float alignment = max(0.0, dot(ray/distanceToSurface,scene_directional_light.direction));
    highp vec3 scatter = fog_color.rgb + 0.055*scene_directional_light.color*pow(alignment,8.0);
    return mix(radiance,scatter,opacity);
}

highp vec3 environmentSky(highp samplerCube primary, highp vec3 ray)
{
    highp vec3 uv = ray.xzy;
    highp float blend = environment_params.x;
    highp vec3 sky = blend < 1.0 ? textureLod(primary,uv,0.0).rgb : vec3(0.0);
    if (blend > 0.0)
        sky = mix(sky,textureLod(secondary_sky,uv,0.0).rgb,blend);
    highp float angle = max(0.0,1.0-dot(ray,scene_directional_light.direction));
    highp float glow = 0.15*exp(-9.0*angle) + 0.52*exp(-220.0*angle) + 2.0*max(0.0,1.0-4200.0*angle);
    return sky * sky_tint.rgb + scene_directional_light.color * (glow*environment_params.w);
}
