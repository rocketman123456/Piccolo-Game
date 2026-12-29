shader_type spatial;
render_mode cull_disabled, specular_disabled;

uniform sampler2D pigment : source_color, filter_nearest, repeat_disable;
uniform float opacity = 1.0;

void fragment() {
	vec4 pixel = texture(pigment,UV);
	if (pixel.a < 0.5) discard;
	ALBEDO = pixel.rgb;
	vec2 step_px = 1.0 / vec2(textureSize(pigment,0));
	float rim = 1.0-texture(pigment,UV-vec2(step_px.x,step_px.y)).a;
	EMISSION = pixel.rgb * 0.22 + rim*vec3(0.09,0.13,0.18);
	ALPHA = opacity;
}

void light() {
	// A flat billboard should not brighten or darken when the camera turns.
	float wrap = LIGHT_IS_DIRECTIONAL ? 0.62 : 0.72;
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * (ATTENUATION * wrap / PI);
	if (LIGHT_IS_DIRECTIONAL) {
		vec2 texel = 1.0 / vec2(textureSize(pigment,0));
		vec2 edge = vec2(sign(LIGHT.x),-1.0)*texel;
		float rim = 1.0-texture(pigment,UV+edge).a;
		// Keep dark outlines readable even in direct sun.
		vec3 bounce = vec3(0.055, 0.038, 0.027) + ALBEDO * 0.12;
		DIFFUSE_LIGHT += LIGHT_COLOR * bounce * (ATTENUATION*rim/PI);
	}
}
