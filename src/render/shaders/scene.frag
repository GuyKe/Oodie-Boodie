#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec3 vWorld;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
} frame;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 n = normalize(vNormal);
    float ndl = max(dot(n, normalize(frame.lightDir.xyz)), 0.0);
    vec3 base = pc.color.rgb;
    if (pc.params.x > 0.5) {
        vec2 g = abs(fract(vWorld.xz - 0.5) - 0.5) / fwidth(vWorld.xz);
        float line = 1.0 - min(min(g.x, g.y), 1.0);
        base = mix(base, vec3(0.8), line * 0.55);
    }
    outColor = vec4(base * (0.35 + 0.65 * ndl), 1.0);
}
