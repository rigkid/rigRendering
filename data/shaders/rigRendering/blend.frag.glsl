#include "common/blend_modes.glsl"

uniform sampler2D uOverlay;
uniform sampler2D uMask;
uniform int uHasMask;
uniform int uInvertMask;
uniform int uMaskFromAlpha;
uniform int uMode;
uniform float uOpacity;

float rigSampleMask(vec4 c) {
	return uMaskFromAlpha != 0 ? c.a : rigLuma(c.rgb);
}

void main() {
	vec4 dst = rigSample(uTex, vUv);
	vec4 src = rigSample(uOverlay, vUv);
	float m = 1.0;
	if (uHasMask != 0) {
		m = rigSampleMask(rigSample(uMask, vUv));
		if (uInvertMask != 0) {
			m = 1.0 - m;
		}
	}
	float sa = clamp(src.a * uOpacity * m, 0.0, 1.0);
	if (sa <= 0.0) {
		RIG_OUT_COLOR = dst;
		return;
	}
	vec3 br = rigBlendRgb(dst.rgb, src.rgb, uMode);
	float da = dst.a;
	float outA = sa + da * (1.0 - sa);
	vec3 outRgb = (br * sa + dst.rgb * da * (1.0 - sa)) / max(outA, 1e-5);
	RIG_OUT_COLOR = vec4(clamp(outRgb, 0.0, 1.0), clamp(outA, 0.0, 1.0));
}
