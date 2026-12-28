#define PI 3.1416

// todo: param/const
#define MAX_REFLECTION_LOD 8.0

// Normal Distribution function --------------------------------------
highp float D_GGX(highp float dotNH, highp float roughness)
{
    highp float alpha  = roughness * roughness;
    highp float alpha2 = alpha * alpha;
    highp float denom  = dotNH * dotNH * (alpha2 - 1.0) + 1.0;
    return (alpha2) / (PI * denom * denom);
}

// Geometric Shadowing function --------------------------------------
highp float G_SchlicksmithGGX(highp float dotNL, highp float dotNV, highp float roughness)
{
    highp float r  = (roughness + 1.0);
    highp float k  = (r * r) / 8.0;
    highp float GL = dotNL / (dotNL * (1.0 - k) + k);
    highp float GV = dotNV / (dotNV * (1.0 - k) + k);
    return GL * GV;
}

// Fresnel function ----------------------------------------------------
highp float Pow5(highp float x)
{
    return (x * x * x * x * x);
}

highp vec3 F_Schlick(highp float cosTheta, highp vec3 F0) 
{ 
    return F0 + (1.0 - F0) * Pow5(1.0 - cosTheta); 
    }

highp vec3 F_SchlickR(highp float cosTheta, highp vec3 F0, highp float roughness)
{
    return F0 + (max(vec3(1.0 - roughness, 1.0 - roughness, 1.0 - roughness), F0) - F0) * Pow5(1.0 - cosTheta);
}

// Specular and diffuse BRDF composition --------------------------------------------
highp vec3 BRDF(highp vec3  L,
                highp vec3  V,
                highp vec3  N,
                highp vec3  F0,
                highp vec3  basecolor,
                highp float metallic,
                highp float roughness)
{
    // Precalculate vectors and dot products
    highp vec3  H     = normalize(V + L);
    highp float dotNV = clamp(dot(N, V), 0.0, 1.0);
    highp float dotNL = clamp(dot(N, L), 0.0, 1.0);
    highp float dotLH = clamp(dot(L, H), 0.0, 1.0);
    highp float dotNH = clamp(dot(N, H), 0.0, 1.0);

    highp float rroughness = max(0.05, roughness);
    // D = Normal distribution (Distribution of the microfacets)
    highp float D = D_GGX(dotNH, rroughness);
    // G = Geometric shadowing term (Microfacets shadowing)
    highp float G = G_SchlicksmithGGX(dotNL, dotNV, rroughness);
    // F = Fresnel factor (Reflectance depending on angle of incidence)
    highp vec3 F = F_Schlick(dotLH, F0);

    highp vec3 spec = D * F * G / (4.0 * dotNL * dotNV + 0.001);
    highp vec3 kD   = (vec3(1.0) - F) * (1.0 - metallic);

    // Fresnel is already included in spec; the caller supplies N.L.
    return kD * basecolor / PI + spec;
}

highp vec2 ndcxy_to_uv(highp vec2 ndcxy) { return ndcxy * vec2(0.5, 0.5) + vec2(0.5, 0.5); }

highp vec2 uv_to_ndcxy(highp vec2 uv) { return uv * vec2(2.0, 2.0) + vec2(-1.0, -1.0); }

// Filter the four comparisons within one shadow tile. Clamping the taps keeps
// the last texel of a cube face from sampling another face or a different lamp.
highp float filteredShadow(highp sampler2D map, highp vec2 uv, highp ivec2 origin,
                           highp ivec2 size, highp float receiver)
{
    highp vec2 p = uv * vec2(size) - 0.5;
    highp ivec2 base = ivec2(floor(p));
    highp ivec2 a = origin + clamp(base, ivec2(0), size - 1);
    highp ivec2 b = origin + clamp(base + 1, ivec2(0), size - 1);
    highp vec4 depths = vec4(texelFetch(map, a, 0).r,
                              texelFetch(map, ivec2(b.x, a.y), 0).r,
                              texelFetch(map, ivec2(a.x, b.y), 0).r,
                              texelFetch(map, b, 0).r);
    highp vec4 lit = step(receiver, depths);
    highp vec2 f = fract(p);
    return mix(mix(lit.x, lit.y, f.x), mix(lit.z, lit.w, f.x), f.y);
}

// Origins and sizes match PointShadowTile. Faces use the axes in PointShadowMatrix.
highp float pointShadow(highp vec3 ray, highp float radius, highp uint tile, highp float NoL)
{
    if (tile == 0u)
        return 1.0;

    highp vec3 d = abs(ray);
    highp float major = max(d.x, max(d.y, d.z));
    highp float nearPlane = radius * 0.01;
    if (major <= nearPlane)
        return 1.0;

    highp int face;
    highp vec2 st;
    if (major == d.x)
    {
        face = ray.x > 0.0 ? 0 : 1;
        st = vec2(-sign(ray.x) * ray.z, -ray.y);
    }
    else if (major == d.y)
    {
        face = ray.y > 0.0 ? 2 : 3;
        st = vec2(ray.x, sign(ray.y) * ray.z);
    }
    else
    {
        face = ray.z > 0.0 ? 4 : 5;
        st = vec2(sign(ray.z) * ray.x, -ray.y);
    }

    highp int size = int(tile >> 16u);
    highp ivec2 origin = ivec2(tile & 255u, (tile >> 8u) & 255u) * 16;
    origin.x += face * size;
    highp vec2 uv = ndcxy_to_uv(st / major);
    // Offset the receiver in world space before projecting into Vulkan depth.
    highp float bias = major * (0.5 + 1.5 * (1.0 - NoL)) / float(size);
    highp float depth = (1.0 - nearPlane / (major - bias)) / 0.99;
    return filteredShadow(point_lights_shadow, uv, origin, ivec2(size), depth);
}

highp uint clusterWord(highp uint i)
{
    return lighting_data[2u * point_light_num + i / 4u][i % 4u];
}

highp uvec2 clusterRange(highp vec3 world_position)
{
    if (cluster_columns == 0u)
        return uvec2(0u, point_light_num);

    // Compute from clip space so a docked, offset or resized viewport uses the
    // same cells as the game. clip.w is linear depth even with reversed Z.
    highp vec4 clip = proj_view_matrix * vec4(world_position, 1.0);
    highp float w = max(clip.w, 1.e-6);
    highp vec2 uv = ndcxy_to_uv(clip.xy / w);
    highp float z = log2(w) * cluster_depth_scale + cluster_depth_bias;
    highp vec3 grid = vec3(cluster_columns, cluster_rows, cluster_slices);
    highp uvec3 cell = uvec3(clamp(vec3(uv * grid.xy, z), vec3(0.0), grid - 1.0));
    highp uint index = (cell.z * cluster_rows + cell.y) * cluster_columns + cell.x;
    return uvec2(clusterWord(index), clusterWord(index + 1u));
}
