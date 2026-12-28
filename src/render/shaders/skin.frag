#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "light.glsl"
layout(set = 1, binding = 0) uniform sampler2D uTex[3];   // colour, normal, glow
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vN;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec3 vRest;
layout(location = 5) flat in vec3 vEye;
layout(location = 0) out vec4 oCol;
float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float vnoise(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x), mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x), mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
void main() {
    mirrorClip(vPos, vEye);
    vec3 eye = MIRROR == 1 ? reflectPoint(vEye) : vEye;
    vec3 albedo = texture(uTex[0], vUv).rgb * P.tint.rgb;
    vec2 nt = texture(uTex[1], vUv).xy * 2.0 - 1.0;
    // skin that was pulled together on a wound has no normal: use the face's, and show torn flesh
    float ln = length(vN), raw = 1.0 - smoothstep(0.25, 0.7, ln / max(P.params.w, 0.01));
    vec3 fn = normalize(cross(dFdx(vPos), dFdy(vPos)));
    if (dot(fn, eye - vPos) < 0.0) fn = -fn;
    vec3 gn = ln > 1e-3 ? vN / ln : fn;
    vec3 n = raw > 0.5 ? gn : bump(gn, vPos, vUv, nt);
    float rough = 0.78 - P.params.z * 0.45;
    float fuzz = P.params.x * (1.0 - raw);   // wet or torn skin has no soft rim
    if (P.params.y > 0.0 || P.wound.w > 0.0) {
        // spatter everywhere, and fur that is soaked around the wound with fingers of blood running from it
        float near = P.wound.w > 0.0 ? exp(-max(0.0, distance(vPos, P.wound.xyz) / P.wound.w - 0.45) * 1.9) : 0.0;
        float a = clamp(P.params.y * 0.62 + near * 0.72, 0.0, 1.0);
        float k = vnoise(vRest * vec3(17.0, 6.0, 17.0)) * 0.55 + vnoise(vRest * 38.0) * 0.30 + vnoise(vRest * 95.0) * 0.15;
        float b = smoothstep(1.0 - a, 1.07 - a, k + 0.02);
        albedo = mix(albedo, vec3(0.055, 0.003, 0.004), b * 0.94);
        rough = mix(rough, 0.34, b);
        fuzz *= 1.0 - b;
    }
    if (raw > 0.0) { albedo = mix(albedo, vec3(0.075, 0.004, 0.006) * (0.3 + 1.1 * vnoise(vPos * 70.0)), raw); rough = mix(rough, 0.5, raw); }
    vec3 c = shade(vPos, gn, n, eye, albedo, rough, 0.0, fuzz) + texture(uTex[2], vUv).rgb * P.tint.w;
    oCol = vec4(finish(c, vPos, eye), 1.0);
}
