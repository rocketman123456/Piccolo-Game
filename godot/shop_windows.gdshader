shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, fog_disabled;

#include "res://player_cutout.gdshaderinc"
#include "res://estate_entry.gdshaderinc"
uniform bool raining = false;
varying vec2 pos;
varying flat float window_seed;
varying flat float runoff;

void vertex() {
	if (entry_time >= 0.0) assemble(MODELVIEW_MATRIX,MODEL_MATRIX,VIEW_MATRIX[1].xyz,true);
	// Derive a physical pane coordinate and one stable phase per instance.
	pos = VERTEX.xy*vec2(length(MODEL_MATRIX[0].xyz),length(MODEL_MATRIX[1].xyz));
	window_seed = dot(MODEL_MATRIX[3].xz,vec2(1.71,3.13));
	runoff = 1.0-COLOR.a;
	if (runoff > 0.5 && !raining) VERTEX = vec3(0.0);
}

float random_cell(vec2 id) {
	vec3 p = fract(id.xyx*vec3(0.1031,0.1030,0.0973));
	p += dot(p,p.yzx+33.33);
	return fract((p.x+p.y)*p.z);
}

void fragment() {
	if (runoff > 0.5) {
		// Each hem catches water at a different rate. Stretch the falling bead as it accelerates.
		float lane = UV.x*7.0;
		float seed = random_cell(vec2(floor(lane),window_seed));
		float t = fract(TIME*(0.53+seed*0.64)+seed*9.0)*1.67;
		float dx = abs(fract(lane)-0.73+0.24*seed-0.11*t*t);
		float dy = UV.y-t*t;
		float shape = length(vec2(dx*8.5,dy/(0.018+0.084*t)));
		ALPHA = (1.0-smoothstep(0.17,1.0,shape))*0.72;
		ALBEDO = vec3(0.72,0.87,1.0);
	} else {
		vec3 ray = mat3(INV_VIEW_MATRIX)*reflect(-VIEW,NORMAL);
		float stripe = fract((pos.x+ray.x*3.0+pos.y*0.52)*0.77+window_seed);
		float glint = smoothstep(0.62,0.98,stripe);
		float rim = pow(1.0-clamp(dot(VIEW,NORMAL),0.0,1.0),3.0);
		float water = 0.0;
		if (raining) {
			vec2 grid = pos*vec2(28.0,21.0)+window_seed;
			float speck = random_cell(floor(grid));
			vec2 bead = fract(grid)-vec2(0.2+0.6*speck,0.45);
			water = (1.0-smoothstep(0.03,0.29,length(bead)))*step(0.73,speck);
			float lane = pos.x*9.0;
			float seed = random_cell(vec2(floor(lane),window_seed));
			float y = fract(seed*15.0+TIME*(0.15+0.24*seed))*1.68;
			float dx = fract(lane)-0.25-seed*0.5+sin(pos.y*17.0+seed*31.0)*0.05;
			float dy = UV.y-y;
			water += 1.0-smoothstep(0.1,1.0,length(vec2(dx*8.0,dy*45.0)));
			water += 0.44*(1.0-smoothstep(0.0,0.073,abs(dx)))*smoothstep(-0.48,0.0,dy)*step(dy,0.0);
		}
		ALBEDO = mix(vec3(0.19,0.41,0.54),vec3(0.83,0.97,1.0),clamp(glint*0.5+water,0.0,1.0));
		ALPHA = min(0.74,0.085+0.14*glint+0.4*rim+0.53*water);
	}
	if (-VERTEX.z < player_screen.z) ALPHA *= player_opacity(SCREEN_UV);
}
