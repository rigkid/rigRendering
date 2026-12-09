#pragma once

#include "core/U_core.h"
#include "packs/rigRendering/src/IGpuBackend.h"

/**
 * @brief Spins a colored triangle through the rigRendering trunk.
 * @details App code only sees opaque handles and `IGpuBackend`; the GL calls live in
 * the rigGL leaf. Draws into an offscreen target, then presents it with blitToScreen.
 */
class RenderingApp : public rigkit::IApp {
  public:
	void setup() override;
	void update(float dt) override { m_time += dt; }
	void draw() override;
	void exit() override;

  private:
	rig::rendering::GeometryPassDesc m_pass;
	rig::rendering::TargetHandle m_target{};
	int m_targetW = 0;
	int m_targetH = 0;
	float m_time = 0.f;
};
