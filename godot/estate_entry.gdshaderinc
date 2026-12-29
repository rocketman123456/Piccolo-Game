// View-space displacement keeps instanced frames, glass and their reflections together.
uniform float entry_time = -1.0;
uniform vec2 entry_origin;
uniform float entry_floor;

void assemble(inout mat4 mv, mat4 model, vec3 up, bool pane) {
	vec3 center = model[3].xyz;
	// Keep the supporting storey in place, even at a high mountain spawn.
	float elevation = center.y-entry_floor;
	if (elevation > 0.0) {
		float height = length(model[1].xyz);
		float base = max(0.0,elevation-height*0.5);
		float wave = min(1.25,length(center.xz-entry_origin)*0.055);
		bool pillar = height > 1.12 && !pane;
		float start = 0.14+wave+min(base*0.66,3.45);
		if (!pillar) start += pane ? 1.38 : 0.94;
		float t = smoothstep(start,start+(pillar ? 1.18 : 0.78),entry_time);
		if (pillar) {
			mv[1].xyz *= t;
			mv[3].xyz -= up*height*0.5*(1.0-t);
		} else {
			mv[0].xyz *= t;
			mv[1].xyz *= t;
			mv[2].xyz *= t;
			mv[3].xyz += up*(1.0-t)*(0.75+0.18*min(elevation,4.0));
		}
	}
}
