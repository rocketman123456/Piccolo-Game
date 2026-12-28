#version 310 es

layout(early_fragment_tests) in;

layout(location = 0) out highp float out_depth;

void main()
{
    // Each bilinear comparison may be one texel away in either shadow projection.
    // Bias the sampled depth by that plane's slope, leaving the depth test intact.
    highp float slope = fwidth(gl_FragCoord.z);
    out_depth = min(1.0, gl_FragCoord.z + slope);
}
