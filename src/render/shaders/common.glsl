#extension GL_GOOGLE_include_directive : require
layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj[2];
    vec4 eye[2];
    vec4 fog;        // rgb, density
    vec4 misc;       // power (baked light multiplier), time, exposure, dither
    vec4 volMin;     // xyz
    vec4 volInvSize; // xyz
    vec4 mirC, mirR, mirU, mirN;   // mirror rectangle: centre, right (w half width), up (w half height), normal
    vec4 lightPos[4], lightCol[4], lightCone[4];
} F;
layout(push_constant) uniform Push {
    vec4 tint;    // rgb, glow strength
    vec4 params;  // fuzz, blood, wetness, scale
    vec4 wound;   // world position, radius
} P;
layout(constant_id = 0) const int MIRROR = 0;

vec3 reflectPoint(vec3 p) { return p - 2.0 * dot(p - F.mirC.xyz, F.mirN.xyz) * F.mirN.xyz; }
