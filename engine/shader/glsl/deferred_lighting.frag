#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"
#include "gbuffer.h"

#include "mesh_frame.h"

layout(set = 0, binding = 3) uniform sampler2D brdfLUT_sampler;
layout(set = 0, binding = 4) uniform samplerCube irradiance_sampler;
layout(set = 0, binding = 5) uniform samplerCube specular_sampler;
layout(set = 0, binding = 6) uniform highp sampler2D point_lights_shadow;
layout(set = 0, binding = 7) uniform highp sampler2D directional_light_shadow;

layout(input_attachment_index = 0, set = 1, binding = 0) uniform highp subpassInput in_gbuffer_a;
layout(input_attachment_index = 1, set = 1, binding = 1) uniform highp subpassInput in_gbuffer_b;
layout(input_attachment_index = 2, set = 1, binding = 2) uniform highp subpassInput in_gbuffer_c;
layout(set = 1, binding = 3) uniform highp sampler2D in_scene_depth;

layout(set = 2, binding = 1) uniform highp samplerCube skybox_sampler;
layout(set = 0, binding = 8) uniform highp samplerCube secondary_irradiance;
layout(set = 0, binding = 9) uniform highp samplerCube secondary_sky;

layout(location = 0) in highp vec2 in_texcoord;
layout(location = 0) out highp vec4 out_color;

#include "mesh_lighting.h"
#include "atmosphere.h"

// Measure how much of the normal-facing hemisphere is occupied by nearby surfaces.
// Work in homogeneous differences to avoid subtracting two large world positions.
highp float screenVisibility(highp vec3 position, highp vec3 normal, highp float depth,
                             highp float invClipW, highp vec2 ndcPerPixel)
{
    highp float radius = ssao_params.x;
    highp float metersPerPixel = length(inverse_proj_view_matrix[1].xyz) * abs(ndcPerPixel.y) / invClipW;
    highp float pixels = min(radius / metersPerPixel, ssao_params.w);
    if (pixels < 1.0)
        return 1.0;

    // Rotate a golden-angle spiral per pixel, without a noise texture or temporal jitter.
    highp float angle = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    highp vec2 direction = vec2(cos(angle), sin(angle));
    const highp mat2 turn = mat2(-0.73736888, 0.67549029, -0.67549029, -0.73736888);
    const int taps = 12;
    highp ivec2 size = textureSize(in_scene_depth, 0);
    highp float invRadius2 = 1.0 / (radius * radius);
    highp float obscurance = 0.0;
    for (int i = 0; i < taps; ++i)
    {
        highp vec2 offset = round(direction * (1.0 + (pixels - 1.0) * (float(i) / float(taps))));
        direction = turn * direction;
        highp ivec2 pixel = ivec2(gl_FragCoord.xy) + ivec2(offset);
        if (any(lessThan(pixel, ivec2(0))) || any(greaterThanEqual(pixel, size)))
            continue;
        highp float z = texelFetch(in_scene_depth, pixel, 0).r;
        if (z >= 1.0)
            continue;

        highp vec4 delta = inverse_proj_view_matrix * vec4(offset * ndcPerPixel, z - depth, 0.0);
        highp vec3 ray = (delta.xyz - position * delta.w) / (invClipW + delta.w);
        highp float d2 = dot(ray, ray);
        highp float falloff = max(1.0 - d2 * invRadius2, 0.0);
        highp float height = max(dot(normal, ray) - ssao_params.z, 0.0);
        obscurance += height * inversesqrt(max(d2, 1e-10)) * falloff * falloff;
    }
    return clamp(1.0 - ssao_params.y * obscurance / float(taps), 0.0, 1.0);
}

void main()
{
    PGBufferData gbuffer;
    highp vec4   gbuffer_a = subpassLoad(in_gbuffer_a).rgba;
    highp vec4   gbuffer_b = subpassLoad(in_gbuffer_b).rgba;
    highp vec4   gbuffer_c = subpassLoad(in_gbuffer_c).rgba;
    DecodeGBufferData(gbuffer, gbuffer_a, gbuffer_b, gbuffer_c);

    highp vec3  N                   = normalize(gbuffer.worldNormal);
    highp float occlusion           = gbuffer.occlusion;
    highp vec3  basecolor           = gbuffer.baseColor;
    highp float metallic            = gbuffer.metallic;
    highp float dielectric_specular = 0.08 * gbuffer.specular;
    highp float roughness           = gbuffer.roughness;

    highp float scene_depth = texelFetch(in_scene_depth, ivec2(gl_FragCoord.xy), 0).r;
    highp vec4 world = inverse_proj_view_matrix * vec4(uv_to_ndcxy(in_texcoord), scene_depth, 1.0);
    highp vec3 in_world_position = world.xyz / world.w;
    // The editor viewport can be inset in the depth texture. Take derivatives
    // before branching on the shading model, using viewport rather than image UVs.
    highp vec2 ndcPerPixel = 2.0 * vec2(dFdx(in_texcoord.x), dFdy(in_texcoord.y));
    highp vec3 result_color = vec3(0.0, 0.0, 0.0);

    if (SHADINGMODELID_UNLIT == gbuffer.shadingModelID)
    {
        // skybox
        highp vec3 in_UVW = normalize(in_world_position - camera_position);
        result_color = environmentSky(skybox_sampler, in_UVW);
    }
    else if (SHADINGMODELID_EMISSIVE == gbuffer.shadingModelID)
    {
        result_color = basecolor;
    }
    else if (SHADINGMODELID_DEFAULT_LIT == gbuffer.shadingModelID)
    {
        if (ssao_params.x > 0.0 && ssao_params.y > 0.0)
            occlusion *= screenVisibility(in_world_position, N, scene_depth, world.w, ndcPerPixel);
#include "mesh_lighting.inl"
    }

    if (SHADINGMODELID_UNLIT != gbuffer.shadingModelID)
        result_color = aerialPerspective(result_color, in_world_position);
    out_color = vec4(result_color, 1.0f);
}
