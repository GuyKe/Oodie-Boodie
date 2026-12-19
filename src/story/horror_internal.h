#pragma once
// Shared layout numbers and drawing helpers of the horror modes (all positions are relative to a mode's origin unless said otherwise).
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

#include "decor/decor.h"

namespace hz {
constexpr float kPi = 3.14159265f;
constexpr int kMazeN = 9;
constexpr float kCell = 3.0f;
constexpr float kMazeH = 2.8f;

// ---- the woods ----
constexpr float kWoodsHalf = 29.0f;
inline glm::vec2 woodsPage(int i) {
    static const glm::vec2 p[6] = {{-20, -16}, {17, -20}, {22, 7}, {-8, 21}, {-23, 9}, {3, -4}};
    return p[i];
}
constexpr float kPageY = 1.5f;

// ---- night shift ----
constexpr float kOfficeX = 4.0f, kOfficeZ = 3.0f, kOfficeH = 3.0f, kHallLen = 16.0f, kHallHalf = 1.4f, kDoorHalf = 0.9f, kDoorH = 2.3f;
inline float stageX(int stage) {
    static const float x[5] = {30.0f, 14.5f, 10.5f, 7.0f, 5.2f};
    return x[stage];
}

// ---- the basement ----
constexpr float kBaseHalfX = 19.0f, kRoomDepth = 9.0f, kCorrHalf = 1.5f, kBaseH = 3.0f;
inline float roomCenterX(int k) { return -12.5f + 12.0f * k; }

// ---- the chase ----
constexpr float kChaseHalf = 3.5f, kChaseH = 4.0f, kChaseStart = 26.0f, kChaseEndZ = -115.0f, kChaseExitZ = -111.0f;
constexpr int kObstacles = 11;
inline float obstacleZ(int k) { return -12.0f - 9.0f * k; }
inline float obstacleGapX(int k) { return (k % 2 == 0) ? -2.3f : 2.3f; }

inline glm::mat4 at(const glm::vec3& p) { return glm::translate(glm::mat4(1.0f), p); }
inline glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
// an axis-aligned box from corner to corner
inline void slab(DecorBuilder& b, const glm::vec3& o, glm::vec3 lo, glm::vec3 hi, int color, bool collide = true, bool glow = false) {
    b.box(o + 0.5f * (lo + hi), 0.5f * (hi - lo), 0.0f, color, glow, collide);
}
// a long box cut into pieces along `axis` (0 = x, 2 = z): the collision query is unreliable on very long thin triangles
inline void longSlab(DecorBuilder& b, const glm::vec3& o, glm::vec3 lo, glm::vec3 hi, int color, int axis, float piece = 8.0f) {
    const int n = std::max(1, (int)std::ceil((hi[axis] - lo[axis]) / piece));
    for (int i = 0; i < n; ++i) {
        glm::vec3 a = lo, c = hi;
        a[axis] = lo[axis] + (hi[axis] - lo[axis]) * (float)i / n;
        c[axis] = lo[axis] + (hi[axis] - lo[axis]) * (float)(i + 1) / n;
        slab(b, o, a, c, color);
    }
}
// text on a wall or any vertical plane; `normal` points toward the reader
inline void wtext(DecorBuilder& b, const std::string& s, const glm::vec3& c, const glm::vec3& normal, float px, int color) {
    b.textCentered(s, c, glm::cross(glm::vec3(0, 1, 0), normal), glm::vec3(0, 1, 0), px, color, true);
}
struct Rng {
    uint32_t s;
    float next() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * next(); }
};
}  // namespace hz
