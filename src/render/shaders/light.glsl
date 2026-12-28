layout(set = 0, binding = 6) uniform sampler3D uVolCol;
layout(set = 0, binding = 7) uniform sampler3D uVolDir;

// a reflected fragment only shows where the line from the eye goes through the mirror's rectangle
void mirrorClip(vec3 world, vec3 eye) {
    if (MIRROR == 0) return;
    vec3 v = reflectPoint(world);
    vec3 d = v - eye;
    float den = dot(d, F.mirN.xyz);
    float t = dot(F.mirC.xyz - eye, F.mirN.xyz) / den;
    vec3 h = eye + d * t - F.mirC.xyz;
    if (dot(world - F.mirC.xyz, F.mirN.xyz) < 0.005 || t <= 0.0 || t >= 1.0 || abs(dot(h, F.mirR.xyz)) > F.mirR.w || abs(dot(h, F.mirU.xyz)) > F.mirU.w) discard;
}
// what the mains still give at a point: the darkness can close in from far away
float mains(vec3 p) { return F.dark.w <= 0.0 ? F.misc.x : F.misc.x * mix(1.0, 0.03, smoothstep(F.dark.w - 1.2, F.dark.w + 1.2, distance(p.xz, F.dark.xz))); }
vec3 gAir = vec3(0.0);   // the light around the surface: it also lights the mist in front of it
vec3 volCol(vec3 p, out float focus) {
    vec4 c = textureLod(uVolCol, (p - F.volMin.xyz) * F.volInvSize.xyz, 0.0);
    focus = c.a;
    return c.rgb * c.rgb * 4.0 * mains(p);
}
vec3 shade(vec3 pos, vec3 gn, vec3 n, vec3 eye, vec3 albedo, float rough, float metal, float fuzz) {
    vec3 v = normalize(eye - pos);
    float focus;
    vec3 sp = pos + gn * 0.30;
    vec3 irr = volCol(sp, focus);
    vec3 ld = textureLod(uVolDir, (sp - F.volMin.xyz) * F.volInvSize.xyz, 0.0).rgb * 2.0 - 1.0;
    ld = normalize(ld + vec3(0.0, 0.001, 0.0));
    float w = dot(n, ld) * 0.5 + 0.5;
    vec3 diff = irr * (1.0 - focus + focus * w * w * 2.1);
    float gloss = 1.0 - rough;
    float nv = max(dot(n, v), 0.0);
    vec3 f0 = mix(vec3(0.04), albedo, metal);
    vec3 fr = f0 + (max(vec3(gloss), f0) - f0) * pow(1.0 - nv, 5.0);
    vec3 r = reflect(-v, n);
    float fz;
    vec3 env = volCol(pos + gn * 0.3 + r * mix(2.6, 0.8, rough), fz);
    vec3 h = normalize(ld + v);
    float e = exp2(1.0 + 9.0 * gloss);
    vec3 spec = env * fr * (0.35 + 1.4 * gloss) + irr * focus * fr * pow(max(dot(n, h), 0.0), e) * (e + 8.0) * 0.045;
    diff += irr * fuzz * pow(1.0 - nv, 3.0);
    for (int i = 0; i < 4; ++i) {
        if (F.lightCol[i].w <= 0.0) continue;
        vec3 l = F.lightPos[i].xyz - pos;
        float d = length(l);
        l /= max(d, 1e-3);
        float a = clamp(1.0 - d / F.lightPos[i].w, 0.0, 1.0);
        a = a * a / (1.0 + d * d * 0.18);
        if (F.lightCone[i].w > 0.0) { float c = dot(-l, F.lightCone[i].xyz); a *= smoothstep(F.lightCone[i].w, mix(F.lightCone[i].w, 1.0, 0.55), c); }
        vec3 lc = F.lightCol[i].rgb * (F.lightCol[i].w * a);
        float nl = max(dot(n, l), 0.0);
        diff += lc * nl;
        spec += lc * nl * fr * pow(max(dot(n, normalize(l + v)), 0.0), e) * (e + 8.0) * 0.04;
        gAir += lc * 0.25;
    }
    gAir += irr;
    return albedo * diff * (1.0 - metal * 0.75) + spec;
}
vec3 finish(vec3 c, vec3 pos, vec3 eye) {
    float d = distance(pos, eye);
    c = mix(F.fog.rgb, c, exp(-d * F.fog.w));
    if (F.mood.y > 0.0) {   // mist that lies on the floor and drifts
        float y0 = min(pos.y, eye.y), H = F.mood.z;
        y0 = max(y0, 0.0);
        float y1 = max(max(pos.y, eye.y), y0 + 0.01);
        float col = H * (exp(-y0 / H) - exp(-y1 / H)) / (y1 - y0);
        vec2 q = pos.xz * 0.55 + vec2(F.misc.y * 0.11, -F.misc.y * 0.07);
        float wisp = 0.5 + 0.5 * sin(q.x * 1.7 + 1.9 * sin(q.y * 1.3 + F.misc.y * 0.13)) * sin(q.y * 2.1 + 1.6 * sin(q.x * 0.9 - F.misc.y * 0.09));
        float a = 1.0 - exp(-min(d, 16.0) * col * F.mood.y * (0.45 + 1.1 * wisp));
        c = mix(c, F.fog.rgb * 1.5 + gAir * 0.30, a * 0.85);
    }
    c *= F.misc.z;
    float edge = 1.0 - clamp(dot((pos - eye) / max(d, 1e-3), F.view.xyz), 0.0, 1.0);   // 0 = straight ahead; the same for both eyes
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);   // filmic curve
    if (F.mood.x > 0.0) {   // sick greens in the shadows, tired colours, a dark rim that closes in with fear
        float l = dot(c, vec3(0.299, 0.587, 0.114));
        float reds = clamp((c.r - max(c.g, c.b)) * 5.0, 0.0, 1.0);   // blood keeps its colour
        c = mix(c, mix(vec3(l), c, 0.72 - 0.35 * F.view.w + reds * 0.4), F.mood.x);
        c *= mix(vec3(1.0), mix(vec3(0.80, 1.02, 0.98), vec3(1.06, 1.0, 0.90), smoothstep(0.05, 0.55, l)), F.mood.x);
        c *= 1.0 - F.mood.x * smoothstep(0.10, 0.62, edge) * (0.42 + 0.50 * F.view.w);
    }
    float g = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float gr = fract(sin(dot(gl_FragCoord.xy + fract(F.misc.y * 7.13) * 311.0, vec2(12.9898, 78.233))) * 43758.5453);   // film grain
    return c + ((g - 0.5) * F.misc.w + (gr - 0.5) * F.mood.w) * (0.25 + sqrt(c));      // the first part hides banding in the dark
}
vec3 bump(vec3 gn, vec3 pos, vec2 uv, vec2 t) {
    vec3 dpx = dFdx(pos), dpy = dFdy(pos);
    vec2 dux = dFdx(uv), duy = dFdy(uv);
    vec3 a = cross(dpy, gn), b = cross(gn, dpx);
    vec3 T = a * dux.x + b * duy.x, B = a * dux.y + b * duy.y;
    float m = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-20));
    return normalize(T * m * t.x + B * m * t.y + gn * sqrt(max(0.05, 1.0 - dot(t, t))));
}
