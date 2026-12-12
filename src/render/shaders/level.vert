#version 450
#extension GL_EXT_multiview : require

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
} frame;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;  // xyz = emissive colour
} pc;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUV;
layout(location = 2) out vec3 vWorld;

void main() {
    vec4 world = pc.model * vec4(inPos, 1.0);
    vNormal = mat3(pc.model) * inNormal;
    vUV = inUV;
    vWorld = world.xyz;
    gl_Position = frame.viewProj[gl_ViewIndex] * world;
}
