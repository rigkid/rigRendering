#include "BlendCpu.h"

#include <algorithm>
#include <cmath>

namespace rigkit {
namespace rendering {
namespace {

float sat(float v) {
	return std::clamp(v, 0.f, 1.f);
}

float softLightChannel(float d, float s) {
	if (s <= 0.5f) {
		return d - (1.f - 2.f * s) * d * (1.f - d);
	}
	const float d2 = d <= 0.25f ? ((16.f * d - 12.f) * d + 4.f) * d : std::sqrt(d);
	return d + (2.f * s - 1.f) * (d2 - d);
}

float lum(float r, float g, float b) {
	return 0.3f * r + 0.59f * g + 0.11f * b;
}

float satRgb(float r, float g, float b) {
	return std::max(r, std::max(g, b)) - std::min(r, std::min(g, b));
}

void clipColor(float& r, float& g, float& b) {
	const float l = lum(r, g, b);
	const float n = std::min(r, std::min(g, b));
	const float x = std::max(r, std::max(g, b));
	if (n < 0.f) {
		const float denom = l - n;
		if (std::abs(denom) > 1e-6f) {
			r = l + ((r - l) * l) / denom;
			g = l + ((g - l) * l) / denom;
			b = l + ((b - l) * l) / denom;
		}
	}
	if (x > 1.f) {
		const float denom = x - l;
		if (std::abs(denom) > 1e-6f) {
			r = l + ((r - l) * (1.f - l)) / denom;
			g = l + ((g - l) * (1.f - l)) / denom;
			b = l + ((b - l) * (1.f - l)) / denom;
		}
	}
}

void setLum(float& r, float& g, float& b, float l) {
	const float d = l - lum(r, g, b);
	r += d;
	g += d;
	b += d;
	clipColor(r, g, b);
}

void setSat(float& r, float& g, float& b, float s) {
	float* c[3] = {&r, &g, &b};
	if (*c[0] > *c[1]) {
		std::swap(c[0], c[1]);
	}
	if (*c[0] > *c[2]) {
		std::swap(c[0], c[2]);
	}
	if (*c[1] > *c[2]) {
		std::swap(c[1], c[2]);
	}
	if (*c[2] > *c[0]) {
		*c[1] = ((*c[1] - *c[0]) * s) / (*c[2] - *c[0]);
		*c[2] = s;
	} else {
		*c[1] = 0.f;
		*c[2] = 0.f;
	}
	*c[0] = 0.f;
}

void blendRgb(float dr, float dg, float db, float sr, float sg, float sb,
			  rigkit::ecs::BlendMode mode, float& br, float& bg, float& bb) {
	using rigkit::ecs::BlendMode;
	switch (mode) {
	case BlendMode::Multiply:
		br = dr * sr;
		bg = dg * sg;
		bb = db * sb;
		break;
	case BlendMode::Screen:
		br = 1.f - (1.f - dr) * (1.f - sr);
		bg = 1.f - (1.f - dg) * (1.f - sg);
		bb = 1.f - (1.f - db) * (1.f - sb);
		break;
	case BlendMode::Overlay:
		br = dr < 0.5f ? 2.f * dr * sr : 1.f - 2.f * (1.f - dr) * (1.f - sr);
		bg = dg < 0.5f ? 2.f * dg * sg : 1.f - 2.f * (1.f - dg) * (1.f - sg);
		bb = db < 0.5f ? 2.f * db * sb : 1.f - 2.f * (1.f - db) * (1.f - sb);
		break;
	case BlendMode::Darken:
		br = std::min(dr, sr);
		bg = std::min(dg, sg);
		bb = std::min(db, sb);
		break;
	case BlendMode::Lighten:
		br = std::max(dr, sr);
		bg = std::max(dg, sg);
		bb = std::max(db, sb);
		break;
	case BlendMode::Add:
		br = sat(dr + sr);
		bg = sat(dg + sg);
		bb = sat(db + sb);
		break;
	case BlendMode::Subtract:
		br = sat(dr - sr);
		bg = sat(dg - sg);
		bb = sat(db - sb);
		break;
	case BlendMode::Difference:
		br = std::abs(dr - sr);
		bg = std::abs(dg - sg);
		bb = std::abs(db - sb);
		break;
	case BlendMode::Exclusion:
		br = dr + sr - 2.f * dr * sr;
		bg = dg + sg - 2.f * dg * sg;
		bb = db + sb - 2.f * db * sb;
		break;
	case BlendMode::HardLight:
		br = sr < 0.5f ? 2.f * dr * sr : 1.f - 2.f * (1.f - dr) * (1.f - sr);
		bg = sg < 0.5f ? 2.f * dg * sg : 1.f - 2.f * (1.f - dg) * (1.f - sg);
		bb = sb < 0.5f ? 2.f * db * sb : 1.f - 2.f * (1.f - db) * (1.f - sb);
		break;
	case BlendMode::SoftLight:
		br = softLightChannel(dr, sr);
		bg = softLightChannel(dg, sg);
		bb = softLightChannel(db, sb);
		break;
	case BlendMode::ColorDodge:
		br = sr >= 1.f ? 1.f : sat(dr / (1.f - sr));
		bg = sg >= 1.f ? 1.f : sat(dg / (1.f - sg));
		bb = sb >= 1.f ? 1.f : sat(db / (1.f - sb));
		break;
	case BlendMode::ColorBurn:
		br = sr <= 0.f ? 0.f : sat(1.f - (1.f - dr) / sr);
		bg = sg <= 0.f ? 0.f : sat(1.f - (1.f - dg) / sg);
		bb = sb <= 0.f ? 0.f : sat(1.f - (1.f - db) / sb);
		break;
	case BlendMode::Hue: {
		br = sr;
		bg = sg;
		bb = sb;
		setSat(br, bg, bb, satRgb(dr, dg, db));
		setLum(br, bg, bb, lum(dr, dg, db));
		break;
	}
	case BlendMode::Saturation: {
		br = dr;
		bg = dg;
		bb = db;
		setSat(br, bg, bb, satRgb(sr, sg, sb));
		setLum(br, bg, bb, lum(dr, dg, db));
		break;
	}
	case BlendMode::Color: {
		br = sr;
		bg = sg;
		bb = sb;
		setLum(br, bg, bb, lum(dr, dg, db));
		break;
	}
	case BlendMode::Luminosity: {
		br = dr;
		bg = dg;
		bb = db;
		setLum(br, bg, bb, lum(sr, sg, sb));
		break;
	}
	case BlendMode::Normal:
	default:
		br = sr;
		bg = sg;
		bb = sb;
		break;
	}
}

} // namespace

float sampleMaskLumaOrAlpha(const uint8_t* rgba, int w, int h, int x, int y, bool fromAlpha) {
	x = std::clamp(x, 0, w - 1);
	y = std::clamp(y, 0, h - 1);
	const uint8_t* p = rgba + static_cast<size_t>((y * w + x) * 4);
	if (fromAlpha) {
		return p[3] / 255.f;
	}
	return (0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]) / 255.f;
}

void blendPixel(uint8_t* dst, const uint8_t* src, rigkit::ecs::BlendMode mode, float opacity) {
	const float sa = (src[3] / 255.f) * opacity;
	if (sa <= 0.f) {
		return;
	}
	const float da = dst[3] / 255.f;
	float sr = src[0] / 255.f, sg = src[1] / 255.f, sb = src[2] / 255.f;
	float dr = dst[0] / 255.f, dg = dst[1] / 255.f, db = dst[2] / 255.f;
	float br = 0.f, bg = 0.f, bb = 0.f;
	blendRgb(dr, dg, db, sr, sg, sb, mode, br, bg, bb);

	const float outA = sa + da * (1.f - sa);
	if (outA <= 1e-6f) {
		dst[0] = dst[1] = dst[2] = dst[3] = 0;
		return;
	}
	dr = (br * sa + dr * da * (1.f - sa)) / outA;
	dg = (bg * sa + dg * da * (1.f - sa)) / outA;
	db = (bb * sa + db * da * (1.f - sa)) / outA;
	dst[0] = static_cast<uint8_t>(sat(dr) * 255.f + 0.5f);
	dst[1] = static_cast<uint8_t>(sat(dg) * 255.f + 0.5f);
	dst[2] = static_cast<uint8_t>(sat(db) * 255.f + 0.5f);
	dst[3] = static_cast<uint8_t>(sat(outA) * 255.f + 0.5f);
}

void blendLayerCpu(std::vector<uint8_t>& dst, int w, int h, const uint8_t* src, int srcW, int srcH,
				   rigkit::ecs::BlendMode mode, float opacity, const uint8_t* mask, int maskW,
				   int maskH, bool invertMask, bool maskIsAlpha, const uint8_t* clip, int clipW,
				   int clipH) {
	if (!src || w <= 0 || h <= 0 || srcW <= 0 || srcH <= 0) {
		return;
	}
	opacity = sat(opacity);
	const bool useMask = mask && maskW > 0 && maskH > 0;
	const bool useClip = clip && clipW > 0 && clipH > 0;
	for (int y = 0; y < h; ++y) {
		const int sy = std::clamp(y * srcH / h, 0, srcH - 1);
		for (int x = 0; x < w; ++x) {
			const int sx = std::clamp(x * srcW / w, 0, srcW - 1);
			const uint8_t* s = src + static_cast<size_t>((sy * srcW + sx) * 4);
			float op = opacity;
			if (useMask) {
				const int mx = std::clamp(x * maskW / w, 0, maskW - 1);
				const int my = std::clamp(y * maskH / h, 0, maskH - 1);
				float m = sampleMaskLumaOrAlpha(mask, maskW, maskH, mx, my, maskIsAlpha);
				if (invertMask) {
					m = 1.f - m;
				}
				op *= m;
			}
			if (useClip) {
				const int cx = std::clamp(x * clipW / w, 0, clipW - 1);
				const int cy = std::clamp(y * clipH / h, 0, clipH - 1);
				op *= sampleMaskLumaOrAlpha(clip, clipW, clipH, cx, cy, true);
			}
			blendPixel(dst.data() + static_cast<size_t>((y * w + x) * 4), s, mode, op);
		}
	}
}

} // namespace rendering
} // namespace rigkit
