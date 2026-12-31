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
    const uint PLANET = 27u;   // M_P_MOON in materials.h
    if (glow > 1.5 && vMat.x >= PLANET && vMat.x < PLANET + 7u) {
        // a whole world. The vertex colour is its sunlight; the rest is worked out here, pixel by pixel
        const vec3 air[7] = vec3[7](vec3(0.35, 0.36, 0.42), vec3(0.22, 0.52, 1.0), vec3(0.45, 0.80, 1.0), vec3(1.0, 0.30, 0.04), vec3(0.55, 0.55, 1.0), vec3(1.0, 0.70, 0.40), vec3(0.60, 0.08, 1.0));
        const vec3 sun = vec3(0.442, 0.589, 0.638);
        int k = int(vMat.x - PLANET);
        vec3 n = normalize(vN), view = normalize(eye - vPos);
        vec3 mask = texture(uNrm, uv).rgb;
        // finer grain from the same map, laid over it many times: there is always something more to see
        float grain = dot(texture(uMat, vec3(vUv * vec2(16.0, 7.0), uv.z)).rgb, vec3(0.333)) / max(dot(textureLod(uMat, vec3(0.5, 0.5, uv.z), 16.0).rgb, vec3(0.333)), 0.01);
        vec3 tex = texture(uMat, uv).rgb * mix(1.0, clamp(grain, 0.35, 1.9), 0.30);
        vec3 light = vCol.rgb * glow;
        float day = clamp(light.g * 0.9, 0.0, 1.0);
        c = tex * light;
        float shine = k == 1 ? 1.0 - smoothstep(0.04, 0.16, vCol.g) : 1.0;   // towns only show at night
        c = mix(c, k == 1 ? vec3(1.6, 1.0, 0.42) : tex * 1.9, mask.b * shine);
        c += vec3(1.0, 0.92, 0.75) * mask.r * day * pow(max(dot(n, normalize(sun + view)), 0.0), 70.0) * 0.9;   // the sun on the water
        float rim = 1.0 - abs(dot(n, view));
        c = mix(c, air[k] * (0.08 + 1.1 * day), pow(rim, 3.0) * (k == 0 ? 0.25 : 0.85));
        float broken = vCol.a + (grain - 1.0) * 0.30;   // cracking: scorched ground, then a red edge, and white heat only down in the middle
        c = mix(c, tex * 0.10, smoothstep(0.10, 0.45, broken) * step(0.02, vCol.a) * 0.85);
        c = mix(c, mix(vec3(0.95, 0.10, 0.01), vec3(2.0, 0.72, 0.12), smoothstep(0.75, 1.15, broken)), smoothstep(0.42, 0.62, broken) * step(0.02, vCol.a));
        gAir = c * 0.02;
    }
    else if (glow > 1.5 || lamp) { c = albedo * glow; gAir = c * 0.1; }
    else {
        vec3 nr = texture(uNrm, uv).rgb;
        vec3 gn = normalize(vN);
        vec3 n = bump(gn, vPos, vUv, (nr.xy * 2.0 - 1.0));
        c = shade(vPos, gn, n, eye, albedo, nr.z, float(vMat.z) / 255.0, 0.0) + albedo * glow;
    }
    oCol = vec4(finish(c, vPos, eye), 1.0);
}
