#pragma once

/**
 * @file
 * @brief Per-engine registry of draw passes that populate `CViewTarget` surfaces.
 * @details Render packs (`rigRender3D`, `rigParticles`, `rigSystems`, ...)
 * register ordered draw passes here during `IPack::setup()`. `SViewTargetPresent`
 * invokes all registered passes inside each active `CViewTarget`'s bound FBO so
 * every camera or view automatically receives meshes, particles, and overlays
 * without UI packs knowing any render pack internals.
 */

#include <cstdint>
#include <entt/entt.hpp>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace rigkit {
class MEcs;
class RigKitEngine;
} // namespace rigkit

namespace rigkit {
namespace rendering {

class IGpuBackend;

/** @brief Conventional pass order bands (lower runs first). */
namespace viewPassOrder {
constexpr int kOpaque3D = 100;		///< 3D meshes, skybox, shadows (`rigRender3D`)
constexpr int kTransparent3D = 200; ///< Particles, billboards, volumetric (`rigParticles`)
constexpr int kScene2D = 300;		///< 2D shapes, canvas, vector scenes (`rigSystems`)
constexpr int kOverlay = 400;		///< Guides, markers, debug overlays
} // namespace viewPassOrder

/** @brief Per-target render parameters passed to each registered `ViewPassFn`. */
struct ViewRenderContext {
	rigkit::RigKitEngine* engine = nullptr;
	IGpuBackend* backend = nullptr;
	int width = 0;
	int height = 0;
	uint32_t layerMask = 0xFFFFFFFFu;
	uint64_t frameStamp = 0;
	/// True when the target has a depth buffer that has not yet been cleared.
	/// The first pass that clears depth sets `depthCleared = true`.
	bool hasDepth = true;
	bool depthCleared = false;
};

using ViewPassFn =
	std::function<void(rigkit::MEcs& ecs, entt::entity viewEntity, ViewRenderContext& ctx)>;

struct ViewPassEntry {
	std::string name;
	int order = viewPassOrder::kOpaque3D;
	ViewPassFn fn;
};

/**
 * @brief Per-engine ordered list of view draw passes.
 * @details Owned by `rigRendering`. Re-registering the same @p name replaces in place.
 */
class ViewPassRegistry {
  public:
	void registerPass(std::string name, int order, ViewPassFn fn);
	void unregisterPass(std::string_view name);
	std::vector<ViewPassEntry> snapshot() const;
	void clear();

  private:
	mutable std::mutex m_mu;
	std::vector<ViewPassEntry> m_passes;
};

void registerViewPassRegistry(rigkit::RigKitEngine* engine, ViewPassRegistry* registry);
ViewPassRegistry* viewPassRegistry(rigkit::RigKitEngine* engine = nullptr);

} // namespace rendering
} // namespace rigkit
