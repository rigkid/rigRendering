#pragma once

#include "core/U_core.h"
#include "packs/rigRendering/src/IGpuBackend.h"
#include "packs/rigRendering/src/ShaderLibrary.h"

/**
 * @brief Spins a colored triangle through the rigRendering trunk using external `.glsl` files.
 * @details App code only sees opaque handles, `ShaderLibrary`, and `IGpuBackend`; the GL calls
 * live in the rigGL leaf. Draws into an offscreen target, then presents it with blitToScreen.
 */
class RenderingApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override;
	void exit() override;

  private:
	bool runSmoke();

	rigkit::rendering::ShaderLoadOptions m_shaderOpts;
	rigkit::rendering::GeometryPassDesc m_pass;
	rigkit::rendering::TargetHandle m_target{};
	int m_targetW = 0;
	int m_targetH = 0;
	float m_time = 0.f;
	float m_reloadAccum = 0.f;
	bool m_smoke = false;
	bool m_smokeRan = false;
};
