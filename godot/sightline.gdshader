shader_type spatial;

uniform vec4 player_screen;
uniform vec3 feet[4];
uniform int actor_count;
uniform float dusk = 0.0;
varying vec3 world;

void vertex() {
	world = (MODEL_MATRIX * vec4(VERTEX,1.0)).xyz;
}

float hash(vec2 p) {
	vec3 q = fract(p.xyx * vec3(0.1031,0.1030,0.0973));
	q += dot(q,q.yzx+33.33);
	return fract((q.x+q.y)*q.z);
}

float noise_at(vec2 p) {
	vec2 cell = floor(p);
	vec2 f = smoothstep(vec2(0.0),vec2(1.0),fract(p));
	return mix(mix(hash(cell),hash(cell+vec2(1,0)),f.x),
		mix(hash(cell+vec2(0,1)),hash(cell+vec2(1)),f.x),f.y);
}

void fragment() {
	vec3 normal = (mat3(INV_VIEW_MATRIX) * NORMAL);
	float contact = 0.0;
	if (normal.y > 0.6) {
		for (int i=0; i<actor_count; i++) {
			vec3 offset = world - feet[i];
			float r2 = dot(offset.xz, offset.xz);
			float proximity = 1.0-smoothstep(0.09,0.22,abs(offset.y));
			contact = max(contact, proximity*(0.38*exp(-24.0*r2)+0.17*exp(-6.0*r2)));
		}
	}
	// Sample continuously so a face on a cell boundary cannot switch grain as the camera moves.
	float grain = noise_at((world.xz + world.y)*20.0);
	ALBEDO = COLOR.rgb * (0.95+0.10*grain) * (1.0-vec3(1.0,0.93,0.76)*contact);
	// Instance alpha marks paper lanterns and backlit panes, never transparency.
	EMISSION = COLOR.rgb * (1.0-COLOR.a) * (0.30+0.85*dusk);
	ROUGHNESS = 1.0;
	// Only the player can cut a sightline. Test horizontal depth as well as
	// view depth: a high wall behind the feet can be nearer than the head.
	if (PROJECTION_MATRIX[3][3] == 0.0 && actor_count>0 && world.y > feet[0].y+0.06) {
		float front = dot(world.xz-feet[0].xz, normalize(INV_VIEW_MATRIX[3].xz-feet[0].xz));
		if (front > 0.0 && -VERTEX.z < player_screen.z) {
			vec2 d = abs(SCREEN_UV*VIEWPORT_SIZE-player_screen.xy)/player_screen.w;
			d.y = max(0.0,d.y-0.56);
			float fade = 0.94*smoothstep(0.0,0.18,front)*(1.0-smoothstep(0.57,1.16,length(d)));
			ivec2 p = ivec2(FRAGCOORD.xy) % 4;
			const int bayer[16] = int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);
			if (float(bayer[p.x+p.y*4])+0.5 < fade*16.0) discard;
		}
	}
}

void light() {
	float diffuse = max(dot(NORMAL,LIGHT),0.0);
	if (LIGHT_IS_DIRECTIONAL) {
		// Only sunlight passes through the canopy. Keep the pattern anchored as the camera turns.
		vec2 drift = vec2(sin(TIME*0.58),cos(TIME*0.39))*0.07;
		float canopy = noise_at(world.xz*0.39+drift);
		float leaves = noise_at(world.xz*2.3+drift*2.0);
		float shade = smoothstep(0.48,0.76,canopy*0.73+leaves*0.27);
		diffuse *= 1.12-0.72*shade;
	}
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * (ATTENUATION*diffuse/PI);
}
