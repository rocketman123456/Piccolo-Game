shader_type canvas_item;

#include "res://player_cutout.gdshaderinc"

uniform float dusk = 0.0;
uniform float wetness = 0.0;
uniform bool editing = false;
uniform bool arcade = false;
uniform bool autumn = false;
// Projected actor centre (pixels) and inverse visible radii. Zero disables the veil.
uniform vec4 veil = vec4(0.0);

vec3 radiance(vec3 c) {
	float brightness = mix(dot(c,vec3(0.30,0.59,0.11)),max(c.r,max(c.g,c.b)),0.44);
	return c*smoothstep(0.74,0.99,brightness);
}

void fragment() {
	vec2 p = UV-0.5;
	float blur = autumn ? smoothstep(0.21,0.52,abs(p.y+0.025)) : smoothstep(0.32,0.53,abs(p.y));
	if (editing) blur = 0.0;
	vec3 c = texture(TEXTURE,UV).rgb;
	// Resolve opaque coverage only in the transition band, never over the character.
	float opacity = editing ? 1.0 : player_opacity(UV);
	if (opacity > 0.0 && opacity < 1.0) {
		vec3 sum = vec3(0.0);
		for (int y=-1; y<=1; y++) {
			for (int x=-1; x<=1; x++) {
				sum += texture(TEXTURE,UV+vec2(float(x),float(y))*TEXTURE_PIXEL_SIZE).rgb;
			}
		}
		c = mix(c,sum/9.0,smoothstep(0.0,0.12,min(opacity,1.0-opacity)));
	}
	vec3 soft = vec3(0.0);
	vec3 glow = vec3(0.0);
	// Two staggered rings keep the highlight halo wider than the focal blur.
	for (int i=0; i<8; i++) {
		float a = float(i)*0.785398;
		vec2 d = vec2(cos(a),sin(a));
		// Interleave two focal radii instead of doubling sharp edges with a single ring.
		float radius = autumn ? 1.5+blur*mix(1.0,3.9,mod(float(i),2.0)) : 1.5+blur*3.5;
		vec3 tap = texture(TEXTURE,UV+d*TEXTURE_PIXEL_SIZE*radius).rgb;
		soft += tap;
		vec2 outer = d*9.6 + vec2(-d.y,d.x)*3.3;
		outer.y *= 1.0+wetness*dusk*0.42;
		glow += radiance(tap)+0.6*radiance(texture(TEXTURE,UV+outer*TEXTURE_PIXEL_SIZE).rgb);
	}
	c = mix(c,soft*0.125,(autumn ? 0.72 : 0.44)*blur);
	float light = dot(c,vec3(0.299,0.587,0.114));
	float lit = smoothstep(0.17,0.76,light);
	c = mix(vec3(light),c,0.98);
	c *= mix(vec3(0.83,0.96,1.01),vec3(1.035,1.015,0.96),lit);
	c += vec3(0.032,0.041,0.052)*(1.0-lit);
	// Keep warm, luminous windows out of the cool twilight grade.
	c = mix(c,c*vec3(0.77,0.91,1.09)+vec3(0.012,0.017,0.047),dusk*(1.0-smoothstep(0.35,0.78,c.r)));
	c += glow*(0.009+0.015*dusk)*(1.0-0.7*c);
	c *= 1.0-0.15*smoothstep(0.09,0.53,dot(p,p));
	if (autumn) {
		// Preserve warm lanterns in the blue shadows and roll off bright stone.
		float amber = smoothstep(0.12,0.48,c.r-c.b);
		float shade = (1.0-lit)*(1.0-amber);
		c *= mix(vec3(1.045,1.018,0.965),vec3(0.81,0.94,1.04),shade);
		c = max(c-vec3(0.026,0.032,0.034)*shade,vec3(0.0));
		c += glow*vec3(0.019,0.015,0.011)*(1.0-clamp(c,0.0,1.0));
		c -= max(c-0.86,vec3(0.0))*0.32;
		float edge = smoothstep(0.055,0.46,dot(p,p));
		c *= 1.0-vec3(0.25,0.24,0.19)*edge*(1.0-0.6*amber);
	}
	if (arcade && dusk > 0.0) {
		vec3 ink = max(c-vec3(0.039,0.046,0.053),vec3(0.0));
		ink *= vec3(1.055,1.066,1.086);
		ink += glow*(0.011+0.006*wetness)*(1.0-clamp(c,0.0,1.0));
		ink *= 1.0-0.23*smoothstep(0.055,0.42,dot(p,p));
		c = mix(c,ink+vec3(0.009,0.014,0.036),dusk);
	}
	if (veil.z > 0.0) {
		vec2 offset = (UV / TEXTURE_PIXEL_SIZE - veil.xy) * veil.zw;
		float shadow = smoothstep(0.30, 1.0, length(offset));
		c *= mix(vec3(0.96, 0.98, 1.0), vec3(0.44, 0.57, 0.78), shadow);
		c *= 1.0 - shadow;
	}
	COLOR = vec4(c,1.0);
}
