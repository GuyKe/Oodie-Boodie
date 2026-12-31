// The end of a world, piece by piece: its crust tears along the edges of its plates, the plates lift off and tumble away with their
// cut sides glowing, the molten inside swells, bursts and cools. Everything is worked out from the age alone.
#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "game/cosmos.h"

using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace cosmos {
namespace {
constexpr int kPlates = 26;
constexpr float kCrust = 0.075f;   // how thick, of the radius
constexpr float kPi = 3.14159265f;
struct Plate {
    vec3 mid{0};
    std::vector<vec3> n;                      // directions, in the frame of the world's picture
    std::vector<vec2> uv;
    std::vector<float> edge;                  // 1 at the tear, less one step further in
    std::vector<uint32_t> tri;
    std::vector<std::array<uint32_t, 2>> rim; // the tear, counter-clockwise seen from outside
    float f[6] = {};                          // its own luck, 0..1
};
struct Ball { std::vector<vec3> v; std::vector<std::array<uint32_t, 3>> t; };
Ball icosphere(int level) {
    Ball b;
    const float p = (1 + std::sqrt(5.0f)) / 2;
    for (const vec3& v : {vec3(-1, p, 0), vec3(1, p, 0), vec3(-1, -p, 0), vec3(1, -p, 0), vec3(0, -1, p), vec3(0, 1, p), vec3(0, -1, -p), vec3(0, 1, -p), vec3(p, 0, -1), vec3(p, 0, 1), vec3(-p, 0, -1), vec3(-p, 0, 1)}) b.v.push_back(glm::normalize(v));
    b.t = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int l = 0; l < level; ++l) {
        std::map<uint64_t, uint32_t> half;
        auto mid = [&](uint32_t i, uint32_t j) {
            const uint64_t key = (uint64_t)std::min(i, j) << 32 | std::max(i, j);
            const auto it = half.find(key);
            if (it != half.end()) return it->second;
            b.v.push_back(glm::normalize(b.v[i] + b.v[j]));
            return half[key] = (uint32_t)b.v.size() - 1;
        };
        std::vector<std::array<uint32_t, 3>> next;
        for (const auto& t : b.t) {
            const uint32_t x = mid(t[0], t[1]), y = mid(t[1], t[2]), z = mid(t[2], t[0]);
            next.push_back({t[0], x, z});
            next.push_back({t[1], y, x});
            next.push_back({t[2], z, y});
            next.push_back({x, y, z});
        }
        b.t.swap(next);
    }
    return b;
}
const std::vector<Plate>& platesOf(int which, bool small) {
    static std::vector<Plate> sets[4];
    std::vector<Plate>& out = sets[(which & 1) + (small ? 2 : 0)];
    if (!out.empty()) return out;
    static const Ball fine = icosphere(4), rough = icosphere(2);
    const Ball& ball = small ? rough : fine;
    Rng g(4100 + (uint32_t)(which & 1));
    vec3 seed[kPlates];
    float reach[kPlates];
    for (int i = 0; i < kPlates; ++i) {   // spread evenly, then pushed about: some plates are big, some are small
        const float y = 1 - 2 * (i + 0.5f) / kPlates, a = i * 2.399963f, q = std::sqrt(1 - y * y);
        const vec3 push = g.unit();
        seed[i] = glm::normalize(vec3(q * std::cos(a), y, q * std::sin(a)) + push * 0.20f);
        reach[i] = g.range(-0.10f, 0.10f);
    }
    out.assign(kPlates, Plate());
    std::vector<std::map<uint32_t, uint32_t>> at(kPlates);
    std::vector<std::map<uint64_t, int>> sides(kPlates);
    std::vector<int> owner;
    std::vector<vec3> pos = ball.v;
    for (const auto& t : ball.t) {
        const vec3 c = (ball.v[t[0]] + ball.v[t[1]] + ball.v[t[2]]) / 3.0f;
        const vec3 w = glm::normalize(c + 0.10f * vec3(std::sin(c.y * 11 + 1), std::sin(c.z * 13 + 2), std::sin(c.x * 12 + 4)) + 0.04f * vec3(std::sin(c.z * 31), std::sin(c.x * 29), std::sin(c.y * 33)));   // ragged tears
        int best = 0;
        float near = 9;
        for (int i = 0; i < kPlates; ++i) { const float d = glm::length(w - seed[i]) + reach[i]; if (d < near) { near = d; best = i; } }
        owner.push_back(best);
    }
    {   // the tears run along the sides of triangles: pull them straight, or they look like a saw
        std::map<uint64_t, int> first;
        std::vector<std::array<uint32_t, 2>> tear;
        for (size_t k = 0; k < ball.t.size(); ++k) for (int e = 0; e < 3; ++e) {
            const uint32_t i = ball.t[k][e], j = ball.t[k][(e + 1) % 3];
            const auto [it, fresh] = first.try_emplace((uint64_t)std::min(i, j) << 32 | std::max(i, j), owner[k]);
            if (!fresh && it->second != owner[k]) tear.push_back({i, j});
        }
        for (int pass = 0; pass < 5; ++pass) {
            std::vector<vec3> sum(pos.size(), vec3(0));
            std::vector<int> n(pos.size(), 0);
            for (const auto& e : tear) { sum[e[0]] += pos[e[1]]; sum[e[1]] += pos[e[0]]; ++n[e[0]]; ++n[e[1]]; }
            for (size_t i = 0; i < pos.size(); ++i) if (n[i] > 1) pos[i] = glm::normalize(glm::mix(pos[i], sum[i] / (float)n[i], 0.6f));
        }
    }
    for (size_t k0 = 0; k0 < ball.t.size(); ++k0) {
        const auto& t = ball.t[k0];
        const int best = owner[k0];
        Plate& p = out[best];
        for (const uint32_t v : t) {
            auto [it, fresh] = at[best].try_emplace(v, (uint32_t)p.n.size());
            if (fresh) p.n.push_back(pos[v]);
            p.tri.push_back(it->second);
        }
        const size_t k = p.tri.size() - 3;
        for (int e = 0; e < 3; ++e) ++sides[best][(uint64_t)p.tri[k + e] << 32 | p.tri[k + (e + 1) % 3]];
    }
    for (int i = 0; i < kPlates; ++i) {
        Plate& p = out[i];
        for (const vec3& v : p.n) p.mid += v;
        p.mid = p.n.empty() ? seed[i] : glm::normalize(p.mid);
        for (float& f : p.f) f = g.f();
        p.edge.assign(p.n.size(), 0);
        for (const auto& [k, n] : sides[i]) if (!sides[i].count(k << 32 | k >> 32)) { p.rim.push_back({(uint32_t)(k >> 32), (uint32_t)k}); p.edge[k >> 32] = p.edge[(uint32_t)k] = 1; }
        for (size_t t = 0; t < p.tri.size(); t += 3) { bool any = false; for (int e = 0; e < 3; ++e) any |= p.edge[p.tri[t + e]] == 1; if (any) for (int e = 0; e < 3; ++e) p.edge[p.tri[t + e]] = std::max(p.edge[p.tri[t + e]], 0.42f); }
        const float mid = std::atan2(p.mid.z, p.mid.x) / (2 * kPi);
        for (const vec3& v : p.n) { float u = std::atan2(v.z, v.x) / (2 * kPi); u -= std::round(u - mid); p.uv.push_back({u, std::acos(std::clamp(v.y, -1.0f, 1.0f)) / kPi}); }   // in one piece across the seam of the picture
    }
    return out;
}
uint8_t u8(float v) { return (uint8_t)std::clamp(v * 255.0f, 0.0f, 255.0f); }
void setN(Vertex& v, const vec3& n) { for (int k = 0; k < 3; ++k) v.n[k] = (int8_t)std::lround(std::clamp(n[k], -1.0f, 1.0f) * 127.0f); }
vec3 ember(float hot) { return glm::mix(vec3(0.30f, 0.035f, 0.01f), glm::mix(vec3(1.0f, 0.26f, 0.03f), vec3(1.0f, 0.78f, 0.36f), smooth01(hot * 2 - 1)), smooth01(hot * 2)); }
float rnd(uint32_t i, uint32_t k) { uint32_t h = (i * 374761393u + k * 668265263u + 77u); h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
vec3 rndDir(uint32_t i, uint32_t k) { const float y = rnd(i, k) * 2 - 1, a = rnd(i, k + 1) * 2 * kPi, q = std::sqrt(1 - y * y); return {q * std::cos(a), y, q * std::sin(a)}; }
void ring(Builder& b, const vec3& p, const vec3& n, float size, const vec3& col, float a) { if (a > 0.01f) b.decal(p, n, std::fabs(n.y) > 0.95f ? Z : Y, size, size, D_HALO, col, std::min(1.0f, a), 3, 2); }
}  // namespace

static float plateLeaves(const Breaking& w, const vec3& n, float luck) { return 0.25f + w.slow * (1.7f * std::acos(std::clamp(glm::dot(n, w.hit), -1.0f, 1.0f)) / kPi * 2.0f + 0.7f * luck); }

Seen breaking(Builder& b, const vec3& eye, float t, const Breaking& w, const vec3& sun) {
    const float k = w.k > 0 ? w.k : seen(eye, w.pos).k, R = w.r, age = std::max(0.0f, w.age);
    const vec3 lightDir = glm::normalize(sun), hit = glm::normalize(w.hit);
    auto at = [&](const vec3& p) { return eye + (p - eye) * k; };
    const float cs = std::cos(w.spin), sn = std::sin(w.spin);
    auto turn = [&](const vec3& u) { const vec3 q(u.x * cs - u.z * sn, u.y, u.x * sn + u.z * cs); return w.lying ? vec3(q.x, q.z, -q.y) : q; };
    const float burst = kBurst * w.slow, after = age - burst;
    // ---- what was under it
    if (!w.hollow) {
        if (after < 0) {
            PlanetDraw m;
            m.pos = at(w.pos);
            m.r = R * k * (0.935f + 0.045f * smooth01(age / burst) + 0.012f * std::sin(age * 9) * smooth01(age / burst - 0.4f));
            m.look = LOOK_LAVA;
            m.which = w.which;
            m.molten = 0.62f + 0.38f * smooth01(age / burst);
            m.spin = w.spin + age * 0.04f;
            m.detail = w.small ? 3 : 2;
            planetTrue(b, m, lightDir);
        } else {   // the heart that is left, and what it threw out
            PlanetDraw m;
            const float cool = std::exp(-after * 0.16f);
            m.pos = at(w.pos + -hit * (R * 0.05f * after));
            m.r = R * k * (0.42f + 0.40f * std::exp(-after * 1.8f));
            m.look = LOOK_LAVA;
            m.which = w.which;
            m.molten = 0.45f + 0.55f * cool;
            m.spin = age * 0.25f;
            m.relief = 3.2f;
            m.detail = 3;
            planetTrue(b, m, lightDir);
            b.billboard(m.pos, eye, m.r * 4.6f, D_SOFT, ember(cool), 0.75f * cool, 3);
            for (uint32_t i = 0; i < 22; ++i) {
                const vec3 d = rndDir(i + 60 * w.which, 11);
                const float sp = 0.16f + 0.42f * rnd(i, 14), s = R * (0.035f + 0.11f * rnd(i, 15) * rnd(i, 16)), far = R * (0.5f + sp * after + 0.45f * (1 - std::exp(-after * 1.4f)));
                const vec3 p = at(w.pos + d * far);
                const float hot = std::clamp(1.05f * std::exp(-after * (0.10f + 0.12f * rnd(i, 17))), 0.0f, 1.0f);
                b.rock(p, vec3(s * k, s * k * 0.85f, s * k * 0.92f), i * 91 + 7, hot > 0.35f ? Glow(ember(hot), 1.6f + 1.6f * hot) : Mat(M_ROCK, vec3(0.42f, 0.30f, 0.26f), 0, 1, 0.8f * hot), 1);
                b.billboard(p, eye, s * k * 5.0f, D_SOFT, ember(hot), 0.6f * hot, 3);
                streak(b, eye, at(w.pos + d * (far - R * 0.45f * std::min(1.0f, after))), p, s * k * 1.4f, ember(hot * 0.8f), 0.5f * hot);
            }
        }
    }
    // ---- the crust
    MeshData& mesh = b.mesh();
    static const uint8_t layers[LOOK_COUNT] = {M_P_EARTH, M_P_LAVA, M_P_ICE, M_P_DARK, M_P_MOON};
    Vertex face{};
    face.mat[0] = layers[w.look];
    face.mat[1] = 64;
    {   // where the sun is, packed as the shader wants it
        const vec3 n = lightDir / (std::fabs(lightDir.x) + std::fabs(lightDir.y) + std::fabs(lightDir.z));
        float x = n.x, y = n.y;
        if (n.z < 0) { x = (1 - std::fabs(n.y)) * (n.x >= 0 ? 1.0f : -1.0f); y = (1 - std::fabs(n.x)) * (n.y >= 0 ? 1.0f : -1.0f); }
        face.mat[2] = (uint8_t)std::lround(std::clamp(x * 0.5f + 0.5f, 0.0f, 1.0f) * 255);
        face.mat[3] = (uint8_t)std::lround(std::clamp(y * 0.5f + 0.5f, 0.0f, 1.0f) * 255);
    }
    const std::vector<Plate>& plates = platesOf(w.which, w.small);
    for (size_t i = 0; i < plates.size(); ++i) {
        const Plate& p = plates[i];
        if (p.n.empty()) continue;
        const vec3 mid = turn(p.mid);
        if (w.spare > -1 && glm::dot(mid, w.spareAt) > w.spare) continue;
        const float leaves = plateLeaves(w, mid, p.f[0]), gone = age - leaves, strain = smooth01(age / leaves);
        const vec3 luck = rndDir((uint32_t)i + 40 * w.which, 3), side = mid - hit * glm::dot(mid, hit);
        // away from the middle, and those next to the blow sideways out from between the two worlds
        const vec3 dir = glm::normalize(mid + side * (0.9f * smooth01(glm::dot(mid, hit) * 1.6f)) - hit * 0.30f + luck * 0.22f);
        vec3 off = mid * (R * 0.022f * strain * strain) + luck * (R * 0.004f * strain * std::sin(t * 31 + i * 5));
        glm::quat rot(1, 0, 0, 0);
        if (gone > 0) {
            const float sp = 0.07f + 0.16f * p.f[1], kick = 0.30f + 0.30f * p.f[2];
            float far = sp * gone + kick * (1 - std::exp(-gone * 0.75f)) + 0.05f * gone * gone / (1 + gone * 0.5f) * p.f[3];
            if (after > 0) far += 0.55f * (1 - std::exp(-after * 1.1f)) + 0.10f * after;   // and when the inside goes, everything goes faster
            off += dir * (R * far);
            rot = glm::angleAxis((0.10f + 0.34f * p.f[4]) * (gone + (after > 0 ? after * 0.8f : 0.0f)), glm::normalize(glm::cross(dir, luck) + luck * 0.2f));
        }
        const vec3 pivot = mid * (R * (1 - kCrust * 0.5f)), base = w.pos + pivot + off;
        const float shrink = 1 - 0.018f * strain;
        auto place = [&](const vec3& n, float rad) { return at(base + rot * ((n * rad - pivot) * shrink)); };
        const float hot = gone < 0 ? 1.0f : std::exp(-gone * 0.075f);
        const uint32_t top = (uint32_t)mesh.v.size();
        for (size_t j = 0; j < p.n.size(); ++j) {   // the land that was on it
            const vec3 n = turn(p.n[j]);
            Vertex v = face;
            v.pos = place(n, R);
            setN(v, rot * n);
            v.uv = {(w.look == LOOK_EARTH ? 1 - p.uv[j].x : p.uv[j].x) + w.which * 0.37f, p.uv[j].y};
            const float blow = smooth01((glm::dot(n, hit) - 0.55f + 0.35f * smooth01(age / 3)) * 2.0f) * std::exp(-std::max(0.0f, gone) * 0.10f);
            v.color[3] = u8(std::max(std::min(1.0f, strain * 1.3f) * p.edge[j] * (0.40f + 0.42f * hot), 0.80f * blow * std::min(1.0f, age * 1.5f)));
            if (w.through) { const vec3 h = skyAt(*w.through, glm::normalize(v.pos - eye)); for (int c = 0; c < 3; ++c) v.color[c] = u8(std::sqrt(std::max(0.0f, h[c])) * 0.5f); }
            mesh.v.push_back(v);
        }
        for (const uint32_t q : p.tri) mesh.solid.push_back(top + q);
        if (strain < 0.2f) continue;   // nothing to see between them yet
        // the torn side: rock, and further down stone that is still soft
        const float deep = kCrust * (1 + 0.5f * p.f[5]), lay[3] = {1.0f, 1 - deep * 0.38f, 1 - deep};
        for (int band = 0; band < 2; ++band) {
            Vertex v{};
            v.mat[0] = M_ROCK;
            const float g = band ? 1.6f + 1.5f * hot : 0.25f + 0.75f * hot;
            v.mat[1] = (uint8_t)std::clamp(g * 32.0f, 0.0f, 255.0f);
            const vec3 col = band ? ember(0.25f + 0.70f * hot) : glm::mix(vec3(0.50f, 0.42f, 0.38f), vec3(0.95f, 0.36f, 0.12f), hot * 0.55f);
            for (int c = 0; c < 3; ++c) v.color[c] = u8(col[c]);
            v.color[3] = 255;
            for (const auto& e : p.rim) {
                const vec3 a = turn(p.n[e[0]]), c = turn(p.n[e[1]]), n = rot * glm::normalize(glm::cross(c - a, a + c));
                const uint32_t q = (uint32_t)mesh.v.size();
                for (int s = 0; s < 4; ++s) {
                    const bool second = s == 1 || s == 2, low = s < 2;
                    v.pos = place(second ? c : a, R * lay[low ? band + 1 : band]);
                    setN(v, n);
                    v.uv = {second ? 0.5f : 0.0f, low ? 0.4f : 0.0f};
                    mesh.v.push_back(v);
                }
                for (const uint32_t s : {0u, 1u, 2u, 0u, 2u, 3u}) mesh.solid.push_back(q + s);
            }
        }
        {   // its underside: it lay on fire
            const uint32_t low = (uint32_t)mesh.v.size();
            Vertex v{};
            v.mat[0] = M_ROCK;
            v.mat[1] = (uint8_t)std::clamp((1.6f + 1.7f * hot) * 32.0f, 0.0f, 255.0f);
            for (size_t j = 0; j < p.n.size(); ++j) {
                const vec3 n = turn(p.n[j]);
                v.pos = place(n, R * (lay[2] - 0.03f * (1 - p.edge[j]) * rnd((uint32_t)j, 5)));
                setN(v, rot * -n);
                v.uv = {n.x * 3 + n.y, n.z * 3 - n.y};
                const vec3 col = ember(std::clamp(hot * (0.55f + 0.5f * rnd((uint32_t)j, 6)), 0.0f, 1.0f));
                for (int c = 0; c < 3; ++c) v.color[c] = u8(col[c]);
                v.color[3] = 255;
                mesh.v.push_back(v);
            }
            for (size_t j = 0; j < p.tri.size(); j += 3) for (const uint32_t q : {p.tri[j], p.tri[j + 2], p.tri[j + 1]}) mesh.solid.push_back(low + q);
        }
        if (gone > 0) {   // fire hangs under it, and stones break off
            const vec3 under = at(base + rot * (-pivot * 0.10f));
            b.billboard(under, eye, R * k * (0.55f + 0.05f * gone), D_SOFT, ember(hot), 0.42f * hot, 3);
            for (uint32_t s = 0; s < 3; ++s) {
                const uint32_t id = (uint32_t)i * 3 + s + 200 * w.which;
                const vec3 d = glm::normalize(dir + rndDir(id, 21) * 0.55f);
                const float far = R * (0.05f + (0.25f + 0.55f * rnd(id, 23)) * gone * 0.6f), size = R * (0.008f + 0.028f * rnd(id, 24)), h = std::exp(-gone * 0.22f);
                const vec3 q = at(w.pos + mid * R + d * far);
                b.rock(q, vec3(size * k), id * 17 + 3, h > 0.5f ? Glow(ember(h), 1.6f + h) : Mat(M_ROCK, vec3(0.45f, 0.34f, 0.30f), 0, 1, h), 1);
                streak(b, eye, at(w.pos + mid * R + d * (far - R * 0.22f * std::min(1.0f, gone))), q, size * k * 1.8f, ember(h), 0.8f * h);
            }
        }
    }
    // ---- light and dust
    const vec3 c = at(w.pos);
    const float glow = smooth01(age / 2.5f) * std::exp(-std::max(0.0f, after) * 0.14f);
    if (!w.hollow) b.billboard(c, eye, R * k * (2.9f + 0.10f * age), D_SOFT, {1.0f, 0.36f, 0.08f}, 0.50f * glow, 3);
    for (uint32_t i = 0; i < 14; ++i) {   // rock turned to smoke, lit from inside
        const vec3 d = rndDir(i + 30 * w.which, 41);
        const float s = R * (0.7f + 0.16f * age) * (0.7f + 0.7f * rnd(i, 43)), far = R * (0.75f + 0.10f * age + (after > 0 ? 0.5f * (1 - std::exp(-after)) : 0));
        b.billboard(at(w.pos + d * far), eye, s * k, D_NEBULA, glm::mix(vec3(0.55f, 0.20f, 0.09f), vec3(0.20f, 0.14f, 0.16f), smooth01(age / 14)), 0.30f * smooth01(age / 3) * std::exp(-std::max(0.0f, age - 9) * 0.08f), 3);
    }
    if (after > 0 && !w.hollow) {
        const float f = std::exp(-after * 1.5f);
        b.billboard(c, eye, R * k * (4 + 7 * (1 - f)), D_SOFT, glm::mix(vec3(1.0f, 0.45f, 0.12f), vec3(1, 0.95f, 0.85f), f), f, 3);
        b.billboard(c, eye, R * k * (2 + 3 * (1 - f)), D_SOFT, vec3(1), f * f, 3);
        const vec3 tilt = glm::normalize(rndDir(5 + w.which, 51) + Y);
        ring(b, c, tilt, R * k * (1.5f + 4.2f * (1 - std::exp(-after * 0.5f)) + 0.5f * after), {1.0f, 0.62f, 0.32f}, 0.95f * std::exp(-after * 0.40f));
        for (uint32_t i = 0; i < 40; ++i) {
            const vec3 d = rndDir(i + 90, 61 + w.which);
            const float far = R * (0.6f + (1.0f + 1.6f * rnd(i, 63)) * (1 - std::exp(-after * 0.8f)) + 0.2f * after), l = R * 0.6f * f + R * 0.05f;
            streak(b, eye, at(w.pos + d * far), at(w.pos + d * (far + l)), R * k * 0.022f, {1.0f, 0.72f, 0.40f}, std::exp(-after * 0.45f));
        }
    }
    return {c, k};
}

void impact(Builder& b, const vec3& eye, const vec3& mid, const vec3& axis, float R, float k, float age, float slow) {
    const vec3 n = glm::normalize(axis), c = eye + (mid - eye) * k;
    vec3 u = glm::normalize(glm::cross(std::fabs(n.y) > 0.9f ? X : Y, n));
    const vec3 v = glm::cross(n, u);
    auto at = [&](const vec3& p) { return eye + (p - eye) * k; };
    const float f = std::exp(-age * 1.1f), burn = smooth01(age / 0.6f) * std::exp(-std::max(0.0f, age - kBurst * slow) * 0.35f);
    b.billboard(c, eye, R * k * (2.4f + 3.5f * (1 - f)), D_SOFT, glm::mix(vec3(1.0f, 0.50f, 0.16f), vec3(1, 0.96f, 0.9f), f), std::min(1.0f, 0.25f * burn + f), 3);
    // the sheet: everything squeezed out from between them
    for (uint32_t i = 0; i < 90; ++i) {
        const float a = rnd(i, 71) * 2 * kPi, start = rnd(i, 72) * 4.5f * slow, q = age - start;
        if (q < 0 || q > 6) continue;
        const float lean = (rnd(i, 73) - 0.5f) * 0.5f, sp = R * (0.45f + 0.75f * rnd(i, 74)), from = R * (0.25f + 0.55f * std::min(1.0f, start / 3));
        const vec3 d = glm::normalize(u * std::cos(a) + v * std::sin(a) + n * lean), p = mid + d * (from + sp * q), tail = mid + d * (from + sp * std::max(0.0f, q - 0.55f));
        const float fade = std::min(1.0f, q * 4) * std::exp(-q * 0.6f);
        streak(b, eye, at(tail), at(p), R * k * (0.05f + 0.05f * rnd(i, 75)), ember(0.35f + 0.65f * fade), fade);
        if (i % 3 == 0) b.rock(at(p), vec3(R * k * (0.012f + 0.025f * rnd(i, 76))), i * 13 + 1, Glow(ember(0.4f + 0.6f * fade), 1.7f + fade), 1);
    }
    for (int i = 0; i < 3; ++i) {   // and the shock, wave after wave
        const float q = age - i * 1.3f * slow;
        if (q > 0) ring(b, c, n, R * k * (0.8f + 3.4f * (1 - std::exp(-q * 0.55f)) + 0.55f * q), glm::mix(vec3(1.0f, 0.55f, 0.25f), vec3(1), std::exp(-q * 2)), (i ? 0.55f : 1.0f) * std::exp(-q * 0.50f));
    }
}

void tide(Builder& b, const vec3& eye, float t, const vec3& p0, float r0, const vec3& p1, float r1, float k, float amount) {
    if (amount < 0.01f) return;
    const vec3 n = glm::normalize(p1 - p0), a = p0 + n * r0, c = p1 - n * r1, mid = (a + c) * 0.5f;
    const float gap = std::max(0.0f, glm::length(p1 - p0) - r0 - r1);
    vec3 u = glm::normalize(glm::cross(std::fabs(n.y) > 0.9f ? X : Y, n));
    const vec3 v = glm::cross(n, u);
    auto at = [&](const vec3& p) { return eye + (p - eye) * k; };
    const float R = std::min(r0, r1);
    for (int e = 0; e < 2; ++e) b.billboard(at(e ? c - n * (R * 0.02f) : a + n * (R * 0.02f)), eye, R * k * (0.5f + 0.9f * amount), D_SOFT, {1.0f, 0.36f, 0.08f}, 0.75f * amount, 3);
    b.billboard(at(mid), eye, (gap * 0.9f + R * 0.6f) * k, D_SOFT, {1.0f, 0.55f, 0.25f}, 0.40f * amount, 3);
    for (uint32_t i = 0; i < 60; ++i) {   // each pulls at the other's air and stones
        if (rnd(i, 80) > 0.25f + amount) continue;
        const float w = rnd(i, 81) * 2 * kPi, off = R * (0.10f + 0.55f * rnd(i, 82)), q = std::fmod(t * (0.10f + 0.16f * rnd(i, 83)) + rnd(i, 84), 1.0f);
        const vec3 o = (u * std::cos(w) + v * std::sin(w)) * off;
        const bool first = i & 1;
        const vec3 foot = first ? p0 + glm::normalize(n * r0 + o) * r0 : p1 + glm::normalize(-n * r1 + o) * r1;
        auto path = [&](float s) { return glm::mix(foot, mid + o * 0.25f, s * s); };
        const float fade = std::sin(q * kPi) * amount;
        streak(b, eye, at(path(std::max(0.0f, q - 0.10f))), at(path(q)), R * k * 0.030f, i % 3 ? vec3(1.0f, 0.48f, 0.16f) : vec3(0.75f, 0.85f, 1.0f), fade);
        if (i % 5 == 0) b.rock(at(path(q)), vec3(R * k * (0.008f + 0.012f * rnd(i, 85))), i * 7 + 2, Mat(M_ROCK, vec3(0.5f, 0.4f, 0.35f), 0, 1, 0.5f), 1);
    }
    if (amount > 0.5f) for (uint32_t i = 0; i < 8; ++i) {   // lightning
        const float beat = std::fmod(t * 1.7f + i * 0.61f, 1.6f);
        if (beat > 0.14f * amount) continue;
        const uint32_t id = i * 31 + (uint32_t)(int)(t * 1.7f + i * 0.61f);
        const float w = rnd(id, 91) * 2 * kPi;
        const vec3 o = (u * std::cos(w) + v * std::sin(w)) * (R * 0.6f * rnd(id, 92));
        vec3 p = p0 + glm::normalize(n * r0 + o) * r0;
        const vec3 end = p1 + glm::normalize(-n * r1 + o) * r1, step = (end - p) / 6.0f;
        for (uint32_t j = 0; j < 6; ++j) { const vec3 q = p + step + (j < 5 ? rndDir(id + j, 93) * (glm::length(step) * 0.35f + R * 0.01f) : vec3(0)); streak(b, eye, at(p), at(q), R * k * 0.016f, {0.72f, 0.82f, 1.0f}, 1); p = q; }
    }
}
}  // namespace cosmos
