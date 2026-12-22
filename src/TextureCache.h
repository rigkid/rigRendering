#pragma once

/**
 * @file
 * @brief Backend-agnostic (entityId, contentVersion) texture cache.
 */

#include "GpuHandles.h"
#include "IGpuBackend.h"

#include <cstdint>
#include <unordered_map>

namespace rigkit {
namespace rendering {

class TextureCache {
  public:
	TextureCache() = default;
	~TextureCache();

	TextureCache(const TextureCache&) = delete;
	TextureCache& operator=(const TextureCache&) = delete;

	void setBackend(IGpuBackend* backend) { m_backend = backend; }
	void setFilter(TexFilter filter) { m_filter = filter; }
	TexFilter filter() const { return m_filter; }

	/** @brief Get or upload RGBA. Returns invalid handle on failure. */
	TextureHandle overlay(uint32_t entityId, int version, const uint8_t* rgba, int w, int h);
	TextureHandle mask(uint32_t entityId, int version, const uint8_t* rgba, int w, int h);

	TextureHandle overlayTexture(uint32_t entityId) const;

	bool uploadOverlayRect(uint32_t entityId, int version, const uint8_t* rgba, int w, int h, int x,
						   int y, int rw, int rh);

	void markOverlayCurrent(uint32_t entityId, int version, int w, int h);

	void invalidate(uint32_t entityId);
	void clear();

  private:
	struct Entry {
		TextureHandle tex{};
		int version = -1;
		int w = 0;
		int h = 0;
	};

	TextureHandle getOrUpload(std::unordered_map<uint32_t, Entry>& map, uint32_t entityId,
							  int version, const uint8_t* rgba, int w, int h);

	IGpuBackend* m_backend = nullptr;
	TexFilter m_filter = TexFilter::Linear;
	std::unordered_map<uint32_t, Entry> m_overlay;
	std::unordered_map<uint32_t, Entry> m_mask;
};

} // namespace rendering
} // namespace rigkit
