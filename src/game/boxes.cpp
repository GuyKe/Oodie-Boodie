#include "game/boxes.h"

#include <algorithm>
#include <cmath>

using glm::vec2;
namespace boxes {
static float cross(const vec2& a, const vec2& b) { return a.x * b.y - a.y * b.x; }
static vec2 cross(float w, const vec2& r) { return {-w * r.y, w * r.x}; }
static void corners(const Body& b, vec2 v[4]) {
    const vec2 x(std::cos(b.a), std::sin(b.a)), y(-x.y, x.x);
    v[0] = b.pos - x * b.half.x - y * b.half.y; v[1] = b.pos + x * b.half.x - y * b.half.y; v[2] = b.pos + x * b.half.x + y * b.half.y; v[3] = b.pos - x * b.half.x + y * b.half.y;
}
static float apart(const vec2 p[4], const vec2 q[4], int& face) {   // the face of p that q is farthest out of
    float best = -1e9f;
    for (int i = 0; i < 4; ++i) {
        const vec2 e = p[(i + 1) & 3] - p[i], n = glm::normalize(vec2(e.y, -e.x));
        float low = 1e9f;
        for (int k = 0; k < 4; ++k) low = std::min(low, glm::dot(q[k] - p[i], n));
        if (low > best) { best = low; face = i; }
    }
    return best;
}
static void touch(const std::vector<Body>& body, int ia, int ib, std::vector<Contact>& out) {
    const Body &a = body[ia], &b = body[ib];
    if (glm::length(a.pos - b.pos) > glm::length(a.half) + glm::length(b.half)) return;
    vec2 p[4], q[4];
    corners(a, p);
    corners(b, q);
    int fa = 0, fb = 0;
    const float sa = apart(p, q, fa), sb = apart(q, p, fb);
    if (sa > 0 || sb > 0) return;
    const bool flip = sb > sa + 1e-4f;
    const vec2 *r = flip ? q : p, *o = flip ? p : q;
    const int f = flip ? fb : fa;
    const vec2 r0 = r[f], r1 = r[(f + 1) & 3], t = glm::normalize(r1 - r0), n(t.y, -t.x);
    int g = 0;
    float most = 1e9f;
    for (int i = 0; i < 4; ++i) { const vec2 e = o[(i + 1) & 3] - o[i]; const float d = glm::dot(glm::normalize(vec2(e.y, -e.x)), n); if (d < most) { most = d; g = i; } }
    vec2 c0 = o[g], c1 = o[(g + 1) & 3];
    auto clip = [&](const vec2& at, const vec2& d) {   // keep what lies on the d side of at
        const float d0 = glm::dot(c0 - at, d), d1 = glm::dot(c1 - at, d);
        if (d0 < 0 && d1 < 0) return false;
        if (d0 < 0) c0 += (c1 - c0) * (d0 / (d0 - d1)); else if (d1 < 0) c1 += (c0 - c1) * (d1 / (d1 - d0));
        return true;
    };
    if (!clip(r0, t) || !clip(r1, -t)) return;
    for (const vec2& c : {c0, c1}) {
        const float d = glm::dot(c - r0, n);
        if (d < 0) out.push_back({ia, ib, c, flip ? -n : n, -d, 0, 0, 0, 0});
    }
}
void World::step() {
    static thread_local std::vector<Contact> hit;
    hit.clear();
    const int n = (int)body.size();
    for (Body& b : body) if (!b.gone && b.im > 0) b.vel.y -= kGravity * kStep;
    for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) if (!body[i].gone && !body[j].gone && (body[i].im > 0 || body[j].im > 0)) touch(body, i, j, hit);
    for (Contact& c : hit) {
        const Body &a = body[c.a], &b = body[c.b];
        const vec2 ra = c.p - a.pos, rb = c.p - b.pos, t(-c.n.y, c.n.x);
        c.mn = 1 / (a.im + b.im + a.ii * cross(ra, c.n) * cross(ra, c.n) + b.ii * cross(rb, c.n) * cross(rb, c.n));
        c.mt = 1 / (a.im + b.im + a.ii * cross(ra, t) * cross(ra, t) + b.ii * cross(rb, t) * cross(rb, t));
    }
    for (int it = 0; it < 14; ++it) for (Contact& c : hit) {
        Body &a = body[c.a], &b = body[c.b];
        const vec2 ra = c.p - a.pos, rb = c.p - b.pos, t(-c.n.y, c.n.x);
        auto push = [&](const vec2& j) { a.vel -= j * a.im; a.w -= a.ii * cross(ra, j); b.vel += j * b.im; b.w += b.ii * cross(rb, j); };
        vec2 v = b.vel + cross(b.w, rb) - a.vel - cross(a.w, ra);
        const float bias = 0.15f / kStep * std::max(0.0f, c.depth - 0.0008f), was = c.jn;
        c.jn = std::max(0.0f, was + c.mn * (bias - glm::dot(v, c.n)));
        push(c.n * (c.jn - was));
        v = b.vel + cross(b.w, rb) - a.vel - cross(a.w, ra);
        const float old = c.jt, most = kFriction * c.jn;
        c.jt = std::clamp(old - c.mt * glm::dot(v, t), -most, most);
        push(t * (c.jt - old));
    }
    for (Body& b : body) if (!b.gone && b.im > 0) {
        b.vel *= 0.9985f;
        b.w *= 0.996f;
        b.pos += b.vel * kStep;
        b.a += b.w * kStep;
    }
}
}  // namespace boxes
