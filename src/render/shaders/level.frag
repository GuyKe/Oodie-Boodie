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
    }
    vec3 fill = vec3(0.075, 0.08, 0.10) * (0.6 + 0.4 * n.y);  // the baked cave texture is almost black: a little fill so the floor reads
    // lightDir.w = darkness (horror rooms): the ambient light fades out, only lamps and glowing things show, and fog closes in
    float amb = 1.0 - frame.lightDir.w;
    vec3 col = (fill + base * (0.45 + 0.55 * ndl)) * amb + pc.params.xyz + base * pc.params.w + extraLight(vWorld) * (0.1 + base);
    col *= exp(-frame.lightDir.w * length(vWorld - frame.eyePos[0].xyz) * 0.16);
    outColor = vec4(col, 1.0);
}
