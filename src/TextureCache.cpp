#include "TextureCache.h"

namespace rigkit {
namespace rendering {

TextureCache::~TextureCache() {
	clear();
}

void TextureCache::clear() {
	if (m_backend) {
		for (auto& kv : m_overlay) {
			m_backend->destroyTexture(kv.second.tex);
		}
		for (auto& kv : m_mask) {
			m_backend->destroyTexture(kv.second.tex);
		}
	}
	m_overlay.clear();
	m_mask.clear();
}

void TextureCache::invalidate(uint32_t entityId) {
	if (m_backend) {
		auto o = m_overlay.find(entityId);
		if (o != m_overlay.end()) {
			m_backend->destroyTexture(o->second.tex);
			m_overlay.erase(o);
		}
		auto m = m_mask.find(entityId);
		if (m != m_mask.end()) {
			m_backend->destroyTexture(m->second.tex);
			m_mask.erase(m);
		}
	} else {
		m_overlay.erase(entityId);
		m_mask.erase(entityId);
	}
}

TextureHandle TextureCache::getOrUpload(std::unordered_map<uint32_t, Entry>& map, uint32_t entityId,
										int version, const uint8_t* rgba, int w, int h) {
	if (!m_backend) {
		m_backend = gpuBackend();
	}
	if (!m_backend || !rgba || w <= 0 || h <= 0) {
		return {};
	}
	auto it = map.find(entityId);
	if (it != map.end() && it->second.version == version && it->second.tex && it->second.w == w &&
		it->second.h == h) {
		return it->second.tex;
	}
	Entry e;
	if (it != map.end()) {
		e = it->second;
	}
	if (!e.tex || e.w != w || e.h != h) {
		if (e.tex) {
			m_backend->destroyTexture(e.tex);
		}
		e.tex = m_backend->createTexture(w, h, PixelFormat::Rgba8, m_filter);
		e.w = w;
		e.h = h;
	}
	if (!e.tex || !m_backend->uploadTexture(e.tex, rgba, w, h, PixelFormat::Rgba8, m_filter)) {
		return {};
	}
	e.version = version;
	map[entityId] = e;
	return e.tex;
}

TextureHandle TextureCache::overlay(uint32_t entityId, int version, const uint8_t* rgba, int w,
									int h) {
	return getOrUpload(m_overlay, entityId, version, rgba, w, h);
}

TextureHandle TextureCache::mask(uint32_t entityId, int version, const uint8_t* rgba, int w,
								 int h) {
	return getOrUpload(m_mask, entityId, version, rgba, w, h);
}

TextureHandle TextureCache::overlayTexture(uint32_t entityId) const {
	auto it = m_overlay.find(entityId);
	if (it == m_overlay.end()) {
		return {};
	}
	return it->second.tex;
}

bool TextureCache::uploadOverlayRect(uint32_t entityId, int version, const uint8_t* rgba, int w,
									 int h, int x, int y, int rw, int rh) {
	if (!m_backend) {
		m_backend = gpuBackend();
	}
	if (!m_backend || !rgba || w <= 0 || h <= 0) {
		return false;
	}
	auto it = m_overlay.find(entityId);
	if (it == m_overlay.end() || !it->second.tex || it->second.w != w || it->second.h != h) {
		return overlay(entityId, version, rgba, w, h).valid();
	}
	const int rx = x < 0 ? 0 : (x >= w ? w - 1 : x);
	const int ry = y < 0 ? 0 : (y >= h ? h - 1 : y);
	const int rrw = rw <= 0 ? 0 : (rx + rw > w ? w - rx : rw);
	const int rrh = rh <= 0 ? 0 : (ry + rh > h ? h - ry : rh);
	if (rrw <= 0 || rrh <= 0) {
		it->second.version = version;
		return true;
	}
	if (!m_backend->uploadTextureRect(it->second.tex, rgba, w, h, rx, ry, rrw, rrh,
									  PixelFormat::Rgba8)) {
		return false;
	}
	it->second.version = version;
	return true;
}

void TextureCache::markOverlayCurrent(uint32_t entityId, int version, int w, int h) {
	auto& e = m_overlay[entityId];
	e.version = version;
	e.w = w;
	e.h = h;
}

} // namespace rendering
} // namespace rigkit
