// std430, row major. Matches MeshPerframeStorageBufferObject in render_common.h.
struct DirectionalLight
{
    highp vec3 direction;
    highp float _padding_direction;
    highp vec3 color;
    highp float _padding_color;
};

layout(std430, set = 0, binding = 0) readonly buffer MeshFrame
{
    highp mat4       proj_view_matrix;
    highp vec3       camera_position;
    highp float      cluster_depth_scale;
    highp vec3       ambient_light;
    highp float      cluster_depth_bias;
    highp uint       point_light_num;
    highp uint       cluster_columns;
    highp uint       cluster_rows;
    highp uint       cluster_slices;
    DirectionalLight scene_directional_light;
    highp mat4       directional_light_proj_view;
    highp mat4       inverse_proj_view_matrix;
    highp vec4       ssao_params;
    highp vec4       wind_params;
    highp vec4       fog_params;
    highp vec4       fog_color;
    highp vec4       environment_params;
    highp vec4       sky_tint;

    // Two 16-byte blocks per light, then the packed cluster table. Sharing a
    // single tail keeps this compatible with the existing dynamic SSBO layout.
    highp uvec4 lighting_data[];
};
