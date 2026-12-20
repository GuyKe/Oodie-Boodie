#pragma once
#include <vector>

#include "ape/types.h"
#include "locomotion/collision_world.h"

// Waypoints that monsters and bots walk along. Nodes are placed by the maps; autoLink() joins the ones that can see each other.
class NavGraph {
public:
    int add(const glm::vec3& floorPoint, int tag = 0);
    void link(int a, int b);
    // joins every pair closer than maxDist that has a clear straight path at body height
    void autoLink(const CollisionWorld& w, float maxDist, float radius = 0.25f, float height = 0.7f);
    int nearest(const glm::vec3& p) const;
    int nearestVisible(const CollisionWorld& w, const glm::vec3& p, float height = 0.7f) const;
    std::vector<int> path(int from, int to) const;     // node indices, from..to (empty if there is no route)
    const glm::vec3& at(int i) const { return nodes_[i].p; }
    int tag(int i) const { return nodes_[i].tag; }
    size_t size() const { return nodes_.size(); }
    const std::vector<int>& neighbours(int i) const { return nodes_[i].adj; }
    void clear() { nodes_.clear(); }
    int componentOf(int i) const;   // a number identical for every node that can reach each other
    std::vector<int> nodesWithTag(int tag) const;

    // is the straight line between two points free at body height?
    static bool clear(const CollisionWorld& w, const glm::vec3& a, const glm::vec3& b, float radius = 0.25f, float height = 0.7f);

private:
    struct Node {
        glm::vec3 p;
        int tag;
        std::vector<int> adj;
    };
    std::vector<Node> nodes_;
};

// Something that walks the graph toward a target.
struct NavWalker {
    glm::vec3 pos{0};
    std::vector<int> route;
    size_t at = 0;
    int goalNode = -1;
    float repath = 0;
    // moves `pos` toward `target` at `speed` (m/s); returns the unit direction of travel (0 when there)
    glm::vec3 step(const NavGraph& g, const CollisionWorld* w, const glm::vec3& target, float speed, float dt, float height = 0.7f);
    bool arrived(const glm::vec3& target, float r = 0.4f) const { return xzDist(pos, target) < r; }
};
