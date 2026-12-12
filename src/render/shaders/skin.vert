#version 450
#extension GL_EXT_multiview : require

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUV;
layout(location = 3) in uvec4 inJoints;
layout(location = 4) in vec4 inWeights;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
} frame;

layout(set = 0, binding = 1) uniform Joints {
    mat4 joint[32];
} joints;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;
} pc;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUV;
layout(location = 2) out vec3 vWorld;

void main() {
    mat4 skin = inWeights.x * joints.joint[inJoints.x] + inWeights.y * joints.joint[inJoints.y] +
                inWeights.z * joints.joint[inJoints.z] + inWeights.w * joints.joint[inJoints.w];
    vec4 world = pc.model * (skin * vec4(inPos, 1.0));
    vNormal = mat3(pc.model) * (mat3(skin) * inNormal);
    vUV = inUV;
    vWorld = world.xyz;
    gl_Position = frame.viewProj[gl_ViewIndex] * world;
}
