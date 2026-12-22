#pragma once

/**
 * @file
 * @brief Dual-GLSL shader source with SPIR-V word spans for rigVulkan.
 */

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {
namespace rendering {

/** @brief One interleaved vertex attribute bound by name. */
struct VertexAttrib {
	const char* name = nullptr;
	int floats = 0; ///< 1..4
};

/**
 * @brief Shader program source for compile/cache on the active backend.
 * @details Leaves pick ES100 or GL330. When sibling `.vert.spv` / `.frag.spv` files
 * exist (offline `glslangValidator -V` via `cmake/RigKitSpirv.cmake`), `ShaderLibrary`
 * fills `spirvVert` / `spirvFrag` word spans for **rigVulkan**.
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
} // namespace rigkit
