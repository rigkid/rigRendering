#pragma once

/**
 * @file
 * @brief Opaque GPU resource handles for the rigRendering trunk.
 * @details Leaves map these to GL names / Vulkan objects. Hosts and pixel packs
 * never store raw backend ids except via `IGpuBackend::nativeTextureId` for
 * ImGui / present display.
 */

#include <cstdint>

namespace rig {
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
	Rgba32f
};

/** @brief Sampling filter for textures. */
enum class TexFilter : uint8_t { Linear = 0, Nearest = 1 };

/** @brief Vertical origin for `blitToScreen` / present. */
enum class TextureYOrigin : uint8_t { BottomLeft = 0, TopLeft = 1 };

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
} // namespace rig
