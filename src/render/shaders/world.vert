#version 450
#extension GL_EXT_multiview : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aN;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aCol;
layout(location = 4) in uvec4 aMat;
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vN;
layout(location = 2) out vec2 vUv;
layout(location = 3) out vec4 vCol;
layout(location = 4) flat out uvec4 vMat;
layout(location = 5) flat out vec3 vEye;
void main() {
    vPos = aPos;
    vN = aN.xyz;
    vUv = aUv;
    vCol = vec4(aCol.rgb * aCol.rgb, aCol.a);
    vMat = aMat;
    vEye = F.eye[gl_ViewIndex].xyz;
    gl_Position = F.viewProj[gl_ViewIndex] * vec4(MIRROR == 1 ? reflectPoint(aPos) : aPos, 1.0);
}
