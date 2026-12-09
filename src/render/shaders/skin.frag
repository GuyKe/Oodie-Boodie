#version 450

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUV;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
} frame;

layout(set = 1, binding = 0) uniform sampler2D baseColor;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 n = normalize(vNormal);
    float ndl = max(dot(n, normalize(frame.lightDir.xyz)), 0.0);
    vec3 base = texture(baseColor, vUV).rgb * pc.color.rgb;
    outColor = vec4(base * (0.4 + 0.6 * ndl), 1.0);
}
