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

using glm::vec3;

vec3 closestOnTriangle(const vec3& p, const vec3& a, const vec3& b, const vec3& c) {
    vec3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    vec3 bp = p - b;
    float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    vec3 cp = p - c;
    float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    float denom = 1.0f / (va + vb + vc);
    return a + ab * (vb * denom) + ac * (vc * denom);
}

// Earliest t in [0, maxT] where the unit-speed ray o + dir*t touches the sphere (centre v, radius r).
bool raySphere(const vec3& o, const vec3& dir, const vec3& v, float r, float maxT, float& t) {
    vec3 m = o - v;
    float b = glm::dot(m, dir), c = glm::dot(m, m) - r * r;
    if (c > 0 && b > 0) return false;
    float disc = b * b - c;
    if (disc < 0) return false;
    t = std::max(-b - std::sqrt(disc), 0.0f);
    return t <= maxT;
}

// Earliest hit of the ray with the side of the cylinder of radius r around segment p-q.
bool rayCylinder(const vec3& o, const vec3& dir, const vec3& p, const vec3& q, float r, float maxT, float& t, vec3& normal) {
    vec3 d = q - p, m = o - p;
    float dd = glm::dot(d, d), nd = glm::dot(dir, d), md = glm::dot(m, d);
    float A = dd - nd * nd;
    if (A < 1e-9f * dd) return false;  // moving along the edge: the end spheres handle it
    float B = dd * glm::dot(m, dir) - nd * md;
    float C = dd * (glm::dot(m, m) - r * r) - md * md;
    float disc = B * B - A * C;
    if (disc < 0) return false;
    t = (-B - std::sqrt(disc)) / A;
    if (t < 0 || t > maxT) return false;
    vec3 h = o + dir * t;
    float s = glm::dot(h - p, d) / dd;
    if (s < 0 || s > 1) return false;
    normal = (h - (p + d * s)) / r;
    return true;
}
}  // namespace

// ---------------------------------------------------------------- triangle mesh

void TriangleMesh::build(const std::vector<vec3>& pos, const std::vector<uint32_t>& idx) {
    tris_.clear();
    nodes_.clear();
    tris_.reserve(idx.size() / 3);
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Tri t{pos[idx[i]], pos[idx[i + 1]], pos[idx[i + 2]]};
        vec3 n = glm::cross(t.b - t.a, t.c - t.a);
        if (glm::dot(n, n) < 1e-14f) continue;  // degenerate
        tris_.push_back(t);
    }
    if (tris_.empty()) return;
    nodes_.reserve(tris_.size() / 2);
    nodes_.push_back({});
    buildRec(0, 0, (uint32_t)tris_.size());
}

void TriangleMesh::buildRec(uint32_t node, uint32_t begin, uint32_t end) {
    vec3 lo(1e30f), hi(-1e30f), clo(1e30f), chi(-1e30f);
    for (uint32_t i = begin; i < end; ++i) {
        const Tri& t = tris_[i];
        lo = glm::min(lo, glm::min(t.a, glm::min(t.b, t.c)));
        hi = glm::max(hi, glm::max(t.a, glm::max(t.b, t.c)));
        vec3 c = (t.a + t.b + t.c) * (1.0f / 3.0f);
        clo = glm::min(clo, c);
        chi = glm::max(chi, c);
    }
    nodes_[node].lo = lo;
    nodes_[node].hi = hi;
    if (end - begin <= 4) {
        nodes_[node].left = begin;
        nodes_[node].count = (uint16_t)(end - begin);
        return;
    }
    vec3 ext = chi - clo;
    int axis = ext.x >= ext.y && ext.x >= ext.z ? 0 : (ext.y >= ext.z ? 1 : 2);
    uint32_t mid = (begin + end) / 2;
    std::nth_element(tris_.begin() + begin, tris_.begin() + mid, tris_.begin() + end, [axis](const Tri& l, const Tri& r) {
        return (l.a[axis] + l.b[axis] + l.c[axis]) < (r.a[axis] + r.b[axis] + r.c[axis]);
    });
    uint32_t child = (uint32_t)nodes_.size();
    nodes_.resize(nodes_.size() + 2);
    nodes_[node].left = child;
    nodes_[node].count = 0;
    buildRec(child, begin, mid);
    buildRec(child + 1, mid, end);
}

template <typename F>
void TriangleMesh::query(const vec3& lo, const vec3& hi, F&& visit) const {
    if (nodes_.empty()) return;
    uint32_t stack[96];
    int sp = 0;
    stack[sp++] = 0;
    while (sp) {
        const Node& n = nodes_[stack[--sp]];
        if (n.hi.x < lo.x || n.lo.x > hi.x || n.hi.y < lo.y || n.lo.y > hi.y || n.hi.z < lo.z || n.lo.z > hi.z) continue;
        if (n.count) {
            for (uint32_t i = 0; i < n.count; ++i) visit(tris_[n.left + i]);
        } else {
            stack[sp++] = n.left;
            stack[sp++] = n.left + 1;
        }
    }
}

float TriangleMesh::distance(const vec3& p, float cap) const {
    float best = cap;
    query(p - vec3(cap), p + vec3(cap), [&](const Tri& t) { best = std::min(best, glm::length(p - closestOnTriangle(p, t.a, t.b, t.c))); });
    return best;
}

bool TriangleMesh::depenetrate(const vec3& c, float radius, vec3& push) const {
    float deepest = 0.0f;
    query(c - vec3(radius), c + vec3(radius), [&](const Tri& t) {
        vec3 cp = closestOnTriangle(c, t.a, t.b, t.c);
        vec3 d = c - cp;
        float dist = glm::length(d);
        float depth = radius - dist;
        if (depth <= deepest) return;
        vec3 n = dist > 1e-6f ? d / dist : glm::normalize(glm::cross(t.b - t.a, t.c - t.a));
        deepest = depth;
        push = n * depth;
    });
    return deepest > 0.0f;
}

bool TriangleMesh::sphereCast(const vec3& o, float r, const vec3& dir, float maxDist, float& tHit, vec3& normal, vec3& point) const {
    if (maxDist <= 0.0f || nodes_.empty()) return false;
    constexpr float kMoveIn = -1e-4f;  // a contact only blocks if the motion goes into the surface
    const vec3 end = o + dir * maxDist;
    const vec3 lo = glm::min(o, end) - vec3(r + 1e-3f), hi = glm::max(o, end) + vec3(r + 1e-3f);
    float best = maxDist;
    bool found = false;
    query(lo, hi, [&](const Tri& t) {
        // Already overlapping this triangle at the start: ignore it (Unity semantics).
        if (glm::length(o - closestOnTriangle(o, t.a, t.b, t.c)) < r - 1e-4f) return;
        float tt;
        vec3 n;
        auto consider = [&](float time, const vec3& nrm) {
            if (time < best && glm::dot(dir, nrm) < kMoveIn) {
                best = time;
                normal = nrm;
                found = true;
            }
        };
        // face: the triangle's plane pushed out by r toward the side the sphere comes from
        vec3 tn = glm::normalize(glm::cross(t.b - t.a, t.c - t.a));
        float side = glm::dot(o - t.a, tn);
        if (side < 0) { tn = -tn; side = -side; }
        float denom = glm::dot(dir, tn);
        if (denom < kMoveIn) {
            float time = std::max((side - r) / -denom, 0.0f);
            if (time <= best) {
                vec3 q = o + dir * time - tn * r;  // contact point on the plane
                vec3 cp = closestOnTriangle(q, t.a, t.b, t.c);
                if (glm::dot(q - cp, q - cp) < 1e-8f) consider(time, tn);
            }
        }
        const vec3 v[3] = {t.a, t.b, t.c};
        for (int i = 0; i < 3; ++i) {
            if (raySphere(o, dir, v[i], r, best, tt)) consider(tt, (o + dir * tt - v[i]) / r);
            if (rayCylinder(o, dir, v[i], v[(i + 1) % 3], r, best, tt, n)) consider(tt, n);
        }
    });
    if (!found) return false;
    tHit = best;
    point = o + dir * best - normal * r;
    return true;
}

bool TriangleMesh::raycast(const vec3& o, const vec3& d, float maxDist, float& tHit, vec3& normal) const {
    if (nodes_.empty()) return false;
    const vec3 inv(1.0f / (std::fabs(d.x) > 1e-9f ? d.x : 1e-9f), 1.0f / (std::fabs(d.y) > 1e-9f ? d.y : 1e-9f), 1.0f / (std::fabs(d.z) > 1e-9f ? d.z : 1e-9f));
    float best = maxDist;
    bool found = false;
    auto enter = [&](const Node& n) {
        const vec3 a = (n.lo - o) * inv, b = (n.hi - o) * inv, lo = glm::min(a, b), hi = glm::max(a, b);
        const float t0 = std::max(std::max(lo.x, lo.y), std::max(lo.z, 0.0f)), t1 = std::min(std::min(hi.x, hi.y), std::min(hi.z, best));
        return t0 <= t1 * 1.00001f + 1e-5f ? t0 : 1e30f;
    };
    uint32_t stack[64];
    int sp = 0;
    if (enter(nodes_[0]) < 1e29f) stack[sp++] = 0;
    while (sp) {
        const Node& n = nodes_[stack[--sp]];
        if (enter(n) > best) continue;
        if (n.count) {
            for (uint32_t i = 0; i < n.count; ++i) {
                const Tri& t = tris_[n.left + i];
                const vec3 e1 = t.b - t.a, e2 = t.c - t.a, p = glm::cross(d, e2);
                const float det = glm::dot(e1, p);
                if (std::fabs(det) < 1e-12f) continue;
                const float k = 1.0f / det;
                const vec3 s = o - t.a, q = glm::cross(s, e1);
                const float u = glm::dot(s, p) * k, v = glm::dot(d, q) * k, tt = glm::dot(e2, q) * k;
                if (u < 0 || v < 0 || u + v > 1 || tt < 1e-5f || tt >= best) continue;
                best = tt;
                normal = glm::normalize(glm::cross(e1, e2));
                found = true;
            }
        } else if (sp < 62) {
            const float a = enter(nodes_[n.left]), b = enter(nodes_[n.left + 1]);
            if (a <= b) { if (b < 1e29f) stack[sp++] = n.left + 1; if (a < 1e29f) stack[sp++] = n.left; }
            else { if (a < 1e29f) stack[sp++] = n.left; if (b < 1e29f) stack[sp++] = n.left + 1; }
        }
    }
    if (!found) return false;
    if (glm::dot(normal, d) > 0) normal = -normal;
    tHit = best;
    return true;
}

// ---------------------------------------------------------------- boxes + mesh
bool CollisionWorld::raycast(const glm::vec3& o, const glm::vec3& d, float maxDist, CastHit& out) const {
    float t = maxDist;
    glm::vec3 n;
    bool hit = false;
    for (const TriangleMesh* m : {&mesh_, &extra_}) if (m->raycast(o, d, t, t, n)) { hit = true; out.normal = n; }
    if (!hit) return false;
    out.distance = t;
    out.point = o + d * t;
    out.box = -1;
    return true;
}


float CollisionWorld::distance(const glm::vec3& p) const {
    float best = 1e9f;
    for (const auto& b : boxes_) best = std::min(best, boxSdf(b, p, nullptr));
    if (!mesh_.empty()) best = std::min(best, mesh_.distance(p, std::min(best, 8.0f)));
    if (!extra_.empty()) best = std::min(best, extra_.distance(p, std::min(best, 8.0f)));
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
    glm::vec3 meshPush;
    if (mesh_.depenetrate(c, radius, meshPush) && glm::length(meshPush) > deepest) {
        push = meshPush;
        deepest = glm::length(meshPush);
    }
    if (extra_.depenetrate(c, radius, meshPush) && glm::length(meshPush) > deepest) {
        push = meshPush;
        deepest = glm::length(meshPush);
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
    float tm;
    glm::vec3 nm, pm;
    for (const TriangleMesh* m : {&mesh_, &extra_}) {
        if (m->empty() || !m->sphereCast(origin, radius, dir, bestT, tm, nm, pm)) continue;
        bestT = tm;
        out.distance = tm;
        out.normal = nm;
        out.point = pm;
        out.box = -1;  // level geometry has no per-surface slipperiness
        found = true;
    }
    return found;
}
