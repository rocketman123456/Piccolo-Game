#version 310 es
#extension GL_GOOGLE_include_directive : enable
#include "camera_occlusion.h"

#include "mesh_material.h"
layout(location = 0) out highp vec4 out_scene_color;

void main()
{
    highp vec4 texel = texture(base_color_texture_sampler, in_texcoord) * baseColorFactor;
    applyCameraOcclusion();
    // Match the white point and exposure of tone_mapping.frag.
    out_scene_color = vec4(texel.rgb * (11.2 / 4.5) * texel.a, texel.a);
}
