#pragma once

#include "core/pack/IPack.h"

namespace rigkit {

/**
 * @brief Backend-agnostic GPU surface / shader / blit trunk.
 * @details Registers no GL. Leaves (**rigGL**, later **rigVulkan**) register an
 * `IGpuBackend` during their setup.
 */
class rigRendering : public IPack {
  public:
	rigRendering();
	bool init() override;
	void setup() override;
};

} // namespace rigkit
