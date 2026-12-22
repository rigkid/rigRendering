#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigRendering/src/BlendPass.h"
#include "packs/rigRendering/src/rigRendering.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <spdlog/spdlog.h>
#include <thread>
#include <vector>

namespace rr = rigkit::rendering;
namespace fs = std::filesystem;

namespace {

// Clip-space x, y then r, g, b per vertex - matches the attribs order below.
constexpr float kTriangle[] = {
	0.0f,	0.72f,	0.95f, 0.45f, 0.35f, // top
	-0.78f, -0.62f, 0.35f, 0.85f, 0.55f, // bottom left
	0.78f,	-0.62f, 0.40f, 0.55f, 0.95f, // bottom right
};

void writeTextFileBump(const fs::path& p, const std::string& content, int extraSeconds) {
	std::error_code ec;
	fs::create_directories(p.parent_path(), ec);
	std::ofstream out(p, std::ios::binary | std::ios::trunc);
	out << content;
	out.close();
	const auto now = fs::file_time_type::clock::now();
	fs::last_write_time(p, now + std::chrono::seconds(extraSeconds), ec);
}

} // namespace

void RenderingApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void RenderingApp::setup() {
	spdlog::info("example-rendering - external GLSL shaders, target pass, blitToScreen");
	if (auto* packs = m_engine->getPackManager()) {
		packs->registerPack<rigkit::rigComponent>();
		packs->registerPack<rigkit::rigRendering>();
		packs->registerPack<rigkit::rigGL>();
		packs->initAll();
		packs->setupAll();
	}

	m_shaderOpts.prelude = rr::ShaderPrelude::Raw;
	m_shaderOpts.attribs = {{"aPos", 2}, {"aColor", 3}};

	if (auto* lib = rr::shaderLibrary(m_engine)) {
		m_pass.shader = lib->loadPass("example-rendering/triangle", m_shaderOpts);
	}
	m_pass.verts = kTriangle;
	m_pass.vertexCount = 3;
	m_pass.blend = rr::GeometryBlend::Alpha;
	m_pass.clearRgba[0] = 0.08f;
	m_pass.clearRgba[1] = 0.09f;
	m_pass.clearRgba[2] = 0.12f;
	m_pass.clearRgba[3] = 1.0f;
}

void RenderingApp::update(float dt) {
	m_time += dt;
	if (!m_smoke) {
		m_reloadAccum += dt;
		if (m_reloadAccum >= 0.25f) {
			m_reloadAccum = 0.f;
			if (auto* lib = rr::shaderLibrary(m_engine)) {
				if (lib->reloadModified(rr::gpuBackend(m_engine)) > 0) {
					m_pass.shader = lib->loadPass("example-rendering/triangle", m_shaderOpts);
				}
			}
		}
	}
}

bool RenderingApp::runSmoke() {
	auto* gpu = rr::gpuBackend(m_engine);
	auto* lib = rr::shaderLibrary(m_engine);
	if (!gpu || !gpu->ready() || !lib) {
		spdlog::error("smoke: gpu backend or ShaderLibrary not ready");
		return false;
	}

	// 1. Verify external triangle shader with #include renders non-background pixels.
	rr::TargetHandle t = gpu->createTarget(64, 64);
	if (!t) {
		spdlog::error("smoke: createTarget failed");
		return false;
	}
	m_pass.params.setFloat("uTime", 0.5f);
	if (!gpu->runGeometryPass(t, m_pass)) {
		spdlog::error("smoke: triangle geometry pass failed ({})",
					  gpu->lastShaderError(m_pass.shader.name));
		gpu->destroyTarget(t);
		return false;
	}
	std::vector<uint8_t> rgba;
	if (!gpu->downloadTarget(t, rgba) || rgba.size() != 64u * 64u * 4u) {
		spdlog::error("smoke: downloadTarget failed");
		gpu->destroyTarget(t);
		return false;
	}
	// Center pixel (32, 32) is inside the triangle, far from the dark clear color.
	const size_t center = (32u * 64u + 32u) * 4u;
	if (rgba[center] < 80 && rgba[center + 1] < 80 && rgba[center + 2] < 80) {
		spdlog::error("smoke: triangle did not draw at center ({}, {}, {})", rgba[center],
					  rgba[center + 1], rgba[center + 2]);
		gpu->destroyTarget(t);
		return false;
	}

	// 1b. Verify pack-shipped rigRendering/blend + rigGL/blit shaders compile and run.
	const rr::ShaderSource blendSh = rr::blendShader();
	if (blendSh.fragEs100.empty() || blendSh.fragGl330.empty() || !gpu->compile(blendSh)) {
		spdlog::error("smoke: rigRendering/blend shader failed ({})",
					  gpu->lastShaderError(blendSh.name));
		gpu->destroyTarget(t);
		return false;
	}
	if (!gpu->blitToScreen(gpu->targetColor(t), rr::TextureYOrigin::BottomLeft)) {
		spdlog::error("smoke: rigGL/blit shader failed");
		gpu->destroyTarget(t);
		return false;
	}
	for (const char* unpackId :
		 {"rigGL/unpack_yuy2", "rigGL/unpack_nv12", "rigGL/unpack_depth16"}) {
		const rr::ShaderSource us = lib->loadPass(unpackId);
		if (us.fragEs100.empty() || us.fragGl330.empty() || !gpu->compile(us)) {
			spdlog::error("smoke: {} failed ({})", unpackId, gpu->lastShaderError(us.name));
			gpu->destroyTarget(t);
			return false;
		}
	}

	// 1c. Headless LEDshow smoke: portable shader -> 64x64 TargetHandle -> download -> sample
	// uv_map.
	{
		const rr::ShaderSource ledSh = lib->loadPass("example-rendering/led_pulse");
		if (ledSh.fragEs100.empty() || ledSh.fragGl330.empty()) {
			spdlog::error("smoke: example-rendering/led_pulse failed to load");
			gpu->destroyTarget(t);
			return false;
		}
		rr::PassDesc ledPass;
		ledPass.shader = ledSh;
		ledPass.params.setFloat("TIME", 0.25f);
		ledPass.params.setVec2("RENDERSIZE", 64.0f, 64.0f);
		ledPass.params.setFloat("uBeat", 0.0f);
		ledPass.params.setFloat("uBpm", 120.0f);
		if (!gpu->runPass(t, ledPass)) {
			spdlog::error("smoke: led_pulse pass failed ({})", gpu->lastShaderError(ledSh.name));
			gpu->destroyTarget(t);
			return false;
		}
		std::vector<uint8_t> ledRgba;
		if (!gpu->downloadTarget(t, ledRgba) || ledRgba.size() != 64u * 64u * 4u) {
			spdlog::error("smoke: led_pulse downloadTarget failed");
			gpu->destroyTarget(t);
			return false;
		}
		// Sample a 16-LED virtual strip at y=0.5 across u in [0, 1]; red must ramp up, blue down.
		const size_t leftIdx = (32u * 64u + 2u) * 4u;
		const size_t rightIdx = (32u * 64u + 61u) * 4u;
		if (!(ledRgba[leftIdx] < 40 && ledRgba[rightIdx] > 200 && ledRgba[leftIdx + 2] > 200 &&
			  ledRgba[rightIdx + 2] < 40)) {
			spdlog::error("smoke: led_pulse uv_map sample mismatch L=({},{},{}) R=({},{},{})",
						  ledRgba[leftIdx], ledRgba[leftIdx + 1], ledRgba[leftIdx + 2],
						  ledRgba[rightIdx], ledRgba[rightIdx + 1], ledRgba[rightIdx + 2]);
			gpu->destroyTarget(t);
			return false;
		}
	}

	// 2. Verify fromCode() produces both ES100 and GL330 sources.
	const rr::ShaderSource inlineSrc = rr::ShaderLibrary::fromCode(
		"smoke.fromCode", "void main() { RIG_OUT_COLOR = vec4(1.0, 0.0, 0.0, 1.0); }\n");
	if (inlineSrc.fragEs100.find("#version 100") == std::string::npos ||
		inlineSrc.fragGl330.find("#version 330 core") == std::string::npos) {
		spdlog::error("smoke: fromCode did not stitch ES100 and GL330");
		gpu->destroyTarget(t);
		return false;
	}

	// 3. Isolated temp root: #include + override precedence + hot reload + last-good fallback.
	const fs::path tmpRoot = fs::temp_directory_path() / "rigkit_shader_library_smoke";
	std::error_code ec;
	fs::remove_all(tmpRoot, ec);
	fs::create_directories(tmpRoot / "common", ec);

	writeTextFileBump(tmpRoot / "common" / "color.glsl",
					  "vec4 smokeColor() { return vec4(1.0, 0.0, 0.0, 1.0); }\n", 2);
	writeTextFileBump(tmpRoot / "solid.frag.glsl",
					  "#include \"common/color.glsl\"\n"
					  "void main() { RIG_OUT_COLOR = smokeColor(); }\n",
					  2);
	// Override pair: ES returns green, GL330 returns blue.
	writeTextFileBump(tmpRoot / "override.es.frag",
					  "#version 100\nprecision mediump float;\n"
					  "void main() { gl_FragColor = vec4(0.0, 1.0, 0.0, 1.0); }\n",
					  2);
	writeTextFileBump(tmpRoot / "override.gl330.frag",
					  "#version 330 core\nout vec4 FragColor;\n"
					  "void main() { FragColor = vec4(0.0, 0.0, 1.0, 1.0); }\n",
					  2);

	rr::ShaderLibrary tempLib;
	tempLib.clearSearchRoots();
	tempLib.addSearchRoot(tmpRoot.string());

	const rr::ShaderSource ov = tempLib.loadPass("override");
	if (ov.fragEs100.find("0.0, 1.0, 0.0") == std::string::npos ||
		ov.fragGl330.find("0.0, 0.0, 1.0") == std::string::npos) {
		spdlog::error("smoke: dialect override precedence failed");
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}

	auto samplePixel = [&](const rr::ShaderSource& sh, uint8_t& r, uint8_t& g, uint8_t& b) -> bool {
		rr::PassDesc pd;
		pd.shader = sh;
		if (!gpu->runPass(t, pd)) {
			return false;
		}
		std::vector<uint8_t> px;
		if (!gpu->downloadTarget(t, px) || px.size() < 4u) {
			return false;
		}
		r = px[0];
		g = px[1];
		b = px[2];
		return true;
	};

	uint8_t r = 0, g = 0, b = 0;
	rr::ShaderSource solid = tempLib.loadPass("solid");
	if (!samplePixel(solid, r, g, b) || r < 240 || g > 15 || b > 15) {
		spdlog::error("smoke: initial solid pass expected red, got ({}, {}, {})", r, g, b);
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}

	// Modify included header -> green; reloadModified must pick up transitive #include change.
	writeTextFileBump(tmpRoot / "common" / "color.glsl",
					  "vec4 smokeColor() { return vec4(0.0, 1.0, 0.0, 1.0); }\n", 6);
	if (tempLib.reloadModified(gpu) != 1) {
		spdlog::error("smoke: reloadModified missed transitive #include edit");
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}
	solid = tempLib.loadPass("solid");
	if (!samplePixel(solid, r, g, b) || r > 15 || g < 240 || b > 15) {
		spdlog::error("smoke: reloaded solid pass expected green, got ({}, {}, {})", r, g, b);
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}

	// Break shader -> must keep last-good green program and record an error string.
	writeTextFileBump(tmpRoot / "solid.frag.glsl", "this is not valid GLSL !!!\n", 10);
	if (tempLib.reloadModified(gpu) != 1) {
		spdlog::error("smoke: reloadModified missed broken edit");
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}
	solid = tempLib.loadPass("solid");
	if (!samplePixel(solid, r, g, b) || r > 15 || g < 240 || b > 15) {
		spdlog::error("smoke: broken shader did not keep last-good green ({}, {}, {})", r, g, b);
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}
	if (gpu->lastShaderError(solid.name).empty()) {
		spdlog::error("smoke: broken shader did not record lastShaderError");
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}

	// Fix shader -> blue, and lastShaderError clears.
	writeTextFileBump(tmpRoot / "solid.frag.glsl",
					  "void main() { RIG_OUT_COLOR = vec4(0.0, 0.0, 1.0, 1.0); }\n", 14);
	tempLib.reloadModified(gpu);
	solid = tempLib.loadPass("solid");
	if (!samplePixel(solid, r, g, b) || r > 15 || g > 15 || b < 240) {
		spdlog::error("smoke: recovered shader expected blue, got ({}, {}, {})", r, g, b);
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}
	if (!gpu->lastShaderError(solid.name).empty()) {
		spdlog::error("smoke: recovered shader did not clear lastShaderError");
		gpu->destroyTarget(t);
		fs::remove_all(tmpRoot, ec);
		return false;
	}

	gpu->destroyTarget(t);
	fs::remove_all(tmpRoot, ec);
	spdlog::info("example-rendering --smoke: PASSED (external GLSL, #include, overrides, hot "
				 "reload, last-good fallback)");
	return true;
}

void RenderingApp::draw() {
	auto* gpu = rr::gpuBackend(m_engine);
	if (!gpu || !gpu->ready()) {
		return;
	}
	if (m_smoke && !m_smokeRan) {
		m_smokeRan = true;
		const bool ok = runSmoke();
		std::exit(ok ? 0 : 1);
	}
	// Match the GLFW framebuffer (HiDPI screen pixels), not app.json design size.
	const int w = m_engine->getFramebufferWidth();
	const int h = m_engine->getFramebufferHeight();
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
