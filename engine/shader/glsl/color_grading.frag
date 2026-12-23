#version 310 es
precision highp float;
precision highp int;

layout(input_attachment_index = 0, set = 0, binding = 0) uniform highp subpassInput in_color;
layout(set = 0, binding = 1) uniform highp sampler2D color_grading_lut_texture_sampler;
layout(location = 0) out vec4 out_color;

void main()
{
    vec4 color = subpassLoad(in_color);
    float n = float(textureSize(color_grading_lut_texture_sampler, 0).y);
    if (n < 2.0)
    {
        out_color = color;
        return;
    }

    // Display-space N^3 LUT packed as horizontal blue slices. Sample texel
    // centers at LOD 0 so filtering never blends adjacent slice boundaries.
    vec3 p = clamp(color.rgb, 0.0, 1.0) * (n - 1.0);
    float b = floor(p.b);
    vec2 uv = (p.rg + 0.5) / vec2(n * n, n);
    vec4 lo = textureLod(color_grading_lut_texture_sampler, uv + vec2(b / n, 0.0), 0.0);
    vec4 hi = textureLod(color_grading_lut_texture_sampler, uv + vec2(min(b + 1.0, n - 1.0) / n, 0.0), 0.0);
    vec4 grade = mix(lo, hi, fract(p.b));
    out_color = vec4(mix(color.rgb, grade.rgb, grade.a), color.a);
}
