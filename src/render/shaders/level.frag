#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUV;
layout(location = 2) in vec3 vWorld;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
    vec4 eyePos[2];
    vec4 mirrorCenter;
    vec4 mirrorRight;
    vec4 mirrorUp;
    vec4 mirrorNormal;
    vec4 lightPos[6];  // xyz = position, w = radius (negative: vertical pool of light around the x,z of the position)
    vec4 lightCol[6];  // rgb = colour, w = intensity (0 = unused)
    vec4 lightCone[6]; // xyz = spotlight direction, w = cos of its half angle (0 = a plain point light)
} frame;

vec3 extraLight(vec3 world) {
    vec3 add = vec3(0.0);
    for (int i = 0; i < 6; i++) {
        vec4 lp = frame.lightPos[i];
        vec4 lc = frame.lightCol[i];
        if (lc.w <= 0.0) continue;
        float r = abs(lp.w);
        float d = lp.w < 0.0 ? length(world.xz - lp.xz) : length(world - lp.xyz);
        float k = clamp(1.0 - d / r, 0.0, 1.0);
        k *= k;
        vec4 cn = frame.lightCone[i];
        if (cn.w > 0.0) k *= smoothstep(cn.w, cn.w + 0.10, dot(normalize(world - lp.xyz), cn.xyz));
        if (lp.w < 0.0) k *= 1.0 - smoothstep(lp.y + 1.0, lp.y + 14.0, world.y);
        add += lc.rgb * (lc.w * k);
    }
    return add;
}


// Procedural surface detail for the flat-coloured decor: the palette swatch tells us roughly what a surface is made of (wood, sand, metal,
// plaster ...), so grain, seams, speckle and dirt are layered on in world space. Cheap value noise, no extra textures.
float hash3(vec3 p) { p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3)); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float vnoise(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash3(i), hash3(i + vec3(1, 0, 0)), f.x), mix(hash3(i + vec3(0, 1, 0)), hash3(i + vec3(1, 1, 0)), f.x), f.y),
               mix(mix(hash3(i + vec3(0, 0, 1)), hash3(i + vec3(1, 0, 1)), f.x), mix(hash3(i + vec3(0, 1, 1)), hash3(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}
vec3 detail(vec3 base, vec3 w, vec3 n, float dist) {
    float fade = 1.0 - smoothstep(25.0, 70.0, dist);          // far away the detail would only shimmer
    if (fade <= 0.0) return base;
    float lum = dot(base, vec3(0.3, 0.55, 0.15));
    float sat = max(base.r, max(base.g, base.b)) - min(base.r, min(base.g, base.b));
    bool warm = base.r > base.b * 1.25 && base.r >= base.g;   // browns, tans, rust
    vec3 an0 = abs(n);
    bool wood = warm && base.g < base.r * 0.82 && lum < 0.55 && sat > 0.1;
    bool ground = warm && w.y < 0.1 && an0.y > 0.7;   // the desert floor itself
    bool sand = ground || (warm && base.g >= base.r * 0.78 && lum > 0.4);
    if (ground) wood = false;
    vec3 an = abs(n);
    // the two world axes lying in the surface
    vec2 uv = an.y > 0.7 ? w.xz : (an.x > an.z ? w.zy : w.xy);
    float g = 1.0;
    if (wood) {
        float along = an.y > 0.7 ? uv.y : uv.x;                // grain runs along one axis, planks are 0.22 m wide
        float across = an.y > 0.7 ? uv.x : uv.y;
        float plank = floor(across / 0.22);
        float grain = vnoise(vec3(along * 1.4, across * 38.0, plank)) * 0.5 + vnoise(vec3(along * 6.0, across * 90.0, plank * 3.0)) * 0.25;
        float seam = smoothstep(0.012, 0.0, abs(fract(across / 0.22) - 0.5) - 0.485);
        g = 0.82 + 0.34 * grain - 0.35 * seam + (hash3(vec3(plank, 3.0, 1.0)) - 0.5) * 0.16;
    } else if (sand) {
        g = 0.88 + 0.2 * vnoise(vec3(uv * 5.0, 1.0)) + 0.08 * vnoise(vec3(uv * 40.0, 2.0)) + 0.1 * vnoise(vec3(uv * 0.35, 7.0)) - 0.05;
    } else if (sat < 0.12) {                                    // greys: asphalt, concrete, metal
        float sp = vnoise(vec3(uv * 55.0, 4.0));
        g = 0.9 + 0.12 * vnoise(vec3(uv * 3.0, 5.0)) + 0.16 * (sp - 0.5) * (an.y > 0.7 ? 1.6 : 0.8);
        if (lum > 0.3 && an.y < 0.7) g -= 0.05 * step(0.5, fract(uv.y * 2.0)) ;   // panel lines on walls
    } else {                                                    // painted plaster and everything else
        g = 0.92 + 0.1 * vnoise(vec3(uv * 9.0, 6.0)) + 0.06 * vnoise(vec3(uv * 50.0, 8.0));
        float h = fract(uv.y / 0.6);
        g -= 0.07 * smoothstep(0.03, 0.0, abs(h - 0.0)) * step(an.y, 0.7);       // faint board lines
    }
    // dirt gathers low down
    g *= mix(0.8, 1.0, smoothstep(0.0, 1.2, w.y - frame.eyePos[0].y + 1.7)) ;
    return base * mix(1.0, g, fade);
}

layout(set = 1, binding = 0) uniform sampler2D baseColor;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;  // xyz = emissive colour, w = self-lit fraction of the base colour
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 n = normalize(vNormal);
    // Surfaces are two-sided: light whichever side faces the light.
    float ndl = abs(dot(n, normalize(frame.lightDir.xyz)));
    vec3 base;
    if (pc.color.a < 0.9) {  // tiling rock: triplanar from world space (the model's UVs are a baked atlas)
        vec3 w = pow(abs(n), vec3(4.0));
        w /= (w.x + w.y + w.z);
        const float s = 0.45;
        base = (texture(baseColor, vWorld.zy * s).rgb * w.x + texture(baseColor, vWorld.xz * s).rgb * w.y + texture(baseColor, vWorld.xy * s).rgb * w.z) * pc.color.rgb;
    } else {
        base = texture(baseColor, vUV).rgb * pc.color.rgb;
        base = detail(base, vWorld, n, length(vWorld - frame.eyePos[0].xyz));
    }
    vec3 fill = vec3(0.075, 0.08, 0.10) * (0.6 + 0.4 * n.y);  // the baked cave texture is almost black: a little fill so the floor reads
    // lightDir.w = darkness (horror rooms): the ambient light fades out, only lamps and glowing things show, and fog closes in
    float amb = 1.0 - frame.lightDir.w;
    vec3 col = (fill + base * (0.45 + 0.55 * ndl)) * amb + pc.params.xyz + base * pc.params.w + extraLight(vWorld) * (0.1 + base);
    col *= exp(-frame.lightDir.w * length(vWorld - frame.eyePos[0].xyz) * 0.16);
    outColor = vec4(col, 1.0);
}
