#pragma once

#include "core/pack/IPack.h"
#include "ecs/PropertyReflection.h"
#include "ShaderLibrary.h"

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

  private:
	void applyShaderPreferences();

	std::unique_ptr<rig::rendering::ShaderLibrary> m_shaderLibrary;
	ShaderPreferences m_shaderPrefs;
	std::vector<std::string> m_appliedExtraPaths;
};

} // namespace rigkit

namespace rig {
namespace rendering {

/**
 * @brief Ordered extra shader roots configured via `MSettings` (`rigRendering.shaders`).
 * @details Empty when no extra roots are configured or `rigRendering` is not registered.
 */
std::vector<std::string> extraShaderSearchPaths(rigkit::RigKitEngine* engine);

} // namespace rendering
} // namespace rig
