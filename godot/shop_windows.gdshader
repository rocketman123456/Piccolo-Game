shader_type spatial;
render_mode blend_mix, depth_draw_never, diffuse_burley, specular_schlick_ggx;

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
	vec2 slope = vec2(0.0);
	float water = 0.0;
	if (runoff > 0.5) {
		// Each hem catches water at a different rate. Stretch the falling bead as it accelerates.
		float lane = UV.x*7.0;
		float seed = random_cell(vec2(floor(lane),window_seed));
		float t = fract(TIME*(0.53+seed*0.64)+seed*9.0)*1.67;
		float dx = fract(lane)-0.73+0.24*seed-0.11*t*t;
		slope = vec2(dx*8.5,(t*t-UV.y)/(0.018+0.084*t));
		water = 1.0-smoothstep(0.17,1.0,length(slope));
		if (water == 0.0) discard;
		slope *= 1.55;
	} else if (raining) {
		vec2 grid = pos*vec2(28.0,21.0)+window_seed;
		float speck = random_cell(floor(grid));
		vec2 bead = fract(grid)-vec2(0.24+0.52*fract(speck*13.0),0.45);
		float drops = (1.0-smoothstep(0.03,0.29,length(bead)))*step(0.73,speck);
		float lane = pos.x*9.0;
		float seed = random_cell(vec2(floor(lane),window_seed));
		float y = fract(seed*15.0+TIME*(0.15+0.24*seed))*1.68;
		float dx = fract(lane)-0.25-seed*0.5+sin(pos.y*17.0+seed*31.0)*0.05;
		float dy = UV.y-y;
		vec2 head = vec2(dx*8.0,-dy*45.0);
		float drop = 1.0-smoothstep(0.1,1.0,length(head));
		float trail = (1.0-smoothstep(0.0,0.073,abs(dx)))*smoothstep(-0.48,0.0,dy)*step(dy,0.0);
		slope = bead*6.0*drops+head*1.6*drop+vec2(dx*16.0*trail,0.0);
		water = min(1.0,drops+drop+0.44*trail);
	}

	// Local X runs along the sill; the second axis points up, opposite UV.y.
	NORMAL = normalize(NORMAL+TANGENT*slope.x+VIEW_MATRIX[1].xyz*slope.y);
	METALLIC = 0.0;
	SPECULAR = mix(0.5,0.36,max(runoff,water));
	ROUGHNESS = mix(0.23,0.12,max(runoff,water));
	float grazing = 1.0-clamp(dot(VIEW,NORMAL),0.0,1.0);
	float rim = pow(grazing,5.0);
	float edge = grazing*grazing;
	vec3 reflected = mat3(INV_VIEW_MATRIX)*reflect(-VIEW,NORMAL);
	float band = fract((pos.x+dot(reflected.xz,vec2(3.0,1.4))+pos.y*0.52)*0.77+window_seed);
	float glint = smoothstep(0.66,0.92,band)*(1.0-smoothstep(0.95,1.0,band));
	float sky = smoothstep(-0.85,0.15,reflected.y);
	ALBEDO = mix(vec3(0.11,0.27,0.39),vec3(0.67,0.86,0.98),min(1.0,sky*0.45+glint*0.55+water));

	// Bend an analytic strip of shop light instead of reading the framebuffer.
	vec3 transmitted = refract(-VIEW,NORMAL,mix(0.667,0.75,max(runoff,water)));
	float strip = UV.y-0.24*dot(transmitted,VIEW_MATRIX[1].xyz);
	float tube = 1.0-smoothstep(0.012,0.052,abs(strip-0.18));
	float sparkle = smoothstep(-0.42,0.46,reflected.y);
	EMISSION = COLOR.rgb*(0.055+0.54*tube+0.24*water*(1.0-sparkle))
		+vec3(0.39,0.65,1.0)*(0.065*glint+0.16*rim+water*(0.08+0.62*sparkle));
	ALPHA = mix(min(0.77,0.078+0.12*glint+0.28*edge+0.4*rim+0.46*water),0.72*water,runoff);
	if (-VERTEX.z < player_screen.z) ALPHA *= player_opacity(SCREEN_UV);
}
