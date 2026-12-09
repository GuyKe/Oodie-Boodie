#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cmath>

// Asymmetric OpenXR FOV -> Vulkan projection (y flipped, depth 0..1, finite far plane).
// Matches Khronos' XrMatrix4x4f_CreateProjection(GRAPHICS_VULKAN).
inline glm::mat4 projectionFromFov(float left, float right, float up, float down, float nearZ, float farZ) {
    const float tL = std::tan(left), tR = std::tan(right), tU = std::tan(up), tD = std::tan(down);
    const float w = tR - tL;
    const float h = tD - tU;  // note: down - up, Vulkan's y points down
    glm::mat4 m(0.0f);        // m[column][row]
    m[0][0] = 2.0f / w;
    m[2][0] = (tR + tL) / w;
    m[1][1] = 2.0f / h;
    m[2][1] = (tU + tD) / h;
    m[2][2] = -farZ / (farZ - nearZ);
    m[3][2] = -(farZ * nearZ) / (farZ - nearZ);
    m[2][3] = -1.0f;
    return m;
}

inline glm::mat4 viewFromPose(const glm::vec3& p, const glm::quat& q) {
    return glm::inverse(glm::translate(glm::mat4(1.0f), p) * glm::mat4_cast(q));
}
