// Shared 18-mode SVG / CSS Compositing-1 blend math (matches rigkit::rendering::BlendCpu).
float rigLuma(vec3 c) {
	return dot(c, vec3(0.299, 0.587, 0.114));
}

float rigSoftLight(float d, float s) {
	if (s <= 0.5) {
		return d - (1.0 - 2.0 * s) * d * (1.0 - d);
	}
	float d2 = (d <= 0.25) ? ((16.0 * d - 12.0) * d + 4.0) * d : sqrt(d);
	return d + (2.0 * s - 1.0) * (d2 - d);
}

float rigLumHsl(vec3 c) {
	return 0.3 * c.r + 0.59 * c.g + 0.11 * c.b;
}

float rigSatHsl(vec3 c) {
	return max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
}

vec3 rigClipColor(vec3 c) {
	float l = rigLumHsl(c);
	float n = min(c.r, min(c.g, c.b));
	float x = max(c.r, max(c.g, c.b));
	if (n < 0.0) {
		float den = l - n;
		if (abs(den) > 1e-5) {
			c = l + (c - l) * l / den;
		}
	}
	if (x > 1.0) {
		float den = x - l;
		if (abs(den) > 1e-5) {
			c = l + (c - l) * (1.0 - l) / den;
		}
	}
	return c;
}

vec3 rigSetLum(vec3 c, float l) {
	return rigClipColor(c + (l - rigLumHsl(c)));
}

vec3 rigSetSat(vec3 c, float s) {
	float r = c.r;
	float g = c.g;
	float b = c.b;
	float mn = min(r, min(g, b));
	float mx = max(r, max(g, b));
	float md = r + g + b - mn - mx;
	if (mx > mn) {
		md = (md - mn) * s / (mx - mn);
		mx = s;
	} else {
		md = 0.0;
		mx = 0.0;
	}
	mn = 0.0;
	if (c.r >= c.g && c.r >= c.b) {
		r = mx;
		if (c.g >= c.b) { g = md; b = mn; } else { b = md; g = mn; }
	} else if (c.g >= c.r && c.g >= c.b) {
		g = mx;
		if (c.r >= c.b) { r = md; b = mn; } else { b = md; r = mn; }
	} else {
		b = mx;
		if (c.r >= c.g) { r = md; g = mn; } else { g = md; r = mn; }
	}
	return vec3(r, g, b);
}

vec3 rigBlendRgb(vec3 d, vec3 s, int mode) {
	if (mode == 1) return d * s;
	if (mode == 2) return vec3(1.0) - (vec3(1.0) - d) * (vec3(1.0) - s);
	if (mode == 3) return vec3(
		d.r < 0.5 ? 2.0 * d.r * s.r : 1.0 - 2.0 * (1.0 - d.r) * (1.0 - s.r),
		d.g < 0.5 ? 2.0 * d.g * s.g : 1.0 - 2.0 * (1.0 - d.g) * (1.0 - s.g),
		d.b < 0.5 ? 2.0 * d.b * s.b : 1.0 - 2.0 * (1.0 - d.b) * (1.0 - s.b));
	if (mode == 4) return min(d, s);
	if (mode == 5) return max(d, s);
	if (mode == 6) return clamp(d + s, 0.0, 1.0);
	if (mode == 7) return clamp(d - s, 0.0, 1.0);
	if (mode == 8) return abs(d - s);
	if (mode == 9) return d + s - 2.0 * d * s;
	if (mode == 10) return vec3(
		s.r < 0.5 ? 2.0 * d.r * s.r : 1.0 - 2.0 * (1.0 - d.r) * (1.0 - s.r),
		s.g < 0.5 ? 2.0 * d.g * s.g : 1.0 - 2.0 * (1.0 - d.g) * (1.0 - s.g),
		s.b < 0.5 ? 2.0 * d.b * s.b : 1.0 - 2.0 * (1.0 - d.b) * (1.0 - s.b));
	if (mode == 11) return vec3(rigSoftLight(d.r, s.r), rigSoftLight(d.g, s.g), rigSoftLight(d.b, s.b));
	if (mode == 12) return vec3(
		s.r >= 1.0 ? 1.0 : clamp(d.r / max(1.0 - s.r, 1e-5), 0.0, 1.0),
		s.g >= 1.0 ? 1.0 : clamp(d.g / max(1.0 - s.g, 1e-5), 0.0, 1.0),
		s.b >= 1.0 ? 1.0 : clamp(d.b / max(1.0 - s.b, 1e-5), 0.0, 1.0));
	if (mode == 13) return vec3(
		s.r <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.r) / max(s.r, 1e-5), 0.0, 1.0),
		s.g <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.g) / max(s.g, 1e-5), 0.0, 1.0),
		s.b <= 0.0 ? 0.0 : clamp(1.0 - (1.0 - d.b) / max(s.b, 1e-5), 0.0, 1.0));
	if (mode == 14) return rigSetLum(rigSetSat(s, rigSatHsl(d)), rigLumHsl(d));
	if (mode == 15) return rigSetLum(rigSetSat(d, rigSatHsl(s)), rigLumHsl(d));
	if (mode == 16) return rigSetLum(s, rigLumHsl(d));
	if (mode == 17) return rigSetLum(d, rigLumHsl(s));
	return s;
}
