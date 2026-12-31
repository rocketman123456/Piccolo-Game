shader_type spatial;
render_mode unshaded, fog_disabled, depth_draw_never;

uniform vec2 cells;
uniform bool local_grid = false;
uniform vec2 grid_offset;

// Distance to the closest line in screen pixels, including at oblique angles.
float coverage(vec2 distance_cells, vec2 pixel, float width) {
	vec2 d = distance_cells / pixel;
	return clamp(width + 0.5 - min(d.x,d.y),0.0,1.0);
}

void fragment() {
	vec2 p = UV*cells + grid_offset;
	vec2 dx = dFdx(p);
	vec2 dy = dFdy(p);
	vec2 pixel = sqrt(dx*dx + dy*dy);
	float fine = coverage(abs(p-round(p)),pixel,0.5);
	float major = coverage(abs(p-4.0*round(p*0.25)),pixel,0.72);
	float border = local_grid ? 0.0 : coverage(min(p,cells-p),pixel,1.55);
	ALBEDO = mix(vec3(1.0,0.88,0.61),vec3(1.0,0.73,0.24),border);
	ALPHA = max(max(fine*0.42,major*0.74),border*0.96);
	if (local_grid) ALPHA *= 1.0-smoothstep(0.32,0.5,length(UV-vec2(0.5)));
}
