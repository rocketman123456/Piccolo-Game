highp vec3 V = normalize(camera_position - in_world_position);
highp vec3 R = reflect(-V, N);

highp vec3 origin_samplecube_N = vec3(N.x, N.z, N.y);
highp vec3 origin_samplecube_R = vec3(R.x, R.z, R.y);

highp vec3 F0 = mix(vec3(dielectric_specular, dielectric_specular, dielectric_specular), basecolor, metallic);

// direct light specular and diffuse BRDF contribution
highp vec3 Lo = vec3(0.0, 0.0, 0.0);
highp uvec2 lightRange = clusterRange(in_world_position);
for (highp uint i = lightRange.x; i < lightRange.y; ++i)
{
    highp uint light_index = cluster_columns == 0u ? i : clusterWord(i);
    highp vec4 sphere = uintBitsToFloat(lighting_data[2u * light_index]);
    highp vec3 ray = in_world_position - sphere.xyz;
    highp float radius = sphere.w;
    highp float d2 = dot(ray, ray);
    if (d2 >= radius * radius || d2 < 1e-8)
        continue;

    highp vec3 L = -ray * inversesqrt(d2);
    highp float NoL = clamp(dot(N, L), 0.0, 1.0);
    if (NoL <= 0.0)
        continue;

    highp uvec4 light = lighting_data[2u * light_index + 1u];
    highp float visibility = pointShadow(ray, radius, light.w, NoL);
    highp float falloff = (1.0 - d2 / (radius * radius)) / (1.0 + d2);
    highp vec3 En = uintBitsToFloat(light.xyz) * (NoL * falloff * visibility);
    Lo += BRDF(L, V, N, F0, basecolor, metallic, roughness) * En;
}

// direct ambient contribution
highp vec3 La = basecolor * ambient_light * (1.0 - metallic);

// indirect environment
highp float blend = environment_params.x;
highp vec3 irradiance = blend < 1.0 ? textureLod(irradiance_sampler,origin_samplecube_N,0.0).rgb : vec3(0.0);
if (blend > 0.0)
    irradiance = mix(irradiance,textureLod(secondary_irradiance,origin_samplecube_N,0.0).rgb,blend);
highp vec3 diffuse = irradiance * sky_tint.rgb * basecolor;

highp vec3 F       = F_SchlickR(clamp(dot(N, V), 0.0, 1.0), F0, roughness);
highp vec2 brdfLUT = texture(brdfLUT_sampler, vec2(clamp(dot(N, V), 0.0, 1.0), roughness)).rg;

highp float lod        = roughness * MAX_REFLECTION_LOD;
highp vec3 reflection = blend < 1.0 ? textureLod(specular_sampler,origin_samplecube_R,lod).rgb : vec3(0.0);
if (blend > 0.0)
    reflection = mix(reflection,textureLod(secondary_sky,origin_samplecube_R,lod).rgb,blend);
reflection *= sky_tint.rgb;
highp vec3  specular   = reflection * (F * brdfLUT.x + brdfLUT.y);

highp vec3 kD = 1.0 - F;
kD *= 1.0 - metallic;
highp vec3 Libl = (kD * diffuse + specular);

// directional light
{
    highp vec3  L   = normalize(scene_directional_light.direction);
    highp float NoL = min(dot(N, L), 1.0);

    if (NoL > 0.0)
    {
        highp float shadow;
        {
            highp vec4 position_clip = directional_light_proj_view * vec4(in_world_position, 1.0);
            highp vec3 position_ndc  = position_clip.xyz / position_clip.w;

            highp vec2 uv = ndcxy_to_uv(position_ndc.xy);

            // Bilinearly filter depth comparisons, not raw depths. A single nearest
            // sample toggles the whole light when a shadow edge crosses a pixel.
            shadow = 1.0;
            if (all(greaterThanEqual(position_ndc, vec3(-1.0, -1.0, 0.0))) &&
                all(lessThanEqual(position_ndc, vec3(1.0))))
            {
                highp ivec2 size = textureSize(directional_light_shadow, 0);
                highp float bias = 0.000075 + 0.00015 * (1.0 - NoL);
                shadow = filteredShadow(directional_light_shadow, uv, ivec2(0), size, position_ndc.z - bias);
            }
        }

        if (shadow > 0.0f)
        {
            highp vec3 En = scene_directional_light.color * NoL * shadow;
            Lo += BRDF(L, V, N, F0, basecolor, metallic, roughness) * En;
        }
    }
}

// Cavity occlusion modulates indirect light only. Direct shadows are evaluated above.
result_color = Lo + occlusion * (La + Libl);
