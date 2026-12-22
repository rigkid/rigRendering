#include "BlendPass.h"

#include "ShaderLibrary.h"

namespace rigkit {
namespace rendering {
namespace {

ShaderSource loadBlendSource() {
	if (ShaderLibrary* lib = shaderLibrary()) {
		return lib->loadPass("rigRendering/blend");
	}
	ShaderLibrary local;
	return local.loadPass("rigRendering/blend");
}

} // namespace

ShaderSource blendShader() {
	return loadBlendSource();
}

const char* blendFragEs100() {
	static std::string s_es;
	s_es = loadBlendSource().fragEs100;
	return s_es.c_str();
}

const char* blendFragGl330() {
	static std::string s_gl;
	s_gl = loadBlendSource().fragGl330;
	return s_gl.c_str();
}

bool blendCurrentOver(SurfacePingPong& gpu, TextureHandle overlay, rigkit::ecs::BlendMode mode,
					  float opacity, TextureHandle mask, bool invertMask, bool maskFromAlpha) {
	if (!gpu.valid() || !overlay) {
		return false;
	}
	const ShaderSource shader = blendShader();
	if (shader.fragEs100.empty() && shader.fragGl330.empty()) {
		return false;
	}
	ParamBuf params;
	params.setInt("uMode", static_cast<int>(mode));
	params.setFloat("uOpacity", opacity);
	params.setInt("uHasMask", mask.valid() ? 1 : 0);
	params.setInt("uInvertMask", invertMask ? 1 : 0);
	params.setInt("uMaskFromAlpha", maskFromAlpha ? 1 : 0);
	return gpu.runPass3(shader, overlay, mask, params);
}

} // namespace rendering
} // namespace rigkit
