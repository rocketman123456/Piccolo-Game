layout(set = 2, binding = 0) uniform _unused_name_permaterial
{
    highp vec4  baseColorFactor;
    highp float metallicFactor;
    highp float roughnessFactor;
    highp float normalScale;
    highp float occlusionStrength;
    highp vec3  emissiveFactor;
    uint        is_blend;
    uint        is_double_sided;
    uint        packedORM;
};

layout(set = 2, binding = 1) uniform sampler2D base_color_texture_sampler;
layout(set = 2, binding = 2) uniform sampler2D metallic_roughness_texture_sampler;
layout(set = 2, binding = 3) uniform sampler2D normal_texture_sampler;
layout(set = 2, binding = 4) uniform sampler2D occlusion_texture_sampler;
layout(set = 2, binding = 5) uniform sampler2D emissive_color_texture_sampler;

layout(location = 0) in highp vec3 in_world_position;
layout(location = 1) in highp vec3 in_normal;
layout(location = 2) in highp vec3 in_tangent;
layout(location = 3) in highp vec2 in_texcoord;
layout(location = 5) in highp float in_wind;

highp vec3 surfaceNormal()
{
    highp vec3 N = normalize(in_normal);
    // Track the bent triangle, preserving its authored facing on both sides.
    highp vec3 face = cross(dFdx(in_world_position), dFdy(in_world_position));
    if (in_wind > 0.0 && dot(face, face) > 0.0)
        N = normalize(dot(face, N) < 0.0 ? -face : face);
    highp vec3 tangent = in_tangent - N * dot(N, in_tangent);
    highp float len2 = dot(tangent, tangent);
    if (len2 < 1e-8)
        return N;
    highp vec3 T = tangent * inversesqrt(len2);
    highp vec3 local = texture(normal_texture_sampler, in_texcoord).xyz * 2.0 - 1.0;
    local.xy *= normalScale;
    return normalize(mat3(T, cross(N, T), N) * local);
}

// Linear ORM data. Standalone AO maps retain their own red channel.
highp vec3 surfaceORM()
{
    highp vec3 orm = texture(metallic_roughness_texture_sampler, in_texcoord).rgb;
    if (packedORM == 0u)
        orm.r = texture(occlusion_texture_sampler, in_texcoord).r;
    return clamp(vec3(mix(1.0, orm.r, occlusionStrength), orm.g * roughnessFactor, orm.b * metallicFactor), 0.0, 1.0);
}

highp vec3 surfaceColor() { return texture(base_color_texture_sampler, in_texcoord).rgb * baseColorFactor.rgb; }
highp vec3 surfaceEmission() { return texture(emissive_color_texture_sampler, in_texcoord).rgb * emissiveFactor; }

// Self-lit decals have underlying surfaces. Fade their coverage, not their RGB to opaque black.
void applyEmissionCoverage(highp vec4 environment)
{
    if (environment.z > 0.0 && environment.y < 1.0)
    {
        highp float threshold = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy),vec2(0.06711056,0.00583715))));
        if (threshold >= environment.y) discard;
    }
}
