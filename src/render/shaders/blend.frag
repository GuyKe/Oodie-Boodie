#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "light.glsl"
layout(set = 0, binding = 4) uniform sampler2DArray uDecal;
layout(set = 0, binding = 5) uniform sampler2D uFont;
layout(set = 0, binding = 9) uniform sampler2DArray uGlobeD;
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vN;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vCol;
layout(location = 4) flat in uvec4 vMat;
layout(location = 5) flat in vec3 vEye;
layout(location = 0) out vec4 oCol;   // premultiplied
void main() {
    mirrorClip(vPos, vEye);
    vec3 eye = MIRROR == 1 ? reflectPoint(vEye) : vEye;
    vec4 t;
    if (vMat.x == 255u) {
        float d = texture(uFont, vUv).r;
        float w = max(fwidth(d) * 0.7, 0.004);
        t = vec4(1.0, 1.0, 1.0, smoothstep(0.5 - w, 0.5 + w, d));
    } else if (vMat.x == 254u) {   // clouds overhead: big ones, eaten at the edges by small ones that drift faster
        float big = texture(uGlobeD, vec3(vUv, 4.0)).r, small = texture(uGlobeD, vec3(vUv.yx * 4.3 + F.misc.y * 0.0011, 4.0)).r;
        t = vec4(vec3(1.0), smoothstep(0.04, 0.85, big * (0.75 + 0.9 * small) + small * 0.16));
    } else t = texture(uDecal, vec3(vUv, float(vMat.x)));
    t.rgb *= vCol.rgb;
    t.a *= vCol.a;
    if (t.a < 0.004) discard;
    if ((vMat.y & 1u) != 0u) {   // light cones, sparks: adds
        float d = distance(vPos, eye);
        float fade = smoothstep(0.15, 0.9, d) * exp(-d * F.fog.w);
        oCol = vec4(t.rgb * t.a * fade * (vMat.w != 0u ? mains(vPos) : 1.0), 0.0);
        return;
    }
    vec3 c = t.rgb;
    if ((vMat.y & 2u) == 0u) { vec3 gn = normalize(vN); c = shade(vPos, gn, gn, eye, t.rgb, (vMat.y & 4u) != 0u ? 0.46 : 0.8, 0.0, 0.0); }
    else c *= 1.0 + float(vMat.z) / 32.0;
    oCol = vec4(finish(c, vPos, eye) * t.a, t.a);
}
