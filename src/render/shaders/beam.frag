#version 450
#extension GL_EXT_multiview : require

// A shaft of light: additive, soft at the silhouette, strongest near the top.

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUV;
layout(location = 2) in vec3 vWorld;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
    vec4 eyePos[2];
} frame;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;   // rgb = light colour * intensity
    vec4 params;  // x = y at the bottom of the shaft, y = y at the top
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 v = normalize(frame.eyePos[gl_ViewIndex].xyz - vWorld);
    float edge = pow(abs(dot(normalize(vNormal), v)), 1.6);
    float h = clamp((vWorld.y - pc.params.x) / (pc.params.y - pc.params.x), 0.0, 1.0);
    float fade = mix(0.2, 1.0, h) * (1.0 - smoothstep(0.93, 1.0, h));
    outColor = vec4(pc.color.rgb * edge * fade, 1.0);
}
