#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"
#include "gbuffer.h"

#include "mesh_frame.h"
layout(set = 0, binding = 1) uniform highp samplerCube specular_sampler;
layout(set = 0, binding = 2) uniform highp samplerCube secondary_sky;
#include "atmosphere.h"

layout(location = 0) in highp vec3 in_UVW;

layout(location = 0) out highp vec4 out_scene_color;

void main()
{
    out_scene_color = vec4(environmentSky(specular_sampler, normalize(in_UVW)), 1.0);
}