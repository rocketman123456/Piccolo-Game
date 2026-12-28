shader_type spatial;
render_mode cull_disabled, specular_disabled;

uniform sampler2D pigment : source_color, filter_nearest, repeat_disable;
uniform float opacity = 1.0;

void fragment() {
	vec4 pixel = texture(pigment,UV);
	if (pixel.a < 0.5) discard;
	ALBEDO = pixel.rgb;
	EMISSION = pixel.rgb * 0.16;
	ALPHA = opacity;
}

void light() {
	// A flat billboard should not brighten or darken when the camera turns.
	float wrap = LIGHT_IS_DIRECTIONAL ? 0.68 : 0.8;
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * (ATTENUATION * wrap / PI);
	if (LIGHT_IS_DIRECTIONAL) {
		vec2 texel = 1.0 / vec2(textureSize(pigment,0));
		vec2 edge = vec2(sign(LIGHT.x),-1.0)*texel;
		float rim = 1.0-texture(pigment,UV+edge).a;
		DIFFUSE_LIGHT += LIGHT_COLOR * (ATTENUATION*rim*0.27/PI);
	}
}
