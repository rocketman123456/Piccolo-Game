#version 310 es

#extension GL_GOOGLE_include_directive : enable

#include "constants.h"

layout(input_attachment_index = 0, set = 0, binding = 0) uniform highp subpassInput in_scene_color;

layout(input_attachment_index = 1, set = 0, binding = 1) uniform highp subpassInput in_ui_color;

layout(location = 0) out highp vec4 out_color;

void main()
{
    highp vec4 scene_color = subpassLoad(in_scene_color).rgba;

    highp vec4 ui_color = subpassLoad(in_ui_color).rgba;

    // ImGui already uses display-space colors. The UI attachment was cleared
    // to transparent black and its blend state accumulates premultiplied RGB.
    out_color = vec4(ui_color.rgb + scene_color.rgb * (1.0 - ui_color.a), 1.0);
}
