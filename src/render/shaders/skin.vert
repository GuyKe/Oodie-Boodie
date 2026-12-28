#version 450
#extension GL_EXT_multiview : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(set = 0, binding = 1) uniform Joints { mat4 m[40]; } J;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec2 aUv;
layout(location = 3) in uvec4 aJ;
layout(location = 4) in vec4 aW;
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vN;
layout(location = 2) out vec2 vUv;
layout(location = 3) out vec3 vRest;
layout(location = 5) flat out vec3 vEye;
void main() {
    mat4 m = J.m[aJ.x] * aW.x + J.m[aJ.y] * aW.y + J.m[aJ.z] * aW.z + J.m[aJ.w] * aW.w;
    vPos = (m * vec4(aPos, 1.0)).xyz;
    vN = mat3(m) * aN;
    vUv = aUv;
    vRest = aPos;
    vEye = F.eye[gl_ViewIndex].xyz;
    gl_Position = F.viewProj[gl_ViewIndex] * vec4(MIRROR == 1 ? reflectPoint(vPos) : vPos, 1.0);
}
