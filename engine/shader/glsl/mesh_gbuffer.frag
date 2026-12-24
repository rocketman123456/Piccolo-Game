#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"
#include "camera_occlusion.h"
#include "gbuffer.h"

#include "mesh_frame.h"
#include "mesh_material.h"

layout(location = 0) out highp vec4 out_gbuffer_a;
layout(location = 1) out highp vec4 out_gbuffer_b;
layout(location = 2) out highp vec4 out_gbuffer_c;

void main()
{
    highp vec3 orm = surfaceORM();
    PGBufferData gbuffer;
    gbuffer.worldNormal    = surfaceNormal();
    gbuffer.baseColor      = surfaceColor();
    gbuffer.occlusion      = orm.r;
    gbuffer.roughness      = orm.g;
    gbuffer.metallic       = orm.b;
    gbuffer.specular       = 0.5;
    gbuffer.shadingModelID = SHADINGMODELID_DEFAULT_LIT;

    highp vec3 Le = surfaceEmission();
    // Self-lit pixels store linear radiance in place of albedo.
    if (any(greaterThan(Le, vec3(0.0))))
    {
        applyEmissionCoverage(environment_params);
        gbuffer.baseColor = Le;
        gbuffer.shadingModelID = SHADINGMODELID_EMISSIVE;
    }
    applyCameraOcclusion();
    EncodeGBufferData(gbuffer, out_gbuffer_a, out_gbuffer_b, out_gbuffer_c);
}