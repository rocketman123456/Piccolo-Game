#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"
#include "structures.h"

#include "mesh_frame.h"
#include "mesh_wind.h"

layout(set = 0, binding = 1) readonly buffer _unused_name_per_drawcall
{
    VulkanMeshInstance mesh_instances[m_mesh_per_drawcall_max_instance_count];
};

layout(set = 0, binding = 2) readonly buffer _unused_name_per_drawcall_vertex_blending
{
    highp mat4 joint_matrices[m_mesh_vertex_blending_max_joint_count * m_mesh_per_drawcall_max_instance_count];
};
layout(set = 1, binding = 0) readonly buffer _unused_name_per_mesh_joint_binding
{
    VulkanMeshVertexJointBinding indices_and_weights[];
};

layout(location = 0) in highp vec4 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec3 in_tangent;
layout(location = 3) in vec2 in_texcoord;

layout(location = 0) out vec3 out_world_position; // output in framebuffer 0 for fragment shader
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec3 out_tangent;
layout(location = 3) out vec2 out_texcoord;
layout(location = 4) out highp vec3 out_occlusion;
layout(location = 5) out highp float out_wind;

void main()
{
    highp mat4  model_matrix           = mesh_instances[gl_InstanceIndex].model_matrix;
    highp float enable_vertex_blending = mesh_instances[gl_InstanceIndex].enable_vertex_blending;

    highp vec3 model_position;
    highp vec3 model_normal;
    highp vec3 model_tangent;
    if (enable_vertex_blending > 0.0)
    {
        highp ivec4 in_indices = indices_and_weights[gl_VertexIndex].indices;
        highp vec4  in_weights = indices_and_weights[gl_VertexIndex].weights;

        highp mat4 vertex_blending_matrix = mat4x4(
            vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0), vec4(0.0, 0.0, 0.0, 0.0));

        if (in_weights.x > 0.0 && in_indices.x > 0)
        {
            vertex_blending_matrix +=
                joint_matrices[m_mesh_vertex_blending_max_joint_count * gl_InstanceIndex + in_indices.x] * in_weights.x;
        }

        if (in_weights.y > 0.0 && in_indices.y > 0)
        {
            vertex_blending_matrix +=
                joint_matrices[m_mesh_vertex_blending_max_joint_count * gl_InstanceIndex + in_indices.y] * in_weights.y;
        }

        if (in_weights.z > 0.0 && in_indices.z > 0)
        {
            vertex_blending_matrix +=
                joint_matrices[m_mesh_vertex_blending_max_joint_count * gl_InstanceIndex + in_indices.z] * in_weights.z;
        }

        if (in_weights.w > 0.0 && in_indices.w > 0)
        {
            vertex_blending_matrix +=
                joint_matrices[m_mesh_vertex_blending_max_joint_count * gl_InstanceIndex + in_indices.w] * in_weights.w;
        }

        model_position = (vertex_blending_matrix * vec4(in_position.xyz, 1.0)).xyz;

        highp mat3x3 vertex_blending_tangent_matrix =
            mat3x3(vertex_blending_matrix[0].xyz, vertex_blending_matrix[1].xyz, vertex_blending_matrix[2].xyz);

        model_normal  = normalize(vertex_blending_tangent_matrix * in_normal);
        model_tangent = normalize(vertex_blending_tangent_matrix * in_tangent);
    }
    else
    {
        model_position = in_position.xyz;
        model_normal   = in_normal;
        model_tangent  = in_tangent;
    }

    out_world_position = windPosition(model_matrix, model_position, in_position.w, wind_params);
    out_wind = abs(in_position.w) * wind_params.z;

    gl_Position = proj_view_matrix * vec4(out_world_position, 1.0f);

    // Convert clip-space offsets back to view-space metres. Interpolate before
    // dividing by depth so triangles crossing the near plane remain continuous.
    highp float radius = mesh_instances[gl_InstanceIndex].occlusion_radius;
    highp float distance_to_target = mesh_instances[gl_InstanceIndex].occlusion_distance;
    out_occlusion = vec3(0.0);
    if (radius > 0.0 && distance_to_target > 0.01)
    {
        highp mat3 rows = transpose(mat3(proj_view_matrix));
        highp vec2 offset = gl_Position.xy / vec2(length(rows[0]), length(rows[1]));
        out_occlusion = vec3(offset / radius, gl_Position.w / distance_to_target);
    }

    // TODO: normal matrix
    mat3x3 tangent_matrix = mat3x3(model_matrix[0].xyz, model_matrix[1].xyz, model_matrix[2].xyz);
    out_normal            = normalize(tangent_matrix * model_normal);
    out_tangent           = normalize(tangent_matrix * model_tangent);

    out_texcoord = in_texcoord;
}
