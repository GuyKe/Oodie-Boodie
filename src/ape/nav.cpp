#include "ape/nav.h"

#include <algorithm>
#include <queue>

using glm::vec3;

int NavGraph::add(const vec3& p, int tag) {
    nodes_.push_back({p, tag, {}});
    return (int)nodes_.size() - 1;
}

void NavGraph::link(int a, int b) {
    if (a == b || a < 0 || b < 0) return;
    if (std::find(nodes_[a].adj.begin(), nodes_[a].adj.end(), b) == nodes_[a].adj.end()) nodes_[a].adj.push_back(b);
    if (std::find(nodes_[b].adj.begin(), nodes_[b].adj.end(), a) == nodes_[b].adj.end()) nodes_[b].adj.push_back(a);
}

bool NavGraph::clear(const CollisionWorld& w, const vec3& a, const vec3& b, float radius, float height) {
    const vec3 from = a + vec3(0, height, 0), to = b + vec3(0, height, 0);
    const float d = glm::length(to - from);
    if (d < 1e-4f) return true;
    CastHit h;
    if (w.sphereCast(from, radius, (to - from) / d, d, h)) return false;
    // and floor below the target end (so a path never crosses a pit)
    CastHit g;
    return w.sphereCast(to, 0.05f, {0, -1, 0}, height + 0.6f, g);
}

void NavGraph::autoLink(const CollisionWorld& w, float maxDist, float radius, float height) {
    for (size_t i = 0; i < nodes_.size(); ++i)
        for (size_t j = i + 1; j < nodes_.size(); ++j) {
            if (glm::length(nodes_[i].p - nodes_[j].p) > maxDist) continue;
            if (clear(w, nodes_[i].p, nodes_[j].p, radius, height) && clear(w, nodes_[j].p, nodes_[i].p, radius, height)) link((int)i, (int)j);
        }
}

int NavGraph::nearest(const vec3& p) const {
    int best = -1;
    float bd = 1e30f;
    for (size_t i = 0; i < nodes_.size(); ++i) {
        const float d = glm::length(nodes_[i].p - p);
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}

int NavGraph::nearestVisible(const CollisionWorld& w, const vec3& p, float height) const {
    // test only the few closest nodes: a cast per node over a big map is far too slow to run every few frames
    struct C { float d; int i; };
    std::vector<C> c;
    for (size_t i = 0; i < nodes_.size(); ++i) {
        const float d = glm::length(nodes_[i].p - p);
        if (d < 14.0f) c.push_back({d, (int)i});
    }
    const size_t k = std::min<size_t>(c.size(), 6);
    std::partial_sort(c.begin(), c.begin() + k, c.end(), [](const C& a, const C& b) { return a.d < b.d; });
    for (size_t j = 0; j < k; ++j) if (clear(w, p, nodes_[c[j].i].p, 0.15f, height)) return c[j].i;
    return nearest(p);
}

std::vector<int> NavGraph::path(int from, int to) const {
    if (from < 0 || to < 0 || from >= (int)nodes_.size() || to >= (int)nodes_.size()) return {};
    if (from == to) return {from};
    std::vector<float> g(nodes_.size(), 1e30f);
    std::vector<int> prev(nodes_.size(), -1);
    using QE = std::pair<float, int>;
    std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
    g[from] = 0;
    q.push({glm::length(nodes_[from].p - nodes_[to].p), from});
    while (!q.empty()) {
        const int u = q.top().second;
        q.pop();
        if (u == to) break;
        for (int v : nodes_[u].adj) {
            const float ng = g[u] + glm::length(nodes_[u].p - nodes_[v].p);
            if (ng < g[v]) {
                g[v] = ng;
                prev[v] = u;
                q.push({ng + glm::length(nodes_[v].p - nodes_[to].p), v});
            }
        }
    }
    if (prev[to] < 0) return {};
    std::vector<int> out;
    for (int v = to; v >= 0; v = prev[v]) out.push_back(v);
    std::reverse(out.begin(), out.end());
    return out;
}

int NavGraph::componentOf(int i) const {
    std::vector<int> seen(nodes_.size(), 0), st{i};
    int lo = i;
    seen[i] = 1;
    while (!st.empty()) {
        const int u = st.back();
        st.pop_back();
        lo = std::min(lo, u);
        for (int v : nodes_[u].adj) if (!seen[v]) { seen[v] = 1; st.push_back(v); }
    }
    return lo;
}

std::vector<int> NavGraph::nodesWithTag(int tag) const {
    std::vector<int> r;
    for (size_t i = 0; i < nodes_.size(); ++i) if (nodes_[i].tag == tag) r.push_back((int)i);
    return r;
}

vec3 NavWalker::step(const NavGraph& g, const CollisionWorld* w, const vec3& target, float speed, float dt, float height) {
    repath -= dt;
    vec3 goal = target;
    // a clear line to the target: just walk at it
    const bool direct = w ? (xzDist(pos, target) < 14.0f && NavGraph::clear(*w, pos, target, 0.22f, height)) : true;
    if (!direct && g.size()) {
        const int gn = g.nearest(target);
        if (repath <= 0 || gn != goalNode || at >= route.size()) {
            route = g.path(w ? g.nearestVisible(*w, pos, height) : g.nearest(pos), gn);
            at = 0;
            // start from the furthest of the first few nodes we can already see (otherwise a node behind us pulls us back and forth)
            if (w) for (size_t k = std::min<size_t>(3, route.size() ? route.size() - 1 : 0); k >= 1; --k)
                if (NavGraph::clear(*w, pos, g.at(route[k]), 0.22f, height)) { at = k; break; }
            goalNode = gn;
            repath = 0.6f;
        }
        while (at < route.size() && xzDist(pos, g.at(route[at])) < 0.45f) ++at;   // reached this waypoint
        if (at < route.size()) goal = g.at(route[at]);
        else goal = target;
    } else {
        route.clear();
        at = 0;
    }
    vec3 d = flat(goal - pos);
    const float l = glm::length(d);
    if (l < 1e-4f) return vec3(0);
    d /= l;
    const float stepLen = std::min(l, speed * dt);
    pos += d * stepLen;
    return d;
}
