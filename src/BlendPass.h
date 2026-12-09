#pragma once

/**
 * @file
 * @brief GPU blend pass over `IGpuBackend` for `ecs::BlendMode`.
 */

#include "CRenderBlend.h"
#include "GpuHandles.h"
#include "IGpuBackend.h"
#include "SurfacePingPong.h"

namespace rig {
namespace rendering {

/**
 * @brief Blend @p overlay over the resident ping-pong slot with @p mode / @p opacity.
 * @details Optional @p mask gates the write. Leaves the blend result resident.
 */
bool blendCurrentOver(SurfacePingPong& gpu, TextureHandle overlay, rigkit::ecs::BlendMode mode,
					  float opacity, TextureHandle mask = {}, bool invertMask = false,
					  bool maskFromAlpha = false);

/** @brief Shader bodies for the 18-mode blend pass (shared with compositor adopters). */
const char* blendFragEs100();
const char* blendFragGl330();

} // namespace rendering
} // namespace rig
