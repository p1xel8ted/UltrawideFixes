shader_type canvas_item;
uniform vec2 extent;

void fragment() {
	vec2 p = SCREEN_UV - vec2(0.5);
	vec2 overflow = max(abs(p) - extent, vec2(0.0));
	if (length(overflow) == 0.0) {
		discard;
	}
	vec2 distance_out = overflow / extent;
	vec2 inset = min(distance_out * 0.45, vec2(0.45));
	vec2 sample_uv = 0.5 + sign(p) * (min(abs(p), extent) - inset * extent);
	float fade = smoothstep(0.0, 0.35, length(distance_out));
	COLOR = vec4(textureLod(SCREEN_TEXTURE, sample_uv, 4.0 * fade).rgb * (1.0 - 0.55 * fade), 1.0);
}
