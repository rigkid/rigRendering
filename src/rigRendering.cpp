#include "rigRendering.h"

#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigRendering::rigRendering() : IPack("rigRendering") {}

bool rigRendering::init() {
	spdlog::info("[rigRendering] init");
	return true;
}

void rigRendering::setup() {
	if (!getEngine()) {
		return;
	}
	spdlog::info("[rigRendering] setup (backend from leaf packs)");
}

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
