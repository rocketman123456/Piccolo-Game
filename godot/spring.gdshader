shader_type canvas_item;

uniform float dusk = 0.0;
uniform bool editing = false;

vec3 radiance(vec3 c) {
	float brightness = dot(c,vec3(0.46,0.44,0.10));
	return c*smoothstep(0.71,0.98,brightness);
}

void fragment() {
	vec2 p = UV-0.5;
	float blur = editing ? 0.0 : smoothstep(0.23,0.51,abs(p.y));
	vec3 c = texture(TEXTURE,UV).rgb;
	vec3 soft = vec3(0.0);
	vec3 glow = vec3(0.0);
	// Two staggered rings keep the highlight halo wider than the focal blur.
	for (int i=0; i<8; i++) {
		float a = float(i)*0.785398;
		vec2 d = vec2(cos(a),sin(a));
		vec3 tap = texture(TEXTURE,UV+d*TEXTURE_PIXEL_SIZE*(1.0+blur*1.6)).rgb;
		soft += tap;
		vec2 outer = d*5.6 + vec2(-d.y,d.x)*2.3;
		glow += radiance(tap)+0.6*radiance(texture(TEXTURE,UV+outer*TEXTURE_PIXEL_SIZE).rgb);
	}
	c = mix(c,soft*0.125,0.83*blur);
	float light = dot(c,vec3(0.299,0.587,0.114));
	float lit = smoothstep(0.17,0.76,light);
	c = mix(vec3(light),c,0.94);
	c *= mix(vec3(0.78,0.91,1.07),vec3(1.04,1.01,0.97),lit);
	c += vec3(0.033,0.023,0.063)*(1.0-lit);
	// Keep warm, luminous windows out of the cool twilight grade.
	c = mix(c,c*vec3(0.74,0.84,1.09)+vec3(0.035,0.023,0.065),dusk*(1.0-smoothstep(0.52,0.91,c.r)));
	c += glow*(0.018+0.012*dusk)*(1.0-0.7*c);
	c *= 1.0-0.26*smoothstep(0.06,0.53,dot(p,p));
	COLOR = vec4(c,1.0);
}
