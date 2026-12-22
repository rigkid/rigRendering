#include "ViewTextureRegistry.h"

#include "core/RigKitEngine.h"

#include <algorithm>

namespace rigkit {
namespace rendering {

namespace {

std::mutex g_regMu;
std::unordered_map<rigkit::RigKitEngine*, ViewTextureRegistry*> g_regByEngine;
ViewTextureRegistry* g_regFallback = nullptr;

uint32_t entityKey(entt::entity e) {
	return static_cast<uint32_t>(entt::to_integral(e));
}

} // namespace

uint64_t ViewTextureRegistry::beginFrame() {
	std::lock_guard<std::mutex> lock(m_mu);
	++m_frameStamp;
	// Prune demands older than 1 frame so unviewed targets stop rendering.
	for (auto it = m_demands.begin(); it != m_demands.end();) {
		if (m_frameStamp > it->second.frame + 1) {
			it = m_demands.erase(it);
		} else {
			++it;
		}
	}
	return m_frameStamp;
}

uint64_t ViewTextureRegistry::currentFrame() const {
	std::lock_guard<std::mutex> lock(m_mu);
	return m_frameStamp;
}

void ViewTextureRegistry::publish(entt::entity entity, const PublishedViewTexture& tex,
								  std::string_view slot) {
	if (entity == entt::null) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	SlotKey key{entityKey(entity), slot.empty() ? std::string("color") : std::string(slot)};
	if (!tex.valid()) {
		m_entries.erase(key);
		return;
	}
	PublishedViewTexture stored = tex;
	if (stored.frameStamp == 0) {
		stored.frameStamp = m_frameStamp;
	}
	m_entries[std::move(key)] = std::move(stored);
}

void ViewTextureRegistry::unpublish(entt::entity entity, std::string_view slot) {
	if (entity == entt::null) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	const uint32_t id = entityKey(entity);
	if (slot.empty()) {
		for (auto it = m_entries.begin(); it != m_entries.end();) {
			if (it->first.entity == id) {
				it = m_entries.erase(it);
			} else {
				++it;
			}
		}
		m_demands.erase(id);
		return;
	}
	m_entries.erase(SlotKey{id, std::string(slot)});
}

PublishedViewTexture ViewTextureRegistry::find(entt::entity entity, std::string_view slot) const {
	if (entity == entt::null) {
		return {};
	}
	std::lock_guard<std::mutex> lock(m_mu);
	SlotKey key{entityKey(entity), slot.empty() ? std::string("color") : std::string(slot)};
	auto it = m_entries.find(key);
	if (it == m_entries.end()) {
		return {};
	}
	return it->second;
}

std::vector<PublishedViewEntry> ViewTextureRegistry::listEntries(
	std::string_view slotFilter) const {
	std::lock_guard<std::mutex> lock(m_mu);
	std::vector<PublishedViewEntry> out;
	out.reserve(m_entries.size());
	for (const auto& kv : m_entries) {
		if (!kv.second.valid()) {
			continue;
		}
		if (!slotFilter.empty() && kv.first.slot != slotFilter) {
			continue;
		}
		out.push_back({static_cast<entt::entity>(kv.first.entity), kv.first.slot, kv.second});
	}
	std::sort(out.begin(), out.end(), [](const PublishedViewEntry& a, const PublishedViewEntry& b) {
		if (a.entity != b.entity) {
			return entt::to_integral(a.entity) < entt::to_integral(b.entity);
		}
		return a.slot < b.slot;
	});
	return out;
}

void ViewTextureRegistry::markDemanded(entt::entity entity, int reqW, int reqH) {
	if (entity == entt::null) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	auto& d = m_demands[entityKey(entity)];
	if (d.frame != m_frameStamp) {
		d.frame = m_frameStamp;
		d.reqW = std::max(0, reqW);
		d.reqH = std::max(0, reqH);
	} else {
		d.reqW = std::max(d.reqW, reqW);
		d.reqH = std::max(d.reqH, reqH);
	}
}

bool ViewTextureRegistry::isDemanded(entt::entity entity, int& outReqW, int& outReqH) const {
	outReqW = 0;
	outReqH = 0;
	if (entity == entt::null) {
		return false;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	auto it = m_demands.find(entityKey(entity));
	if (it == m_demands.end()) {
		return false;
	}
	if (m_frameStamp > it->second.frame + 1) {
		return false;
	}
	outReqW = it->second.reqW;
	outReqH = it->second.reqH;
	return true;
}

void ViewTextureRegistry::pushRendering(entt::entity entity) {
	if (entity == entt::null) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	m_rendering.insert(entityKey(entity));
}

void ViewTextureRegistry::popRendering(entt::entity entity) {
	if (entity == entt::null) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	m_rendering.erase(entityKey(entity));
}

bool ViewTextureRegistry::isRendering(entt::entity entity) const {
	if (entity == entt::null) {
		return false;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	return m_rendering.count(entityKey(entity)) > 0;
}

void ViewTextureRegistry::clear() {
	std::lock_guard<std::mutex> lock(m_mu);
	m_entries.clear();
	m_demands.clear();
	m_rendering.clear();
}

void registerViewTextureRegistry(rigkit::RigKitEngine* engine, ViewTextureRegistry* registry) {
	std::lock_guard<std::mutex> lock(g_regMu);
	if (!engine) {
		g_regFallback = registry;
		return;
	}
	if (!registry) {
		auto it = g_regByEngine.find(engine);
		if (it == g_regByEngine.end()) {
			return;
		}
		ViewTextureRegistry* removed = it->second;
		g_regByEngine.erase(it);
		if (g_regFallback == removed) {
			g_regFallback = g_regByEngine.empty() ? nullptr : g_regByEngine.begin()->second;
		}
		return;
	}
	g_regByEngine[engine] = registry;
	g_regFallback = registry;
}

ViewTextureRegistry* viewTextureRegistry(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(g_regMu);
	if (engine) {
		auto it = g_regByEngine.find(engine);
		if (it != g_regByEngine.end()) {
			return it->second;
		}
	}
	return g_regFallback;
}

} // namespace rendering
} // namespace rigkit
