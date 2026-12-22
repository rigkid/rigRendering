#include "rigRendering.h"

#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "core/util/AppPaths.h"
#include "core/util/MSettings.h"
#include "ecs/MEcs.h"
#include "ecs/SystemRegistry.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <spdlog/spdlog.h>
#include <unordered_map>

namespace rigkit {

namespace {

struct ExtraPathsEntry {
	std::vector<std::string> paths;
	uint64_t epoch = 0;
};

std::mutex& extraPathsMutex() {
	static std::mutex m;
	return m;
}

std::unordered_map<RigKitEngine*, ExtraPathsEntry>& extraPathsByEngine() {
	static std::unordered_map<RigKitEngine*, ExtraPathsEntry> map;
	return map;
}

std::string trimCopy(const std::string& s) {
	size_t a = 0;
	while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
		++a;
	}
	size_t b = s.size();
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
		--b;
	}
	return s.substr(a, b - a);
}

std::vector<std::string> parseSearchPaths(const std::string& raw) {
	std::vector<std::string> out;
	std::string cur;
	auto flush = [&]() {
		std::string t = trimCopy(cur);
		cur.clear();
		if (!t.empty() && std::find(out.begin(), out.end(), t) == out.end()) {
			out.push_back(std::move(t));
		}
	};
	for (char c : raw) {
		if (c == ';' || c == '\n' || c == '\r') {
			flush();
		} else {
			cur.push_back(c);
		}
	}
	flush();
	return out;
}

std::vector<std::string> envDevRoots() {
	std::vector<std::string> out;
	const char* raw = std::getenv("RIGKIT_SHADER_DEV_ROOTS");
	if (!raw || !*raw) {
		return out;
	}
#if defined(_WIN32)
	const char sep = ';';
#else
	const char sep = ':';
#endif
	std::string cur;
	for (const char* p = raw; *p; ++p) {
		if (*p == sep) {
			std::string t = trimCopy(cur);
			cur.clear();
			if (!t.empty()) {
				out.push_back(std::move(t));
			}
		} else {
			cur.push_back(*p);
		}
	}
	std::string t = trimCopy(cur);
	if (!t.empty()) {
		out.push_back(std::move(t));
	}
	return out;
}

} // namespace

rigRendering::rigRendering() : IPack("rigRendering") {}

rigRendering::~rigRendering() {
	if (auto* eng = getEngine()) {
		if (m_viewTargetMgr) {
			m_viewTargetMgr->releaseAll(rigkit::rendering::gpuBackend(eng));
		}
		if (m_viewTextures) {
			m_viewTextures->clear();
		}
		if (m_viewPasses) {
			m_viewPasses->clear();
		}
		rigkit::rendering::registerViewTargetManager(eng, nullptr);
		rigkit::rendering::registerViewPassRegistry(eng, nullptr);
		rigkit::rendering::registerViewTextureRegistry(eng, nullptr);
		{
			std::lock_guard<std::mutex> lock(extraPathsMutex());
			extraPathsByEngine().erase(eng);
		}
		rigkit::rendering::registerShaderLibrary(eng, nullptr);
	}
}

void rigRendering::cleanup() {
	if (auto* eng = getEngine()) {
		if (m_viewTargetMgr) {
			m_viewTargetMgr->releaseAll(rigkit::rendering::gpuBackend(eng));
		}
		if (m_viewTextures) {
			m_viewTextures->clear();
		}
		if (m_viewPasses) {
			m_viewPasses->clear();
		}
		rigkit::rendering::registerViewTargetManager(eng, nullptr);
		rigkit::rendering::registerViewPassRegistry(eng, nullptr);
		rigkit::rendering::registerViewTextureRegistry(eng, nullptr);
		if (auto* settings = eng->getSettingsManager()) {
			settings->unregisterPreferences("rigRendering.shaders");
		}
		{
			std::lock_guard<std::mutex> lock(extraPathsMutex());
			extraPathsByEngine().erase(eng);
		}
		rigkit::rendering::registerShaderLibrary(eng, nullptr);
	}
}

bool rigRendering::init() {
	spdlog::info("[rigRendering] init");
	return true;
}

void rigRendering::setExtraSearchPaths(std::string raw) {
	m_shaderPrefs.extraSearchPaths = std::move(raw);
	applyShaderPreferences();
}

void rigRendering::applyShaderPreferences() {
	if (!m_shaderLibrary) {
		return;
	}
	m_appliedExtraPaths = parseSearchPaths(m_shaderPrefs.extraSearchPaths);
	if (auto* eng = getEngine()) {
		std::lock_guard<std::mutex> lock(extraPathsMutex());
		auto& entry = extraPathsByEngine()[eng];
		entry.paths = m_appliedExtraPaths;
		++entry.epoch;
	}
	// Rebuild ordered search roots: dev env > user extra paths > <exeDir>/data/shaders.
	m_shaderLibrary->clearSearchRoots();
	for (const std::string& dir : envDevRoots()) {
		m_shaderLibrary->addSearchRoot(dir, false);
	}
	for (const std::string& dir : m_appliedExtraPaths) {
		m_shaderLibrary->addSearchRoot(dir, false);
	}
	const std::string dataDir = appPaths::getDataDir();
	if (!dataDir.empty()) {
		m_shaderLibrary->addSearchRoot(appPaths::joinPath(dataDir, "shaders"), false);
	}
}

void rigRendering::setup() {
	auto* eng = getEngine();
	if (!eng) {
		return;
	}
	if (!m_shaderLibrary) {
		m_shaderLibrary = std::make_unique<rigkit::rendering::ShaderLibrary>();
	}
	if (!m_viewTextures) {
		m_viewTextures = std::make_unique<rigkit::rendering::ViewTextureRegistry>();
	}
	if (!m_viewPasses) {
		m_viewPasses = std::make_unique<rigkit::rendering::ViewPassRegistry>();
	}
	if (!m_viewTargetMgr) {
		m_viewTargetMgr = std::make_unique<rigkit::rendering::ViewTargetManager>();
	}
	rigkit::rendering::registerShaderLibrary(eng, m_shaderLibrary.get());
	rigkit::rendering::registerViewTextureRegistry(eng, m_viewTextures.get());
	rigkit::rendering::registerViewPassRegistry(eng, m_viewPasses.get());
	rigkit::rendering::registerViewTargetManager(eng, m_viewTargetMgr.get());
	if (auto* ecs = eng->getECSManager()) {
		ecs->registerSystem("SViewTargetPresent", SystemPhase::Draw, [this, eng](MEcs& e) {
			if (m_viewTargetMgr && m_viewTextures && m_viewPasses) {
				m_viewTargetMgr->presentAll(*eng, e, *m_viewTextures, *m_viewPasses);
			}
		});
	}
	if (auto* settings = eng->getSettingsManager()) {
		settings->registerPreferences(
			"rigRendering.shaders", "Shaders", &m_shaderPrefs,
			[this]() { applyShaderPreferences(); }, "Rendering");
	}
	applyShaderPreferences();
	spdlog::info("[rigRendering] setup (ShaderLibrary + ViewTextureRegistry ready)");
}

} // namespace rigkit

namespace rigkit {
namespace rendering {

std::vector<std::string> extraShaderSearchPaths(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(rigkit::extraPathsMutex());
	const auto& map = rigkit::extraPathsByEngine();
	if (engine) {
		auto it = map.find(engine);
		return it != map.end() ? it->second.paths : std::vector<std::string>{};
	}
	if (!map.empty()) {
		return map.begin()->second.paths;
	}
	return {};
}

uint64_t shaderSearchPathsEpoch(rigkit::RigKitEngine* engine) {
	std::lock_guard<std::mutex> lock(rigkit::extraPathsMutex());
	const auto& map = rigkit::extraPathsByEngine();
	if (engine) {
		auto it = map.find(engine);
		return it != map.end() ? it->second.epoch : 0;
	}
	if (!map.empty()) {
		return map.begin()->second.epoch;
	}
	return 0;
}

} // namespace rendering
} // namespace rigkit

namespace {
struct rigRenderingRegistrar {
	rigRenderingRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigRendering", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigRendering>());
		});
	}
};
static rigRenderingRegistrar rigRendering_auto_reg;
} // namespace
