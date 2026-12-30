shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform sampler2D pigment : source_color, filter_nearest, repeat_disable;
uniform float opacity = 1.0;
varying float facing;

void vertex() {
	// Sprite3D mirrors the UVs but leaves the quad and its normals in place.
	facing = sign(VERTEX.x*(UV.x-0.5));
}

void fragment() {
	vec4 pixel = texture(pigment,UV);
	if (pixel.a < 0.5) discard;
	// Round only the outside texels, not the painted eyes and clothing seams.
	vec2 texel = 1.0/vec2(textureSize(pigment,0));
	vec2 dx = vec2(facing*texel.x,0.0);
	vec2 dy = vec2(0.0,texel.y);
	float left = texture(pigment,UV-dx).a;
	float right = texture(pigment,UV+dx).a;
	float top = texture(pigment,UV-dy).a;
	float bottom = texture(pigment,UV+dy).a;
	vec2 edge = vec2(left-right,bottom-top);
	// Anchor the broad face to the sky instead of rotating it with the camera.
	NORMAL = normalize(VIEW_MATRIX[1].xyz + vec3(edge*0.38,0.22));
	float ink = 1.0-smoothstep(0.025,0.16,max(pixel.r,max(pixel.g,pixel.b)));
	ALBEDO = pixel.rgb;
	ROUGHNESS = mix(0.76,0.94,ink);
	SPECULAR = mix(0.28,0.12,ink);
	EMISSION = pixel.rgb*0.22 + (1.0-min(left,top))*vec3(0.065,0.09,0.13);
	ALPHA = opacity;
}
