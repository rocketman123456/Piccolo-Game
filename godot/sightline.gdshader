shader_type spatial;

#include "res://player_cutout.gdshaderinc"
#include "res://estate_entry.gdshaderinc"
uniform vec3 feet[4];
uniform int actor_count;
uniform float dusk = 0.0;
uniform bool raining = false;
uniform float rain_rate = 0.0;
uniform float snow_cover = 0.0;
uniform float dapple = 1.0;
uniform bool road_surface = false;
uniform sampler2D mirror_image : source_color, filter_linear, repeat_disable;
uniform bool shrine = false;
uniform bool autumn = false;
uniform vec2 sun_slope;
varying vec3 world;
varying vec2 board_coord;
varying vec4 panel;

void vertex() {
	world = (MODEL_MATRIX * vec4(VERTEX,1.0)).xyz;
	if (entry_time >= 0.0 && abs(UV.y) < 1.5) assemble(MODELVIEW_MATRIX,MODEL_MATRIX,VIEW_MATRIX[1].xyz,false);
	vec3 size = vec3(length(MODEL_MATRIX[0].xyz),length(MODEL_MATRIX[1].xyz),length(MODEL_MATRIX[2].xyz));
	vec3 p = VERTEX*size;
	vec2 face = abs(NORMAL.x)>0.6 ? p.zy : (abs(NORMAL.y)>0.6 ? p.xz : p.xy);
	vec2 span = abs(NORMAL.x)>0.6 ? size.zy : (abs(NORMAL.y)>0.6 ? size.xz : size.xy);
	board_coord = (span.x>=span.y ? face : face.yx)+MODEL_MATRIX[3].xz;
	panel = all(equal(abs(VERTEX),vec3(0.5))) ? vec4(face,span*0.5) : vec4(0.0);
	// Procedural palettes are authored in sRGB, including MultiMesh colors.
	if (!OUTPUT_IS_SRGB) COLOR.rgb = pow((COLOR.rgb+0.055)/1.055,vec3(2.4));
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

vec3 mineral(vec2 p, float grit) {
	if (autumn) {
		// Iron-stained bands, split along the grain with a thin quartz edge.
		float fold = noise_at(p*vec2(1.9,3.6));
		float bed = p.y*6.2+p.x*1.7+fold*1.25+grit*0.14;
		float fleck = smoothstep(0.92,0.99,grit);
		float seam = smoothstep(0.0,0.16,fract(bed));
		float lip = smoothstep(0.81,1.0,fract(bed));
		vec3 quartz = mix(vec3(0.66,0.77,0.92),vec3(1.19,1.07,0.86),fold);
		return quartz*(0.78+0.25*seam+0.18*lip+0.18*(grit-0.5))+fleck*0.24;
	}
	float vein = noise_at(p*vec2(3.8,16.0)+grit*0.21);
	float mica = smoothstep(0.89,0.99,grit)*0.22;
	return mix(vec3(0.66,0.69,0.73),vec3(1.16,1.09,0.97),vein)+mica+0.19*(grit-0.5);
}

// Project the tea street's light sources onto the wet stones. Rough water
// stretches their images along the view direction, even as the camera turns.
float tea_glow(vec2 offset, vec2 axis, vec2 spread) {
	vec2 d = vec2(dot(offset,vec2(axis.y,-axis.x)),dot(offset,axis))/spread;
	return exp(-dot(d,d));
}

vec3 tea_reflection(vec2 p, vec3 eye) {
	vec2 slope = eye.xz/max(eye.y,0.24);
	vec2 axis = eye.y > 0.9999 ? vec2(0.0,1.0) : normalize(eye.xz);
	if (abs(p.y)>24.0) {
		vec2 square = p-(p.y<0.0 ? vec2(13.0,-36.0) : vec2(-3.0,35.0));
		vec2 lamp = square-slope*1.0;
		lamp.x = abs(lamp.x);
		return vec3(1.0,0.57,0.23)*tea_glow(lamp-vec2(4.6,3.4),axis,vec2(0.39,1.54));
	}
	vec2 street = p-slope*1.85;
	float lamps = tea_glow(street-vec2(12.4,2.6),axis,vec2(0.29,1.54))
		+ tea_glow(street-vec2(19.35,2.9),axis,vec2(0.29,1.54));
	vec2 eaves = p-slope*1.66;
	float lanterns = tea_glow(eaves-vec2(14.33,0.93),axis,vec2(0.22,1.06))
		+ tea_glow(eaves-vec2(16.6,0.93),axis,vec2(0.22,1.06))
		+ tea_glow(eaves-vec2(18.61,0.93),axis,vec2(0.22,1.06));
	vec2 pane = p-slope*1.25-vec2(17.7,-0.025);
	float paper = tea_glow(pane,axis,vec2(0.95,0.94))*(0.65+0.35*smoothstep(0.04,0.2,abs(fract(pane.x*2.0)-0.5)));
	float signboard = tea_glow(p-slope*2.47-vec2(15.45,0.866),axis,vec2(0.91,0.82));
	return vec3(1.0,0.49,0.15)*lamps + vec3(0.83,0.22,0.053)*lanterns
		+ vec3(0.45,0.26,0.10)*paper + vec3(0.046,0.39,0.44)*signboard;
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
	vec3 paint = COLOR.rgb;
	bool tea = abs(UV.y+7.0) < 0.5;
	bool estate = road_surface && UV.y < 1.5;
	bool terrain = UV.y > 1.5 || tea || estate;
	bool mountain = !tea && !estate && terrain && UV.y < 2.5;
	float wet = 0.0;
	vec3 sheen = vec3(0.0);
	if (terrain && normal.y > 0.6) {
		bool street = road_surface;
		bool canal = UV.y > 2.5 && !street;
		float paving = (tea || estate) ? 1.0 : (canal ? 0.0 : smoothstep(0.45, 0.94, UV.x));
		float mottling = noise_at(world.xz*1.7);
		if (mountain) {
			// A ragged transition from cut stone to gravel, then turf. UV2.x is
			// signed distance inside the trail; UV2.y selects the dirt paths.
			float verge = UV2.x + (mottling-0.5)*0.72 + (grain-0.5)*0.22;
			paving *= smoothstep(0.12,0.86,verge);
			vec2 ground = shrine ? (floor(world.xz*32.0)+0.5)/32.0 : world.xz;
			float grit = hash(floor(ground*24.0));
			float gravel = max(UV2.y,1.0-smoothstep(0.0,0.84,abs(verge)));
			vec2 chips = ground*vec2(6.0,8.0);
			vec2 chip = fract(chips)-0.25-0.5*hash(floor(chips));
			float pebble = 1.0-smoothstep(0.12,0.24,length(chip));
			paint *= 1.0+gravel*(0.32*(grit-0.5)+0.42*(mottling-0.5)+pebble*0.36);
			paint *= mix(vec3(1.0),vec3(0.47,0.63,0.36),0.7*gravel*smoothstep(0.55,0.86,mottling));
			if (autumn) {
				// Windrows of russet leaf litter break up the road shoulder.
				float bank = 1.0-smoothstep(0.12,1.2,abs(verge+0.18));
				float litter = bank*smoothstep(0.42,0.74,mottling+0.28*(grit-0.5));
				paint = mix(paint,mix(vec3(0.18,0.051,0.016),vec3(0.67,0.31,0.055),grain),litter*0.83);
				paint *= 1.0+gravel*pebble*clamp(-chip.y*3.3,-0.44,0.44);
			}
			if (shrine && paving > 0.0) {
				// Vary slab width and offset by course to break up long vertical seams.
				float row = floor(ground.y*1.72);
				float seed = hash(vec2(row,3.0));
				vec2 slab = vec2(ground.x*(0.92+seed*0.38)+seed*2.6,ground.y*1.72);
				vec2 cell = fract(slab);
				vec2 edge = min(cell,1.0-cell)*vec2(0.91,0.58);
				float gap = min(edge.x,edge.y) - 0.024*grit;
				float joint = smoothstep(-0.014,0.009,gap);
				float shade = hash(floor(slab));
				vec3 stone = mineral(ground,grit)*mix(vec3(0.65,0.73,0.83),vec3(1.06,1.01,0.94),shade);
				float moss = smoothstep(0.57,0.75,mottling+grit*0.11)*(1.0-smoothstep(0.01,0.14,gap));
				stone *= mix(vec3(1.0),vec3(0.52,0.74,0.32),moss);
				vec2 lip = (1.0-smoothstep(vec2(0.018),vec2(0.072),edge))*sign(cell-0.5);
				NORMAL = normalize(NORMAL+mat3(VIEW_MATRIX)*vec3(lip.x,0.0,lip.y)*0.38*paving);
				paint *= mix(vec3(1.0),stone*(0.39+0.61*joint),paving);
			}
		}
		if (estate && (world.y > 0.024 || max(paint.r,paint.b) < (OUTPUT_IS_SRGB ? 0.46 : 0.18))) {
			// Preserve painted lane lines and the fine aggregate of the asphalt.
			paint *= 0.72+0.28*mottling+0.29*grain;
		} else if (street && abs(world.x+75.0) < 2.85 && world.z >= -29.0) {
			vec2 p = world.xz + vec2(75.0,0.0) + (grain-0.5)*0.038;
			float stripe = step(abs(p.x),2.57)*step(abs(fract(p.x*1.8)-0.5),0.26);
			float crossing = step(abs(abs(p.y-0.75)-4.5),1.0)+step(abs(p.y+26.0),1.0);
			float edge = step(abs(abs(p.x)-2.68),0.055)*step(2.2,abs(p.y-0.75));
			paint = mix(vec3(0.13,0.15,0.2)*(0.66+0.38*mottling+0.41*grain),vec3(0.86,0.83,0.72),max(edge,crossing*stripe)*smoothstep(0.1,0.36,grain));
		} else if (street && !estate && world.z > -1.32 && world.z < 2.82) {
			// Road paint shares the asphalt normal and the same film of water.
			vec2 p = world.xz + (grain-0.5)*0.038;
			float zebra = step(min(abs(p.x),min(abs(p.x+81.0),abs(p.x+69.0))),0.94)*step(abs(p.y-0.69),1.92)*step(abs(fract((p.y+1.02)/0.57+0.5)-0.5),0.26);
			float dash = step(1.5,abs(p.x))*step(abs(p.y-1.79),0.047)*step(fract((abs(p.x)+0.2)/2.1),0.42);
			paint = mix(vec3(0.13,0.15,0.2)*(0.66+0.38*mottling+0.41*grain),vec3(0.84,0.82,0.73),zebra*smoothstep(0.1,0.36,grain));
			paint = mix(paint,vec3(0.95,0.56,0.09),dash);
		} else if (paving > 0.0 && !(shrine && mountain)) {
			// Staggered cut stone, with chipped seams anchored to the slope.
			vec2 slab = world.xz*vec2(1.07,1.72) + (grain-0.5)*0.026;
			slab.x += mod(floor(slab.y),2.0)*0.5;
			if (mountain) slab.x += 0.32*hash(vec2(floor(slab.y),1.0));
			vec2 edge = min(fract(slab),1.0-fract(slab));
			float joint = smoothstep(0.0,0.058,min(edge.x,edge.y));
			vec3 stone = paint*vec3(0.76,0.81,0.91)*(0.80+0.22*hash(floor(slab))+0.16*mottling);
			if (mountain || estate) {
				vec2 bevel = smoothstep(vec2(0.0),vec2(0.10),edge);
				vec2 bevel_slope = (1.0-bevel)*sign(fract(slab)-0.5);
				NORMAL = normalize(NORMAL+mat3(VIEW_MATRIX)*vec3(bevel_slope.x,0.0,bevel_slope.y)*0.22*paving);
				stone *= 0.94+0.11*grain+0.1*joint;
			}
			paint = mix(paint,stone*mix(vec3(0.49,0.55,0.52),vec3(1.0),joint),paving);
		}
		if (canal) {
			float wave = noise_at(world.xz*vec2(2.0,17.0)+vec2(TIME*0.65,0.0));
			paint *= 0.66+wave*0.58;
			wet = 0.92;
			NORMAL = normalize(NORMAL+mat3(VIEW_MATRIX)*vec3(0.0,0.0,(wave-0.5)*0.45));
			sheen = vec3(0.42,0.72,0.76)*smoothstep(0.73,0.95,wave)*0.42;
		}
		if (raining) {
			float pool = smoothstep(0.42,0.57,noise_at(world.xz*0.72)*0.69+mottling*0.26+grain*0.05);
			wet = max(wet,(0.14+0.86*paving)*(0.26+0.74*pool));
			paint *= 0.79-0.25*wet;
			// Offset each impact in space and time. A complete ring fits in its cell.
			vec2 grid = world.xz*1.42;
			float seed = hash(floor(grid));
			float age = fract(TIME*(1.03+rain_rate*0.61)+seed*17.0);
			vec2 delta = fract(grid)-0.35-0.3*vec2(seed,fract(seed*31.0));
			float ring = (1.0-smoothstep(0.0,0.041,abs(length(delta)-age*0.33)))*(1.0-age);
			vec2 ripple = delta*ring*0.74 + (vec2(grain,mottling)-0.5)*0.068;
			NORMAL = normalize(NORMAL + mat3(VIEW_MATRIX)*vec3(ripple.x,0.0,ripple.y));
			float grazing = 1.0-clamp(dot(NORMAL,VIEW),0.0,1.0);
			sheen += vec3(0.26,0.48,0.82)*wet*(0.07+grazing*grazing*0.32+ring*0.47);
			if (tea && dusk > 0.0) {
				float flow = noise_at(world.xz*vec2(4.7,37.0)-vec2(0.0,TIME*1.42));
				vec2 offset = (vec2(flow,grain)-0.5)*vec2(0.42,0.23)+ripple*1.28;
				float film = (0.13+0.66*pool)*(0.26+1.07*flow+ring*0.48);
				sheen += tea_reflection(world.xz+offset,mat3(INV_VIEW_MATRIX)*VIEW)*film*dusk*(1.0-contact);
			} else if (street && dusk > 0.0) {
				vec2 axis = normalize(INV_VIEW_MATRIX[2].xz);
				vec2 flow = vec2(dot(world.xz,vec2(axis.y,-axis.x)),dot(world.xz,axis));
				float streak = noise_at(flow*vec2(5.0,48.0)+vec2(0.0,TIME*1.7));
				vec2 uv = vec2(SCREEN_UV.x,1.0-SCREEN_UV.y);
				uv += vec2(streak-0.5,grain-0.5)*vec2(0.021,0.085)*(1.0-0.7*pool)+ripple*0.083;
				vec3 mirror = texture(mirror_image,uv).rgb;
				float film = (0.24+0.65*wet)*(0.51+0.75*streak);
				sheen += mirror*film*dusk*(1.0-contact);
			}
		}
	}
	if (mountain && normal.y < 0.8) {
		// Broken bedding planes follow elevation around the entire cliff.
		float along = abs(normal.x)>abs(normal.z) ? world.z : world.x;
		vec2 rock = floor(vec2(along,world.y)*16.0)/16.0;
		float fold = noise_at(rock*0.62);
		float course = rock.y*2.6 + fold*0.68;
		if (autumn) course += rock.x*0.61 + fold*1.4 + (grain-0.5)*0.31;
		vec2 block = vec2(rock.x*0.82+hash(vec2(floor(course))),course);
		vec2 joint = min(fract(block),1.0-fract(block));
		float face = smoothstep(0.0,0.12,min(joint.x*2.0,joint.y));
		float moss = smoothstep(0.53,0.8,noise_at(rock*vec2(1.1,0.47))+0.2*normal.y);
		vec3 strata = mix(vec3(0.74,0.68,0.65),vec3(0.6,0.88,0.51),moss);
		if (autumn) {
			float ledge = smoothstep(0.67,0.94,fract(course))*face;
			vec3 shale = mix(vec3(0.58,0.71,0.89),vec3(1.19,0.98,0.77),fold);
			strata = mix(shale,vec3(0.61,0.89,0.38),moss);
			strata *= 0.89+0.31*ledge+0.29*grain;
		}
		paint *= mix(strata*(0.52+0.54*face+0.32*hash(floor(block))),vec3(1.0),smoothstep(0.59,0.8,normal.y));
	}
	if ((mountain && normal.y > 0.6 && UV.x < 0.45 && UV2.x < 0.4) || (!terrain && world.y < 0.0 && normal.y > 0.95)) {
		// Cluster sunlit meadow and cooler moss into stepped, pixel-sized washes.
		vec2 tile = floor(world.xz*12.0)/12.0;
		float field = noise_at(tile*0.46)*0.69 + noise_at(tile*2.2)*0.31;
		float tone = floor((field + grain*0.08)*7.0)/7.0;
		float turf = mountain ? 1.0-smoothstep(-0.55,0.4,UV2.x) : 1.0;
		paint *= mix(vec3(1.0),mix(vec3(0.68,0.84,0.98),vec3(1.31,1.17,0.91),tone),turf);
		if (autumn && mountain) {
			float seed = hash(tile);
			float leaves = smoothstep(0.84,0.96,seed)*smoothstep(0.38,0.63,field);
			vec3 litter = mix(vec3(0.38,0.069,0.012),vec3(0.77,0.39,0.055),grain);
			paint *= mix(vec3(1.0),mix(vec3(0.72,0.87,1.04),vec3(1.22,1.05,0.74),tone),turf);
			paint = mix(paint,litter,leaves*0.74*turf);
		} else if (mountain) {
			float leaves = step(0.92,hash(tile))*smoothstep(0.5,0.69,field);
			paint = mix(paint,vec3(0.68,0.34,0.073),leaves*0.5*turf);
		}
	}
	if (tea) {
		if (normal.y <= 0.6) paint *= vec3(0.56,0.63,0.71);
	} else if (UV.y < -5.5) {
		// Unfold the horizontal runs and vertical drops into one pixel grid.
		// A streak crossing a lip continues down the wall in the same column.
		float tick = floor(TIME*14.0);
		vec2 cell = floor(vec2(world.x,world.z-world.y)*12.0);
		float froth;
		if (UV.y < -7.5) {
			float bubbles = hash(cell-vec2(0.0,floor(tick*0.5)));
			froth = step(0.35,bubbles);
			paint = COLOR.rgb*mix(vec3(0.4,0.75,0.87),vec3(1.0),froth);
		} else {
			float lane = hash(vec2(cell.x,1.0));
			float flow = cell.y-floor(tick*(1.5+lane));
			float ribbon = hash(vec2(cell.x,floor(flow/7.0)));
			float fleck = hash(vec2(cell.x,flow));
			froth = step(0.84,ribbon*0.74+fleck*0.26);
			paint = COLOR.rgb*(0.72+0.36*lane+0.14*floor(ribbon*3.0));
			paint = mix(paint,vec3(0.67,0.96,1.0),0.69*froth+0.18*step(0.91,fleck));
		}
		sheen = vec3(0.43,0.86,1.0)*(0.045+0.24*froth)*(1.0-0.72*dusk);
		wet = 0.78;
	} else if (UV.y < -3.5) {
		vec2 stream = floor(world.xz*42.0)/42.0;
		stream.y -= TIME*(UV.y < -4.5 ? 0.78 : 0.065);
		float ripple = noise_at(stream*vec2(2.6,13.0)+vec2(TIME*0.18,0.0));
		float glint = smoothstep(0.76,0.94,ripple);
		float reflection = noise_at(world.xz*1.3+0.14*ripple);
		if (autumn) {
			// Broad shadows stay anchored to the banks; thin sky reflections travel downstream.
			float basin = noise_at(world.xz*0.38+reflection*0.18);
			float depth = smoothstep(0.25,0.79,basin*0.76+reflection*0.24);
			float sky = 1.0-clamp(dot(NORMAL,VIEW),0.0,1.0);
			vec3 pool = mix(vec3(0.28,0.47,0.73),vec3(0.98,1.29,1.16),depth);
			paint *= pool*(0.72+0.43*reflection+0.24*ripple);
			float crest = glint*(0.15+0.56*reflection);
			sheen = vec3(0.54,0.91,1.0)*(crest+sky*sky*(0.055+0.17*depth))*(1.0-0.79*dusk);
			vec3 slope = vec3(reflection-0.5,0.0,ripple-0.5);
			NORMAL = normalize(NORMAL+mat3(VIEW_MATRIX)*slope*(UV.y < -4.5 ? 0.33 : 0.15));
		} else {
			paint *= 0.56+0.64*reflection+0.25*ripple;
			sheen = vec3(0.52,0.87,0.93)*(glint*0.35+0.12*pow(1.0-max(dot(NORMAL,VIEW),0.0),3.0))*(1.0-0.7*dusk);
		}
		wet = 1.0;
	} else if (shrine && UV.y < -1.5 && UV.y > -2.5) {
		vec2 face = abs(normal.y)>0.65 ? world.xz : (abs(normal.x)>abs(normal.z) ? world.zy : world.xy);
		vec2 pixel = floor(face*32.0);
		paint *= mineral((pixel+0.5)/32.0,hash(pixel));
		if (raining) wet = 0.45;
	} else if (UV.y < -1.5) {
		vec2 face = abs(normal.x)>abs(normal.z) ? world.zy : world.xy;
		float seam = noise_at(face*vec2(3.5,21.0));
		paint *= 0.74+0.32*seam+0.21*grain;
		if (raining) wet = 0.45;
	} else if (!terrain) {
		// Run the grain along narrow posts and horizontal beams, not across them.
		vec2 face = board_coord;
		float timber = smoothstep(0.02,0.16,paint.r-paint.b)*step(paint.g,paint.r)*COLOR.a;
		float bend = noise_at(face*vec2(1.3,5.0));
		float fibre = noise_at(face*vec2(2.3,36.0)+bend*1.6);
		paint *= 1.0+timber*(fibre-0.5)*0.34;
		vec2 border = panel.zw-abs(panel.xy);
		float edge = min(border.x,border.y);
		float width = max(0.012,fwidth(edge));
		float lip = (1.0-smoothstep(0.0,width+0.012,edge))*0.012/width;
		float foot = (1.0-smoothstep(0.0,0.16,panel.w+panel.y))*(1.0-abs(normal.y));
		float solid = smoothstep(0.016,0.055,min(panel.z,panel.w))*COLOR.a;
		paint *= 1.0+solid*(0.24*lip-0.21*foot);
		if (raining && normal.y > 0.65) wet = 0.32;
	}
	// World-space impacts follow sloped paths, roofs, bridges and water at their own elevation.
	if (raining && normal.y > 0.6) {
		vec2 cell = world.xz*2.4;
		float phase = hash(floor(cell));
		vec2 offset = fract(cell)-0.32-vec2(phase,fract(phase*33.0))*0.36;
		float age = fract(TIME*(1.4+phase)+phase*71.0)/min(0.76,0.36*rain_rate);
		float radius = length(offset);
		float burst = 1.0-smoothstep(0.025,0.103,abs(radius-age*0.235));
		float bead = 1.0-smoothstep(0.03,0.13,radius);
		sheen += vec3(0.54,0.76,1.0)*max(0.0,1.0-age)*(burst*0.46+bead*0.68);
	} else if (snow_cover > 0.0 && normal.y > 0.52 && !(terrain && UV.y > 2.5 && !road_surface)) {
		float snow = smoothstep(0.38,0.83,noise_at(world.xz*1.7)*0.44+grain*0.14+normal.y*snow_cover*0.56);
		paint = mix(paint,vec3(0.83,0.91,1.0),snow*0.84*COLOR.a);
	}
	ALBEDO = paint * (0.94+0.12*grain) * (1.0-vec3(1.0,0.93,0.76)*contact);
	// Instance alpha marks paper lanterns and backlit panes, never transparency.
	EMISSION = COLOR.rgb * (1.0-COLOR.a) * (0.24+1.43*dusk) + sheen;
	ROUGHNESS = 1.0-0.88*wet;
	// Only the player can cut a sightline. Test horizontal depth as well as
	// view depth: a high wall behind the feet can be nearer than the head.
	if (PROJECTION_MATRIX[3][3] == 0.0 && actor_count>0 && world.y > feet[0].y+0.06) {
		float front = dot(world.xz-feet[0].xz, normalize(INV_VIEW_MATRIX[3].xz-feet[0].xz));
		if (front > 0.0 && -VERTEX.z < player_screen.z) {
			// Share coverage across depth layers so stacked walls fade as one opaque surface.
			float opacity = player_opacity(SCREEN_UV);
			float threshold = fract(52.9829189*fract(dot(floor(FRAGCOORD.xy),vec2(0.06711056,0.00583715))));
			if (opacity <= threshold) discard;
		}
	}
}

void light() {
	float diffuse = max(dot(NORMAL,LIGHT),0.0);
	if (LIGHT_IS_DIRECTIONAL) {
		// Only sunlight passes through the canopy. Keep the pattern anchored as the camera turns.
		vec2 drift = vec2(sin(TIME*0.58),cos(TIME*0.39))*0.07;
		if (shrine) {
			// Project through the canopy onto steps, walls and roots alike. Only
			// the small leaves sway; broad pools stay fixed on the ground.
			vec2 slope = autumn ? -sun_slope : vec2(0.37,-0.24);
			vec2 p = floor((world.xz+world.y*slope)*20.0)/20.0;
			float canopy = noise_at(p*(autumn ? 0.24 : 0.34));
			float leaves = noise_at(p*2.2+drift);
			float tips = noise_at(p*6.7+drift*2.0);
			float opening = canopy*0.55+leaves*0.3+tips*0.15;
			float sun = smoothstep(0.39,0.52,opening)*0.68+smoothstep(0.54,0.61,opening)*0.54;
			float contrast = dapple;
			if (autumn) {
				float gap = smoothstep(0.37,0.59,canopy*0.7+leaves*0.3);
				sun = 0.13+0.76*sun+0.92*gap;
				contrast *= 1.0-smoothstep(0.47,1.0,dusk);
			} else {
				sun += 0.31;
			}
			diffuse = (diffuse*0.93+0.07)*mix(0.94,sun,contrast);
		} else {
			float canopy = noise_at(world.xz*0.39+drift);
			float leaves = noise_at(world.xz*2.3+drift*2.0);
			float shade = smoothstep(0.48,0.76,canopy*0.73+leaves*0.27);
			float upward = max(0.0,(mat3(INV_VIEW_MATRIX)*NORMAL).y);
			diffuse = (diffuse*0.9+0.1)*mix(1.0,1.1-0.49*shade,dapple*(0.14+0.86*upward));
		}
	}
	DIFFUSE_LIGHT += ALBEDO * LIGHT_COLOR * (ATTENUATION*diffuse/PI);
	if (ROUGHNESS < 1.0 && diffuse > 0.0) {
		float highlight = max(dot(NORMAL,normalize(LIGHT+VIEW)),0.0);
		float shine = pow(highlight, mix(84.0,12.0,ROUGHNESS));
		if (!LIGHT_IS_DIRECTIONAL) {
			float across = normalize(LIGHT+VIEW).x;
			shine += 0.19*exp(-60.0*across*across)*pow(highlight,5.0);
		}
		SPECULAR_LIGHT += LIGHT_COLOR*ATTENUATION*(1.0-ROUGHNESS)*shine*(LIGHT_IS_DIRECTIONAL ? 0.42 : 0.72);
	}
}
