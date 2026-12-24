layout(location = 4) in highp vec3 in_occlusion;

// A stable screen-space coverage mask works with both opaque rendering paths.
// The same threshold across overlapping leaves avoids darkening the aperture.
void applyCameraOcclusion()
{
    highp float depth = in_occlusion.z;
    if (depth <= 0.0 || depth >= 1.0)
        return;

    highp vec2 offset = in_occlusion.xy / max(depth, 0.12);
    // The third-person pivot is near head height. Bias the aperture toward the torso.
    offset.y -= 0.30;
    highp float coverage = (1.0 - smoothstep(0.52, 1.0, length(offset))) *
                           (1.0 - smoothstep(0.94, 1.0, depth));
    highp float threshold = fract(52.982 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
    if (threshold < 0.94 * coverage)
        discard;
}
