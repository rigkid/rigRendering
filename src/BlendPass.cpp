#include "BlendPass.h"

namespace rig {
namespace rendering {
namespace {

#define PP_FRAG_ES_BEGIN                                                                           \
	"#version 100\nprecision mediump float;\nvarying vec2 vUv;\nuniform sampler2D uTex;\n"
#define PP_FRAG_GL_BEGIN                                                                           \
	"#version 330 core\nin vec2 vUv;\nuniform sampler2D uTex;\nout vec4 FragColor;\n"

#define BLEND_COMMON                                                                               \
	"uniform sampler2D uOverlay;\nuniform sampler2D uMask;\nuniform int uHasMask;\nuniform int "   \
	"uInvertMask;\nuniform int uMaskFromAlpha;\nuniform int uMode;\nuniform float uOpacity;\n"     \
	"float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }\n"                           \
	"float sampleMask(vec4 c) { return uMaskFromAlpha != 0 ? c.a : luma(c.rgb); }\n"               \
	"float softLight(float d, float s) {\n"                                                        \
	"  if (s <= 0.5) return d - (1.0 - 2.0 * s) * d * (1.0 - d);\n"                                \
	"  float d2 = (d <= 0.25) ? ((16.0 * d - 12.0) * d + 4.0) * d : sqrt(d);\n"                    \
	"  return d + (2.0 * s - 1.0) * (d2 - d);\n}\n"                                                \
	"float lumHsl(vec3 c) { return 0.3 * c.r + 0.59 * c.g + 0.11 * c.b; }\n"                       \
	"float satHsl(vec3 c) { return max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b)); }\n"         \
	"vec3 clipColor(vec3 c) {\n"                                                                   \
	"  float l = lumHsl(c);\n"                                                                     \
	"  float n = min(c.r, min(c.g, c.b));\n"                                                       \
	"  float x = max(c.r, max(c.g, c.b));\n"                                                       \
	"  if (n < 0.0) { float den = l - n; if (abs(den) > 1e-5) c = l + (c - l) * l / den; }\n"      \
	"  if (x > 1.0) { float den = x - l; if (abs(den) > 1e-5) c = l + (c - l) * (1.0 - l) / den; " \
	"}\n"                                                                                          \
	"  return c;\n}\n"                                                                             \
	"vec3 setLum(vec3 c, float l) { return clipColor(c + (l - lumHsl(c))); }\n"                    \
	"vec3 setSat(vec3 c, float s) {\n"                                                             \
	"  float r = c.r, g = c.g, b = c.b;\n"                                                         \
	"  float mn = min(r, min(g, b));\n"                                                            \
	"  float mx = max(r, max(g, b));\n"                                                            \
	"  float md = r + g + b - mn - mx;\n"                                                          \
	"  if (mx > mn) { md = (md - mn) * s / (mx - mn); mx = s; } else { md = 0.0; mx = 0.0; }\n"    \
	"  mn = 0.0;\n"                                                                                \
	"  if (c.r >= c.g && c.r >= c.b) { r = mx; if (c.g >= c.b) { g = md; b = mn; } else { b = "    \
	"md; g = mn; } }\n"                                                                            \
	"  else if (c.g >= c.r && c.g >= c.b) { g = mx; if (c.r >= c.b) { r = md; b = mn; } else { b " \
	"= md; r = mn; } }\n"                                                                          \
	"  else { b = mx; if (c.r >= c.g) { r = md; g = mn; } else { g = md; r = mn; } }\n"            \
	"  return vec3(r, g, b);\n}\n"                                                                 \
	"vec3 blendRgb(vec3 d, vec3 s, int mode) {\n"                                                  \
	"  if (mode == 1) return d * s;\n"                                                             \
	"  if (mode == 2) return vec3(1.0) - (vec3(1.0) - d) * (vec3(1.0) - s);\n"                     \
	"  if (mode == 3) return vec3(\n"                                                              \
	"    d.r < 0.5 ? 2.0 * d.r * s.r : 1.0 - 2.0 * (1.0 - d.r) * (1.0 - s.r),\n"                   \
	"    d.g < 0.5 ? 2.0 * d.g * s.g : 1.0 - 2.0 * (1.0 - d.g) * (1.0 - s.g),\n"                   \
	"    d.b < 0.5 ? 2.0 * d.b * s.b : 1.0 - 2.0 * (1.0 - d.b) * (1.0 - s.b));\n"                  \
	"  if (mode == 4) return min(d, s);\n"                                                         \
	"  if (mode == 5) return max(d, s);\n"                                                         \
	"  if (mode == 6) return clamp(d + s, 0.0, 1.0);\n"                                            \
	"  if (mode == 7) return clamp(d - s, 0.0, 1.0);\n"                                            \
	"  if (mode == 8) return abs(d - s);\n"                                                        \
	"  if (mode == 9) return d + s - 2.0 * d * s;\n"                                               \
	"  if (mode == 10) return vec3(\n"                                                             \
	"    s.r < 0.5 ? 2.0 * d.r * s.r : 1.0 - 2.0 * (1.0 - d.r) * (1.0 - s.r),\n"                   \
	"    s.g < 0.5 ? 2.0 * d.g * s.g : 1.0 - 2.0 * (1.0 - d.g) * (1.0 - s.g),\n"                   \
	"    s.b < 0.5 ? 2.0 * d.b * s.b : 1.0 - 2.0 * (1.0 - d.b) * (1.0 - s.b));\n"                  \
	"  if (mode == 11) return vec3(softLight(d.r, s.r), softLight(d.g, s.g), softLight(d.b, "      \
	"s.b));\n"                                                                                     \
	"  if (mode == 12) return vec3(\n"                                                             \
	"    s.r >= 1.0 ? 1.0 : clamp(d.r / max(1.0 - s.r, 1e-5), 0.0, 1.0),\n"                        \
	"    s.g >= 1.0 ? 1.0 : clamp(d.g / max(1.0 - s.g, 1e-5), 0.0, 1.0),\n"                        \
	"    s.b >= 1.0 ? 1.0 : clamp(d.b / max(1.0 - s.b, 1e-5), 0.0, 1.0));\n"                       \
	"  if (mode == 13) return vec3(\n"                                                             \
	"    s.r <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.r) / max(s.r, 1e-5), 0.0, 1.0),\n"                \
	"    s.g <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.g) / max(s.g, 1e-5), 0.0, 1.0),\n"                \
	"    s.b <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.b) / max(s.b, 1e-5), 0.0, 1.0));\n"               \
	"  if (mode == 14) return setLum(setSat(s, satHsl(d)), lumHsl(d));\n"                          \
	"  if (mode == 15) return setLum(setSat(d, satHsl(s)), lumHsl(d));\n"                          \
	"  if (mode == 16) return setLum(s, lumHsl(d));\n"                                             \
	"  if (mode == 17) return setLum(d, lumHsl(s));\n"                                             \
	"  return s;\n}\n"

const char* kBlendEs = PP_FRAG_ES_BEGIN BLEND_COMMON R"(
void main() {
	vec4 dst = texture2D(uTex, vUv);
	vec4 src = texture2D(uOverlay, vUv);
	float m = 1.0;
	if (uHasMask != 0) {
		m = sampleMask(texture2D(uMask, vUv));
		if (uInvertMask != 0) m = 1.0 - m;
	}
	float sa = clamp(src.a * uOpacity * m, 0.0, 1.0);
	if (sa <= 0.0) { gl_FragColor = dst; return; }
	vec3 br = blendRgb(dst.rgb, src.rgb, uMode);
	float da = dst.a;
	float outA = sa + da * (1.0 - sa);
	vec3 outRgb = (br * sa + dst.rgb * da * (1.0 - sa)) / max(outA, 1e-5);
	gl_FragColor = vec4(clamp(outRgb, 0.0, 1.0), clamp(outA, 0.0, 1.0));
}
)";

const char* kBlendGl = PP_FRAG_GL_BEGIN BLEND_COMMON R"(
void main() {
	vec4 dst = texture(uTex, vUv);
	vec4 src = texture(uOverlay, vUv);
	float m = 1.0;
	if (uHasMask != 0) {
		m = sampleMask(texture(uMask, vUv));
		if (uInvertMask != 0) m = 1.0 - m;
	}
	float sa = clamp(src.a * uOpacity * m, 0.0, 1.0);
	if (sa <= 0.0) { FragColor = dst; return; }
	vec3 br = blendRgb(dst.rgb, src.rgb, uMode);
	float da = dst.a;
	float outA = sa + da * (1.0 - sa);
	vec3 outRgb = (br * sa + dst.rgb * da * (1.0 - sa)) / max(outA, 1e-5);
	FragColor = vec4(clamp(outRgb, 0.0, 1.0), clamp(outA, 0.0, 1.0));
}
)";

} // namespace

const char* blendFragEs100() {
	return kBlendEs;
}

const char* blendFragGl330() {
	return kBlendGl;
}

bool blendCurrentOver(SurfacePingPong& gpu, TextureHandle overlay, rigkit::ecs::BlendMode mode,
					  float opacity, TextureHandle mask, bool invertMask, bool maskFromAlpha) {
	if (!gpu.valid() || !overlay) {
		return false;
	}
	ShaderSource shader;
	shader.name = "rigRendering.blend";
	shader.fragEs100 = blendFragEs100();
	shader.fragGl330 = blendFragGl330();
	ParamBuf params;
	params.setInt("uMode", static_cast<int>(mode));
	params.setFloat("uOpacity", opacity);
	params.setInt("uHasMask", mask.valid() ? 1 : 0);
	params.setInt("uInvertMask", invertMask ? 1 : 0);
	params.setInt("uMaskFromAlpha", maskFromAlpha ? 1 : 0);
	return gpu.runPass3(shader, overlay, mask, params);
}

} // namespace rendering
} // namespace rig
