#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigRendering/src/rigRendering.h"

#include <spdlog/spdlog.h>

namespace rr = rig::rendering;

namespace {

// Clip-space x, y then r, g, b per vertex - matches the attribs order below.
constexpr float kTriangle[] = {
	0.0f,  0.8f,  1.0f,	 0.42f, 0.21f, // top
	-0.7f, -0.6f, 0.21f, 0.8f,	0.58f, // bottom left
	0.7f,  -0.6f, 0.24f, 0.45f, 1.0f,  // bottom right
};

constexpr const char* kVertEs100 = R"(#version 100
attribute vec2 aPos;
attribute vec3 aColor;
uniform float uTime;
varying vec3 vColor;
void main() {
	float c = cos(uTime);
	float s = sin(uTime);
	gl_Position = vec4(c * aPos.x - s * aPos.y, s * aPos.x + c * aPos.y, 0.0, 1.0);
	vColor = aColor;
}
)";

constexpr const char* kFragEs100 = R"(#version 100
precision mediump float;
varying vec3 vColor;
void main() {
	gl_FragColor = vec4(vColor, 1.0);
}
)";

constexpr const char* kVertGl330 = R"(#version 330 core
in vec2 aPos;
in vec3 aColor;
uniform float uTime;
out vec3 vColor;
void main() {
	float c = cos(uTime);
	float s = sin(uTime);
	gl_Position = vec4(c * aPos.x - s * aPos.y, s * aPos.x + c * aPos.y, 0.0, 1.0);
	vColor = aColor;
}
)";

constexpr const char* kFragGl330 = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
	fragColor = vec4(vColor, 1.0);
}
)";

} // namespace

void RenderingApp::setup() {
	spdlog::info("example-rendering - geometry pass into a target, then blitToScreen");
	if (auto* packs = m_engine->getPackManager()) {
		packs->registerPack<rigkit::rigComponent>();
		packs->registerPack<rigkit::rigRendering>();
		packs->registerPack<rigkit::rigGL>();
		packs->initAll();
		packs->setupAll();
	}

	m_pass.shader.name = "example-rendering.triangle";
	m_pass.shader.vertEs100 = kVertEs100;
	m_pass.shader.fragEs100 = kFragEs100;
	m_pass.shader.vertGl330 = kVertGl330;
	m_pass.shader.fragGl330 = kFragGl330;
	m_pass.shader.attribs = {{"aPos", 2}, {"aColor", 3}};
	m_pass.verts = kTriangle;
	m_pass.vertexCount = 3;
	m_pass.clearRgba[0] = 0.12f;
	m_pass.clearRgba[1] = 0.14f;
	m_pass.clearRgba[2] = 0.18f;
	m_pass.clearRgba[3] = 1.0f;
}

void RenderingApp::draw() {
	auto* gpu = rr::gpuBackend(m_engine);
	if (!gpu || !gpu->ready()) {
		return;
	}
	const int w = window().width;
	const int h = window().height;
	if (w <= 0 || h <= 0) {
		return;
	}
	if (!m_target) {
		m_target = gpu->createTarget(w, h);
	} else if (w != m_targetW || h != m_targetH) {
		gpu->resizeTarget(m_target, w, h);
	}
	m_targetW = w;
	m_targetH = h;

	m_pass.params.setFloat("uTime", m_time);
	if (gpu->runGeometryPass(m_target, m_pass)) {
		gpu->blitToScreen(gpu->targetColor(m_target), rr::TextureYOrigin::BottomLeft);
	}
}

void RenderingApp::exit() {
	if (auto* gpu = rr::gpuBackend(m_engine)) {
		gpu->destroyTarget(m_target);
	}
}
