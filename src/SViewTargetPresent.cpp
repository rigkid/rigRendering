#include "SViewTargetPresent.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "CCamera.h"
#include "CName.h"
#include "CViewTarget.h"
#include "ViewPassRegistry.h"
#include "ViewTextureRegistry.h"

#include <algorithm>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace rigkit {
namespace rendering {

namespace {

std::mutex g_mgrMu;
std::unordered_map<rigkit::RigKitEngine*, ViewTargetManager*> g_mgrByEngine;
ViewTargetManager* g_mgrFallback = nullptr;

uint32_t entityKey(entt::entity e) {
	return static_cast<uint32_t>(entt::to_integral(e));
}

bool descNeedsRecreate(const TargetDesc& a, const TargetDesc& b) {
	return a.colorFmt != b.colorFmt || a.filter != b.filter || a.depth != b.depth ||
		   a.sampleableDepth != b.sampleableDepth || a.samples != b.samples;
}

int clampDim(int v, int maxDim) {
	return std::clamp(v, 1, std::max(1, maxDim));
}

std::string entityLabel(entt::registry& reg, entt::entity e) {
	if (auto* n = reg.try_get<rigkit::ecs::CName>(e)) {
		if (!n->name.empty()) {
			return n->name;
		}
	}
	return "View #" + std::to_string(entityKey(e));
}

} // namespace

ViewTargetManager::~ViewTargetManager() {
	// Targets should already be destroyed via releaseAll() while backend is alive.
	m_targets.clear();
}

void ViewTargetManager::releaseAll(IGpuBackend* backend) {
	if (backend && backend->ready()) {
		for (auto& kv : m_targets) {
			if (kv.second.target) {
				backend->destroyTarget(kv.second.target);
			}
		}
	}
	m_targets.clear();
}

bool ViewTargetManager::presentOne(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs,
								   entt::entity entity, ViewTextureRegistry& textures,
								   ViewPassRegistry& passes, int overrideW, int overrideH) {
	IGpuBackend* backend = gpuBackend(&engine);
	if (!backend || !backend->ready()) {
		return false;
	}
	auto& reg = ecs.registry();
	if (!reg.valid(entity) || !reg.all_of<rigkit::ecs::CViewTarget>(entity)) {
		return false;
	}
	const auto& vt = reg.get<rigkit::ecs::CViewTarget>(entity);
	if (!vt.enabled) {
		return false;
	}
	// Feedback cycle guard: if this view is already on the render stack, keep
	// the previous frame's published texture and skip recursion.
	if (textures.isRendering(entity)) {
		return textures.find(entity).valid();
	}

	const auto passList = passes.snapshot();
	if (passList.empty()) {
		return false;
	}

	int designW = 0, designH = 0, fbW = 0, fbH = 0;
	engine.getPresentSize(designW, designH, fbW, fbH);
	const int fallbackW = fbW > 0 ? fbW : std::max(1, engine.getWindowWidth());
	const int fallbackH = fbH > 0 ? fbH : std::max(1, engine.getWindowHeight());

	int reqW = overrideW;
	int reqH = overrideH;
	if (reqW <= 0 || reqH <= 0) {
		int demW = 0, demH = 0;
		if (textures.isDemanded(entity, demW, demH) && vt.autoResize && demW > 0 && demH > 0) {
			reqW = demW;
			reqH = demH;
		}
	}
	if (reqW <= 0) {
		reqW = vt.width > 0 ? vt.width : fallbackW;
	}
	if (reqH <= 0) {
		reqH = vt.height > 0 ? vt.height : fallbackH;
	}

	const auto& caps = backend->caps();
	const int maxTex = caps.maxTextureSize > 0 ? std::min(4096, caps.maxTextureSize) : 4096;
	const int targetW = clampDim(reqW, maxTex);
	const int targetH = clampDim(reqH, maxTex);

	TargetDesc want;
	want.w = targetW;
	want.h = targetH;
	want.colorFmt = (vt.hdr && caps.floatColorTargets) ? PixelFormat::Rgba16f : PixelFormat::Rgba8;
	want.filter = TexFilter::Linear;
	want.depth = vt.depth;
	want.sampleableDepth = vt.depth && vt.sampleableDepth;
	want.samples = (vt.samples > 1 && caps.msaa) ? vt.samples : 0;

	const uint32_t key = entityKey(entity);
	auto& entry = m_targets[key];
	if (!entry.target || descNeedsRecreate(entry.desc, want)) {
		if (entry.target) {
			backend->destroyTarget(entry.target);
		}
		entry.target = backend->createTarget(want);
		entry.desc = want;
	} else if (entry.desc.w != want.w || entry.desc.h != want.h) {
		if (backend->resizeTarget(entry.target, want.w, want.h)) {
			entry.desc.w = want.w;
			entry.desc.h = want.h;
		}
	}
	if (!entry.target) {
		return false;
	}

	const float clearRgba[4] = {vt.clearRgba.r, vt.clearRgba.g, vt.clearRgba.b, vt.clearRgba.a};
	ViewRenderContext ctx;
	ctx.engine = &engine;
	ctx.backend = backend;
	ctx.width = targetW;
	ctx.height = targetH;
	ctx.layerMask = vt.layerMask;
	ctx.frameStamp = textures.currentFrame();
	ctx.hasDepth = want.depth;
	ctx.depthCleared = false;

	textures.pushRendering(entity);
	const bool ok = backend->runExternalPass(entry.target, clearRgba, [&]() {
		for (const auto& pass : passList) {
			if (pass.fn) {
				pass.fn(ecs, entity, ctx);
			}
		}
		return true;
	});
	textures.popRendering(entity);

	if (!ok) {
		return false;
	}

	PublishedViewTexture pub;
	pub.color = backend->targetColor(entry.target);
	pub.depth = want.sampleableDepth ? backend->targetDepth(entry.target) : TextureHandle{};
	pub.width = targetW;
	pub.height = targetH;
	pub.yOrigin = TextureYOrigin::BottomLeft;
	pub.frameStamp = textures.currentFrame();
	pub.label = entityLabel(reg, entity);
	textures.publish(entity, pub, "color");
	return pub.valid();
}

void ViewTargetManager::presentAll(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs,
								   ViewTextureRegistry& textures, ViewPassRegistry& passes) {
	textures.beginFrame();

	IGpuBackend* backend = gpuBackend(&engine);
	auto& reg = ecs.registry();

	// Collect currently valid, enabled CViewTarget entities.
	std::unordered_set<uint32_t> alive;
	auto view = reg.view<rigkit::ecs::CViewTarget>();
	for (auto entity : view) {
		const auto& vt = view.get<rigkit::ecs::CViewTarget>(entity);
		if (!vt.enabled) {
			continue;
		}
		alive.insert(entityKey(entity));
	}

	// Prune GPU targets & published entries for removed or disabled CViewTarget entities.
	for (auto it = m_targets.begin(); it != m_targets.end();) {
		if (alive.count(it->first) == 0) {
			if (backend && backend->ready() && it->second.target) {
				backend->destroyTarget(it->second.target);
			}
			textures.unpublish(static_cast<entt::entity>(it->first));
			it = m_targets.erase(it);
		} else {
			++it;
		}
	}

	if (!backend || !backend->ready()) {
		return;
	}

	for (auto entity : view) {
		const auto& vt = view.get<rigkit::ecs::CViewTarget>(entity);
		if (!vt.enabled) {
			continue;
		}
		int reqW = 0;
		int reqH = 0;
		const bool demanded = textures.isDemanded(entity, reqW, reqH);
		const auto* cam = reg.try_get<rigkit::ecs::CCamera>(entity);
		const bool isPrimaryCamera = cam && cam->active;
		if (!vt.alwaysRender && !demanded && !isPrimaryCamera) {
			continue;
		}
		presentOne(engine, ecs, entity, textures, passes, vt.autoResize ? reqW : 0,
				   vt.autoResize ? reqH : 0);
	}
}

bool ViewTargetManager::blitPrimaryToScreen(rigkit::RigKitEngine& engine, rigkit::MEcs& ecs,
											const ViewTextureRegistry& textures) const {
	IGpuBackend* backend = gpuBackend(&engine);
	if (!backend || !backend->ready()) {
		return false;
	}
	auto& reg = ecs.registry();
	entt::entity primary = entt::null;
	for (auto e : reg.view<rigkit::ecs::CCamera, rigkit::ecs::CViewTarget>()) {
		if (reg.get<rigkit::ecs::CCamera>(e).active &&
			reg.get<rigkit::ecs::CViewTarget>(e).enabled) {
			primary = e;
			break;
		}
	}
	if (primary == entt::null) {
		for (auto e : reg.view<rigkit::ecs::CViewTarget>()) {
			if (reg.get<rigkit::ecs::CViewTarget>(e).enabled) {
				primary = e;
				break;
			}
		}
	}
	if (primary == entt::null) {
		return false;
	}
	const PublishedViewTexture pub = textures.find(primary);
	if (!pub.valid()) {
		return false;
	}
	return backend->blitToScreen(pub.color, pub.yOrigin);
}

void registerViewTargetManager(rigkit::RigKitEngine* engine, ViewTargetManager* mgr) {
	std::lock_guard<std::mutex> lock(g_mgrMu);
	if (!engine) {
		g_mgrFallback = mgr;
		return;
	}
	if (!mgr) {
		auto it = g_mgrByEngine.find(engine);
		if (it == g_mgrByEngine.end()) {
			return;
		}
		ViewTargetManager* removed = it->second;
		g_mgrByEngine.erase(it);
		if (g_mgrFallback == removed) {
			g_mgrFallback = g_mgrByEngine.empty() ? nullptr : g_mgrByEngine.begin()->second;
		}
		return;
	}
	g_mgrByEngine[engine] = mgr;
	g_mgrFallback = mgr;
}

ViewTargetManager* viewTargetManager(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(g_mgrMu);
	if (engine) {
		auto it = g_mgrByEngine.find(engine);
		if (it != g_mgrByEngine.end()) {
			return it->second;
		}
	}
	return g_mgrFallback;
}

} // namespace rendering
} // namespace rigkit
