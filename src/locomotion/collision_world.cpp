#include "collision_world.h"

#include <algorithm>
#include <cmath>

namespace {
// Signed distance to an axis-aligned box and the outward normal at (or nearest to) p.
float boxSdf(const CollisionBox& b, const glm::vec3& p, glm::vec3* normal) {
    glm::vec3 rel = p - b.center;
    glm::vec3 q = glm::abs(rel) - b.half;
    glm::vec3 outside = glm::max(q, glm::vec3(0.0f));
    float outLen = glm::length(outside);
    if (normal) {
        glm::vec3 s(rel.x < 0 ? -1.f : 1.f, rel.y < 0 ? -1.f : 1.f, rel.z < 0 ? -1.f : 1.f);
        if (outLen > 1e-9f) {
            *normal = s * outside / outLen;
        } else {  // inside: push out through the nearest face
            *normal = glm::vec3(0);
            if (q.x >= q.y && q.x >= q.z) normal->x = s.x;
            else if (q.y >= q.z) normal->y = s.y;
            else normal->z = s.z;
        }
    }
    return outLen + std::min(std::max(q.x, std::max(q.y, q.z)), 0.0f);
}
}  // namespace

float CollisionWorld::distance(const glm::vec3& p) const {
    float best = 1e9f;
    for (const auto& b : boxes_) best = std::min(best, boxSdf(b, p, nullptr));
    return best;
}

bool CollisionWorld::depenetrate(const glm::vec3& c, float radius, glm::vec3& push) const {
    float deepest = 0.0f;
    for (const auto& b : boxes_) {
        glm::vec3 n;
        float depth = radius - boxSdf(b, c, &n);
        if (depth > deepest) {
            deepest = depth;
            push = n * depth;
        }
    }
    return deepest > 0.0f;
}

bool CollisionWorld::sphereCast(const glm::vec3& origin, float radius, const glm::vec3& dir, float maxDist, CastHit& out) const {
    if (maxDist <= 0.0f) return false;
    constexpr float kEps = 1e-5f;
    bool found = false;
    float bestT = maxDist;
    for (int i = 0; i < (int)boxes_.size(); ++i) {
        const CollisionBox& b = boxes_[i];
        if (boxSdf(b, origin, nullptr) - radius < 0.0f) continue;  // already overlapping: ignored, like Unity
        // Sphere tracing: the distance to the box minus the radius is always a safe step for a convex shape.
        float t = 0.0f;
        for (int it = 0; it < 160 && t <= bestT; ++it) {
            glm::vec3 p = origin + dir * t, n;
            float d = boxSdf(b, p, &n) - radius;
            if (d < kEps) {
                if (glm::dot(dir, n) < 0.0f && t < bestT) {  // only count it if we are moving into the surface
                    bestT = t;
                    out.distance = t;
                    out.normal = n;
                    out.point = p - n * radius;
                    out.box = i;
                    found = true;
                }
                break;
            }
            t += d;
        }
    }
    return found;
}
