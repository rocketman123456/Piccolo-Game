shader_type spatial;
render_mode cull_disabled, shadows_disabled;
uniform sampler2D mask : filter_linear_mipmap, repeat_disable;
uniform bool mirror = false;
void fragment() {
	vec2 uv = vec2(mirror ? 1.0-UV.x : UV.x, UV.y);
	ALPHA = texture(mask,uv).a;
	ALPHA_SCISSOR_THRESHOLD = 0.48;
}
