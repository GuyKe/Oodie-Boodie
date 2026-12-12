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
    vec4 params;  // xyz = emissive colour, w = self-lit fraction of the base colour
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 n = normalize(vNormal);
    // Surfaces are two-sided: light whichever side faces the light.
    float ndl = abs(dot(n, normalize(frame.lightDir.xyz)));
    vec3 base = texture(baseColor, vUV).rgb * pc.color.rgb;
    outColor = vec4(base * (0.45 + 0.55 * ndl) + pc.params.xyz + base * pc.params.w, 1.0);
}
