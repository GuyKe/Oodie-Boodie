#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "light.glsl"
layout(set = 0, binding = 2) uniform sampler2DArray uMat;
layout(set = 0, binding = 3) uniform sampler2DArray uNrm;
layout(set = 0, binding = 8) uniform sampler2DArray uGlobe;    // 0 earth, 1 lava, 2 ice, 3 dark, 4 the sky
layout(set = 0, binding = 9) uniform sampler2DArray uGlobeD;   // their slopes and lights; 4: clouds
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vN;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vCol;
layout(location = 4) flat in uvec4 vMat;
layout(location = 5) flat in vec3 vEye;
layout(location = 0) out vec4 oCol;
vec3 unpackDir(uvec2 q) {
    vec2 e = vec2(q) / 127.5 - 1.0;
    vec3 v = vec3(e, 1.0 - abs(e.x) - abs(e.y));
    if (v.z < 0.0) v.xy = (1.0 - abs(v.yx)) * vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0);
    return normalize(v);
}
// A whole world. vCol: the air between it and you, and how broken it is; vMat: which world, how hot it is where it is about to touch, where the sun is
vec3 globe(int L, vec3 eye, float hot, vec3 sun) {
    const vec3 airs[4] = vec3[4](vec3(0.20, 0.44, 1.0), vec3(1.0, 0.34, 0.10), vec3(0.45, 0.72, 1.0), vec3(0.42, 0.16, 0.85));
    const float dens[4] = float[4](1.0, 0.75, 0.55, 0.40), weather[4] = float[4](1.0, 0.45, 0.40, 0.0);
    vec3 n = normalize(vN), view = normalize(eye - vPos);
    vec3 d = texture(uGlobeD, vec3(vUv, float(L))).rgb, tex = texture(uGlobe, vec3(vUv, float(L))).rgb;
    // close up the picture runs out of detail: stone laid over it carries on
    vec2 fw = fwidth(vUv);
    float mag = 1.0 - smoothstep(0.0003, 0.0012, max(fw.x, fw.y));
    float stone = dot(texture(uMat, vec3(vUv * vec2(110.0, 55.0), 19.0)).rgb, vec3(0.333)) / max(dot(textureLod(uMat, vec3(0.5, 0.5, 19.0), 16.0).rgb, vec3(0.333)), 0.01);
    float land = smoothstep(0.10, 0.20, d.b);
    tex *= mix(1.0, clamp(stone, 0.3, 1.8), (0.25 + 0.55 * mag) * land);
    // which way the picture's sides point here, for its slopes and for the shadows of its clouds
    vec3 dpx = dFdx(vPos), dpy = dFdy(vPos), a = cross(dpy, n), b = cross(n, dpx);
    vec2 dux = dFdx(vUv), duy = dFdy(vUv);
    vec3 T = a * dux.x + b * duy.x, B = a * dux.y + b * duy.y;
    float m = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-20));
    T *= m; B *= m;
    vec2 sl = (d.xy * 2.0 - 1.0) * land;
    vec3 bn = normalize(T * sl.x + B * sl.y + n * sqrt(max(0.05, 1.0 - dot(sl, sl))));
    float face = dot(n, sun), mu = clamp(dot(n, view), 0.0, 1.0), day = smoothstep(-0.06, 0.22, face);
    vec2 drift = vUv + vec2(F.misc.y * 0.0007, 0.0);
    float cl = texture(uGlobeD, vec3(drift, 4.0)).r * weather[L], sh = textureLod(uGlobeD, vec3(drift + vec2(dot(sun, T), dot(sun, B)) * 0.0045, 4.0), 1.5).r * weather[L];
    vec3 white = mix(vec3(1.0, 0.42, 0.18), vec3(1.0, 0.96, 0.90), smoothstep(-0.02, 0.32, face)) * 2.6;   // the sun, red where it is setting
    vec3 c = tex * (vec3(0.010, 0.013, 0.022) + white * max(dot(bn, sun), 0.0) * day * (1.0 - 0.6 * sh));
    float own = clamp((d.b - 0.28) / 0.72, 0.0, 1.0);
    if (L == 0) {
        vec3 h = normalize(sun + view);
        float s = max(dot(n, h), 0.0);
        c += white * (1.0 - land) * day * (pow(s, 160.0) * 0.9 + pow(s, 18.0) * 0.10) * (1.0 - cl);
        c += vec3(1.5, 0.86, 0.36) * own * own * 2.2 * (1.0 - smoothstep(-0.12, 0.10, face)) * (1.0 - 0.8 * cl);
    } else if (L == 1) c += mix(vec3(0.75, 0.05, 0.004), vec3(2.2, 0.62, 0.07), own * own) * smoothstep(0.02, 0.55, own) * (0.85 + 0.15 * sin(F.misc.y * 0.7 + vUv.x * 60.0));
    else if (L == 3) c += vec3(0.50, 0.07, 1.25) * own * (1.1 + 0.3 * sin(F.misc.y * 0.9 + vUv.y * 40.0));
    vec3 puff = L == 1 ? vec3(0.20, 0.15, 0.13) : vec3(0.92);
    c = mix(c, puff * (vec3(0.012, 0.015, 0.024) + white * (0.10 + 0.55 * max(face, 0.0)) * day), clamp(cl * 1.15, 0.0, 0.96));
    // broken: scorched ground, then a red edge, and white heat only down in the middle
    float veins = texture(uGlobeD, vec3(vUv * vec2(3.0, 2.0) + 0.31, 4.0)).r * 0.6 + texture(uGlobeD, vec3(vUv.yx * vec2(5.0, 11.0), 4.0)).r * 0.4;
    float rough = vCol.a + (veins - 0.34) * 0.42 + (stone - 1.0) * 0.16 * mag, some = step(0.02, vCol.a);
    c = mix(c, c * 0.12, smoothstep(0.08, 0.42, rough) * some);
    c = mix(c, mix(vec3(0.85, 0.07, 0.005), vec3(3.4, 1.35, 0.30), smoothstep(0.62, 1.05, rough)), smoothstep(0.46, 0.66, rough) * some);
    // the air over it: thin when you look straight down, thick at the rim, and it carries daylight a little way into the night
    float path = pow(1.0 - mu, 3.4), glow = smoothstep(-0.26, 0.36, face);
    vec3 air = mix(mix(airs[L], vec3(1.0, 0.36, 0.14), 0.55), airs[L], smoothstep(-0.05, 0.30, face));
    c = c * (1.0 - 0.70 * path * dens[L]) + air * glow * dens[L] * (0.035 + 1.10 * path);
    // where two worlds are about to touch the air burns
    if (hot > 0.0) {
        float f1 = texture(uGlobeD, vec3(n.xy * 1.1 + vec2(F.misc.y * 0.004, -F.misc.y * 0.006), 4.0)).r, f2 = texture(uGlobeD, vec3(n.yx * 2.7 - vec2(F.misc.y * 0.010, 0.0), 4.0)).r;
        float x = smoothstep(0.92 - 0.60 * hot, 1.0, mu) * hot;
        x = clamp(x * (0.45 + 1.7 * f1 + 0.9 * f2), 0.0, 1.4);
        c = mix(c, c * 0.35, min(x * 1.4, 1.0)) + mix(vec3(0.9, 0.10, 0.01), vec3(3.0, 1.35, 0.42), smoothstep(0.35, 1.15, x)) * x;
    }
    vec3 haze = vCol.rgb * 4.0;
    return c * exp(-haze * 0.8) + haze * 0.62;
}
void main() {
    mirrorClip(vPos, vEye);
    vec3 eye = MIRROR == 1 ? reflectPoint(vEye) : vEye;
    vec3 uv = vec3(vUv, float(vMat.x));
    vec3 albedo = texture(uMat, uv).rgb * vCol.rgb;
    float glow = float(vMat.y) / 32.0;
    vec3 c;
    const uint PLANET = 27u, SKY = 250u;   // M_P_MOON and M_SKY in materials.h
    bool world = vMat.x >= PLANET && glow > 1.5;
    bool lamp = vMat.w != 0u && vMat.y != 0u && !world;   // on the mains
    if (lamp) glow *= mains(vPos);
    int L = vMat.x == PLANET + 1u ? 0 : vMat.x == PLANET + 3u ? 1 : vMat.x == PLANET + 2u ? 2 : vMat.x == PLANET + 6u ? 3 : -1;
    if (world && vMat.x == SKY) { c = vCol.rgb * 4.0 + texture(uGlobe, vec3(vUv, 4.0)).rgb * vCol.a; gAir = c * 0.1; }
    else if (world && L >= 0) { c = globe(L, eye, float(vMat.y - 64u) / 191.0, unpackDir(vMat.zw)); gAir = c * 0.02; }
    else if (world) {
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
