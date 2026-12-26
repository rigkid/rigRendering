#pragma once

/**
 * @file
 * @brief Per-engine GPU backend seam (textures, targets, shaders, blit).
 * @details Implemented by **rigGL**. Future **rigVulkan** is a second leaf - not a stub.
 */

#include "GpuCaps.h"
#include "GpuHandles.h"
#include "ParamBuf.h"
#include "ShaderSource.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace rigkit {
class RigKitEngine;
}

namespace rigkit {
namespace rendering {

/**
 * @brief Pixel rectangle inside a target.
 * @details Row 0 is the first row of the target's memory (the same on every leaf, so a
 * pass keeps its GL clip math). `w <= 0` or `h <= 0` means the whole target.
 */
struct PassRect {
	int x = 0;
	int y = 0;
	int w = 0;
	int h = 0;
	bool whole() const { return w <= 0 || h <= 0; }
};

struct PassDesc {
	ShaderSource shader;
	ParamBuf params;
	TextureHandle src{};	 ///< Bound as `uTex` when valid
	TextureHandle overlay{}; ///< Optional `uOverlay`
	TextureHandle mask{};	 ///< Optional `uMask`
	/// Draw only inside this rect; `gl_FragCoord` stays the target pixel. Whole target by default.
	PassRect viewport{};
	/// Clear the whole target to `clearRgba` before drawing (a partial `viewport` then leaves
	/// the clear colour around it).
	bool clear = false;
	float clearRgba[4] = {0.f, 0.f, 0.f, 0.f};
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

/** @brief Create / upload description for 2D and cube textures. */
struct TextureDesc {
	int w = 0;
	int h = 0;
	PixelFormat fmt = PixelFormat::Rgba8;
	TexFilter filter = TexFilter::Linear;
	TexWrap wrap = TexWrap::Clamp;
	TexKind kind = TexKind::Tex2D;
	bool mipmaps = false;
	int levels = 1; ///< Cube prefilter mip count; ignored when `mipmaps` is false
};

/** @brief Render-target description (float color, depth, optional MSAA). */
struct TargetDesc {
	int w = 0;
	int h = 0;
	PixelFormat colorFmt = PixelFormat::Rgba8;
	TexFilter filter = TexFilter::Linear;
	bool depth = false;
	bool sampleableDepth = false; ///< Depth as a texture (`targetDepth`) when true
	int samples = 0;			  ///< 0 = single-sample; 2/4 when `GpuCaps::msaa`
};

/** @brief Interleaved vertex layout for a retained `GeometryHandle`. */
struct GeometryDesc {
	std::vector<VertexAttrib> attribs;
	GeometryUsage usage = GeometryUsage::Static;
};

/** @brief CPU payload for `createGeometry` / `updateGeometry`. */
struct GeometryUpload {
	const float* verts = nullptr;
	int vertexCount = 0;
	const void* indices = nullptr; ///< Optional; `uint16_t` unless `index32`
	int indexCount = 0;
	bool index32 = false;
};

/**
 * @brief One retained-geometry draw into a bound target.
 * @details Prefer this over `GeometryPassDesc` when the same mesh is drawn
 * repeatedly (stops per-frame VBO orphaning on Pi).
 */
struct DrawState {
	ShaderSource shader;
	ParamBuf params;
	GeometryHandle geometry{};
	GeometryMode mode = GeometryMode::Triangles;
	GeometryBlend blend = GeometryBlend::Alpha;
	int first = 0;
	int count = -1; ///< -1 = full buffer
	TextureHandle sampleTex{};
	bool depthTest = false;
	bool depthWrite = true;
	bool cullBack = false;
	float clearRgba[4] = {0.f, 0.f, 0.f, 0.f};
	bool clear = false;
	bool clearDepth = false;
};

/**
 * @brief Backend-agnostic GPU resource and pass API.
 */
class IGpuBackend {
  public:
	virtual ~IGpuBackend() = default;

	virtual bool ready() const = 0;

	/**
	 * @brief Probed capability bits for the live context.
	 * @details Default is an empty `GpuCaps` (all false / zero). Leaves override.
	 */
	virtual const GpuCaps& caps() const {
		static const GpuCaps kEmpty{};
		return kEmpty;
	}

	/**
	 * @brief True when the active backend supports RGBA32F render targets plus
	 * vertex-shader texture fetch (at least 2 samplers) for GPU ping-pong sim.
	 */
	virtual bool supportsFloatTargets() const { return caps().floatColorTargets; }

	virtual TextureHandle createTexture(int w, int h, PixelFormat fmt,
										TexFilter filter = TexFilter::Linear) = 0;
	/**
	 * @brief Create a 2D or cube texture from @p desc.
	 * @details Default forwards 2D creates to `createTexture(w,h,fmt,filter)` and
	 * rejects cubes. Leaves fulfill wrap / mipmap / cubemap.
	 */
	virtual TextureHandle createTexture(const TextureDesc& desc) {
		if (desc.kind != TexKind::Tex2D) {
			return {};
		}
		return createTexture(desc.w, desc.h, desc.fmt, desc.filter);
	}
	virtual bool uploadTexture(TextureHandle tex, const void* data, int w, int h, PixelFormat fmt,
							   TexFilter filter = TexFilter::Linear) = 0;
	virtual bool uploadTextureRect(TextureHandle tex, const void* data, int w, int h, int x, int y,
								   int rw, int rh, PixelFormat fmt) = 0;
	/**
	 * @brief Upload one cube face (0=+X .. 5=-Z). False when @p tex is not a cube.
	 */
	virtual bool uploadCubeFace(TextureHandle tex, int face, const void* data, int w, int h,
								PixelFormat fmt) {
		(void)tex;
		(void)face;
		(void)data;
		(void)w;
		(void)h;
		(void)fmt;
		return false;
	}
	/** @brief Build mip chain when the texture was created with `mipmaps`. */
	virtual bool generateMipmaps(TextureHandle tex) {
		(void)tex;
		return false;
	}
	virtual void destroyTexture(TextureHandle& tex) = 0;

	virtual TargetHandle createTarget(int w, int h, PixelFormat fmt = PixelFormat::Rgba8,
									  TexFilter filter = TexFilter::Linear) = 0;
	/**
	 * @brief Create a target from @p desc (float color, depth, optional MSAA).
	 * @details Default forwards to color-only `createTarget(w,h,fmt,filter)`.
	 */
	virtual TargetHandle createTarget(const TargetDesc& desc) {
		return createTarget(desc.w, desc.h, desc.colorFmt, desc.filter);
	}
	virtual bool resizeTarget(TargetHandle target, int w, int h) = 0;
	/**
	 * @brief Resolve an MSAA target into its sampleable color texture.
	 * @details No-op (true) when the target is single-sample.
	 */
	virtual bool resolveTarget(TargetHandle target) {
		(void)target;
		return true;
	}
	/**
	 * @brief Push the current framebuffer binding and bind @p dest for nested draws.
	 * @details Saves viewport (and leaf-specific MSAA bind state). Pair with `popTarget`.
	 * Default returns false (no nested bind). Leaves that own FBOs fulfill this.
	 */
	virtual bool pushTarget(TargetHandle dest) {
		(void)dest;
		return false;
	}
	/**
	 * @brief Restore the framebuffer binding saved by the matching `pushTarget`.
	 * @details Empty stack restores the default framebuffer. Does not resolve MSAA;
	 * callers that need a sampleable color texture call `resolveTarget` explicitly.
	 */
	virtual void popTarget() {}
	virtual void destroyTarget(TargetHandle& target) = 0;
	virtual TextureHandle targetColor(TargetHandle target) const = 0;
	/** @brief Sampleable depth texture when the target was created with `sampleableDepth`. */
	virtual TextureHandle targetDepth(TargetHandle target) const {
		(void)target;
		return {};
	}

	/**
	 * @brief Allocate a retained geometry buffer; optional initial @p upload.
	 */
	virtual GeometryHandle createGeometry(const GeometryDesc& desc,
										  const GeometryUpload& upload = {}) {
		(void)desc;
		(void)upload;
		return {};
	}
	virtual bool updateGeometry(GeometryHandle geo, const GeometryUpload& upload) {
		(void)geo;
		(void)upload;
		return false;
	}
	virtual void destroyGeometry(GeometryHandle& geo) { geo = {}; }

	/**
	 * @brief Clear (optional) and draw one or more retained `DrawState`s into @p dest.
	 */
	virtual bool runDrawPass(TargetHandle dest, const DrawState* draws, int drawCount) {
		(void)dest;
		(void)draws;
		(void)drawCount;
		return false;
	}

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
	 * The callback issues immediate-mode GL calls, so only the GL leaf can run it; a leaf
	 * with no GL context (rigVulkan) fails with a message in `lastShaderError("")`.
	 */
	virtual bool runExternalPass(TargetHandle dest, const float clearRgba[4],
								 const std::function<bool()>& draw) = 0;

	/**
	 * @brief Fullscreen present of @p tex to the default framebuffer.
	 * @details Used by CPU rasterizers (`rigBlend2D`) and FBO producers. Targets rendered by a
	 * pass keep GL clip math and are `BottomLeft` on every leaf; CPU uploads are `TopLeft`.
	 */
	virtual bool blitToScreen(TextureHandle tex, TextureYOrigin yOrigin) = 0;

	virtual bool downloadTarget(TargetHandle target, std::vector<uint8_t>& rgbaOut) const = 0;
	virtual bool downloadTexture(TextureHandle tex, int w, int h,
								 std::vector<uint8_t>& rgbaOut) const = 0;

	/**
	 * @brief Native texture id for ImGui / present only.
	 * @details GL: GLuint. Vulkan has no integer texture names, so rigVulkan returns 0; present
	 * with `blitToScreen` instead.
	 */
	virtual unsigned nativeTextureId(TextureHandle tex) const = 0;

	/**
	 * @brief Legacy callback pass for filters not yet on ParamBuf.
	 * @details Temporary bridge while pixel FX migrate. Prefer `runPass(PassDesc)`. The
	 * callback receives a GL program name, so only the GL leaf can run it; rigVulkan fails with
	 * a message in `lastShaderError("")`.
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
} // namespace rigkit
