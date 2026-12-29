shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, fog_disabled;

uniform float rate = 1.0;
varying float strength;

void vertex() {
	float id = float(INSTANCE_ID) + 1.0;
	vec3 seed = fract(vec3(0.75487767,0.56984029,0.438579) * id);
	float size = fract(id * 0.32113);
	vec3 velocity = rate > 0.0 ? vec3(1.25*rate*rate,-7.8-rate,0.54) : vec3(0.56,-1.22,0.19);
	velocity *= 0.76+0.48*size;
	vec3 extent = vec3(26.0,16.0,26.0);
	vec3 center = MODEL_MATRIX[3].xyz;
	vec3 p = mod(seed*extent + velocity*TIME - center,extent)-extent*0.5;
	strength = (0.28+size*0.4)*(1.0-smoothstep(9.0,13.0,length(p.xz)));
	if (rate == 0.0) {
		p.xz += vec2(sin(id+TIME),cos(id*5.0+TIME*0.7))*0.38;
		VERTEX = p + mat3(INV_VIEW_MATRIX)*VERTEX*(0.038+0.068*size);
	} else {
		VERTEX = p + VERTEX.y*velocity*(0.012+size*0.021)*sqrt(rate) + INV_VIEW_MATRIX[0].xyz*VERTEX.x*(0.019+size*0.017);
	}
}

void fragment() {
	vec2 d = abs(UV*2.0-1.0);
	ALBEDO = vec3(0.77,0.88,1.0);
	if (rate == 0.0) {
		ALPHA = strength*(1.0-smoothstep(0.42,1.0,length(d)));
	} else {
		float bead = 1.0-smoothstep(0.06,0.2,length(vec2(d.x*0.19,UV.y-0.16)));
		ALPHA = strength*max(bead,(1.0-d.x)*(1.0-d.y*d.y)*0.72);
	}
}
