#pragma once

/**
 * @file
 * @brief Typed uniform / sampler table for shader passes.
 * @details Callers never invoke `glUniform*` or `glActiveTexture`. The active
 * `IGpuBackend` applies entries when running a pass.
 */

#include "GpuHandles.h"

#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {
namespace rendering {

enum class ParamKind : uint8_t {
	Float = 0,
	Int,
	Vec2,
	Vec3,
	Vec4,
	Mat3,
	Mat4,
	FloatArray,
	Vec2Array,
	Vec3Array,
	Vec4Array,
	Texture
};

struct ParamEntry {
	std::string name;
	ParamKind kind = ParamKind::Float;
	float f[16] = {};
	int i = 0;
	TextureHandle tex{};
	int slot = 0;
	std::vector<float> arr;
	int count = 0;
};

/**
 * @brief Named parameters for one fullscreen / geometry pass.
 */
class ParamBuf {
  public:
	void clear();

	void setFloat(const char* name, float v);
	void setInt(const char* name, int v);
	void setVec2(const char* name, float x, float y);
	void setVec3(const char* name, float x, float y, float z);
	void setVec4(const char* name, float x, float y, float z, float w);
	/** @brief Column-major 3x3 (9 floats). */
	void setMat3(const char* name, const float* m9);
	/** @brief Column-major 4x4 (16 floats). */
	void setMat4(const char* name, const float* m16);
	void setFloatArray(const char* name, const float* data, int count);
	void setVec2Array(const char* name, const float* data, int count);
	void setVec3Array(const char* name, const float* data, int count);
	void setVec4Array(const char* name, const float* data, int count);
	void setTexture(const char* name, TextureHandle tex, int slot = 0);

	const std::vector<ParamEntry>& entries() const { return m_entries; }

  private:
	ParamEntry& upsert(const char* name, ParamKind kind);
	std::vector<ParamEntry> m_entries;
};

} // namespace rendering
} // namespace rigkit
