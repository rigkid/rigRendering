#pragma once

/**
 * @file
 * @brief Opaque GPU resource handles for the rigRendering trunk.
 * @details Leaves map these to GL names / Vulkan objects. Hosts and pixel packs
 * never store raw backend ids except via `IGpuBackend::nativeTextureId` for
 * ImGui / present display.
 */

#include <cstdint>

namespace rigkit {
namespace rendering {

/** @brief Pixel layout for create / upload / render targets. */
enum class PixelFormat : uint8_t {
	Rgba8 = 0,
	Bgra8,
	Rgb8,
	Bgr8,
	Gray8,
	Depth16,
	Yuy2,
	Nv12,
	Rgba16f,
	Rgba32f,
	Rg16f,	   ///< BRDF LUT / two-channel HDR
	Depth24,   ///< 24-bit depth texture / renderbuffer
	Rgba8Srgb ///< sRGB8_ALPHA8 when the backend supports it
};

/** @brief Sampling filter for textures. */
enum class TexFilter : uint8_t { Linear = 0, Nearest = 1 };

/** @brief Wrap mode for S/T (and R on cubes). */
enum class TexWrap : uint8_t { Clamp = 0, Repeat = 1, Mirror = 2 };

/** @brief Texture dimensionality. */
enum class TexKind : uint8_t { Tex2D = 0, Cube = 1 };

/** @brief Vertical origin for `blitToScreen` / present. */
enum class TextureYOrigin : uint8_t { BottomLeft = 0, TopLeft = 1 };

/** @brief CPU -> GPU geometry residency hint. */
enum class GeometryUsage : uint8_t { Static = 0, Dynamic = 1 };

struct TextureHandle {
	uint64_t id = 0;
	bool valid() const { return id != 0; }
	explicit operator bool() const { return valid(); }
	bool operator==(TextureHandle o) const { return id == o.id; }
	bool operator!=(TextureHandle o) const { return id != o.id; }
};

struct TargetHandle {
	uint64_t id = 0;
	bool valid() const { return id != 0; }
	explicit operator bool() const { return valid(); }
	bool operator==(TargetHandle o) const { return id == o.id; }
	bool operator!=(TargetHandle o) const { return id != o.id; }
};

struct ShaderHandle {
	uint64_t id = 0;
	bool valid() const { return id != 0; }
	explicit operator bool() const { return valid(); }
	bool operator==(ShaderHandle o) const { return id == o.id; }
	bool operator!=(ShaderHandle o) const { return id != o.id; }
};

struct GeometryHandle {
	uint64_t id = 0;
	bool valid() const { return id != 0; }
	explicit operator bool() const { return valid(); }
	bool operator==(GeometryHandle o) const { return id == o.id; }
	bool operator!=(GeometryHandle o) const { return id != o.id; }
};

} // namespace rendering
} // namespace rigkit
