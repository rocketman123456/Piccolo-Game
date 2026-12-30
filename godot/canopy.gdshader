shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform sampler2D pigment : source_color, filter_linear_mipmap, repeat_disable;
varying vec2 crown;

void vertex() {
	// Keep trunks vertical; use the physical quad, not the possibly mirrored UVs.
	vec3 up = vec3(0.0,1.0,0.0);
	vec3 right = normalize(cross(up,INV_VIEW_MATRIX[2].xyz));
	MODELVIEW_MATRIX = VIEW_MATRIX*mat4(vec4(right,0.0),vec4(up,0.0),vec4(cross(right,up),0.0),MODEL_MATRIX[3]);
	crown = vec2(sign(VERTEX.x),1.0-2.0*UV.y);
}

void fragment() {
	vec4 pixel = texture(pigment,UV);
	if (pixel.a < 0.004) discard;
	float leaf = 1.0-smoothstep(0.55,0.72,UV.y);
	float lightness = dot(pixel.rgb,vec3(0.21,0.72,0.07));
	// The painted boughs form a broad dome, with matte bark beneath it.
	NORMAL = normalize(VIEW_MATRIX[1].xyz + vec3(crown.x*leaf*0.58,0.0,0.32-0.23*crown.y));
	ROUGHNESS = mix(0.94,0.76-0.14*lightness,leaf);
	SPECULAR = mix(0.16,0.33,leaf);
	ALBEDO = pixel.rgb;
	EMISSION = pixel.rgb*mix(0.055,0.11,leaf);
	ALPHA = pixel.a*COLOR.a;
}
