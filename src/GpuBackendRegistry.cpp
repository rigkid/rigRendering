#include "IGpuBackend.h"

#include "core/RigKitEngine.h"

#include <mutex>
#include <unordered_map>

namespace rigkit {
namespace rendering {
namespace {

std::mutex g_mu;
std::unordered_map<rigkit::RigKitEngine*, IGpuBackend*> g_byEngine;
IGpuBackend* g_fallback = nullptr;

} // namespace

void registerGpuBackend(rigkit::RigKitEngine* engine, IGpuBackend* backend) {
	std::lock_guard<std::mutex> lock(g_mu);
	if (!engine) {
		g_fallback = backend;
		return;
	}
	if (!backend) {
		auto it = g_byEngine.find(engine);
		if (it == g_byEngine.end()) {
			return;
		}
		IGpuBackend* removed = it->second;
		g_byEngine.erase(it);
		// The owning leaf destroys the backend after unregistering; never hand it out again.
		if (g_fallback == removed) {
			g_fallback = g_byEngine.empty() ? nullptr : g_byEngine.begin()->second;
		}
		return;
	}
	g_byEngine[engine] = backend;
	g_fallback = backend;
}

IGpuBackend* gpuBackend(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(g_mu);
	if (engine) {
		auto it = g_byEngine.find(engine);
		if (it != g_byEngine.end()) {
			return it->second;
		}
	}
	return g_fallback;
}

IGpuBackend* gpuBackend() {
	return gpuBackend(nullptr);
}

} // namespace rendering
} // namespace rigkit
