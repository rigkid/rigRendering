#pragma once

/**
 * @file
 * @brief Backend-agnostic shader file loader, `#include` expander, and mtime reload tracker.
 * @details Pure C++ (zero GL/Vulkan/ImGui headers). Resolves pack-namespaced shader files
 * under `data/shaders/` (with optional `RIGKIT_SHADER_DEV_ROOTS` dev overrides), stitches
 * single-source portable GLSL into both ES 1.00 and GL 3.30, and honors explicit `.es.*` /
 * `.gl330.*` dialect overrides when needed.
 */

#include "ShaderSource.h"

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace rigkit {
class RigKitEngine;
}

namespace rigkit {
namespace rendering {

class IGpuBackend;

enum class ShaderStage : uint8_t { Vertex = 0, Fragment = 1 };

enum class ShaderDialect : uint8_t {
	Portable = 0, ///< Single body stitched into both ES 1.00 and GL 3.30
	Es100 = 1,	  ///< Explicit GLSL ES 1.00 (#version 100)
	Gl330 = 2	  ///< Explicit desktop GLSL 3.30 core (#version 330 core)
};

enum class ShaderPrelude : uint8_t {
	Fullscreen = 0, ///< Default fullscreen quad pass (`vUv`, `uTex`, `RIG_OUT_COLOR`, `rigSample`)
	Raw = 1			///< Only `#version`, precision, and `RIG_IN`/`RIG_OUT`/`RIG_OUT_COLOR` macros
};

/** @brief Options for `ShaderLibrary::loadPass` and `ShaderLibrary::fromCode`. */
struct ShaderLoadOptions {
	ShaderPrelude prelude = ShaderPrelude::Fullscreen;
	std::string extraDefines; ///< Optional `#define` lines injected after the prelude
	std::vector<VertexAttrib> attribs;
};

/**
 * @brief Instanced shader asset loader and hot-reload tracker.
 * @details Does not compile GPU programs; pair with `IGpuBackend::invalidateShader` via
 * `reloadModified(backend)` to recompile modified shaders with last-good fallback.
 */
class ShaderLibrary {
  public:
	/**
	 * @brief Initialize with default search roots (`RIGKIT_SHADER_DEV_ROOTS` if set, then
	 * `<exeDir>/data/shaders`).
	 */
	ShaderLibrary();

	/** @brief Add a shader root directory; @p prepend puts it ahead of existing roots. */
	void addSearchRoot(const std::string& dir, bool prepend = false);

	/** @brief Remove all configured search roots (e.g. for isolated unit tests). */
	void clearSearchRoots();

	/** @brief Ordered list of search root directories (first match wins). */
	const std::vector<std::string>& searchRoots() const;

	/**
	 * @brief Load (and cache) a shader pass by pack-namespaced id (e.g. `"rigPixelFx/image/blur"`).
	 * @details Resolution order per stage:
	 * 1. Explicit dialect pair: `<id>.es.{frag,vert}` + `<id>.gl330.{frag,vert}` (or
	 * `<id>.{frag,vert}`).
	 * 2. Single-source portable body: `<id>.{frag,vert}.glsl` (or `<id>.glsl` /
	 * `<id>.{frag,vert}`). Vertex stage is optional; empty vertex strings let the backend supply
	 * its default quad vertex shader. Returns a `ShaderSource` with empty fragments if no file was
	 * found.
	 */
	ShaderSource loadPass(const std::string& id, const ShaderLoadOptions& opts = {});

	/**
	 * @brief Load (and cache) a raw shader or prelude snippet relative to the search roots.
	 * @param relPath Relative file path (e.g. `"rigPixelFx/common/isf_common.glsl"`).
	 * @param expandIncludes Expand `#include "..."` directives when true.
	 */
	std::string loadRawFile(const std::string& relPath, bool expandIncludes = true);

	/**
	 * @brief Build a `ShaderSource` directly from in-memory GLSL (e.g. `CCode` live buffers).
	 * @details Pre-versioned bodies (starting with `#version`) are preserved verbatim.
	 */
	static ShaderSource fromCode(const std::string& name, const std::string& fragBody,
								 ShaderDialect dialect = ShaderDialect::Portable,
								 const ShaderLoadOptions& opts = {},
								 const std::string& vertBody = {});

	/**
	 * @brief Check file modification times across all cached shaders and their `#include` deps.
	 * @details Evicts changed entries from the cache and returns the list of invalidated
	 * `ShaderSource::name` keys (ready to pass to `IGpuBackend::invalidateShader`).
	 */
	std::vector<std::string> pollModified();

	/**
	 * @brief Poll modified shaders and call `backend->invalidateShader(name)` for each.
	 * @return Number of shader keys invalidated.
	 */
	size_t reloadModified(IGpuBackend* backend);

	/** @brief Drop all cached sources and tracked mtimes. */
	void clearCache();

  private:
	struct TrackedFile {
		std::string path;
		int64_t mtimeNs = 0;
		bool existed = false;
	};
	struct CachedPass {
		ShaderSource source;
		std::vector<TrackedFile> deps;
		std::vector<uint32_t> spirvVertOwned;
		std::vector<uint32_t> spirvFragOwned;
	};
	struct CachedRaw {
		std::string text;
		std::vector<TrackedFile> deps;
	};

	std::string findFile(const std::string& relPath) const;
	bool readAndExpand(const std::string& absPath, bool expandIncludes, int depth,
					   std::vector<std::string>& includeStack, std::vector<TrackedFile>& deps,
					   std::string& outText) const;

	mutable std::mutex m_mu;
	std::vector<std::string> m_roots;
	std::unordered_map<std::string, CachedPass> m_passCache;
	std::unordered_map<std::string, CachedRaw> m_rawCache;
};

/** @brief Register the active `ShaderLibrary` for @p engine (owned by `rigRendering`). */
void registerShaderLibrary(rigkit::RigKitEngine* engine, ShaderLibrary* lib);

/** @brief Active `ShaderLibrary` for @p engine, or null when none registered. */
ShaderLibrary* shaderLibrary(rigkit::RigKitEngine* engine);

/** @brief Active `ShaderLibrary` for the current process fallback engine, or null. */
ShaderLibrary* shaderLibrary();

} // namespace rendering
} // namespace rigkit
