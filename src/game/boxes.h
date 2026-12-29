// Boxes that fall, tip over and pile up, in two dimensions. Sequential impulses at a fixed step, so the same taps always end the same way.
#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace boxes {
struct Body {
    int kind = 0;                                  // the game's business
    glm::vec2 pos{0}, half{0.05f}, vel{0};
    float a = 0, w = 0, im = 0, ii = 0;            // im, ii: one over mass and inertia; 0 for what never moves
    bool gone = false;
    void weigh(float density = 1) { const float m = density * 4 * half.x * half.y; im = 1 / m; ii = 3 / (m * (half.x * half.x + half.y * half.y)); }
};
struct Contact { int a, b; glm::vec2 p, n; float depth, jn, jt, mn, mt; };
struct World {
    std::vector<Body> body;
    static constexpr float kStep = 1 / 120.0f, kFriction = 0.55f, kGravity = 3.2f;
    float left = 0;
    void step();
    void update(float dt) { left = std::min(left + dt, 0.1f); while (left >= kStep) { left -= kStep; step(); } }
    float stir() const { float v = 0; for (const Body& b : body) if (!b.gone && b.im > 0) v = std::max(v, glm::length(b.vel) + 0.05f * std::abs(b.w)); return v; }
};
}  // namespace boxes
