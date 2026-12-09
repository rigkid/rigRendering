// Portable single-source LEDshow shader using the shared ISF/LEDshow uniform contract.
uniform float TIME;
uniform vec2 RENDERSIZE;
uniform float uBeat;
uniform float uBpm;

void main() {
	vec2 uv = gl_FragCoord.xy / max(RENDERSIZE, vec2(1.0));
	float beatPulse = 0.5 + 0.5 * cos(uBeat * 6.2831853);
	float wave = 0.5 + 0.5 * sin(uv.x * 6.2831853 + TIME * (uBpm / 60.0));
	RIG_OUT_COLOR = vec4(uv.x, wave * beatPulse, 1.0 - uv.x, 1.0);
}
