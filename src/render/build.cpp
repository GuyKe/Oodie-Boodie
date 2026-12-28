#include "build.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

#include "font_adv.h"

using glm::vec2;
using glm::vec3;
using glm::vec4;

namespace {
constexpr float kTau = 6.2831853f;
uint8_t u8(float v) { return (uint8_t)std::clamp(v * 255.0f + 0.5f, 0.0f, 255.0f); }
vec3 perp(const vec3& n) { return glm::normalize(std::fabs(n.y) < 0.95f ? glm::cross(vec3(0, 1, 0), n) : glm::cross(vec3(0, 0, 1), n)); }
vec3 unit(const vec3& v) { const float l = glm::length(v); return l > 1e-8f ? v / l : vec3(0, 1, 0); }
}  // namespace

Builder::Scope Builder::at(const vec3& p, float yaw, float pitch, float roll) {
    glm::mat4 m = glm::translate(glm::mat4(1), p);
    if (yaw != 0) m = glm::rotate(m, yaw, vec3(0, 1, 0));
    if (pitch != 0) m = glm::rotate(m, pitch, vec3(1, 0, 0));
    if (roll != 0) m = glm::rotate(m, roll, vec3(0, 0, 1));
    return with(m);
}

uint32_t Builder::vert(const vec3& p, const vec3& n, const vec2& uv, const Mat& m) {
    Vertex v;
    v.pos = vec3(xf * vec4(p, 1));
    const vec3 w = unit(glm::mat3(xf) * n);
    for (int i = 0; i < 3; ++i) v.n[i] = (int8_t)std::lround(std::clamp(w[i], -1.0f, 1.0f) * 127.0f);
    v.n[3] = 0;
    v.uv = uv;
    v.color[0] = u8(m.tint.x); v.color[1] = u8(m.tint.y); v.color[2] = u8(m.tint.z); v.color[3] = 255;
    v.mat[0] = m.layer;
    v.mat[1] = (uint8_t)std::clamp(m.glow * 32.0f, 0.0f, 255.0f);
    v.mat[2] = u8(m.metal);
    v.mat[3] = 0;
    m_->v.push_back(v);
    return (uint32_t)m_->v.size() - 1;
}
void Builder::idx(uint32_t a, uint32_t b, uint32_t c) {
    m_->solid.push_back(a);
    m_->solid.push_back(b);
    m_->solid.push_back(c);
    if (tag) solidTag.push_back((uint32_t)(uint16_t)roomA | ((uint32_t)(uint16_t)roomB << 16));
}
vec2 Builder::project(const vec3& local, const vec3& n, const Mat& m) const {
    vec3 p = local, a = glm::abs(n), nn = n;
    if (worldUv) { p = vec3(xf * vec4(local, 1)); nn = glm::mat3(xf) * n; a = glm::abs(nn); }
    const float s = m.scale > 0 ? 1.0f / m.scale : 1.0f;
    if (a.y >= a.x && a.y >= a.z) return vec2(p.x, p.z) * s;
    if (a.x >= a.z) return vec2(nn.x > 0 ? -p.z : p.z, -p.y) * s;
    return vec2(nn.z > 0 ? p.x : -p.x, -p.y) * s;
}

void Builder::tri(const vec3 p[3], const vec3 n[3], const vec2 uv[3], const Mat& m) {
    const uint32_t a = vert(p[0], n[0], uv[0], m), b = vert(p[1], n[1], uv[1], m), c = vert(p[2], n[2], uv[2], m);
    idx(a, b, c);
}
void Builder::quad(const vec3& a, const vec3& b, const vec3& c, const vec3& d, const Mat& m) {
    const vec3 n = unit(glm::cross(b - a, d - a));
    const vec3 p[4] = {a, b, c, d};
    static const vec2 fit[4] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    uint32_t i[4];
    for (int k = 0; k < 4; ++k) i[k] = vert(p[k], n, m.scale > 0 ? project(p[k], n, m) : fit[k], m);
    idx(i[0], i[1], i[2]);
    idx(i[0], i[2], i[3]);
}

void Builder::box(const vec3& c, const vec3& h, const Mat& m, float bevel, bool collide) {
    if (collide) cbox(c, h);
    bevel = std::min(bevel, 0.45f * std::min(h.x, std::min(h.y, h.z)));
    uint32_t id[3][2][2][2];   // axis of the normal, then sign bits of the corner (x, y, z)
    for (int ax = 0; ax < 3; ++ax)
        for (int s = 0; s < 2; ++s) {
            vec3 n(0);
            n[ax] = s ? 1.0f : -1.0f;
            const int u = (ax + 1) % 3, v = (ax + 2) % 3;
            uint32_t q[4];
            for (int k = 0; k < 4; ++k) {   // counter-clockwise seen from outside
                const int su = (k == 1 || k == 2) ? 1 : 0, sv = k >= 2 ? 1 : 0;
                const int uu = s ? su : 1 - su;
                vec3 l(0);
                l[ax] = n[ax] * h[ax];
                l[u] = (uu ? 1.0f : -1.0f) * (h[u] - bevel);
                l[v] = (sv ? 1.0f : -1.0f) * (h[v] - bevel);
                vec2 uv;
                if (m.scale > 0) uv = project(worldUv ? c + l : l + h, n, m);
                else if (ax == 1) uv = {l.x / (2 * h.x) + 0.5f, l.z / (2 * h.z) + 0.5f};
                else if (ax == 0) uv = {(s ? -l.z : l.z) / (2 * h.z) + 0.5f, 0.5f - l.y / (2 * h.y)};
                else uv = {(s ? l.x : -l.x) / (2 * h.x) + 0.5f, 0.5f - l.y / (2 * h.y)};
                q[k] = vert(c + l, n, uv, m);
                int bit[3];
                bit[ax] = s; bit[u] = uu; bit[v] = sv;
                id[ax][bit[0]][bit[1]][bit[2]] = q[k];
            }
            idx(q[0], q[1], q[2]);
            idx(q[0], q[2], q[3]);
        }
    if (bevel < 1e-4f) return;
    auto face = [&](uint32_t a, uint32_t b, uint32_t d, uint32_t e, const vec3& out) {   // emits a quad facing `out`
        const glm::mat3 R(xf);
        const vec3 n = glm::cross(m_->v[b].pos - m_->v[a].pos, m_->v[d].pos - m_->v[a].pos);
        if (glm::dot(n, R * out) > 0) { idx(a, b, d); if (e != a) idx(a, d, e); }
        else { idx(a, d, b); if (e != a) idx(a, e, d); }
    };
    for (int ax = 0; ax < 3; ++ax) {   // edges parallel to ax, between faces u and v
        const int u = (ax + 1) % 3, v = (ax + 2) % 3;
        for (int su = 0; su < 2; ++su)
            for (int sv = 0; sv < 2; ++sv) {
                int b0[3], b1[3];
                b0[ax] = 0; b1[ax] = 1; b0[u] = b1[u] = su; b0[v] = b1[v] = sv;
                vec3 out(0);
                out[u] = su ? 1.0f : -1.0f;
                out[v] = sv ? 1.0f : -1.0f;
                face(id[u][b0[0]][b0[1]][b0[2]], id[u][b1[0]][b1[1]][b1[2]], id[v][b1[0]][b1[1]][b1[2]], id[v][b0[0]][b0[1]][b0[2]], out);
            }
    }
    for (int i = 0; i < 8; ++i) {
        const int x = i & 1, y = (i >> 1) & 1, z = i >> 2;
        face(id[0][x][y][z], id[1][x][y][z], id[2][x][y][z], id[0][x][y][z], vec3(x ? 1 : -1, y ? 1 : -1, z ? 1 : -1));
    }
}

void Builder::cyl(const vec3& a, const vec3& b, float ra, float rb, int segs, const Mat& m, bool caps) {
    const vec3 ax = unit(b - a), u = perp(ax), v = glm::cross(ax, u);
    const float len = glm::length(b - a), slope = len > 1e-5f ? (ra - rb) / len : 0;
    const float circ = kTau * std::max(ra, rb), rep = m.scale > 0 ? std::max(1.0f, std::round(circ / m.scale)) : 1.0f, vl = m.scale > 0 ? len / m.scale : 1.0f;
    uint32_t base = 0;
    for (int i = 0; i <= segs; ++i) {
        const float t = kTau * i / segs;
        const vec3 d = u * std::cos(t) + v * std::sin(t), n = unit(d + ax * slope);
        const uint32_t k = vert(a + d * ra, n, {rep * i / segs, vl}, m);
        vert(b + d * rb, n, {rep * i / segs, 0}, m);
        if (!i) base = k;
        else { const uint32_t p = base + (uint32_t)(i - 1) * 2; idx(p, p + 2, p + 3); idx(p, p + 3, p + 1); }
    }
    if (!caps) return;
    for (int e = 0; e < 2; ++e) {
        const float r = e ? rb : ra;
        if (r < 1e-4f) continue;
        const vec3 n = e ? ax : -ax, c = e ? b : a;
        const uint32_t cc = vert(c, n, vec2(0.5f), m);
        const float s = m.scale > 0 ? 1.0f / m.scale : 0.5f / r;
        for (int i = 0; i <= segs; ++i) {
            const float t = kTau * i / segs * (e ? 1.0f : -1.0f);
            vert(c + (u * std::cos(t) + v * std::sin(t)) * r, n, vec2(0.5f) + vec2(std::cos(t), std::sin(t)) * r * s, m);
            if (i) idx(cc, cc + (uint32_t)i, cc + (uint32_t)i + 1);
        }
    }
}

void Builder::lathe(const vec3& o, const std::vector<vec2>& pr, int segs, const Mat& m) {
    if (pr.size() < 2) return;
    const float s = m.scale > 0 ? 1.0f / m.scale : 1.0f;
    float vy = 0;
    for (size_t j = 0; j + 1 < pr.size(); ++j) {   // hard edges between profile segments steeper than ~35 degrees would need splits; each segment is smooth on its own
        const vec2 d = pr[j + 1] - pr[j];
        const float l = glm::length(d);
        if (l < 1e-6f) continue;
        const vec2 sn(d.y / l, -d.x / l);
        const float circ = std::max(1.0f, std::round(kTau * std::max(pr[j].x, pr[j + 1].x) * s));
        const uint32_t base = (uint32_t)m_->v.size();
        for (int i = 0; i <= segs; ++i) {
            const float t = kTau * i / segs, c = std::cos(t), q = std::sin(t);
            const vec3 n(c * sn.x, sn.y, q * sn.x);
            vert(o + vec3(c * pr[j].x, pr[j].y, q * pr[j].x), n, {circ * i / segs, -vy}, m);
            vert(o + vec3(c * pr[j + 1].x, pr[j + 1].y, q * pr[j + 1].x), n, {circ * i / segs, -vy - l * s}, m);
            if (i) { const uint32_t p = base + (uint32_t)(i - 1) * 2; if (pr[j].x > 1e-5f) idx(p, p + 3, p + 2); if (pr[j + 1].x > 1e-5f) idx(p, p + 1, p + 3); }
        }
        vy += l * s;
    }
}

void Builder::sphere(const vec3& c, const vec3& r, const Mat& m, int lat, int lon) {
    const uint32_t base = (uint32_t)m_->v.size();
    const float s = m.scale > 0 ? std::max(1.0f, std::round(kTau * std::max(r.x, r.z) / m.scale)) : 1.0f;
    for (int i = 0; i <= lat; ++i)
        for (int j = 0; j <= lon; ++j) {
            const float th = kTau * 0.5f * i / lat, ph = kTau * j / lon;
            const vec3 p(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
            vert(c + p * r, p / r, {-s * j / lon, 0.5f * s * i / lat}, m);
        }
    for (int i = 0; i < lat; ++i)
        for (int j = 0; j < lon; ++j) {
            const uint32_t a = base + (uint32_t)(i * (lon + 1) + j), b = a + (uint32_t)lon + 1;
            if (i) idx(a, a + 1, b);
            if (i != lat - 1) idx(a + 1, b + 1, b);
        }
}

void Builder::tube(const std::vector<vec3>& path, float r, int segs, const Mat& m, bool smooth) {
    if (path.size() < 2) return;
    std::vector<vec3> p = path;
    if (smooth && path.size() > 2) {   // round the corners
        p.assign(1, path[0]);
        for (size_t i = 1; i + 1 < path.size(); ++i) {
            const vec3 a = path[i - 1] - path[i], b = path[i + 1] - path[i];
            const float k = std::min(r * 2.6f, 0.45f * std::min(glm::length(a), glm::length(b)));
            const vec3 s = path[i] + unit(a) * k, e = path[i] + unit(b) * k;
            for (int q = 0; q <= 3; ++q) { const float t = q / 3.0f; p.push_back((1 - t) * (1 - t) * s + 2 * t * (1 - t) * path[i] + t * t * e); }
        }
        p.push_back(path.back());
    }
    vec3 u = perp(unit(p[1] - p[0]));
    float v = 0;
    const float s = m.scale > 0 ? 1.0f / m.scale : 1.0f, circ = std::max(1.0f, std::round(kTau * r * s));
    const uint32_t base = (uint32_t)m_->v.size();
    for (size_t i = 0; i < p.size(); ++i) {
        const vec3 t = unit((i + 1 < p.size() ? p[i + 1] : p[i]) - (i ? p[i - 1] : p[i]));
        u = unit(u - t * glm::dot(u, t));
        const vec3 w = glm::cross(t, u);
        if (i) v += glm::length(p[i] - p[i - 1]) * s;
        for (int j = 0; j <= segs; ++j) {
            const float a = kTau * j / segs;
            const vec3 n = u * std::cos(a) + w * std::sin(a);
            vert(p[i] + n * r, n, {circ * j / segs, v}, m);
        }
        if (i) for (int j = 0; j < segs; ++j) {
            const uint32_t k = base + (uint32_t)((i - 1) * (segs + 1) + j), q = k + (uint32_t)segs + 1;
            idx(k, k + 1, q + 1);
            idx(k, q + 1, q);
        }
    }
}

void Builder::torus(const vec3& c, const vec3& axis, float R, float r, int segs, int sides, const Mat& m, float arc) {
    const vec3 ax = unit(axis), u = perp(ax), v = glm::cross(ax, u);
    std::vector<vec3> p;
    for (int i = 0; i <= segs; ++i) { const float t = arc * i / segs; p.push_back(c + (u * std::cos(t) + v * std::sin(t)) * R); }
    tube(p, r, sides, m, false);
}

void Builder::gem(const vec3& c, float r, float h, int sides, const Mat& m) {   // a brilliant cut: flat table, crown, pavilion
    auto ring = [&](float rr, float y, float off) { std::vector<vec3> q; for (int i = 0; i < sides; ++i) { const float a = kTau * (i + off) / sides; q.push_back(c + vec3(std::cos(a) * rr, y, std::sin(a) * rr)); } return q; };
    const auto t = ring(r * 0.58f, h * 0.38f, 0), g = ring(r, h * 0.12f, 0.5f);
    const vec3 top = c + vec3(0, h * 0.38f, 0), bot = c - vec3(0, h * 0.62f, 0);
    const vec2 uv[3] = {{0, 0}, {1, 0}, {0, 1}};
    auto f = [&](const vec3& a, const vec3& b, const vec3& d) { vec3 n = unit(glm::cross(b - a, d - a)); if (glm::dot(n, (a + b + d) / 3.0f - c) < 0) { const vec3 p[3] = {a, d, b}, nn[3] = {-n, -n, -n}; tri(p, nn, uv, m); } else { const vec3 p[3] = {a, b, d}, nn[3] = {n, n, n}; tri(p, nn, uv, m); } };
    for (int i = 0; i < sides; ++i) {
        const int j = (i + 1) % sides;
        f(top, t[i], t[j]); f(t[i], g[i], t[j]); f(t[j], g[i], g[j]); f(g[i], bot, g[j]);
    }
}

void Builder::rock(const vec3& c, const vec3& r, uint32_t seed, const Mat& m, int detail) {
    const int lat = 3 + detail * 2, lon = 5 + detail * 3;
    auto h = [&](int i, int j) { uint32_t x = seed * 747796405u + (uint32_t)i * 2891336453u + (uint32_t)(j % lon) * 277803737u; x ^= x >> 15; x *= 2654435761u; x ^= x >> 13; return (x & 1023) / 1023.0f; };
    auto pt = [&](int i, int j) {
        const float th = kTau * 0.5f * i / lat, ph = kTau * (j % lon) / lon;
        const float k = (i == 0 || i == lat) ? 0.75f + 0.3f * h(i, 0) : 0.7f + 0.45f * h(i, j);
        return c + vec3(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph)) * r * k;
    };
    auto f = [&](const vec3& a, const vec3& b, const vec3& d) { const vec3 n = unit(glm::cross(b - a, d - a)); const vec3 p[3] = {a, b, d}, nn[3] = {n, n, n}; const vec2 uv[3] = {project(a, n, m), project(b, n, m), project(d, n, m)}; tri(p, nn, uv, m); };
    for (int i = 0; i < lat; ++i)
        for (int j = 0; j < lon; ++j) {
            if (i) f(pt(i, j), pt(i, j + 1), pt(i + 1, j));
            if (i != lat - 1) f(pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j));
        }
}

void Builder::decalQuad(const vec3 p[4], int layer, const vec3& col, float alpha, int flags, float glow, vec4 uv) {
    const vec3 n = unit(glm::cross(p[1] - p[0], p[3] - p[0]));
    Mat m((uint8_t)layer, col);
    const vec2 t[4] = {{uv.x, uv.w}, {uv.z, uv.w}, {uv.z, uv.y}, {uv.x, uv.y}};
    uint32_t i[4];
    for (int k = 0; k < 4; ++k) {
        i[k] = vert(p[k], n, t[k], m);
        Vertex& v = m_->v[i[k]];
        v.color[3] = u8(alpha);
        v.mat[1] = (uint8_t)flags;
        v.mat[2] = (uint8_t)std::clamp(glow * 32.0f, 0.0f, 255.0f);
    }
    for (int k : {0, 1, 2, 0, 2, 3}) m_->blend.push_back(i[k]);
    if (tag) for (int k = 0; k < 2; ++k) blendTag.push_back((uint32_t)(uint16_t)roomA | ((uint32_t)(uint16_t)roomB << 16));
}
void Builder::decal(const vec3& c, const vec3& n, const vec3& up, float w, float h, int layer, const vec3& col0, float alpha, int flags, float glow) {
    const glm::vec3 col = col0 * (layer == D_BLOOD || layer == D_SMEAR || layer == D_HAND ? 0.5f : 1.0f);
    const vec3 r = unit(glm::cross(up, n)) * (w * 0.5f), u = unit(glm::cross(n, r)) * (h * 0.5f), o = c + n * 0.004f;
    const vec3 p[4] = {o - r - u, o + r - u, o + r + u, o - r + u};
    decalQuad(p, layer, col, alpha, flags, glow);
}
void Builder::billboard(const vec3& c, const vec3& eye, float size, int layer, const vec3& col, float alpha, int flags) {
    const vec3 n = unit(eye - c), r = perp(n) * (size * 0.5f), u = glm::cross(n, r);
    const vec3 p[4] = {c - r - u, c + r - u, c + r + u, c - r + u};
    decalQuad(p, layer, col, alpha, flags);
}

// The font image: 16 x 6 cells of 64 x 85 px (1024 x 512), baseline 66 px down, 56 px type; capitals are about 41 px tall.
float Builder::textWidth(const std::string& s, float height) {
    float w = 0;
    for (char ch : s) if (ch >= 32 && ch < 127) w += kFontAdv[ch - 32];
    return w * height * 64.0f / 41.0f;
}
void Builder::text(const std::string& s, const vec3& c, const vec3& right, const vec3& up, float height, const vec3& col, float glow, int align, bool lit) {
    const float px = height / 41.0f;
    vec3 pen = c - up * (height * 0.5f);
    if (align == 0) pen -= right * (textWidth(s, height) * 0.5f);
    for (char ch : s) {
        if (ch < 32 || ch >= 127) continue;
        const int i = ch - 32;
        const float adv = kFontAdv[i] * 64.0f;
        if (ch != ' ') {
            const float x0 = (i % 16) * 64.0f, y0 = (i / 16) * 85.0f;
            const vec3 a = pen - right * (3 * px) - up * (18.0f * px);
            const float w = 63.0f, h = 84.0f;
            const vec3 p[4] = {a, a + right * (w * px), a + right * (w * px) + up * (h * px), a + up * (h * px)};
            decalQuad(p, D_FONT, col, 1, lit ? 0 : 2, glow, {(x0 + 0.5f) / 1024, (y0 + 0.5f) / 512, (x0 + w) / 1024, (y0 + h + 0.0f) / 512});
        }
        pen += right * (adv * px);
    }
}

void Builder::cbox(const vec3& c, const vec3& h) {
    const uint32_t base = (uint32_t)cpos.size();
    for (int i = 0; i < 8; ++i) cpos.push_back(vec3(xf * vec4(c + vec3((i & 1) ? h.x : -h.x, (i & 2) ? h.y : -h.y, (i & 4) ? h.z : -h.z), 1)));
    static const int f[6][4] = {{1, 5, 7, 3}, {0, 2, 6, 4}, {2, 3, 7, 6}, {0, 4, 5, 1}, {4, 6, 7, 5}, {0, 1, 3, 2}};
    for (const auto& q : f) for (int k : {0, 1, 2, 0, 2, 3}) cidx.push_back(base + (uint32_t)q[k]);
    cboxes.push_back({vec3(xf * vec4(c, 1)), h, glm::mat3(xf)});
}
void Builder::cquad(const vec3& a, const vec3& b, const vec3& c, const vec3& d) {
    const uint32_t base = (uint32_t)cpos.size();
    for (const vec3& p : {a, b, c, d}) cpos.push_back(vec3(xf * vec4(p, 1)));
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) cidx.push_back(base + k);
}
