#pragma once

/**
 * @file
 * @brief Per-engine GPU backend seam (textures, targets, shaders, blit).
 * @details Implemented by **rigGL**. Future **rigVulkan** is a second leaf - not a stub.
 */

#include "GpuHandles.h"
#include "ParamBuf.h"
#include "ShaderSource.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace rigkit {
class RigKitEngine;
}

namespace rig {
namespace rendering {

struct PassDesc {
	ShaderSource shader;
	ParamBuf params;
	TextureHandle src{};	 ///< Bound as `uTex` when valid
	TextureHandle overlay{}; ///< Optional `uOverlay`
	TextureHandle mask{};	 ///< Optional `uMask`
};

struct GeometryPassDesc {
	ShaderSource shader;
	ParamBuf params;
	const float* verts = nullptr;
	int vertexCount = 0;
	float clearRgba[4] = {0.f, 0.f, 0.f, 0.f};
	GeometryMode mode = GeometryMode::Triangles;
	GeometryBlend blend = GeometryBlend::Alpha;
	TextureHandle sampleTex{}; ///< Optional `uTex` under the geometry
};

/**
 * @brief Backend-agnostic GPU resource and pass API.
 */
class IGpuBackend {
  public:
	virtual ~IGpuBackend() = default;

	virtual bool ready() const = 0;

	/**
	 * @brief True when the active backend supports RGBA32F render targets plus
	 * vertex-shader texture fetch (at least 2 samplers) for GPU ping-pong sim.
	 */
	virtual bool supportsFloatTargets() const { return false; }

	virtual TextureHandle createTexture(int w, int h, PixelFormat fmt,
										TexFilter filter = TexFilter::Linear) = 0;
	virtual bool uploadTexture(TextureHandle tex, const void* data, int w, int h, PixelFormat fmt,
							   TexFilter filter = TexFilter::Linear) = 0;
	virtual bool uploadTextureRect(TextureHandle tex, const void* data, int w, int h, int x, int y,
								   int rw, int rh, PixelFormat fmt) = 0;
	virtual void destroyTexture(TextureHandle& tex) = 0;

	virtual TargetHandle createTarget(int w, int h, PixelFormat fmt = PixelFormat::Rgba8,
									  TexFilter filter = TexFilter::Linear) = 0;
	virtual bool resizeTarget(TargetHandle target, int w, int h) = 0;
	virtual void destroyTarget(TargetHandle& target) = 0;
	virtual TextureHandle targetColor(TargetHandle target) const = 0;

	virtual ShaderHandle compile(const ShaderSource& src) = 0;
	virtual void destroyShader(ShaderHandle& shader) = 0;

	/**
	 * @brief Mark cached program(s) for @p name dirty so the next pass recompiles.
	 * @details Empty @p name invalidates all cached programs. If recompilation fails,
	 * implementations keep the last-good program alive so live output never flashes black.
	 */
	virtual void invalidateShader(const std::string& name) = 0;

	/**
	 * @brief Last compile or link error recorded for @p name (empty when valid).
	 */
	virtual std::string lastShaderError(const std::string& name) const {
		(void)name;
		return {};
	}

	/** @brief Fullscreen pass into @p dest; samples @p pass.src as `uTex` when set. */
	virtual bool runPass(TargetHandle dest, const PassDesc& pass) = 0;

	/** @brief Clear @p dest and draw geometry. */
	virtual bool runGeometryPass(TargetHandle dest, const GeometryPassDesc& pass) = 0;

	/**
	 * @brief Bind @p dest, clear, run @p draw, leave result in place.
	 * @details Escape hatch for Slug / text that paints into the current framebuffer.
	 */
	virtual bool runExternalPass(TargetHandle dest, const float clearRgba[4],
								 const std::function<bool()>& draw) = 0;

	/**
	 * @brief Fullscreen present of @p tex to the default framebuffer.
	 * @details Used by CPU rasterizers (`rigBlend2D`) and FBO producers.
	 */
	virtual bool blitToScreen(TextureHandle tex, TextureYOrigin yOrigin) = 0;

	virtual bool downloadTarget(TargetHandle target, std::vector<uint8_t>& rgbaOut) const = 0;
	virtual bool downloadTexture(TextureHandle tex, int w, int h,
								 std::vector<uint8_t>& rgbaOut) const = 0;

	/**
	 * @brief Native texture id for ImGui / present only.
	 * @details GL: GLuint. Vulkan: leaves define their own present path later.
	 */
	virtual unsigned nativeTextureId(TextureHandle tex) const = 0;

	/**
	 * @brief Legacy callback pass for filters not yet on ParamBuf.
	 * @details Temporary bridge while pixel FX migrate. Prefer `runPass(PassDesc)`.
	 */
	virtual bool runLegacyPass(TargetHandle dest, const ShaderSource& shader, TextureHandle src,
							   TextureHandle overlay, TextureHandle mask,
							   const std::function<void(unsigned program)>& setUniforms) = 0;
};

/** @brief Register the active backend for @p engine (owned by the leaf pack). */
void registerGpuBackend(rigkit::RigKitEngine* engine, IGpuBackend* backend);

/** @brief Active backend for @p engine, or null when none registered. */
IGpuBackend* gpuBackend(rigkit::RigKitEngine* engine);

/** @brief Active backend for the current thread's default engine binding, or null. */
IGpuBackend* gpuBackend();

} // namespace rendering
} // namespace rig
