shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, depth_test_disabled, fog_disabled;

uniform sampler2D pigment : source_color, filter_nearest, repeat_disable;
uniform sampler2D scene_depth : hint_depth_texture, filter_nearest, repeat_disable;

void fragment() {
	// Reverse Z: only paint pixels behind an opaque surface. Leave ground contact alone.
	float depth = textureLod(scene_depth, SCREEN_UV, 0.0).r;
	if (depth <= FRAGCOORD.z || texture(pigment, UV).a < 0.5) discard;
	float wall_z = -1.0 / (INV_PROJECTION_MATRIX[2].w * depth + INV_PROJECTION_MATRIX[3].w);
	float coverage = smoothstep(0.025, 0.18, wall_z - VERTEX.z);
	vec2 step_px = 1.0 / vec2(textureSize(pigment, 0));
	float fill = min(min(texture(pigment, UV + vec2(step_px.x, 0.0)).a, texture(pigment, UV - vec2(step_px.x, 0.0)).a),
		min(texture(pigment, UV + vec2(0.0, step_px.y)).a, texture(pigment, UV - vec2(0.0, step_px.y)).a));
	ALBEDO = mix(vec3(1.0, 0.79, 0.37), vec3(1.0, 0.65, 0.26), fill);
	ALPHA = coverage * mix(0.95, 0.35, fill);
}
