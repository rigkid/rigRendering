#pragma once

#include "core/pack/IPack.h"
#include "ecs/PropertyReflection.h"
#include "SViewTargetPresent.h"
#include "ShaderLibrary.h"
#include "ViewPassRegistry.h"
#include "ViewTextureRegistry.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace rigkit {

/**
 * @brief Persistent user shader preferences (`MSettings` section `"rigRendering.shaders"`).
 * @details Extra shader roots are checked ahead of `<exeDir>/data/shaders` (and scanned by
 * ISF/shader browsers). Separate multiple paths with `;` or newlines.
 */
struct ShaderPreferences {
	std::string extraSearchPaths;
	bool hotReload = true;

	std::vector<sProp> GetProperties() {
		return {
			{1, "Extra Shader Paths (;)", EPT_STRING, &extraSearchPaths},
			{2, "Hot Reload Shaders", EPT_BOOL, &hotReload},
		};
	}
};

/**
 * @brief Backend-agnostic GPU surface / shader / blit trunk.
 * @details Registers no GL. Leaves (**rigGL**, later **rigVulkan**) register an
 * `IGpuBackend` during their setup. Owns the per-engine `ShaderLibrary` instance
 * and registers `Preferences > Shaders` in `MSettings`.
 */
class rigRendering : public IPack {
  public:
	rigRendering();
	~rigRendering() override;
	bool init() override;
	void setup() override;
	void cleanup() override;

	const ShaderPreferences& shaderPreferences() const { return m_shaderPrefs; }
	/**
	 * @brief Update extra shader search paths (`;` or newline separated) and reapply roots.
	 * @details Useful for CLI flags, tests, or host preference bridges.
	 */
	void setExtraSearchPaths(std::string raw);

  private:
	void applyShaderPreferences();

	std::unique_ptr<rigkit::rendering::ShaderLibrary> m_shaderLibrary;
	std::unique_ptr<rigkit::rendering::ViewTextureRegistry> m_viewTextures;
	std::unique_ptr<rigkit::rendering::ViewPassRegistry> m_viewPasses;
	std::unique_ptr<rigkit::rendering::ViewTargetManager> m_viewTargetMgr;
	ShaderPreferences m_shaderPrefs;
	std::vector<std::string> m_appliedExtraPaths;
};

} // namespace rigkit

namespace rigkit {
namespace rendering {

/**
 * @brief Ordered extra shader roots configured via `MSettings` (`rigRendering.shaders`).
 * @details Empty when no extra roots are configured or `rigRendering` is not registered.
 */
std::vector<std::string> extraShaderSearchPaths(rigkit::RigKitEngine* engine);

/**
 * @brief Monotonic revision bumped whenever `rigRendering.shaders` search paths change.
 * @details Host asset browsers can poll this in `update()` to refresh `rigAssetLib::Catalog`
 * roots when the user edits `Preferences > Shaders` at runtime.
 */
uint64_t shaderSearchPathsEpoch(rigkit::RigKitEngine* engine = nullptr);

} // namespace rendering
} // namespace rigkit
