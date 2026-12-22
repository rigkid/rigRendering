#include "ParamBuf.h"

#include <cstring>

namespace rigkit {
namespace rendering {

void ParamBuf::clear() {
	m_entries.clear();
}

ParamEntry& ParamBuf::upsert(const char* name, ParamKind kind) {
	for (auto& e : m_entries) {
		if (e.name == name) {
			e.kind = kind;
			return e;
		}
	}
	ParamEntry e;
	e.name = name ? name : "";
	e.kind = kind;
	m_entries.push_back(std::move(e));
	return m_entries.back();
}

void ParamBuf::setFloat(const char* name, float v) {
	auto& e = upsert(name, ParamKind::Float);
	e.f[0] = v;
}

void ParamBuf::setInt(const char* name, int v) {
	auto& e = upsert(name, ParamKind::Int);
	e.i = v;
}

void ParamBuf::setVec2(const char* name, float x, float y) {
	auto& e = upsert(name, ParamKind::Vec2);
	e.f[0] = x;
	e.f[1] = y;
}

void ParamBuf::setVec3(const char* name, float x, float y, float z) {
	auto& e = upsert(name, ParamKind::Vec3);
	e.f[0] = x;
	e.f[1] = y;
	e.f[2] = z;
}

void ParamBuf::setVec4(const char* name, float x, float y, float z, float w) {
	auto& e = upsert(name, ParamKind::Vec4);
	e.f[0] = x;
	e.f[1] = y;
	e.f[2] = z;
	e.f[3] = w;
}

void ParamBuf::setMat3(const char* name, const float* m9) {
	auto& e = upsert(name, ParamKind::Mat3);
	if (m9) {
		std::memcpy(e.f, m9, sizeof(float) * 9);
	}
}

void ParamBuf::setMat4(const char* name, const float* m16) {
	auto& e = upsert(name, ParamKind::Mat4);
	if (m16) {
		std::memcpy(e.f, m16, sizeof(float) * 16);
	}
}

void ParamBuf::setFloatArray(const char* name, const float* data, int count) {
	auto& e = upsert(name, ParamKind::FloatArray);
	e.count = (data && count > 0) ? count : 0;
	e.arr.assign(e.count ? data : nullptr, e.count ? data + e.count : nullptr);
}

void ParamBuf::setVec2Array(const char* name, const float* data, int count) {
	auto& e = upsert(name, ParamKind::Vec2Array);
	e.count = (data && count > 0) ? count : 0;
	e.arr.assign(e.count ? data : nullptr, e.count ? data + e.count * 2 : nullptr);
}

void ParamBuf::setVec3Array(const char* name, const float* data, int count) {
	auto& e = upsert(name, ParamKind::Vec3Array);
	e.count = (data && count > 0) ? count : 0;
	e.arr.assign(e.count ? data : nullptr, e.count ? data + e.count * 3 : nullptr);
}

void ParamBuf::setVec4Array(const char* name, const float* data, int count) {
	auto& e = upsert(name, ParamKind::Vec4Array);
	e.count = (data && count > 0) ? count : 0;
	e.arr.assign(e.count ? data : nullptr, e.count ? data + e.count * 4 : nullptr);
}

void ParamBuf::setTexture(const char* name, TextureHandle tex, int slot) {
	auto& e = upsert(name, ParamKind::Texture);
	e.tex = tex;
	e.slot = slot;
}

} // namespace rendering
} // namespace rigkit
