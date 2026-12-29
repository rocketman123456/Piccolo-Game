uniform vec4 player_screen;
uniform vec2 logical_view = vec2(1280.0,720.0);

// Keep the silhouette clear, then feather outward in projected character units.
float player_opacity(vec2 uv) {
	if (player_screen.w <= 0.0) return 1.0;
	vec2 d = (uv*logical_view-player_screen.xy)/player_screen.w;
	float radius = length(d*vec2(1.0,0.64));
	return smoothstep(0.75,1.35,radius);
}
