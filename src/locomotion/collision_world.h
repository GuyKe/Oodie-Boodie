#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <memory>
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

// Static triangle soup with a bounding-volume hierarchy. Triangles are two-sided: a sphere is blocked by a
// triangle from whichever side it approaches. Used for the cave map (hundreds of thousands of triangles).
class TriangleMesh {
public:
    void build(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices);
    size_t triangleCount() const { return tris_.size(); }
    bool empty() const { return tris_.empty(); }

    // Exact sweep of a sphere along unit `dir` for at most maxDist. Triangles the sphere already overlaps at the
    // start are ignored (like Unity ignores a collider you start inside of); only surfaces moved *into* count.
    bool sphereCast(const glm::vec3& origin, float radius, const glm::vec3& dir, float maxDist, float& tHit, glm::vec3& normal, glm::vec3& point) const;
    // Plain ray, nearest hit first through the tree: for sight lines and light rays (long rays are cheap, unlike sphereCast).
    bool raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist, float& tHit, glm::vec3& normal) const;
    // Deepest overlap of a sphere with any triangle: push = shortest move that separates it from that triangle.
    bool depenetrate(const glm::vec3& center, float radius, glm::vec3& push) const;
    // Distance from p to the nearest triangle, up to `cap` (returns cap if nothing is closer).
    float distance(const glm::vec3& p, float cap) const;

private:
    struct Tri {
        glm::vec3 a, b, c;
    };
    struct Node {
        glm::vec3 lo, hi;
        uint32_t left;   // first triangle (leaf) or first child index (inner: children are left and left + 1)
        uint16_t count;  // > 0: leaf with `count` triangles
    };
    void buildRec(uint32_t node, uint32_t begin, uint32_t end);
    template <typename F>
    void query(const glm::vec3& lo, const glm::vec3& hi, F&& visit) const;

    std::vector<Tri> tris_;
    std::vector<Node> nodes_;
};

class CollisionWorld {
public:
    // Attach a triangle mesh (the level geometry). Boxes and the mesh can coexist.
    void setMesh(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices) { mesh_.build(positions, indices); }
    const TriangleMesh& mesh() const { return mesh_; }
    // A second, small triangle mesh (props placed on top of the level) so the big level BVH is not rebuilt.
    void setExtraMesh(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices) { extra_.build(positions, indices); }
    const TriangleMesh& extraMesh() const { return extra_; }

    int addBox(const CollisionBox& b) {
        boxes_.push_back(b);
        return (int)boxes_.size() - 1;
    }
    const std::vector<CollisionBox>& boxes() const { return boxes_; }
    float surfaceSlip(int box) const { return box >= 0 ? boxes_[box].slip : -1.0f; }

    // Sweep a sphere from `origin` along unit vector `dir` for at most `maxDist`. radius 0 = raycast.
    bool sphereCast(const glm::vec3& origin, float radius, const glm::vec3& dir, float maxDist, CastHit& out) const;
    // Thin ray against the meshes (not the boxes).
    bool raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist, CastHit& out) const;
    bool blocked(const glm::vec3& a, const glm::vec3& b) const { const glm::vec3 d = b - a; const float l = glm::length(d); CastHit h; return l > 1e-4f && raycast(a, d / l, l, h); }
    // If the sphere overlaps any box, returns true and the shortest push that separates it from the deepest one.
    bool depenetrate(const glm::vec3& center, float radius, glm::vec3& push) const;
    // Smallest distance from p to any box surface (negative if inside).
    float distance(const glm::vec3& p) const;

private:
    std::vector<CollisionBox> boxes_;
    TriangleMesh mesh_;
    TriangleMesh extra_;
};
