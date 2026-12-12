#version 450
#extension GL_EXT_multiview : require

// Draws a reflected object *through* a mirror in one pass. The object has already been reflected behind the mirror
// plane on the CPU; here each fragment is kept only if the line from the eye to it passes through the mirror
// rectangle, and its depth is rewritten to just in front of the glass so it beats the wall behind the mirror but
// loses to anything that is really in front of the glass (your arms).

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec2 vUV;
layout(location = 2) in vec3 vWorld;

layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 lightDir;
    vec4 eyePos[2];
    vec4 mirrorCenter;
    vec4 mirrorRight;   // xyz = right, w = half width
    vec4 mirrorUp;      // xyz = up, w = half height
    vec4 mirrorNormal;  // xyz = normal facing the room
} frame;

layout(set = 1, binding = 0) uniform sampler2D baseColor;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 params;  // xyz = emissive colour, w = self-lit fraction of the base colour
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 eye = frame.eyePos[gl_ViewIndex].xyz;
    vec3 dir = vWorld - eye;
    vec3 n = frame.mirrorNormal.xyz;
    float denom = dot(dir, n);
    if (abs(denom) < 1e-6) discard;
    float t = dot(frame.mirrorCenter.xyz - eye, n) / denom;
    if (t <= 0.0 || t >= 1.0) discard;  // the glass must lie between the eye and this fragment
    vec3 hit = eye + dir * t;
    vec3 rel = hit - frame.mirrorCenter.xyz;
    if (abs(dot(rel, frame.mirrorRight.xyz)) > frame.mirrorRight.w || abs(dot(rel, frame.mirrorUp.xyz)) > frame.mirrorUp.w) discard;

    vec4 clip = frame.viewProj[gl_ViewIndex] * vec4(hit, 1.0);
    float glassZ = clip.z / clip.w;
    // Keep the reflection's own front-to-back order inside a sliver just in front of the glass.
    gl_FragDepth = glassZ - 4e-5 + 2e-5 * clamp((gl_FragCoord.z - glassZ) / 0.05, 0.0, 1.0);

    vec3 nn = normalize(vNormal);
    float ndl = max(dot(nn, normalize(frame.lightDir.xyz)), 0.0);
    vec3 base = texture(baseColor, vUV).rgb * pc.color.rgb;
    outColor = vec4(base * (0.4 + 0.6 * ndl) * 0.92 + pc.params.xyz + base * pc.params.w, 1.0);
}
