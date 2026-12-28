#version 310 es

layout(set = 0, binding = 0) uniform highp sampler2D in_color;
layout(location = 0) in highp vec2 in_uv;
layout(location = 0) out highp vec4 out_color;

void main()
{
    out_color = texelFetch(in_color, ivec2(gl_FragCoord.xy), 0);
}
