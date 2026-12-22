#pragma once

/**
 * @file
 * @brief Runtime GPU capability probe for Tier 0 / Tier 1 rendering paths.
 * @details `IGpuBackend::caps()` fills this once the GL (or future Vulkan) context
 * is live. Packs branch on fields here instead of `#ifdef` sprawl.
 */

#include <cstdint>

namespace rigkit {
namespace rendering {

/**
 * @brief Feature bits probed from the active GPU backend.
 * @details Tier 1 = desktop GL 3.3 or GLES 3.0+ with float targets + `textureLod`.
 * Tier 0 = GLES 2.0 (+ common extensions) with RGBM / packed LUT fallbacks.
 */
struct GpuCaps {
	int glMajor = 0;
	int glMinor = 0;
	bool gles = false;

	bool floatColorTargets = false;	   ///< RGBA32F (or GLES float color buffer)
	bool halfFloatColorTargets = false; ///< RGBA16F color renderable
	bool textureLod = false;			   ///< Explicit LOD sample (ES3 / EXT_shader_texture_lod)
	bool derivatives = false;			   ///< dFdx / dFdy (OES_standard_derivatives on ES2)
	bool cubemaps = false;
	bool depthTextures = false;
	bool msaa = false;
	bool srgbTextures = false;
	bool geometryBuffers = false; ///< Retained VAO / VBO path available

	int maxTextureSize = 0;
	int maxCubeMapSize = 0;
	int maxSamples = 0;

	/** @brief Suggested long-edge cap for skybox / prefilter HDR decode (Pi 1024 / desktop 2048). */
	int iblHdrMaxEdge = 1024;

	/** @brief Split-Sum IBL / HDR scene path (float targets + explicit LOD). */
	bool tier1() const { return floatColorTargets && halfFloatColorTargets && textureLod; }
};

} // namespace rendering
} // namespace rigkit
