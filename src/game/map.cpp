#include "game/map.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <queue>

#include "common/log.h"
#include "game/props.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

int Map::room(const std::string& n, float x0, float z0, float x1, float z1, float h, const Style& s, bool safe) {
    rooms.push_back({n, {x0, z0, x1, z1}, h, s, safe});
    return (int)rooms.size() - 1;
}
void Map::door(float x, float z, bool alongX, float w, float h, int kind) {
    Door d;
    d.pos = {x, 0, z};
    d.alongX = alongX;
    d.w = w;
    d.h = h;
    d.kind = kind;
    d.open = kind == DOOR_OPEN ? 1.0f : 0.0f;
    doors.push_back(d);
}

int Map::roomAt(const vec3& p) const { return cellId((int)std::floor(p.x), (int)std::floor(p.z)); }

bool Map::solidAt(const vec3& p) const {
    const int r = roomAt(p);
    if (r < 0 || p.y < 0 || p.y > rooms[r].h) return true;
    for (int ax = 0; ax < 2; ++ax) {   // the wall lines around this cell
        const float v = ax ? p.z : p.x, line = std::round(v);
        if (std::fabs(v - line) >= kWall - 1e-3f) continue;
        const int cx = (int)std::floor(p.x), cz = (int)std::floor(p.z), l = (int)line;
        const int a = ax ? cellId(cx, l - 1) : cellId(l - 1, cz), b2 = ax ? cellId(cx, l) : cellId(l, cz);
        if (a == b2) continue;
        bool inDoor = false;
        for (const Door& d : doors) if (d.alongX == (ax == 1) && std::fabs((d.alongX ? d.pos.z : d.pos.x) - line) < 0.01f && std::fabs((d.alongX ? p.x - d.pos.x : p.z - d.pos.z)) < d.w / 2 && p.y < d.h) inDoor = true;
        if (!inDoor) return true;
    }
    for (const OrientedBox& o : b.cboxes) {
        const vec3 dd = p - o.c;
        const float rr = glm::dot(o.h, o.h);
        if (glm::dot(dd, dd) > rr) continue;
        const vec3 q = glm::transpose(o.rot) * dd;
        if (std::fabs(q.x) < o.h.x && std::fabs(q.y) < o.h.y && std::fabs(q.z) < o.h.z) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------- walls
void Map::wallRun(bool alongX, int line, int from, int to, int side, int id, float s, float e) {
    // one face of a wall, seen from room `id`; `side` = +1 when the room is at the higher coordinate
    const Room& R = rooms[id];
    const Style& S = R.s;
    const float at = line + side * kWall;
    const vec3 n = alongX ? vec3(0, 0, side) : vec3(side, 0, 0);
    auto P = [&](float t, float y, float out = 0) { return alongX ? vec3(t, y, at + side * out) : vec3(at + side * out, y, t); };
    // the direction in which t grows, seen from the front, goes right when cross(up, n) agrees
    const vec3 along = alongX ? vec3(1, 0, 0) : vec3(0, 0, 1);
    const bool fwd = glm::dot(glm::cross(vec3(0, 1, 0), n), along) > 0;
    auto piece = [&](float t0, float t1, float y0, float y1, const Mat& m, float out = 0, bool col = true) {
        if (t1 - t0 < 1e-3f || y1 - y0 < 1e-3f) return;
        const vec3 a = P(fwd ? t0 : t1, y0, out), c = P(fwd ? t1 : t0, y0, out), up(0, y1 - y0, 0);
        b.quad(a, c, c + up, a + up, m);
        if (col) b.cquad(a, c, c + up, a + up);
    };
    auto strip = [&](float t0, float t1, float y0, float y1, float thick, const Mat& m) {
        if (t1 - t0 < 0.02f) return;
        const vec3 c = (P(t0, y0) + P(t1, y1)) * 0.5f + n * (thick * 0.5f);
        b.box(c, alongX ? vec3((t1 - t0) / 2, (y1 - y0) / 2, thick / 2) : vec3(thick / 2, (y1 - y0) / 2, (t1 - t0) / 2), m, 0.008f);
    };
    auto wash = [&](float t0, float t1, float y0, float y1, int layer, float alpha, bool flip) {
        const vec3 a = P(fwd ? t0 : t1, y0, 0.006f), c = P(fwd ? t1 : t0, y0, 0.006f), up(0, y1 - y0, 0);
        const vec3 q[4] = {a, c, c + up, a + up}, f[4] = {c + up, a + up, a, c};
        b.decalQuad(flip ? f : q, layer, vec3(1), alpha, 0, 0, {t0 * 0.25f, 0, t1 * 0.25f, 1});
    };
    // openings in this stretch
    struct Gap { float a, b, h; };
    std::vector<Gap> gaps;
    for (const Door& d : doors)
        if (d.alongX == alongX && std::fabs((alongX ? d.pos.z : d.pos.x) - line) < 0.01f) {
            const float c = alongX ? d.pos.x : d.pos.z;
            if (c > from && c < to) gaps.push_back({c - d.w / 2, c + d.w / 2, d.h});
        }
    // the mirror is a hole in the wall that shows the reflected room
    if (mirror.enabled && mirror.room == id && std::fabs(glm::dot(mirror.center - P(0, 0), n)) < 0.05f && glm::dot(mirror.normal, n) > 0.9f) {
        const float c = alongX ? mirror.center.x : mirror.center.z, y0 = mirror.center.y - mirror.halfH, y1 = mirror.center.y + mirror.halfH;
        if (c > from && c < to) {
            piece(s, c - mirror.halfW, 0, R.h, S.wallUp);
            piece(c + mirror.halfW, e, 0, R.h, S.wallUp);
            piece(c - mirror.halfW, c + mirror.halfW, 0, y0, S.wallUp);
            piece(c - mirror.halfW, c + mirror.halfW, y1, R.h, S.wallUp);
            b.cquad(P(c - mirror.halfW, y0), P(c + mirror.halfW, y0), P(c + mirror.halfW, y1), P(c - mirror.halfW, y1));
            strip(s, e, 0, 0.12f, 0.03f, S.trim);
            wash(s, e, 0.0f, 0.5f, D_EDGE, 0.5f, true);
            return;
        }
    }
    std::sort(gaps.begin(), gaps.end(), [](const Gap& x, const Gap& y) { return x.a < y.a; });
    b.worldUv = true;
    float t = s;
    auto full = [&](float t0, float t1) {
        const float lo = std::min(S.lowH, R.h);
        piece(t0, t1, 0, lo, S.wallLow);
        piece(t0, t1, lo, R.h, S.wallUp);
        b.worldUv = false;
        strip(t0, t1, 0, 0.12f, 0.035f, S.trim);
        if (lo > 0.2f && lo < R.h) { strip(t0, t1, lo - 0.02f, lo + 0.02f, 0.025f, S.trim); Mat paint(M_PLAIN, S.stripe, 0, 1.5f); piece(t0, t1, lo + 0.06f, lo + 0.16f, paint, 0.004f, false); }
        strip(t0, t1, R.h - 0.09f, R.h, 0.05f, S.trim);
        b.worldUv = true;
        wash(t0, t1, 0, 0.9f, D_EDGE, 0.75f, true);
        wash(t0, t1, R.h - 0.8f, R.h, D_EDGE, 0.6f, false);
        // grime, rust and worse
        const float len = t1 - t0;
        const int spots = (int)(len * (0.25f + S.dirt * 0.6f));
        for (int i = 0; i < spots; ++i) {
            const float w = rng.range(0.8f, 2.0f), h = rng.range(0.8f, std::min(2.4f, R.h - 0.3f)), c = rng.range(t0 + 0.2f, t1 - 0.2f);
            if (c - w / 2 < t0 || c + w / 2 > t1) continue;
            const float k = rng.f();
            const vec3 up(0, 1, 0);
            if (k < S.gore) {
                const int kind = rng.i(5);
                if (kind == 0) b.decal(P(c, rng.range(0.7f, 1.5f), 0.005f), n, up, w, w, D_BLOOD, vec3(1), 0.95f, 4);
                else if (kind == 1) b.decal(P(c, 0.8f, 0.005f), n, up, w * 0.8f, 1.4f, D_SMEAR, vec3(1), 0.95f, 4);
                else if (kind == 2) { { const float hy = rng.range(0.7f, 1.5f), tilt = rng.range(-0.5f, 0.5f); b.decal(P(c, hy, 0.005f), n, glm::normalize(up + along * tilt), 0.3f, 0.3f, D_HAND, vec3(1), 0.95f, 4); } }
                else { const float hy = rng.range(0.9f, 1.8f), tilt = rng.range(-0.6f, 0.6f); b.decal(P(c, hy, 0.005f), n, glm::normalize(up + along * tilt), 0.7f, 1.0f, D_CLAW, vec3(1), 0.95f); }
            } else if (rng.f() < S.dirt) {
                const int kind = rng.i(4);
                b.decal(P(c, R.h - 0.1f - h / 2, 0.003f), n, up, w, h, kind == 0 ? D_RUST : D_GRIME, vec3(1), 0.35f + 0.5f * S.dirt);
                if (kind == 1) b.decal(P(c, rng.range(0.6f, 2.0f), 0.004f), n, up, 1.4f, 1.4f, D_CRACK);
                if (kind == 2 && S.dirt > 0.5f) b.decal(P(c, 0.6f, 0.004f), n, up, 1.6f, 1.2f, D_MOSS, vec3(1), 0.9f);
            }
        }
    };
    for (const Gap& g : gaps) {
        full(t, g.a);
        piece(g.a, g.b, g.h, R.h, S.wallUp);
        b.worldUv = false;
        strip(g.a, g.b, R.h - 0.09f, R.h, 0.05f, S.trim);
        b.worldUv = true;
        t = g.b;
    }
    full(t, e);
    b.worldUv = false;
    // ribs, conduits and small wall fixtures
    if (S.ribs > 0)
        for (float x = std::ceil((s + 0.3f) / S.ribs) * S.ribs; x < e - 0.3f; x += S.ribs) {
            bool nearDoor = false;
            for (const Gap& g : gaps) nearDoor |= x > g.a - 0.35f && x < g.b + 0.35f;
            if (nearDoor) continue;
            const vec3 c = P(x, R.h / 2, 0.06f), h = alongX ? vec3(0.13f, R.h / 2, 0.06f) : vec3(0.06f, R.h / 2, 0.13f);
            if (S.ceiling == CEIL_ROCK) continue;
            b.solid(c, h, S.trim, 0.02f);
            b.box(P(x, 0.25f, 0.07f), alongX ? vec3(0.17f, 0.25f, 0.075f) : vec3(0.075f, 0.25f, 0.17f), S.trim.dim(0.8f), 0.02f);
        }
}

static void addDoorTrim(Map& m, const Door& d, float side) {
    Builder& b = m.b;
    const Style& S = m.rooms[side < 0 ? d.a : d.b].s;
    auto s = b.at(d.pos + (d.alongX ? vec3(0, 0, side * kWall) : vec3(side * kWall, 0, 0)), d.alongX ? (side > 0 ? 0.0f : 3.14159265f) : (side > 0 ? 1.5707963f : -1.5707963f));
    const Mat fr = d.kind == DOOR_BLAST ? Mat(M_HAZARD, vec3(0.95f), 0, 0.8f) : Mat(M_METAL, S.trim.tint * 0.8f, 0.7f, 1);
    const float t = d.kind == DOOR_BLAST ? 0.22f : 0.1f, out = d.kind == DOOR_BLAST ? 0.09f : 0.05f;
    for (int k = -1; k <= 1; k += 2) b.box({k * (d.w / 2 + t / 2), (d.h + t) / 2, out / 2}, {t / 2, (d.h + t) / 2, out / 2}, fr, 0.012f);
    b.box({0, d.h + t / 2, out / 2}, {d.w / 2, t / 2, out / 2}, fr, 0.012f);
    if (d.w < 4) {   // a lamp and a sign over it
        const bool safe = m.rooms[d.a].safe && m.rooms[d.b].safe;
        b.box({0, d.h + t + 0.12f, 0.05f}, {0.16f, 0.05f, 0.05f}, Glow(safe ? vec3(0.4f, 1, 0.6f) : vec3(1, 0.35f, 0.15f), 2.2f), 0.02f);
        const std::string& to = m.rooms[side < 0 ? d.b : d.a].name;
        if (m.rooms[side < 0 ? d.a : d.b].h > d.h + 0.75f) {
            const float w = Builder::textWidth(to, 0.11f) / 2 + 0.12f;
            b.box({0, d.h + t + 0.36f, 0.02f}, {w, 0.13f, 0.02f}, Mat(M_METAL, vec3(0.16f, 0.18f, 0.2f), 0.3f, 1), 0.01f);
            b.text(to, {0, d.h + t + 0.36f, 0.046f}, {1, 0, 0}, {0, 1, 0}, 0.11f, vec3(0.95f, 0.93f, 0.85f), 0.4f);
        }
    }
}

void Map::doorFrame(const Door& d) {
    // the jambs, lintel and threshold inside the wall
    b.roomA = d.a;
    b.roomB = d.b;
    const Mat jamb(M_METAL, vec3(0.62f), 0.6f, 1);
    const vec3 x = d.alongX ? vec3(1, 0, 0) : vec3(0, 0, 1), z = d.alongX ? vec3(0, 0, 1) : vec3(1, 0, 0), up(0, 1, 0);
    auto q = [&](vec3 p0, vec3 p1, vec3 p2, vec3 p3, const vec3& n) { if (glm::dot(glm::cross(p1 - p0, p3 - p0), n) < 0) std::swap(p1, p3); b.quad(p0, p1, p2, p3, jamb); b.cquad(p0, p1, p2, p3); };
    for (int s = -1; s <= 1; s += 2) {
        const vec3 c = d.pos + x * (s * d.w / 2);
        q(c - z * kWall, c + z * kWall, c + z * kWall + up * d.h, c - z * kWall + up * d.h, x * -(float)s);
    }
    const vec3 c = d.pos + up * d.h, hw = x * (d.w / 2);
    q(c - hw - z * kWall, c + hw - z * kWall, c + hw + z * kWall, c - hw + z * kWall, -up);
    b.box(d.pos + up * 0.004f, d.alongX ? vec3(d.w / 2, 0.006f, kWall) : vec3(kWall, 0.006f, d.w / 2), Mat(M_TREAD, vec3(0.7f), 0.5f, 0.8f), 0.002f);
    b.roomB = -1;
    b.roomA = d.a;
    addDoorTrim(*this, d, -1);
    b.roomA = d.b;
    addDoorTrim(*this, d, 1);
}

// ---------------------------------------------------------------------------------------------- ceilings and lamps
void Map::ceilingOf(int id) {
    const Room& R = rooms[id];
    const Style& S = R.s;
    const Rect& r = R.r;
    const float h = R.h;
    const bool lx = r.w() >= r.d();   // the long axis
    const float L0 = lx ? r.x0 : r.z0, L1 = lx ? r.x1 : r.z1, W0 = lx ? r.z0 : r.x0, W1 = lx ? r.z1 : r.x1;
    auto P = [&](float l, float w, float y) { return lx ? vec3(l, y, w) : vec3(w, y, l); };
    auto H = [&](float l, float w, float y) { return lx ? vec3(l, y, w) : vec3(w, y, l); };
    if (S.ceiling == CEIL_PIPES || S.ceiling == CEIL_TRUSS) {
        const float bh = S.ceiling == CEIL_TRUSS ? 0.3f : 0.12f;
        for (float l = L0 + 2; l < L1 - 1; l += 4) {   // I-beams across
            const float w = (W1 - W0) / 2 - kWall, m = (W0 + W1) / 2;
            b.box(P(l, m, h - 0.03f), H(0.12f, w, 0.02f), S.trim, 0.006f);
            b.box(P(l, m, h - bh), H(0.03f, w, bh * 0.8f), S.trim, 0.006f);
            b.box(P(l, m, h - bh * 1.9f), H(0.12f, w, 0.02f), S.trim, 0.006f);
        }
        static const vec3 cols[5] = {{0.75f, 0.76f, 0.78f}, {0.62f, 0.2f, 0.15f}, {0.75f, 0.6f, 0.2f}, {0.25f, 0.4f, 0.5f}, {0.4f, 0.42f, 0.4f}};
        const int runs = S.ceiling == CEIL_TRUSS ? 2 : 4;
        float w = W0 + 0.45f;
        for (int k = 0; k < runs && w < W1 - 0.4f; ++k) {
            const float rad = rng.range(0.045f, 0.11f), y = h - bh * 2 - 0.05f - rad;
            const Mat m(k % 3 == 2 ? M_RUST : M_METAL, cols[rng.i(5)], 0.5f, 1);
            b.tube({P(L0 + kWall, w, y), P(L1 - kWall, w, y)}, rad, 8, m);
            for (float l = L0 + 1.6f; l < L1; l += 3.2f) { b.torus(P(l, w, y), H(1, 0, 0), rad + 0.012f, 0.018f, 10, 4, S.trim); b.cyl(P(l, w, y + rad), P(l, w, h), 0.01f, 0.01f, 4, S.trim, false); }
            if (rng.chance(0.4f)) b.torus(P(L0 + 1.0f + rng.f() * (L1 - L0 - 2), w, y - rad - 0.12f), {0, 1, 0}, 0.11f, 0.014f, 12, 5, Mat(M_PLAIN, {0.7f, 0.1f, 0.08f}));
            w += rad * 2 + rng.range(0.12f, 0.25f);
        }
        {   // a square duct on the other side
            const float dw = 0.3f, y = h - bh * 2 - 0.28f, wd = W1 - kWall - 0.1f - dw;
            if (W1 - W0 > 3.5f) {
                b.box(P((L0 + L1) / 2, wd, y), H((L1 - L0) / 2 - kWall, dw, 0.22f), Mat(M_METAL, vec3(0.62f, 0.64f, 0.66f), 0.6f, 1.5f), 0.02f);
                for (float l = L0 + 1; l < L1 - 0.6f; l += 2.4f) b.box(P(l, wd, y), H(0.03f, dw + 0.025f, 0.245f), S.trim, 0.008f);
                for (float l = L0 + 2.2f; l < L1 - 1; l += 4.8f) { b.box(P(l, wd, y - 0.225f), H(0.28f, 0.18f, 0.012f), Mat(M_VENT, vec3(0.8f), 0.4f).fit(), 0.004f); }
            }
        }
        // slack cables
        for (int k = 0; k < (int)((L1 - L0) / 7); ++k) {
            const float l = rng.range(L0 + 1, L1 - 3), ww = rng.range(W0 + 0.8f, W1 - 0.8f), drop = rng.range(0.25f, 0.7f);
            std::vector<vec3> c;
            for (int i = 0; i <= 8; ++i) { const float t = i / 8.0f; c.push_back(P(l + t * 2.2f, ww + 0.2f * t, h - bh - drop * 4 * t * (1 - t))); }
            b.tube(c, 0.014f, 4, Mat(M_RUBBER, vec3(0.13f)), false);
        }
    } else if (S.ceiling == CEIL_ROCK) {
        for (int k = 0; k < (int)(r.w() * r.d() * 0.35f); ++k) {
            const vec3 p{rng.range(r.x0 + 0.4f, r.x1 - 0.4f), h, rng.range(r.z0 + 0.4f, r.z1 - 0.4f)};
            const float s = rng.range(0.15f, 0.7f);
            if (rng.chance(0.45f)) b.cyl(p + vec3(0, 0.1f, 0), p - vec3(rng.range(-0.1f, 0.1f), s * 1.8f, 0), s * 0.35f, 0.01f, 6, S.ceil, false);
            else b.rock(p, {s, s * 0.6f, s}, rng.next(), S.ceil, 0);
        }
    }
    // lamps
    if (S.lamp == LAMP_NONE) return;
    const int nl = std::max(1, (int)std::round((L1 - L0) / S.lampStep)), nw = std::max(1, (int)std::round((W1 - W0) / (S.lampStep * 1.1f)));
    const float drop = S.ceiling == CEIL_PIPES ? 0.34f : S.ceiling == CEIL_TRUSS ? 0.7f : 0.0f;
    float acc = rng.f() * 0.6f;   // broken lamps are spread evenly so no room goes completely dark
    for (int i = 0; i < nl; ++i)
        for (int j = 0; j < nw; ++j) {
            const vec3 p = P(L0 + (L1 - L0) * (i + 0.5f) / nl, W0 + (W1 - W0) * (j + 0.5f) / nw, h - drop);
            acc += S.lampDead;
            b.mains = true;
            const bool dead = acc >= 1;
            if (dead) acc -= 1;
            const vec3 col = S.lampCol;
            const float g = dead ? 0 : 5.0f;
            const Mat bulb = dead ? Mat(M_PLAIN, vec3(0.35f)) : Glow(glm::mix(col, vec3(1), 0.35f), g), shell(M_METAL, vec3(0.7f), 0.4f, 1);
            const int fz = b.roomA;
            (void)fz;
            if (S.lamp == LAMP_TUBE) {
                const float tilt = dead ? 0.35f : 0.0f;
                auto sc = b.with(glm::translate(glm::mat4(1), p) * glm::rotate(glm::mat4(1), lx ? 0.0f : 1.5707963f, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1), tilt, vec3(0, 0, 1)));
                b.box({0, -0.05f, 0}, {0.68f, 0.03f, 0.13f}, shell, 0.012f);
                for (int k = -1; k <= 1; k += 2) b.cyl({-0.6f, -0.105f, k * 0.06f}, {0.6f, -0.105f, k * 0.06f}, 0.02f, 0.02f, 8, bulb);
                for (int k = -1; k <= 1; k += 2) { b.box({k * 0.63f, -0.1f, 0}, {0.025f, 0.035f, 0.11f}, shell, 0.006f); if (drop > 0) b.cyl({k * 0.5f, -0.02f, 0}, {k * 0.5f, drop, 0}, 0.008f, 0.008f, 4, shell, false); }
            } else if (S.lamp == LAMP_PANEL) {
                b.box(p - vec3(0, 0.012f, 0), {0.62f, 0.012f, 0.62f}, shell, 0.006f);
                b.box(p - vec3(0, 0.026f, 0), {0.55f, 0.006f, 0.55f}, bulb, 0.002f);
            } else if (S.lamp == LAMP_CAGE) {
                b.cyl(p, p - vec3(0, 0.08f, 0), 0.12f, 0.12f, 10, shell);
                b.sphere(p - vec3(0, 0.17f, 0), {0.075f, 0.1f, 0.075f}, bulb, 6, 8);
                for (int k = 0; k < 4; ++k) { const float a = k * 0.785f; const vec3 d(std::cos(a) * 0.105f, 0, std::sin(a) * 0.105f); b.tube({p + d - vec3(0, 0.07f, 0), p + d - vec3(0, 0.2f, 0), p - vec3(0, 0.3f, 0), p - d - vec3(0, 0.2f, 0), p - d - vec3(0, 0.07f, 0)}, 0.007f, 4, shell); }
                b.torus(p - vec3(0, 0.17f, 0), {0, 1, 0}, 0.107f, 0.007f, 12, 4, shell);
            } else {
                const float dl = std::min(1.2f, h * 0.22f);
                const vec3 q = p - vec3(0, dl, 0);
                b.cyl(p + vec3(0, drop, 0), q, 0.012f, 0.012f, 5, Mat(M_RUBBER, vec3(0.12f)), false);
                b.lathe(q - vec3(0, 0.2f, 0), {{0.30f, 0.0f}, {0.24f, 0.09f}, {0.10f, 0.17f}, {0.06f, 0.26f}, {0.0f, 0.27f}}, 14, Mat(M_PLAIN, S.stripe * 0.6f, 0.2f));
                b.lathe(q - vec3(0, 0.2f, 0), {{0.09f, 0.16f}, {0.23f, 0.085f}, {0.29f, 0.0f}}, 14, Mat(M_PLAIN, vec3(0.9f)));
                b.sphere(q - vec3(0, 0.12f, 0), vec3(0.07f), bulb, 6, 8);
            }
            if (dead) { mark("dead", p - vec3(0, 0.15f, 0)); continue; }
            const float low = S.lamp == LAMP_HANG ? std::min(1.2f, h * 0.22f) + 0.25f : 0.22f;
            Lamp l;
            l.pos = p - vec3(0, low, 0);
            l.col = col;
            l.power = S.lampPower;
            l.radius = std::max(9.0f, h * 1.6f + 4);
            l.size = S.lamp == LAMP_CAGE ? 0.08f : 0.35f;
            lamps.push_back(l);
            // the glow around it and a shaft of dusty light
            const float cone = std::min(h - low - 0.1f, 3.2f), cw = cone * 0.75f;
            for (int k = 0; k < 2; ++k) {
                const vec3 d = k ? vec3(1, 0, 0) : vec3(0, 0, 1);
                b.decal(l.pos - vec3(0, cone / 2 - 0.12f, 0), d, {0, 1, 0}, cw, cone, D_CONE, col, 0.085f * std::min(1.5f, S.lampPower / 3), 1);
            }
            b.decal(l.pos + vec3(0, 0.05f, 0), {0, -1, 0}, {0, 0, 1}, 1.5f, 1.5f, D_SOFT, col, 0.16f, 1);
        }
    b.mains = false;
}

// ---------------------------------------------------------------------------------------------- shell
void Map::shell() {
    b.tag = true;
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (const Room& r : rooms) { x0 = std::min(x0, r.r.x0); z0 = std::min(z0, r.r.z0); x1 = std::max(x1, r.r.x1); z1 = std::max(z1, r.r.z1); }
    gx0_ = (int)x0 - 1; gz0_ = (int)z0 - 1; gw_ = (int)(x1 - x0) + 2; gh_ = (int)(z1 - z0) + 2;
    grid_.assign((size_t)gw_ * gh_, -1);
    for (size_t i = 0; i < rooms.size(); ++i)
        for (int z = (int)rooms[i].r.z0; z < (int)rooms[i].r.z1; ++z)
            for (int x = (int)rooms[i].r.x0; x < (int)rooms[i].r.x1; ++x) {
                int& c = grid_[(z - gz0_) * gw_ + x - gx0_];
                if (c >= 0) LOGE("Map %s: rooms %s and %s overlap at %d,%d", name.c_str(), rooms[c].name.c_str(), rooms[i].name.c_str(), x, z);
                c = (int)i;
            }
    for (Door& d : doors) {
        d.a = d.alongX ? cellId((int)std::floor(d.pos.x), (int)d.pos.z - 1) : cellId((int)d.pos.x - 1, (int)std::floor(d.pos.z));
        d.b = d.alongX ? cellId((int)std::floor(d.pos.x), (int)d.pos.z) : cellId((int)d.pos.x, (int)std::floor(d.pos.z));
        if (d.a < 0 || d.b < 0 || d.a == d.b) LOGE("Map %s: door at %.1f,%.1f does not join two rooms", name.c_str(), d.pos.x, d.pos.z);
    }
    for (size_t i = 0; i < rooms.size(); ++i) {
        const Room& R = rooms[i];
        const Rect& r = R.r;
        inRoom((int)i);
        b.worldUv = true;
        if (R.s.ceiling == CEIL_SKY) {   // out of doors: only something to stand on; what is seen is built by hand
            b.worldUv = false;
            b.cquad({r.x0, 0, r.z1}, {r.x1, 0, r.z1}, {r.x1, 0, r.z0}, {r.x0, 0, r.z0});
            continue;
        }
        b.quad({r.x0, 0, r.z1}, {r.x1, 0, r.z1}, {r.x1, 0, r.z0}, {r.x0, 0, r.z0}, R.s.floor);
        b.quad({r.x0, R.h, r.z0}, {r.x1, R.h, r.z0}, {r.x1, R.h, r.z1}, {r.x0, R.h, r.z1}, R.s.ceil);
        b.worldUv = false;
        b.cquad({r.x0, 0, r.z1}, {r.x1, 0, r.z1}, {r.x1, 0, r.z0}, {r.x0, 0, r.z0});
        b.cquad({r.x0, R.h, r.z0}, {r.x1, R.h, r.z0}, {r.x1, R.h, r.z1}, {r.x0, R.h, r.z1});
        // dark edges where the floor meets the walls
        const float k = kWall, w = 0.7f;
        const vec3 c[4] = {{r.x0 + k, 0.004f, r.z0 + k}, {r.x1 - k, 0.004f, r.z0 + k}, {r.x1 - k, 0.004f, r.z1 - k}, {r.x0 + k, 0.004f, r.z1 - k}};
        const vec3 in[4] = {{0, 0, w}, {-w, 0, 0}, {0, 0, -w}, {w, 0, 0}};
        for (int e = 0; e < 4; ++e) { const vec3 q[4] = {c[e] + in[e], c[(e + 1) % 4] + in[e], c[(e + 1) % 4], c[e]}; const vec3 f[4] = {q[1], q[0], q[3], q[2]}; (void)f; b.decalQuad(q, D_EDGE, vec3(1), 0.8f, 0, 0, {0, 0, 1, 1}); }
        const float area = r.w() * r.d();
        for (int s = 0; s < (int)(area * R.s.dirt * 0.09f) + 1; ++s) {
            const float z = rng.range(0.9f, 2.6f);
            if (r.w() < z + 1 || r.d() < z + 1) continue;
            const vec3 p{rng.range(r.x0 + z / 2 + 0.2f, r.x1 - z / 2 - 0.2f), 0.004f, rng.range(r.z0 + z / 2 + 0.2f, r.z1 - z / 2 - 0.2f)};
            const float a = rng.range(0, 6.28f);
            const vec3 up(std::cos(a), 0, std::sin(a));
            const float q = rng.f();
            if (R.s.ceiling == CEIL_ROCK && q > 0.6f) continue;
            if (q < R.s.gore * 0.7f) b.decal(p, {0, 1, 0}, up, z, z, rng.chance(0.5f) ? D_BLOOD : D_SMEAR, vec3(1), 0.95f, 4);
            else if (q < 0.45f) b.decal(p, {0, 1, 0}, up, z, z, D_STAIN, vec3(1), 0.6f);
            else if (q < 0.65f) b.decal(p, {0, 1, 0}, up, z, z, D_PUDDLE, vec3(0.8f), 0.8f, 4);
            else if (q < 0.8f) b.decal(p, {0, 1, 0}, up, z, z, D_CRACK, vec3(1), 0.9f);
            else b.decal(p, {0, 1, 0}, up, 0.55f, 0.55f, D_PAPER, vec3(0.85f), 1);
        }
    }
    // walls: every line between two different cells
    for (int ax = 0; ax < 2; ++ax) {
        const bool alongX = ax == 0;
        const int lines = alongX ? gh_ : gw_, len = alongX ? gw_ : gh_, l0 = alongX ? gz0_ : gx0_, t0 = alongX ? gx0_ : gz0_;
        auto id = [&](int l, int t) { return alongX ? cellId(t, l) : cellId(l, t); };
        for (int l = l0 + 1; l < l0 + lines; ++l)
            for (int side = -1; side <= 1; side += 2) {
                const int mine = side > 0 ? l : l - 1, other = side > 0 ? l - 1 : l;
                for (int t = t0; t < t0 + len;) {
                    const int r = id(mine, t), o = id(other, t);
                    if (r < 0 || r == o || rooms[r].s.ceiling == CEIL_SKY) { ++t; continue; }
                    int e = t;
                    while (e < t0 + len && id(mine, e) == r && id(other, e) != r) ++e;
                    const float s0 = t + (id(mine, t - 1) != r ? kWall : (id(other, t - 1) == r ? -kWall : 0.0f));
                    const float e0 = e - (id(mine, e) != r ? kWall : (id(other, e) == r ? -kWall : 0.0f));
                    inRoom(r);
                    wallRun(alongX, l, t, e, side, r, s0, e0);
                    t = e;
                }
            }
    }
    for (const Door& d : doors) doorFrame(d);
    for (size_t i = 0; i < rooms.size(); ++i) if (rooms[i].s.ceiling != CEIL_SKY) { inRoom((int)i); ceilingOf((int)i); }
}

void Map::finish() {
    // bucket the triangles by room and 10 m cell so whole pieces can be skipped
    std::map<uint64_t, std::pair<std::vector<uint32_t>, std::vector<uint32_t>>> buckets;
    auto put = [&](const std::vector<uint32_t>& idx, const std::vector<uint32_t>& tags, bool blend) {
        for (size_t t = 0; t < tags.size(); ++t) {
            const vec3 c = (mesh.v[idx[t * 3]].pos + mesh.v[idx[t * 3 + 1]].pos + mesh.v[idx[t * 3 + 2]].pos) / 3.0f;
            const float cs = tags[t] >> 14 & 1 && (tags[t] & 0xffff) != 0xffff ? 6.0f : 10.0f;
            const uint64_t key = ((uint64_t)tags[t] << 16) | ((uint64_t)((int)std::floor(c.x / cs) & 255) << 8) | (uint64_t)((int)std::floor(c.z / cs) & 255);
            auto& bk = buckets[key];
            auto& v = blend ? bk.second : bk.first;
            v.insert(v.end(), idx.begin() + t * 3, idx.begin() + t * 3 + 3);
        }
    };
    if (b.solidTag.size() * 3 != mesh.solid.size() || b.blendTag.size() * 3 != mesh.blend.size()) LOGE("Map %s: untagged geometry", name.c_str());
    put(mesh.solid, b.solidTag, false);
    put(mesh.blend, b.blendTag, true);
    mesh.solid.clear();
    mesh.blend.clear();
    chunks.clear();
    for (auto& [k, v] : buckets) {
        Chunk c;
        c.roomA = (int16_t)((k >> 16) & 0xffff);
        if (c.roomA >= 0 && c.roomA & 0x4000) { c.fine = true; c.roomA &= 0x3fff; }
        c.roomB = (int16_t)(k >> 32);
        c.lo = vec3(1e9f);
        c.hi = vec3(-1e9f);
        for (const auto* list : {&v.first, &v.second}) for (uint32_t i : *list) { c.lo = glm::min(c.lo, mesh.v[i].pos); c.hi = glm::max(c.hi, mesh.v[i].pos); }
        c.solidFirst = (uint32_t)mesh.solid.size(); c.solidCount = (uint32_t)v.first.size();
        c.blendFirst = (uint32_t)mesh.blend.size(); c.blendCount = (uint32_t)v.second.size();
        mesh.solid.insert(mesh.solid.end(), v.first.begin(), v.first.end());
        mesh.blend.insert(mesh.blend.end(), v.second.begin(), v.second.end());
        chunks.push_back(c);
    }
    b.solidTag.clear();
    b.blendTag.clear();
    bakeWorld.setMesh(b.cpos, b.cidx);
    nav.build(bakeWorld, *this);
    if (const Asset a = findAsset("light/" + lightFile)) { if (!(lightFits = loadLight(a))) LOGW("Light volume %s does not fit the map; bake again (--bake-light)", lightFile.c_str()); }
}

// ---------------------------------------------------------------------------------------------- which rooms can be seen
void Map::visible(const vec3& eye, const glm::mat4 vp[2], std::vector<uint8_t>& out) const {
    out.assign(rooms.size(), 0);
    const int start = roomAt(eye);
    if (start < 0) { out.assign(rooms.size(), 1); return; }
    struct R4 { float x0, y0, x1, y1; };
    std::vector<uint8_t> onPath(rooms.size(), 0);
    std::function<void(int, R4, int)> go = [&](int r, R4 c, int depth) {
        out[r] = 1;
        if (depth > 9) return;
        onPath[r] = 1;
        for (const Door& d : doors) {
            if ((d.a != r && d.b != r) || d.open < 0.01f) continue;
            const int o = d.a == r ? d.b : d.a;
            if (o < 0 || onPath[o]) continue;
            R4 q{1, 1, -1, -1};
            const vec3 h = d.alongX ? vec3(d.w / 2, 0, kWall) : vec3(kWall, 0, d.w / 2);
            const vec3 rel = glm::abs(eye - d.pos);
            if (rel.x < h.x + 0.35f && rel.z < h.z + 0.35f && eye.y < d.h + 0.3f) q = {-1, -1, 1, 1};
            else for (int e = 0; e < 2; ++e) {
                int behind = 0;
                for (int i = 0; i < 8; ++i) {
                    const vec4 p = vp[e] * vec4(d.pos + vec3((i & 1) ? h.x : -h.x, (i & 2) ? d.h : 0, (i & 4) ? h.z : -h.z), 1);
                    if (p.w < 0.05f) { ++behind; continue; }
                    q.x0 = std::min(q.x0, p.x / p.w); q.x1 = std::max(q.x1, p.x / p.w); q.y0 = std::min(q.y0, p.y / p.w); q.y1 = std::max(q.y1, p.y / p.w);
                }
                if (behind && behind < 8) q = {-1, -1, 1, 1};
            }
            const R4 n{std::max(c.x0, q.x0), std::max(c.y0, q.y0), std::min(c.x1, q.x1), std::min(c.y1, q.y1)};
            if (n.x0 < n.x1 && n.y0 < n.y1) go(o, n, depth + 1);
        }
        onPath[r] = 0;
    };
    go(start, {-1, -1, 1, 1}, 0);
}

int Map::hops(int a, int c) const {
    if (a < 0 || c < 0) return 99;
    std::vector<int> d(rooms.size(), 99);
    std::queue<int> q;
    d[a] = 0;
    q.push(a);
    while (!q.empty()) {
        const int r = q.front();
        q.pop();
        for (const Door& e : doors) { const int o = e.a == r ? e.b : e.b == r ? e.a : -1; if (o >= 0 && d[o] == 99) { d[o] = d[r] + 1; q.push(o); } }
    }
    return d[c];
}

// ---------------------------------------------------------------------------------------------- navigation
void NavGrid::build(const CollisionWorld& w, const Map& m) {
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (const Room& r : m.rooms) { x0 = std::min(x0, r.r.x0); z0 = std::min(z0, r.r.z0); x1 = std::max(x1, r.r.x1); z1 = std::max(z1, r.r.z1); }
    x0_ = x0; z0_ = z0;
    nx_ = (int)((x1 - x0) * 2); nz_ = (int)((z1 - z0) * 2);
    ok_.assign((size_t)nx_ * nz_, 0);
    wide_ = ok_;
    room_.assign(ok_.size(), -1);
    comp_.assign(ok_.size(), -1);
    count_ = 0;
    for (int c = 0; c < nx_ * nz_; ++c) {
        const vec3 p = center(c);
        const int r = m.roomAt(p);
        room_[c] = (int16_t)r;
        vec3 push;
        if (r < 0 || m.solidAt(p + vec3(0, 0.4f, 0)) || w.depenetrate(p + vec3(0, 0.42f, 0), 0.34f, push) || w.depenetrate(p + vec3(0, 1.0f, 0), 0.3f, push)) continue;
        ok_[c] = 1;
        ++count_;
    }
    for (int c = 0; c < nx_ * nz_; ++c) {   // cells with free neighbours all round are nicer to walk on
        if (!ok_[c]) continue;
        const int x = c % nx_, z = c / nx_;
        bool all = x > 0 && z > 0 && x < nx_ - 1 && z < nz_ - 1;
        for (int k = 0; k < 9 && all; ++k) all = ok_[(z + k / 3 - 1) * nx_ + x + k % 3 - 1];
        wide_[c] = all;
    }
    int16_t n = 0;
    for (int c = 0; c < nx_ * nz_; ++c) {
        if (!ok_[c] || comp_[c] >= 0) continue;
        std::vector<int> st{c};
        comp_[c] = n;
        while (!st.empty()) {
            const int k = st.back();
            st.pop_back();
            const int x = k % nx_, z = k / nx_;
            for (int d = 0; d < 4; ++d) { const int a = x + (d == 0) - (d == 1), e = z + (d == 2) - (d == 3); if (a < 0 || e < 0 || a >= nx_ || e >= nz_) continue; const int q = e * nx_ + a; if (ok_[q] && comp_[q] < 0) { comp_[q] = n; st.push_back(q); } }
        }
        ++n;
    }
}
int NavGrid::cell(const vec3& p) const {
    const int x = (int)std::floor((p.x - x0_) * 2), z = (int)std::floor((p.z - z0_) * 2);
    return x < 0 || z < 0 || x >= nx_ || z >= nz_ ? -1 : z * nx_ + x;
}
vec3 NavGrid::nearest(const vec3& p, float maxR) const {
    float best = maxR * maxR;
    vec3 out(p.x, 0, p.z);
    bool any = false;
    const int R = (int)(maxR * 2) + 1, x = (int)std::floor((p.x - x0_) * 2), z = (int)std::floor((p.z - z0_) * 2);
    for (int dz = -R; dz <= R; ++dz)
        for (int dx = -R; dx <= R; ++dx) {
            const int a = x + dx, c = z + dz;
            if (a < 0 || c < 0 || a >= nx_ || c >= nz_ || !ok_[c * nx_ + a]) continue;
            const vec3 q = center(c * nx_ + a);
            const float d = (q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z);
            if (d < best) { best = d; out = q; any = true; }
        }
    (void)any;
    return out;
}
vec3 NavGrid::random(Rng& r, int room) const {
    for (int i = 0; i < 4000; ++i) { const int c = r.i(nx_ * nz_); if (wide_[c] && (room < 0 || room_[c] == room)) return center(c); }
    for (int c = 0; c < nx_ * nz_; ++c) if (ok_[c] && (room < 0 || room_[c] == room)) return center(c);
    return vec3(0);
}
bool NavGrid::connected(const vec3& a, const vec3& b) const { const int x = cell(a), y = cell(b); return x >= 0 && y >= 0 && ok_[x] && ok_[y] && comp_[x] == comp_[y]; }
bool NavGrid::lineFree(const vec3& a, const vec3& b) const {
    const float l = xzDist(a, b);
    const int n = (int)(l / 0.2f) + 1;
    for (int i = 0; i <= n; ++i) if (!walkable(glm::mix(a, b, (float)i / n))) return false;
    return true;
}
std::vector<vec3> NavGrid::path(const vec3& from, const vec3& to) const {
    const int s = cell(walkable(from) ? from : nearest(from)), e = cell(walkable(to) ? to : nearest(to));
    if (s < 0 || e < 0 || !ok_[s] || !ok_[e] || comp_[s] != comp_[e]) return {};
    static thread_local std::vector<float> g;
    static thread_local std::vector<int> prev;
    g.assign(ok_.size(), 1e9f);
    prev.assign(ok_.size(), -1);
    using N = std::pair<float, int>;
    std::priority_queue<N, std::vector<N>, std::greater<N>> q;
    auto H = [&](int c) { return std::hypot((float)(c % nx_ - e % nx_), (float)(c / nx_ - e / nx_)); };
    g[s] = 0;
    q.push({H(s), s});
    while (!q.empty()) {
        const auto [f, c] = q.top();
        q.pop();
        if (c == e) break;
        if (f > g[c] + H(c) + 1e-3f) continue;
        const int x = c % nx_, z = c / nx_;
        for (int k = 0; k < 9; ++k) {
            const int dx = k % 3 - 1, dz = k / 3 - 1, a = x + dx, b = z + dz;
            if ((!dx && !dz) || a < 0 || b < 0 || a >= nx_ || b >= nz_) continue;
            const int d = b * nx_ + a;
            if (!ok_[d] || (dx && dz && (!ok_[z * nx_ + a] || !ok_[b * nx_ + x]))) continue;
            const float n = g[c] + ((dx && dz) ? 1.4142f : 1.0f) * (wide_[d] ? 1.0f : 1.6f);
            if (n < g[d]) { g[d] = n; prev[d] = c; q.push({n + H(d), d}); }
        }
    }
    if (prev[e] < 0 && e != s) return {};
    std::vector<vec3> raw;
    for (int c = e; c >= 0; c = prev[c]) raw.push_back(center(c));
    std::reverse(raw.begin(), raw.end());
    std::vector<vec3> out;   // pull the string tight
    size_t i = 0;
    while (i + 1 < raw.size()) {
        size_t j = std::min(raw.size() - 1, i + 24);
        while (j > i + 1 && !lineFree(raw[i], raw[j])) --j;
        out.push_back(raw[j]);
        i = j;
    }
    if (out.empty()) out.push_back(raw.back());
    return out;
}

// ---------------------------------------------------------------------------------------------- doors
void drawDoor(Builder& b, const Door& d, bool collide) {
    if (d.kind == DOOR_OPEN) return;
    auto s = b.at(d.pos, d.alongX ? 0.0f : 1.5707963f);
    const float half = d.w / 4, slide = d.open * (d.w / 2 - 0.02f);
    for (int k = -1; k <= 1; k += 2) {
        const vec3 c(k * (half + slide), d.h / 2, 0), h(half, d.h / 2, d.kind == DOOR_BLAST ? 0.14f : 0.06f);
        if (d.open > 0.97f) continue;
        if (collide) { if (d.open < 0.85f) b.cbox(c, h); continue; }
        if (d.kind == DOOR_BLAST) {
            b.box(c, h, Mat(M_METAL, vec3(0.55f, 0.57f, 0.6f), 0.6f, 1.2f), 0.03f);
            for (int f = -1; f <= 1; f += 2) {
                b.box(c + vec3(0, 0, f * 0.145f), {half - 0.12f, 0.16f, 0.02f}, Mat(M_HAZARD, vec3(1), 0, 0.7f), 0.01f);
                for (float y : {0.5f, d.h - 0.5f}) b.box(c + vec3(0, y - d.h / 2, f * 0.145f), {half - 0.15f, 0.07f, 0.03f}, Mat(M_METAL, vec3(0.4f), 0.6f, 1), 0.015f);
                for (int e = -1; e <= 1; e += 2) for (float y : {0.25f, d.h - 0.25f}) b.sphere(c + vec3(e * (half - 0.1f), y - d.h / 2, f * 0.14f), vec3(0.035f), Mat(M_METAL, vec3(0.7f), 0.7f), 4, 8);
            }
        } else {
            b.box(c, h, Mat(M_PANEL, vec3(0.75f, 0.8f, 0.84f), 0.2f, 2), 0.015f);
            for (int f = -1; f <= 1; f += 2) { b.box(c + vec3(0, 0.25f, f * 0.06f), {half - 0.1f, 0.3f, 0.008f}, Mat(M_PLAIN, vec3(0.1f, 0.16f, 0.2f), 0.4f), 0.005f); b.box(c + vec3(-k * (half - 0.08f), -0.1f, f * 0.075f), {0.02f, 0.18f, 0.02f}, Mat(M_METAL, vec3(0.9f), 0.8f), 0.008f); }
        }
    }
}
