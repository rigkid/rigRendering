#include "SurfacePingPong.h"

#include "ShaderLibrary.h"

namespace rigkit {
namespace rendering {
namespace {

ShaderSource loadBlitSource() {
	if (ShaderLibrary* lib = shaderLibrary()) {
		return lib->loadPass("rigRendering/blit");
	}
	ShaderLibrary local;
	return local.loadPass("rigRendering/blit");
}

} // namespace

SurfacePingPong::~SurfacePingPong() {
	destroy();
}

void SurfacePingPong::destroy() {
	if (!m_backend) {
		m_ready = false;
		m_w = m_h = 0;
		m_target[0] = m_target[1] = {};
		m_spare[0] = m_spare[1] = {};
		m_spareW = m_spareH = 0;
		m_src = 0;
		return;
	}
	m_backend->destroyTarget(m_target[0]);
	m_backend->destroyTarget(m_target[1]);
	m_backend->destroyTarget(m_spare[0]);
	m_backend->destroyTarget(m_spare[1]);
	m_ready = false;
	m_w = m_h = 0;
	m_spareW = m_spareH = 0;
	m_src = 0;
}

bool SurfacePingPong::createTargets(int w, int h, PixelFormat fmt, TexFilter filter) {
	if (!m_backend || w <= 0 || h <= 0) {
		return false;
	}
	if (m_ready && m_w == w && m_h == h && m_fmt == fmt && m_filter == filter) {
		return true;
	}
	// Spare pool: swap previous size aside instead of reallocating every resize.
	if (m_ready && m_spareW == w && m_spareH == h && m_spareFmt == fmt && m_spareFilter == filter &&
		m_spare[0] && m_spare[1]) {
		TargetHandle cur0 = m_target[0];
		TargetHandle cur1 = m_target[1];
		const int curW = m_w;
		const int curH = m_h;
		const PixelFormat curFmt = m_fmt;
		const TexFilter curFilter = m_filter;
		m_target[0] = m_spare[0];
		m_target[1] = m_spare[1];
		m_spare[0] = cur0;
		m_spare[1] = cur1;
		m_spareW = curW;
		m_spareH = curH;
		m_spareFmt = curFmt;
		m_spareFilter = curFilter;
		m_w = w;
		m_h = h;
		m_fmt = fmt;
		m_filter = filter;
		m_src = 0;
		return true;
	}
	if (m_ready) {
		m_backend->destroyTarget(m_spare[0]);
		m_backend->destroyTarget(m_spare[1]);
		m_spare[0] = m_target[0];
		m_spare[1] = m_target[1];
		m_spareW = m_w;
		m_spareH = m_h;
		m_spareFmt = m_fmt;
		m_spareFilter = m_filter;
		m_target[0] = m_target[1] = {};
	}
	m_target[0] = m_backend->createTarget(w, h, fmt, filter);
	m_target[1] = m_backend->createTarget(w, h, fmt, filter);
	if (!m_target[0] || !m_target[1]) {
		m_backend->destroyTarget(m_target[0]);
		m_backend->destroyTarget(m_target[1]);
		m_ready = false;
		return false;
	}
	m_w = w;
	m_h = h;
	m_fmt = fmt;
	m_filter = filter;
	m_src = 0;
	m_ready = true;
	return true;
}

bool SurfacePingPong::ensure(int w, int h, PixelFormat fmt, TexFilter filter) {
	if (!m_backend) {
		m_backend = gpuBackend();
	}
	if (!m_backend || !m_backend->ready()) {
		return false;
	}
	return createTargets(w, h, fmt, filter);
}

bool SurfacePingPong::blitIntoSource(TextureHandle src) {
	if (!m_backend || !m_ready || !src) {
		return false;
	}
	PassDesc pass;
	pass.shader = loadBlitSource();
	if (pass.shader.fragEs100.empty() && pass.shader.fragGl330.empty()) {
		return false;
	}
	pass.shader.name = "surface.blit";
	pass.src = src;
	return m_backend->runPass(m_target[m_src], pass);
}

bool SurfacePingPong::uploadRgba(const uint8_t* rgba, int w, int h) {
	return upload(rgba, w, h, PixelFormat::Rgba8);
}

bool SurfacePingPong::upload(const void* data, int w, int h, PixelFormat fmt) {
	const TexFilter filter = (fmt == PixelFormat::Rgba32f || fmt == PixelFormat::Rgba16f)
								 ? TexFilter::Nearest
								 : m_filter;
	if (!ensure(w, h, fmt, filter) || !data) {
		return false;
	}
	TextureHandle stage = m_backend->createTexture(w, h, fmt, filter);
	if (!stage) {
		return false;
	}
	if (!m_backend->uploadTexture(stage, data, w, h, fmt, filter)) {
		m_backend->destroyTexture(stage);
		return false;
	}
	const bool ok = blitIntoSource(stage);
	m_backend->destroyTexture(stage);
	return ok;
}

TextureHandle SurfacePingPong::currentTexture() const {
	if (!m_ready || !m_backend) {
		return {};
	}
	return m_backend->targetColor(m_target[m_src]);
}

TextureHandle SurfacePingPong::destTexture() const {
	if (!m_ready || !m_backend) {
		return {};
	}
	return m_backend->targetColor(m_target[1 - m_src]);
}

void SurfacePingPong::commitDrawnDest() {
	if (m_ready) {
		m_src = 1 - m_src;
	}
}

unsigned SurfacePingPong::nativeCurrentTexture() const {
	if (!m_backend) {
		return 0;
	}
	return m_backend->nativeTextureId(currentTexture());
}

bool SurfacePingPong::runPass(const ShaderSource& shader, const ParamBuf& params) {
	if (!m_ready || !m_backend) {
		return false;
	}
	PassDesc pass;
	pass.shader = shader;
	pass.params = params;
	pass.src = currentTexture();
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runPass(dest, pass)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runPass2(const ShaderSource& shader, TextureHandle overlay,
							   const ParamBuf& params) {
	if (!m_ready || !m_backend) {
		return false;
	}
	PassDesc pass;
	pass.shader = shader;
	pass.params = params;
	pass.src = currentTexture();
	pass.overlay = overlay;
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runPass(dest, pass)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runPass3(const ShaderSource& shader, TextureHandle overlay,
							   TextureHandle mask, const ParamBuf& params) {
	if (!m_ready || !m_backend) {
		return false;
	}
	PassDesc pass;
	pass.shader = shader;
	pass.params = params;
	pass.src = currentTexture();
	pass.overlay = overlay;
	pass.mask = mask;
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runPass(dest, pass)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runSizedPass(int dstW, int dstH, const ShaderSource& shader,
								   const ParamBuf& params) {
	if (!m_backend || !m_ready) {
		return false;
	}
	TextureHandle snap{};
	int sw = 0, sh = 0;
	if (!snapshotCurrent(snap, sw, sh) || !snap) {
		return false;
	}
	if (!ensure(dstW, dstH)) {
		m_backend->destroyTexture(snap);
		return false;
	}
	PassDesc pass;
	pass.shader = shader;
	pass.params = params;
	pass.src = snap;
	const bool ok = m_backend->runPass(m_target[m_src], pass);
	m_backend->destroyTexture(snap);
	return ok;
}

bool SurfacePingPong::runProceduralPass(int dstW, int dstH, const ShaderSource& shader,
										const ParamBuf& params) {
	if (!ensure(dstW, dstH) || !m_backend) {
		return false;
	}
	PassDesc pass;
	pass.shader = shader;
	pass.params = params;
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runPass(dest, pass)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runGeometryPass(const GeometryPassDesc& pass) {
	if (!m_ready || !m_backend) {
		return false;
	}
	GeometryPassDesc local = pass;
	if (!local.sampleTex) {
		local.sampleTex = currentTexture();
	}
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runGeometryPass(dest, local)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runExternalPass(int dstW, int dstH, const float clearRgba[4],
									  const std::function<bool()>& draw) {
	if (!ensure(dstW, dstH) || !m_backend) {
		return false;
	}
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runExternalPass(dest, clearRgba, draw)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::runLegacyPass(const ShaderSource& shader,
									const std::function<void(unsigned program)>& setUniforms,
									TextureHandle overlay, TextureHandle mask) {
	if (!m_ready || !m_backend) {
		return false;
	}
	const TargetHandle dest = m_target[1 - m_src];
	if (!m_backend->runLegacyPass(dest, shader, currentTexture(), overlay, mask, setUniforms)) {
		return false;
	}
	m_src = 1 - m_src;
	return true;
}

bool SurfacePingPong::downloadRgba(std::vector<uint8_t>& out) const {
	if (!m_ready || !m_backend) {
		return false;
	}
	return m_backend->downloadTarget(m_target[m_src], out);
}

bool SurfacePingPong::snapshotCurrent(TextureHandle& tex, int& outW, int& outH) {
	if (!m_ready || !m_backend) {
		return false;
	}
	outW = m_w;
	outH = m_h;
	if (!tex) {
		tex = m_backend->createTexture(m_w, m_h, PixelFormat::Rgba8, TexFilter::Linear);
	}
	if (!tex) {
		return false;
	}
	std::vector<uint8_t> rgba;
	if (!downloadRgba(rgba)) {
		return false;
	}
	return m_backend->uploadTexture(tex, rgba.data(), m_w, m_h, PixelFormat::Rgba8,
									TexFilter::Linear);
}

bool SurfacePingPong::setResidentFromTexture(TextureHandle tex, int w, int h) {
	if (!tex || !ensure(w, h)) {
		return false;
	}
	return blitIntoSource(tex);
}

bool SurfacePingPong::resizeResident(int dstW, int dstH) {
	if (!m_ready || !m_backend) {
		return false;
	}
	TextureHandle snap{};
	int sw = 0, sh = 0;
	if (!snapshotCurrent(snap, sw, sh)) {
		return false;
	}
	if (!ensure(dstW, dstH)) {
		m_backend->destroyTexture(snap);
		return false;
	}
	const bool ok = blitIntoSource(snap);
	m_backend->destroyTexture(snap);
	return ok;
}

} // namespace rendering
} // namespace rigkit
