// Highest solid cover per building cell, in eighths of a metre. Zero means open sky.
uniform sampler2D shelter_map : filter_nearest, repeat_disable;
uniform vec4 shelter_bounds = vec4(0.0);

float shelter_height(vec2 point) {
	vec2 uv = (point - shelter_bounds.xy) * shelter_bounds.zw;
	if (shelter_bounds.z == 0.0 || any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 0.0;
	return textureLod(shelter_map, uv, 0.0).r * (255.0 / 8.0);
}
