shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform sampler2D pigment : source_color, filter_nearest, repeat_disable;
uniform float roughness = 0.84;
uniform float fill = 0.16;

void vertex() {
	// Face the camera without losing the petal's spin around its local Z.
	MODELVIEW_MATRIX = mat4(MODEL_MATRIX[0],MODEL_MATRIX[1],MODEL_MATRIX[2],VIEW_MATRIX*MODEL_MATRIX[3]);
	if (!OUTPUT_IS_SRGB) COLOR.rgb = pow((COLOR.rgb+0.055)/1.055,vec3(2.4));
}

void fragment() {
	vec4 pixel = texture(pigment,UV)*COLOR;
	ALPHA = pixel.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	ALBEDO = pixel.rgb;
	NORMAL = normalize(VIEW_MATRIX[1].xyz + vec3(0.0,0.0,0.12+0.45*UV.y));
	ROUGHNESS = roughness;
	SPECULAR = 0.28;
	EMISSION = pixel.rgb*fill;
}
