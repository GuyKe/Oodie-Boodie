#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "light.glsl"
layout(set = 0, binding = 2) uniform sampler2DArray uMat;
layout(set = 0, binding = 3) uniform sampler2DArray uNrm;
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vN;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vCol;
layout(location = 4) flat in uvec4 vMat;
layout(location = 5) flat in vec3 vEye;
layout(location = 0) out vec4 oCol;
void main() {
    mirrorClip(vPos, vEye);
    vec3 eye = MIRROR == 1 ? reflectPoint(vEye) : vEye;
    vec3 uv = vec3(vUv, float(vMat.x));
    vec3 albedo = texture(uMat, uv).rgb * vCol.rgb;
    float glow = float(vMat.y) / 32.0;
    vec3 c;
    bool lamp = vMat.w != 0u && vMat.y != 0u;   // on the mains
    if (lamp) glow *= mains(vPos);
    if (glow > 1.5 || lamp) { c = albedo * glow; gAir = c * 0.1; }
    else {
        vec3 nr = texture(uNrm, uv).rgb;
        vec3 gn = normalize(vN);
        vec3 n = bump(gn, vPos, vUv, (nr.xy * 2.0 - 1.0));
        c = shade(vPos, gn, n, eye, albedo, nr.z, float(vMat.z) / 255.0, 0.0) + albedo * glow;
    }
    oCol = vec4(finish(c, vPos, eye), 1.0);
}
