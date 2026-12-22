#pragma once

/**
 * @file
 * @brief CPU SVG/CSS Compositing-1 blend for `ecs::BlendMode`.
 * @details Single source of truth for pixel layer and compositor CPU paths.
 */

#include "CRenderBlend.h"

#include <cstdint>
#include <vector>

namespace rigkit {
namespace rendering {

/** @brief Blend one premultiplied-style source-over pixel into @p dst. */
void blendPixel(uint8_t* dst, const uint8_t* src, rigkit::ecs::BlendMode mode, float opacity);

/**
 * @brief Blend @p src (srcW x srcH) onto @p dst (w x h), optionally masked.
 */
void blendLayerCpu(std::vector<uint8_t>& dst, int w, int h, const uint8_t* src, int srcW, int srcH,
				   rigkit::ecs::BlendMode mode, float opacity, const uint8_t* mask = nullptr,
				   int maskW = 0, int maskH = 0, bool invertMask = false, bool maskIsAlpha = false,
				   const uint8_t* clip = nullptr, int clipW = 0, int clipH = 0);

float sampleMaskLumaOrAlpha(const uint8_t* rgba, int w, int h, int x, int y, bool fromAlpha);

} // namespace rendering
} // namespace rigkit
