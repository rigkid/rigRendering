#include "ViewPassRegistry.h"

#include "core/RigKitEngine.h"

#include <algorithm>
#include <unordered_map>

namespace rigkit {
namespace rendering {

namespace {

std::mutex g_passMu;
std::unordered_map<rigkit::RigKitEngine*, ViewPassRegistry*> g_passByEngine;
ViewPassRegistry* g_passFallback = nullptr;

} // namespace

void ViewPassRegistry::registerPass(std::string name, int order, ViewPassFn fn) {
	if (name.empty() || !fn) {
		return;
	}
	std::lock_guard<std::mutex> lock(m_mu);
	for (auto& p : m_passes) {
		if (p.name == name) {
			p.order = order;
			p.fn = std::move(fn);
			std::stable_sort(
				m_passes.begin(), m_passes.end(),
				[](const ViewPassEntry& a, const ViewPassEntry& b) { return a.order < b.order; });
			return;
		}
	}
	m_passes.push_back({std::move(name), order, std::move(fn)});
	std::stable_sort(
		m_passes.begin(), m_passes.end(),
		[](const ViewPassEntry& a, const ViewPassEntry& b) { return a.order < b.order; });
}

void ViewPassRegistry::unregisterPass(std::string_view name) {
	std::lock_guard<std::mutex> lock(m_mu);
	m_passes.erase(std::remove_if(m_passes.begin(), m_passes.end(),
								  [name](const ViewPassEntry& p) { return p.name == name; }),
				   m_passes.end());
}

std::vector<ViewPassEntry> ViewPassRegistry::snapshot() const {
	std::lock_guard<std::mutex> lock(m_mu);
	return m_passes;
}

void ViewPassRegistry::clear() {
	std::lock_guard<std::mutex> lock(m_mu);
	m_passes.clear();
}

void registerViewPassRegistry(rigkit::RigKitEngine* engine, ViewPassRegistry* registry) {
	std::lock_guard<std::mutex> lock(g_passMu);
	if (!engine) {
		g_passFallback = registry;
		return;
	}
	if (!registry) {
		auto it = g_passByEngine.find(engine);
		if (it == g_passByEngine.end()) {
			return;
		}
		ViewPassRegistry* removed = it->second;
		g_passByEngine.erase(it);
		if (g_passFallback == removed) {
			g_passFallback = g_passByEngine.empty() ? nullptr : g_passByEngine.begin()->second;
		}
		return;
	}
	g_passByEngine[engine] = registry;
	g_passFallback = registry;
}

ViewPassRegistry* viewPassRegistry(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(g_passMu);
	if (engine) {
		auto it = g_passByEngine.find(engine);
		if (it != g_passByEngine.end()) {
			return it->second;
		}
	}
	return g_passFallback;
}

} // namespace rendering
} // namespace rigkit
