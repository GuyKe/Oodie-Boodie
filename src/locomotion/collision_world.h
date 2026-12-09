#pragma once
#include <glm/glm.hpp>
#include <vector>

// Static world made of axis-aligned boxes, with exact sphere sweeps (Unity's Physics.SphereCast
// semantics: a collider the sphere already overlaps at the start is ignored). This is a deliberately
// small stand-in for a physics engine; the locomotion code only needs sphereCast(), so Jolt can replace
// this class later without touching the locomotion port.
struct CollisionBox {
    glm::vec3 center{0}, half{0.5f};
    float slip = -1.0f;  // surface slipperiness; < 0 means "no surface component" (use defaults)
};

struct CastHit {
    float distance = 0;       // how far the sphere centre travelled before touching
    glm::vec3 point{0};       // contact point on the box
    glm::vec3 normal{0, 1, 0};  // surface normal at the contact, pointing out of the box
    int box = -1;
};

class CollisionWorld {
public:
    int addBox(const CollisionBox& b) {
        boxes_.push_back(b);
        return (int)boxes_.size() - 1;
    }
    const std::vector<CollisionBox>& boxes() const { return boxes_; }
    float surfaceSlip(int box) const { return box >= 0 ? boxes_[box].slip : -1.0f; }

    // Sweep a sphere from `origin` along unit vector `dir` for at most `maxDist`. radius 0 = raycast.
    bool sphereCast(const glm::vec3& origin, float radius, const glm::vec3& dir, float maxDist, CastHit& out) const;
    // If the sphere overlaps any box, returns true and the shortest push that separates it from the deepest one.
    bool depenetrate(const glm::vec3& center, float radius, glm::vec3& push) const;
    // Smallest distance from p to any box surface (negative if inside).
    float distance(const glm::vec3& p) const;

private:
    std::vector<CollisionBox> boxes_;
};
