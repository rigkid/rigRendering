#pragma once

/**
 * @file
 * @brief Dual-GLSL shader source with reserved SPIR-V slots for future rigVulkan.
 */

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rig {
namespace rendering {

/** @brief One interleaved vertex attribute bound by name. */
struct VertexAttrib {
	const char* name = nullptr;
	int floats = 0; ///< 1..4
};

/**
 * @brief Shader program source for compile/cache on the active backend.
 * @details Leaves pick ES100 or GL330. `spirvVert` / `spirvFrag` stay empty until
 * a Vulkan leaf ships; do not invent a no-op Vulkan stub.
 */
struct ShaderSource {
	std::string name;
	std::string vertEs100;
	std::string fragEs100;
	std::string vertGl330;
	std::string fragGl330;
	const uint32_t* spirvVert = nullptr;
	size_t spirvVertWords = 0;
	const uint32_t* spirvFrag = nullptr;
	size_t spirvFragWords = 0;
	std::vector<VertexAttrib> attribs;
};

enum class GeometryMode : uint8_t { Triangles = 0, TriangleStrip = 1 };

enum class GeometryBlend : uint8_t {
	Alpha = 0,	 ///< Straight source-over
	Additive = 1 ///< Premultiplied additive
};

} // namespace rendering
} // namespace rig
