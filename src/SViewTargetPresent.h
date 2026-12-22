#pragma once

/**
 * @file
 * @brief SUDE Draw system rendering active `CViewTarget` entities into reusable textures.
 * @details Allocates backend `TargetHandle`s through `IGpuBackend`, runs all
 * ordered passes registered in `ViewPassRegistry`, resolves MSAA, and publishes
 * the resulting `TextureHandle`s in `ViewTextureRegistry`.
 */

#include "GpuHandles.h"
#include "IGpuBackend.h"

#include <cstdint>
#include <entt/entt.hpp>
#include <unordered_map>

namespace rigkit {
class MEcs;
class RigKitEngine;
} // namespace rigkit

namespace rigkit {
namespace rendering {

class ViewPassRegistry;
class ViewTextureRegistry;

/**
 * @brief Per-engine owner of GPU `TargetHandle`s for `CViewTarget` entities.
 * @details Held by `rigRendering` so every target is released cleanly on shutdown.
 */
class ViewTargetManager {
  public:
	~ViewTargetManager();

	/**
	 * @brief Render all eligible `CViewTarget` entities for the current frame.
	 * @details Renders an entity when `CViewTarget::enabled` is true and at least
	 * one of: demanded via `ViewTextureRegistry::markDemanded`, `alwaysRender`,
	 * or the entity carries an active `CCamera` (`CCamera::active == true`).
	 */
	void presentAll(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs, ViewTextureRegistry& textures,
					ViewPassRegistry& passes);

	/**
	 * @brief Render one specific `CViewTarget` entity immediately and publish it.
	 * @return True when a valid color texture was produced and published.
	 */
	bool presentOne(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs, entt::entity entity,
					ViewTextureRegistry& textures, ViewPassRegistry& passes, int overrideW = 0,
					int overrideH = 0);

	/**
	 * @brief Blit the active primary `CViewTarget` (active `CCamera` or first
	 * published `CViewTarget`) to the default framebuffer (`--show` / fullscreen).
	 */
	bool blitPrimaryToScreen(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs,
							 const ViewTextureRegistry& textures) const;

	/** @brief Destroy all cached GPU targets (called on `rigRendering::cleanup`). */
	void releaseAll(IGpuBackend* backend);

  private:
	struct Entry {
		TargetHandle target{};
		TargetDesc desc{};
	};

	std::unordered_map<uint32_t, Entry> m_targets;
};

/** @brief Register the active `ViewTargetManager` for @p engine. */
void registerViewTargetManager(rigkit::RigKitEngine* engine, ViewTargetManager* mgr);

/** @brief Active `ViewTargetManager` for @p engine, or null. */
ViewTargetManager* viewTargetManager(rigkit::RigKitEngine* engine = nullptr);

} // namespace rendering
} // namespace rigkit
