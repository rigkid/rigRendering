#pragma once

/**
 * @file
 * @brief Per-engine registry of live view textures published by view entities.
 * @details Any view producer (3D camera, orthographic view, 2D canvas, pixel
 * document, video feed, or node graph `tex.out`) publishes its backend-agnostic
 * `TextureHandle` under its ECS `entt::entity` id. Any consumer (Generalized
 * Viewer, `CRenderMaterial` maps, `CParticleEmitter::spriteAsset`, compositor,
 * or Node Editor `view.texture`) resolves it by entity id without knowing how
 * the texture was produced.
 */

#include "GpuHandles.h"

#include <cstdint>
#include <entt/entt.hpp>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace rigkit {
class RigKitEngine;
}

namespace rigkit {
namespace rendering {

/** @brief Live texture metadata published under an ECS entity id. */
struct PublishedViewTexture {
	TextureHandle color{};
	TextureHandle depth{};
	int width = 0;
	int height = 0;
	TextureYOrigin yOrigin = TextureYOrigin::BottomLeft;
	uint64_t frameStamp = 0;
	std::string label;

	bool valid() const { return color.valid() && width > 0 && height > 0; }
};

/** @brief Summary row returned by `ViewTextureRegistry::listEntries`. */
struct PublishedViewEntry {
	entt::entity entity = entt::null;
	std::string slot;
	PublishedViewTexture texture;
};

/**
 * @brief Per-engine live view-texture table, demand tracker, and cycle guard.
 * @details Owned by `rigRendering`. Thread-safe for read/publish; GPU calls
 * remain on the host render thread.
 */
class ViewTextureRegistry {
  public:
	/** @brief Advance the monotonic frame stamp and roll demand from last frame. */
	uint64_t beginFrame();
	uint64_t currentFrame() const;

	/**
	 * @brief Publish or update the live texture for @p entity under @p slot.
	 * @param slot Logical attachment slot (default `"color"`).
	 */
	void publish(entt::entity entity, const PublishedViewTexture& tex,
				 std::string_view slot = "color");

	/**
	 * @brief Remove published texture(s) for @p entity.
	 * @param slot When empty, removes all slots for @p entity.
	 */
	void unpublish(entt::entity entity, std::string_view slot = {});

	/**
	 * @brief Look up a published texture for @p entity and @p slot.
	 * @return Copy of the entry (`.valid() == false` when absent or currently
	 * without a resolved handle).
	 */
	PublishedViewTexture find(entt::entity entity, std::string_view slot = "color") const;

	/** @brief Snapshot all valid published view entries (for Viewer / Node pickers). */
	std::vector<PublishedViewEntry> listEntries(std::string_view slotFilter = "color") const;

	/**
	 * @brief Record that a Viewer, material, emitter, or node wants @p entity rendered.
	 * @param reqW Optional preferred pixel width (0 = no size preference).
	 * @param reqH Optional preferred pixel height (0 = no size preference).
	 */
	void markDemanded(entt::entity entity, int reqW = 0, int reqH = 0);

	/**
	 * @brief True when @p entity was demanded during the previous or current frame.
	 * @details Fills @p outReqW / @p outReqH with the largest requested size (>0)
	 * when any caller supplied explicit panel dimensions.
	 */
	bool isDemanded(entt::entity entity, int& outReqW, int& outReqH) const;

	/** @brief Feedback cycle guard: push before rendering @p entity into its target. */
	void pushRendering(entt::entity entity);
	/** @brief Feedback cycle guard: pop after resolving @p entity's target. */
	void popRendering(entt::entity entity);
	/** @brief True while @p entity is currently mid-render on the call stack. */
	bool isRendering(entt::entity entity) const;

	/** @brief Clear all entries and demand state (called on engine cleanup). */
	void clear();

  private:
	struct SlotKey {
		uint32_t entity = 0;
		std::string slot;
		bool operator==(const SlotKey& o) const { return entity == o.entity && slot == o.slot; }
	};
	struct SlotKeyHash {
		size_t operator()(const SlotKey& k) const noexcept {
			return std::hash<uint32_t>{}(k.entity) ^ (std::hash<std::string>{}(k.slot) << 1);
		}
	};
	struct Demand {
		uint64_t frame = 0;
		int reqW = 0;
		int reqH = 0;
	};

	mutable std::mutex m_mu;
	uint64_t m_frameStamp = 0;
	std::unordered_map<SlotKey, PublishedViewTexture, SlotKeyHash> m_entries;
	std::unordered_map<uint32_t, Demand> m_demands;
	std::unordered_set<uint32_t> m_rendering;
};

/** @brief Register the active `ViewTextureRegistry` for @p engine (owned by `rigRendering`). */
void registerViewTextureRegistry(rigkit::RigKitEngine* engine, ViewTextureRegistry* registry);

/** @brief Active `ViewTextureRegistry` for @p engine, or null when `rigRendering` is absent. */
ViewTextureRegistry* viewTextureRegistry(rigkit::RigKitEngine* engine = nullptr);

} // namespace rendering
} // namespace rigkit
