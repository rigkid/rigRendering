#include "common/rotate2d.glsl"

RIG_IN vec2 aPos;
RIG_IN vec3 aColor;
uniform float uTime;
RIG_OUT vec3 vColor;

void main() {
	vec2 p = rigRotate2d(aPos, uTime);
	gl_Position = vec4(p, 0.0, 1.0);
	vColor = aColor;
}
