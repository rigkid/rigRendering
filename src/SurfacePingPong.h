#pragma once

/**
 * @file
 * @brief Backend-agnostic RGBA ping-pong targets + fullscreen / geometry passes.
 * @details Generic core extracted from pixel `GpuPingPong`. Plate/brush stamping
 * stays in pixel packs on top of this class.
 */

#include "GpuHandles.h"
#include "IGpuBackend.h"
#include "ParamBuf.h"
#include "ShaderSource.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace rigkit {
namespace rendering {

class SurfacePingPong {
  public:
	SurfacePingPong() = default;
	~SurfacePingPong();

	SurfacePingPong(const SurfacePingPong&) = delete;
	SurfacePingPong& operator=(const SurfacePingPong&) = delete;

	/** @brief Bind @p backend (usually `gpuBackend()`). Null clears. */
	void setBackend(IGpuBackend* backend) { m_backend = backend; }
	IGpuBackend* backend() const { return m_backend; }

	bool ensure(int w, int h, PixelFormat fmt = PixelFormat::Rgba8,
				TexFilter filter = TexFilter::Linear);
	bool valid() const { return m_ready && m_w > 0 && m_h > 0; }
	int width() const { return m_w; }
	int height() const { return m_h; }
	PixelFormat format() const { return m_fmt; }
	TexFilter filter() const { return m_filter; }

	bool uploadRgba(const uint8_t* rgba, int w, int h);
	bool upload(const void* data, int w, int h, PixelFormat fmt);

	bool runPass(const ShaderSource& shader, const ParamBuf& params);
	bool runPass2(const ShaderSource& shader, TextureHandle overlay, const ParamBuf& params);
	bool runPass3(const ShaderSource& shader, TextureHandle overlay, TextureHandle mask,
				  const ParamBuf& params);

	bool runSizedPass(int dstW, int dstH, const ShaderSource& shader, const ParamBuf& params);
	bool runProceduralPass(int dstW, int dstH, const ShaderSource& shader, const ParamBuf& params);
	bool runGeometryPass(const GeometryPassDesc& pass);
	bool runExternalPass(int dstW, int dstH, const float clearRgba[4],
						 const std::function<bool()>& draw);

	/** @brief Legacy uniform callback bridge (filters mid-migration). */
	bool runLegacyPass(const ShaderSource& shader,
					   const std::function<void(unsigned program)>& setUniforms,
					   TextureHandle overlay = {}, TextureHandle mask = {});

	bool downloadRgba(std::vector<uint8_t>& out) const;
	bool snapshotCurrent(TextureHandle& tex, int& outW, int& outH);

	bool setResidentFromTexture(TextureHandle tex, int w, int h);
	bool resizeResident(int dstW, int dstH);

	TextureHandle currentTexture() const;
	TextureHandle destTexture() const;
	void commitDrawnDest();

	unsigned nativeCurrentTexture() const;

	void destroy();

  private:
	bool createTargets(int w, int h, PixelFormat fmt, TexFilter filter);
	bool blitIntoSource(TextureHandle src);

	IGpuBackend* m_backend = nullptr;
	bool m_ready = false;
	int m_w = 0;
	int m_h = 0;
	PixelFormat m_fmt = PixelFormat::Rgba8;
	TexFilter m_filter = TexFilter::Linear;
	TargetHandle m_target[2]{};
	int m_src = 0;
	TargetHandle m_spare[2]{};
	int m_spareW = 0;
	int m_spareH = 0;
	PixelFormat m_spareFmt = PixelFormat::Rgba8;
	TexFilter m_spareFilter = TexFilter::Linear;
};

} // namespace rendering
} // namespace rigkit
