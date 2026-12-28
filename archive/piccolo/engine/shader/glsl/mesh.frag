#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"
#include "camera_occlusion.h"

#include "mesh_frame.h"

layout(set = 0, binding = 3) uniform sampler2D brdfLUT_sampler;
layout(set = 0, binding = 4) uniform samplerCube irradiance_sampler;
layout(set = 0, binding = 5) uniform samplerCube specular_sampler;
layout(set = 0, binding = 6) uniform highp sampler2D point_lights_shadow;
layout(set = 0, binding = 7) uniform highp sampler2D directional_light_shadow;

layout(set = 0, binding = 8) uniform highp samplerCube secondary_irradiance;
layout(set = 0, binding = 9) uniform highp samplerCube secondary_sky;
#include "atmosphere.h"
#include "mesh_material.h"
#include "mesh_lighting.h"

layout(location = 0) out highp vec4 out_scene_color;

void main()
{
    highp vec3  N                   = surfaceNormal();
    highp vec3  basecolor           = surfaceColor();
    highp vec3  orm                 = surfaceORM();
    highp float occlusion           = orm.r;
    highp float roughness           = orm.g;
    highp float metallic            = orm.b;
    highp float dielectric_specular = 0.04;

    highp vec3 result_color;

#include "mesh_lighting.inl"

    applyCameraOcclusion();
    highp vec3 Le = surfaceEmission();
    if (any(greaterThan(Le, vec3(0.0))))
    {
        applyEmissionCoverage(environment_params);
        result_color = Le;
    }
    out_scene_color = vec4(aerialPerspective(result_color, in_world_position), 1.0);
}
