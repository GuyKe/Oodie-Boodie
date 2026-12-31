#include "game/cosmos.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace cosmos {
namespace {
float hashf(int x, int y, int z) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 1442695041u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
float noise(const vec3& p) {
    const vec3 f = glm::floor(p), t = p - f, s = t * t * (vec3(3) - 2.0f * t);
    const int x = (int)f.x, y = (int)f.y, z = (int)f.z;
    auto at = [&](int i, int j, int k) { return hashf(x + i, y + j, z + k); };
    return glm::mix(glm::mix(glm::mix(at(0, 0, 0), at(1, 0, 0), s.x), glm::mix(at(0, 1, 0), at(1, 1, 0), s.x), s.y), glm::mix(glm::mix(at(0, 0, 1), at(1, 0, 1), s.x), glm::mix(at(0, 1, 1), at(1, 1, 1), s.x), s.y), s.z);
}
// each layer is turned against the last, so the grid the noise sits on never shows
float fbm(vec3 p) {
    const glm::mat3 turn(0.36f, 0.48f, -0.8f, -0.8f, 0.6f, 0.0f, 0.48f, 0.64f, 0.6f);
    const vec3 a = turn * p, b = turn * a;
    return 0.55f * noise(a) + 0.3f * noise(b * 2.3f) + 0.15f * noise(turn * b * 5.1f);
}
constexpr int kLat = 96, kLon = 144;   // a far world is drawn with every other line
float ridge(const vec3& p) { return 1 - std::fabs(fbm(p) - 0.5f) * 2; }   // thin lines where this is near 1
// a field of craters: how deep (negative) or how high (the rim) this direction is
float craters(const vec3& n, float cells, int seed) {
    const vec3 p = n * cells, f = glm::floor(p);
    float h = 0;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
            for (int k = -1; k <= 1; ++k) {
                const int x = (int)f.x + i, y = (int)f.y + j, z = (int)f.z + k;
                if (hashf(x + seed, y, z) > 0.34f) continue;
                const vec3 c(x + hashf(x, y + seed, z), y + hashf(x, y, z + seed), z + hashf(x + seed, y + seed, z));
                const float r = 0.25f + 0.55f * hashf(x + 7, y + seed, z + 3), d = glm::length(p - c) / r;
                if (d < 0.85f) h -= (1 - d * d / 0.72f) * r;
                else if (d < 1.2f) h += (1 - std::fabs(d - 1.0f) / 0.2f) * r * 0.55f;
            }
    return h;
}
// every point of a world, worked out once: colour, height, what shines by itself, where it will crack
struct Skin { std::vector<vec3> n; std::vector<float> high, crack; };
const Skin& skinOf(int look, int which) {
    static Skin skins[LOOK_COUNT][2];
    Skin& s = skins[look][which & 1];
    if (!s.n.empty()) return s;
    static const float seed[LOOK_COUNT] = {7.3f, 21.9f, 14.6f, 36.5f, 0.0f};
    for (int la = 0; la <= kLat; ++la)
        for (int lo = 0; lo <= kLon; ++lo) {
            const float a = 3.14159265f * la / kLat, o = 6.2831853f * (lo % kLon) / kLon;
            const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o)), p = n * 2.4f + vec3(seed[look] + which * 13.1f);
            const float v = fbm(p) + (noise(p * 7.0f) - 0.5f) * 0.08f;
            float high = 0;
            if (look == LOOK_MOON) high = 0.028f * craters(n, 3.2f, 5 + which) + 0.010f * craters(n, 8.0f, 40 + which);
            else if (look == LOOK_EARTH) high = v > 0.505f ? 0.004f + 0.07f * std::max(0.0f, ridge(p * 2.6f) - 0.72f) * std::clamp((v - 0.54f) * 9, 0.0f, 1.0f) : 0.0f;
            else if (look == LOOK_ICE) high = std::max(0.0f, v - 0.55f) * 0.09f;
            else if (look == LOOK_LAVA) high = std::max(0.0f, v - 0.45f) * 0.07f;
            else high = 0.024f * craters(n, 4.0f, 90 + which);
            s.n.push_back(n);
            s.high.push_back(std::clamp(high, -0.03f, 0.035f));
            s.crack.push_back(ridge(p * 2.2f + vec3(31)));
        }
    return s;
}
uint8_t layerOf(int look) { static const uint8_t l[LOOK_COUNT] = {M_P_EARTH, M_P_LAVA, M_P_ICE, M_P_DARK, M_P_MOON}; return l[look]; }
// a direction in two bytes, for world.frag
void packDir(const vec3& v, uint8_t* o) {
    const vec3 n = v / (std::fabs(v.x) + std::fabs(v.y) + std::fabs(v.z));
    float x = n.x, y = n.y;
    if (n.z < 0) { x = (1 - std::fabs(n.y)) * (n.x >= 0 ? 1.0f : -1.0f); y = (1 - std::fabs(n.x)) * (n.y >= 0 ? 1.0f : -1.0f); }
    o[0] = (uint8_t)std::lround(std::clamp(x * 0.5f + 0.5f, 0.0f, 1.0f) * 255);
    o[1] = (uint8_t)std::lround(std::clamp(y * 0.5f + 0.5f, 0.0f, 1.0f) * 255);
}
void packLight(const vec3& c, uint8_t* o) { for (int k = 0; k < 3; ++k) o[k] = (uint8_t)std::clamp(std::sqrt(std::max(0.0f, c[k])) * 0.5f * 255.0f, 0.0f, 255.0f); }   // up to 4; the shader squares it and gives back the 4
bool pictured(int look) { return look != LOOK_MOON; }   // these have big pictures, and world.frag lights them
// a sphere straight into the mesh: its shape here, its face from the pictures, the light in the shader (the moon's here)
void globe(MeshData& m, const vec3& c, float R, const Skin& s, const PlanetDraw& p, const vec3& eye, const vec3& sun) {
    const uint32_t base = (uint32_t)m.v.size();
    const float cs = std::cos(p.spin), sn = std::sin(p.spin), relief = pictured(p.look) ? p.relief * 0.35f : p.relief;
    const int rows = kLat / p.detail, cols = kLon / p.detail;
    uint8_t at[2];
    packDir(glm::normalize(sun), at);
    for (int la = 0; la <= rows; ++la)
      for (int lo = 0; lo <= cols; ++lo) {
        const size_t i = (size_t)(la * p.detail) * (kLon + 1) + lo * p.detail;
        const vec3& u = s.n[i];
        const vec3 w(u.x * cs - u.z * sn, u.y, u.x * sn + u.z * cs), n = p.lying ? vec3(w.x, w.z, -w.y) : w, q = c + n * (R * (1 + s.high[i] * relief));
        Vertex v{};
        v.pos = q;
        for (int k = 0; k < 3; ++k) v.n[k] = (int8_t)std::lround(std::clamp(n[k], -1.0f, 1.0f) * 127.0f);
        const float round = (float)lo / cols;
        v.uv = {(p.look == LOOK_EARTH ? 1 - round : round) + p.which * 0.37f, (float)la / rows};   // Earth is a real map: it must not be a mirror image
        const float crack = p.hurt > 0.02f ? std::clamp((s.crack[i] - (1 - p.hurt * 0.27f)) * 9 + 0.5f, 0.0f, 1.0f) : 0.0f;
        const float blow = p.scorch > 0.01f ? smooth01((glm::dot(n, p.hit) - 1 + 0.55f * p.scorch) * 2.6f) * p.scorch : 0.0f;
        v.color[3] = (uint8_t)(std::max({crack * 0.72f, 0.85f * blow, p.molten > 0 ? 0.30f + 0.34f * p.molten + 0.42f * smooth01((s.crack[i] - 0.62f) * 3.2f) - 0.10f * smooth01((0.62f - s.crack[i]) * 3) : 0.0f}) * 255.0f);
        v.mat[0] = layerOf(p.look);
        v.mat[1] = 64;
        if (pictured(p.look)) {
            packLight(p.through ? skyAt(*p.through, glm::normalize(q - eye)) : vec3(0), v.color);
            v.mat[1] = (uint8_t)(64 + std::lround(std::clamp(p.heat, 0.0f, 1.0f) * 191));
            v.mat[2] = at[0];
            v.mat[3] = at[1];
        } else {
            const float day = std::clamp(glm::dot(n, sun) * 0.9f + 0.3f, 0.0f, 1.0f), lit = 0.16f + day * 0.9f;
            for (int k = 0; k < 3; ++k) v.color[k] = (uint8_t)std::clamp(lit * 0.75f * 255.0f, 0.0f, 255.0f);
        }
        m.v.push_back(v);
      }
    for (int la = 0; la < rows; ++la)
        for (int lo = 0; lo < cols; ++lo) {
            const uint32_t i = base + la * (cols + 1) + lo;
            for (const uint32_t k : {i, i + 1, i + cols + 2, i, i + cols + 2, i + cols + 1}) m.solid.push_back(k);
        }
}
float frac(float v) { return v - std::floor(v); }
float rnd(int i, int k) { return hashf(i * 7 + 13, k * 31 + 5, i ^ (k << 4)); }
void sideOf(const vec3& n, vec3& a, vec3& c) { a = glm::normalize(glm::cross(std::fabs(n.y) > 0.9f ? X : Y, n)); c = glm::cross(n, a); }
}  // namespace

vec3 airOf(int look) {
    static const vec3 a[LOOK_COUNT] = {{0.30f, 0.60f, 1.0f}, {1.0f, 0.36f, 0.06f}, {0.55f, 0.85f, 1.0f}, {0.65f, 0.12f, 1.0f}, {0.5f, 0.5f, 0.6f}};
    return a[look];
}

// ---------------------------------------------------------------------------------------------- the sky
vec3 skyAt(const SkyStyle& s, const vec3& dir) {
    if (s.air <= 0) return glm::mix(s.down, s.up, smooth01(dir.y * 0.9f + 0.5f));
    const float y = (dir.y + s.dip) / (1 + s.dip), up = std::max(0.0f, y), k = std::pow(1 - up, 3.2f), mu = std::max(0.0f, glm::dot(dir, s.sun)), below = std::clamp(-y * 1.6f, 0.0f, 1.0f);
    return (glm::mix(s.up, s.down, k) + s.sunCol * (0.16f * std::pow(mu, 5.0f) + 0.30f * std::pow(mu, 22.0f)) * s.air) * (1 - 0.72f * below);
}
void sky(Builder& b, const vec3& eye, float t, const SkyStyle& s) {
    MeshData& mesh = b.mesh();
    constexpr int la = 28, lo = 40;
    // the clouds between the stars never move: worked out once
    static std::vector<glm::vec2> gas;
    static std::vector<vec3> dir;
    if (gas.empty()) for (int i = 0; i <= la; ++i) for (int j = 0; j <= lo; ++j) {
        const float a = 3.14159265f * i / la, o = 6.2831853f * (j % lo) / lo;
        const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o));
        dir.push_back(n);
        gas.push_back({std::clamp((fbm(n * 3.0f + vec3(5)) - 0.50f) * 3, 0.0f, 1.0f), std::clamp((fbm(n * 2.0f + vec3(19)) - 0.52f) * 3, 0.0f, 1.0f)});
    }
    const uint32_t base = (uint32_t)mesh.v.size();
    for (size_t i = 0; i < dir.size(); ++i) {
        const vec3 col = skyAt(s, dir[i]) + (s.gasA * gas[i].x + s.gasB * gas[i].y) * (s.air > 0 ? 0.0f : 0.5f);
        Vertex v{};
        v.pos = eye + dir[i] * 156.0f;
        v.n[1] = 127;
        v.uv = {(float)(i % (lo + 1)) / lo, (float)(i / (lo + 1)) / la};
        packLight(col, v.color);
        v.color[3] = (uint8_t)(255 * std::clamp(s.galaxy * (1 - 3.0f * std::max(col.x, std::max(col.y, col.z))), 0.0f, 1.0f));   // daylight drowns the stars
        v.mat[0] = M_SKY;
        v.mat[1] = 64;
        mesh.v.push_back(v);
    }
    for (int i = 0; i < la; ++i) for (int j = 0; j < lo; ++j) {
        const uint32_t q = base + i * (lo + 1) + j;
        for (const uint32_t k : {q, q + lo + 2, q + 1, q, q + lo + 1, q + lo + 2}) mesh.solid.push_back(k);
    }
    if (s.stars > 0) {
        Rng st(77);
        for (int i = 0; i < 420; ++i) {
            const vec3 n = st.unit();
            const float size = st.range(0.10f, 0.30f) * (i % 37 == 0 ? 1.8f : 1.0f), bright = st.range(1.2f, 4.0f), hue = st.f(), tw = st.range(0, 6.28f);
            const vec3 tint = hue < 0.15f ? vec3(1.0f, 0.8f, 0.6f) : hue < 0.4f ? vec3(0.7f, 0.82f, 1.0f) : vec3(1), air = s.air > 0 ? skyAt(s, n) : vec3(0);
            const float seen = s.stars * std::clamp(1 - 3.0f * std::max(air.x, std::max(air.y, air.z)), 0.0f, 1.0f) * std::min(1.0f, bright * 0.4f * (0.9f + 0.1f * std::sin(t * 1.7f + tw)));
            if (seen > 0.02f) b.billboard(eye + n * 153.0f, eye, size * 3.0f, D_SOFT, tint, seen, 3);
        }
    }
    struct Gas { vec3 dir; float size; vec3 col; };
    static const Gas gases[9] = {{{-0.7f, 0.2f, -0.7f}, 120, {0.45f, 0.12f, 0.65f}}, {{-0.5f, 0.35f, -0.8f}, 70, {0.9f, 0.25f, 0.45f}}, {{0.8f, -0.1f, -0.55f}, 100, {0.08f, 0.45f, 0.60f}},
        {{0.9f, 0.1f, -0.3f}, 60, {0.2f, 0.75f, 0.7f}}, {{0.3f, 0.8f, 0.5f}, 130, {0.14f, 0.18f, 0.60f}}, {{-0.9f, -0.3f, 0.3f}, 90, {0.55f, 0.20f, 0.10f}},
        {{0.1f, -0.85f, -0.5f}, 110, {0.20f, 0.10f, 0.45f}}, {{0.2f, 0.15f, 1.0f}, 110, {0.10f, 0.30f, 0.55f}}, {{-0.15f, 0.5f, -0.85f}, 50, {0.95f, 0.6f, 0.3f}}};
    if (s.gas > 0) for (const Gas& g : gases) {   // the corners stay inside the far plane
        const float k = g.size / 298.0f, far = 150.0f / std::sqrt(1 + 2 * k * k);
        b.billboard(eye + glm::normalize(g.dir) * far, eye, 2 * k * far, D_NEBULA, g.col, s.gas, 3);
    }
    b.sphere(eye + s.sun * 150.0f, vec3(5.0f), Glow(s.sunCol, 4.0f), 8, 14);
    b.decal(eye + s.sun * 143.0f, -s.sun, Y, 30, 30, D_SOFT, s.sunCol, 0.75f, 3, 2);
    b.decal(eye + s.sun * 136.0f, -s.sun, Y, 88, 88, D_SOFT, s.sunCol * vec3(1, 0.8f, 0.55f), 0.22f, 3, 2);
}
void overcast(Builder& b, const vec3& eye, const vec3& c, float r, float t, const SkyStyle& s, float amount, const vec3& hole, float open) {
    if (amount < 0.02f) return;
    MeshData& m = b.mesh();
    constexpr int rows = 14, cols = 40;
    const uint32_t base = (uint32_t)m.v.size();
    const float edge = 0.80f;   // how far round the world the deck is drawn (radians)
    for (int i = 0; i <= rows; ++i) for (int j = 0; j <= cols; ++j) {
        const float a = edge * i / rows, o = 6.2831853f * j / cols;
        const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o)), q = c + n * r, to = q - eye;
        const float far = glm::length(to);
        const vec3 d = to / std::max(far, 1e-3f), air = skyAt(s, d);
        const float mu = std::max(0.0f, glm::dot(d, s.sun)), gone = 1 - smooth01((std::acos(std::clamp(glm::dot(d, hole), -1.0f, 1.0f)) / std::max(open, 0.01f) - 0.75f) / 0.5f);
        Vertex v{};
        v.pos = q;
        v.n[1] = -127;
        v.uv = glm::vec2(n.x, n.z) * (r / 190.0f) + glm::vec2(t * 0.0009f, t * 0.0004f);
        const vec3 col = glm::min(air * 1.15f + s.sunCol * (0.16f + 0.30f * mu * mu) * std::min(1.0f, s.air), vec3(1));
        for (int k = 0; k < 3; ++k) v.color[k] = (uint8_t)(std::sqrt(std::max(0.0f, col[k])) * 255);
        v.color[3] = (uint8_t)(255 * 0.85f * amount * (open > 0 ? 1 - gone : 1.0f) * smooth01((1 - (float)i / rows) * 3.0f) * std::clamp((far - 3) / 16, 0.0f, 1.0f));
        v.mat[0] = D_WEATHER;
        v.mat[1] = 2;
        m.v.push_back(v);
    }
    for (int i = 0; i < rows; ++i) for (int j = 0; j < cols; ++j) { const uint32_t q = base + i * (cols + 1) + j; for (const uint32_t k : {q, q + 1, q + cols + 2, q, q + cols + 2, q + cols + 1}) m.blend.push_back(k); }
}
static float squeeze(float d) { return d < 80 ? d : 80 + 65 * (1 - std::exp(-(d - 80) / 500)); }
Seen seen(const vec3& eye, const vec3& p) {
    const float len = glm::length(p - eye);
    return seenWith(eye, p, len > 1e-3f ? squeeze(len) / len : 1.0f);
}
Seen seenWith(const vec3& eye, const vec3& p, float k) { return {eye + (p - eye) * k, k}; }

void limb(Builder& b, const vec3& eye, const vec3& c, float r, float thick, const vec3& col, const vec3& sun, float strength) {
    const vec3 to = eye - c;
    const float D = glm::length(to);
    if (D < r * 1.01f || strength < 0.01f) return;
    // the edge of a ball as you see it is a circle a little nearer than its middle
    const vec3 n = to / D, mid = c + n * (r * r / D);
    const float R = r * std::sqrt(1 - r * r / (D * D));
    vec3 u, v;
    sideOf(n, u, v);
    constexpr int K = 72, B = 6;
    static const float out[B] = {-0.12f, 0.02f, 0.12f, 0.30f, 0.60f, 1.0f}, much[B] = {0.0f, 1.0f, 0.62f, 0.28f, 0.08f, 0.0f};
    MeshData& m = b.mesh();
    const uint32_t base = (uint32_t)m.v.size();
    for (int i = 0; i <= K; ++i) {
        const float a = 6.2831853f * i / K;
        const vec3 d = u * std::cos(a) + v * std::sin(a);
        const float day = smooth01((glm::dot(d, sun) + 0.30f) / 0.75f);
        const vec3 tone = glm::mix(glm::mix(col, vec3(1.0f, 0.40f, 0.15f), 0.45f), col, day);
        for (int k = 0; k < B; ++k) {
            Vertex q{};
            q.pos = mid + d * (R * (1 + thick * out[k]));
            q.n[1] = 127;
            q.uv = {0.5f, 0.5f};
            for (int j = 0; j < 3; ++j) q.color[j] = (uint8_t)(std::sqrt(std::clamp(tone[j], 0.0f, 1.0f)) * 255);
            q.color[3] = (uint8_t)(255 * std::clamp(strength * (0.05f + 0.95f * day) * much[k], 0.0f, 1.0f));
            q.mat[0] = D_SOFT;
            q.mat[1] = 3;
            m.v.push_back(q);
        }
    }
    for (int i = 0; i < K; ++i) for (int k = 0; k + 1 < B; ++k) { const uint32_t q = base + i * B + k; for (const uint32_t j : {q, q + 1, q + B + 1, q, q + B + 1, q + B}) m.blend.push_back(j); }
}

Seen planet(Builder& b, const vec3& eye, float t, const PlanetDraw& p, const vec3& sun) {
    const Seen at = seen(eye, p.pos);
    const float R = p.r * at.k;
    const bool inside = glm::length(eye - p.pos) < p.r * 1.02f;
    static const float thick[LOOK_COUNT] = {0.050f, 0.055f, 0.035f, 0.045f, 0.0f}, bright[LOOK_COUNT] = {0.85f, 0.65f, 0.55f, 0.55f, 0.0f};
    if (!inside) limb(b, eye, at.pos, R, thick[p.look], airOf(p.look), glm::normalize(sun), bright[p.look] * p.halo);
    if (p.heat > 0 && !inside) limb(b, eye, at.pos, R, 0.10f + 0.22f * p.heat, {1.0f, 0.34f, 0.07f}, glm::normalize(eye - p.pos), 1.1f * p.heat);
    globe(b.mesh(), at.pos, R, skinOf(p.look, p.which), p, eye, sun);
    if (p.look == LOOK_MOON && !inside) for (int c = 0; c < 40; ++c) {   // rubble in orbit
        const float o = c * 2.39996f + t * (0.06f + 0.02f * (c % 3)), far = R * (1.35f + 0.3f * ((c * 7) % 11) / 11.0f);
        b.sphere(at.pos + vec3(std::cos(o), 0.22f * std::sin(o) + 0.05f * ((c % 5) - 2), std::sin(o)) * far, vec3(R * (0.008f + 0.018f * ((c * 5) % 7) / 7.0f)), Glow(vec3(0.55f), 1.2f), 3, 5);
    }
    return at;
}

void planetTrue(Builder& b, const PlanetDraw& p, const vec3& sun) { globe(b.mesh(), p.pos, p.r, skinOf(p.look, p.which), p, p.pos, sun); }

// ---------------------------------------------------------------------------------------------- light
void streak(Builder& b, const vec3& eye, const vec3& a, const vec3& c, float w, const vec3& col, float alpha) {
    const vec3 d = c - a, v = glm::cross(d, eye - (a + c) * 0.5f);
    const float l = glm::length(v);
    if (l < 1e-6f || alpha < 0.01f) return;
    const vec3 s = v * (w * 0.5f / l), e = d * 0.12f;   // the soft dot of the texture, drawn out
    const vec3 q[4] = {a - e - s, c + e - s, c + e + s, a - e + s};
    b.decalQuad(q, D_SOFT, col, alpha, 3);
}
void smoke(Builder& b, const vec3& eye, const vec3& a, const vec3& c, float w, const vec3& col, float alpha) {   // covers what is behind it, unlike a streak
    const vec3 d = c - a, v = glm::cross(d, eye - (a + c) * 0.5f);
    const float l = glm::length(v);
    if (l < 1e-6f || alpha < 0.01f) return;
    const vec3 s = v * (w * 0.5f / l), e = d * 0.9f;
    const vec3 q[4] = {a - e - s, c + e - s, c + e + s, a - e + s};
    b.decalQuad(q, D_SOFT, col, alpha, 2);
}
void beam(Builder& b, const vec3& eye, const vec3& a, const vec3& c, float w, const vec3& col, float t) {
    const float k = 0.85f + 0.15f * std::sin(t * 60);
    const vec3 v = glm::cross(c - a, eye - (a + c) * 0.5f);
    const float l = glm::length(v);
    if (l < 1e-6f) return;
    for (int i = 0; i < 3; ++i) {   // wide and faint, then narrow and white. The texture's middle line runs along it
        const vec3 s = v * (w * (i == 0 ? 3.2f : i == 1 ? 1.4f : 0.6f) * k / l);
        const vec3 q[4] = {a - s, c - s, c + s, a + s};
        b.decalQuad(q, D_SOFT, i == 2 ? vec3(1) : col, i == 0 ? 0.55f : 1.0f, 3, 0, {0.49f, 0, 0.51f, 1});
    }
    b.billboard(a, eye, w * 7, D_SOFT, col, 0.9f, 3);
    b.billboard(c, eye, w * 12 * k, D_SOFT, glm::mix(col, vec3(1), 0.4f), 1, 3);
    const vec3 d = c - a;   // sparks crawling along it
    for (int i = 0; i < 8; ++i) { const float q = frac(t * 2.3f + i * 0.37f); const vec3 o(std::sin(t * 31 + i * 5), std::cos(t * 27 + i * 3), std::sin(t * 23 + i)); b.billboard(a + d * q + o * w * 0.8f, eye, w * 1.6f, D_SPARK, glm::mix(col, vec3(1), 0.5f), 0.9f, 3); }
}
static void trailCone(Builder& b, const vec3& eye, const vec3& p, const vec3& back, float len, float w, const vec3& col, float t, float seed) {
    for (int i = 0; i < 9; ++i) {
        const float k = frac(i / 9.0f + t * 2.0f + seed);
        b.billboard(p + back * (len * k), eye, w * (0.35f + k), D_SOFT, glm::mix(vec3(1.0f, 0.95f, 0.8f), col, std::min(1.0f, k * 2)), (1 - k) * 0.85f, 3);
    }
}
void missile(Builder& b, const vec3& eye, const vec3& p, const vec3& dir, float s, const vec3& team, bool nova, float t) {
    const vec3 d = glm::normalize(dir);
    b.cyl(p - d * s * 0.9f, p + d * s * 0.5f, s * 0.16f, s * 0.16f, 10, Mat(M_PANEL, vec3(0.85f), 0.3f, 1, 0.12f));
    b.cyl(p + d * s * 0.5f, p + d * s, s * 0.16f, 0.0f, 10, Glow(nova ? vec3(1.0f, 0.85f, 0.4f) : team, nova ? 3.0f : 1.6f), false);
    b.cyl(p - d * s * 0.1f, p + d * s * 0.05f, s * 0.168f, s * 0.168f, 10, Glow(team, 2.2f), false);
    vec3 u, v;
    sideOf(d, u, v);
    for (int i = 0; i < 4; ++i) { const float a = i * 1.5708f; const vec3 o = u * std::cos(a) + v * std::sin(a), n = glm::cross(o, d) * (s * 0.012f), q = p - d * s * 0.9f; b.quad(q + o * s * 0.14f + n, q + o * s * 0.42f + n, q + o * s * 0.3f + d * s * 0.35f + n, q + o * s * 0.14f + d * s * 0.45f + n, Mat(M_PLAIN, team * 0.7f, 0.2f, 1, 0.3f)); b.quad(q + o * s * 0.14f + d * s * 0.45f - n, q + o * s * 0.3f + d * s * 0.35f - n, q + o * s * 0.42f - n, q + o * s * 0.14f - n, Mat(M_PLAIN, team * 0.7f, 0.2f, 1, 0.3f)); }
    trailCone(b, eye, p - d * s, -d, s * (nova ? 7.0f : 4.5f), s * (nova ? 1.5f : 0.9f), nova ? vec3(1.0f, 0.6f, 0.2f) : glm::mix(team, vec3(1.0f, 0.5f, 0.15f), 0.5f), t, p.x);
}
void blast(Builder& b, const vec3& eye, const vec3& p, float age, float size, const vec3& col) {
    if (age >= 1) return;
    const float k = 1 - age, grow = 1 - k * k * k;
    b.billboard(p, eye, size * (0.8f + 2.2f * grow), D_SOFT, glm::mix(col, vec3(1, 0.95f, 0.85f), k * k), k, 3);
    b.billboard(p, eye, size * (0.5f + 1.0f * grow), D_SOFT, vec3(1), k * k, 3);
    b.billboard(p, eye, size * (0.4f + 3.0f * grow), D_HALO, col, k * k * 0.7f, 3);
    for (int i = 0; i < 18; ++i) {
        const vec3 d = glm::normalize(vec3(rnd(i, 1) - 0.5f, rnd(i, 2) - 0.5f, rnd(i, 3) - 0.5f) + vec3(1e-3f, 0, 0));
        const float out = size * grow * (0.8f + 1.4f * rnd(i, 4));
        streak(b, eye, p + d * out, p + d * (out + size * 0.35f * k), size * 0.05f, glm::mix(col, vec3(1, 0.9f, 0.7f), k), k);
    }
}
void shield(Builder& b, const vec3& eye, const vec3& c, float r, const vec3& col, float a, float t) {
    if (a < 0.01f) return;
    b.billboard(c, eye, r * 2.5f, D_HALO, col, a * 0.5f, 3);
    for (int i = 0; i < 6; ++i) { const float k = (i + 0.5f) / 6 * 1.5708f; b.torus(c + Y * (r * std::sin(k)), Y, r * std::cos(k), r * 0.0016f, 48, 3, Glow(col, 1.0f + a)); }
    for (int i = 0; i < 8; ++i) { const float o = i * 0.7854f + t * 0.05f; vec3 last = c + vec3(std::cos(o), 0, std::sin(o)) * r; for (int j = 1; j <= 8; ++j) { const float k = j / 8.0f * 1.5708f; const vec3 q = c + (vec3(std::cos(o), 0, std::sin(o)) * std::cos(k) + Y * std::sin(k)) * r; streak(b, eye, last, q, r * 0.012f, col, a * 0.7f); last = q; } }
}

// ---------------------------------------------------------------------------------------------- the portal
void portal(Builder& b, const vec3& eye, float t, const PortalDraw& p) {
    if (p.power <= 0.01f) return;
    const vec3 n = glm::normalize(p.n), side = glm::normalize(glm::cross(Y, n)), up = glm::cross(n, side), mid = p.pos + Y * p.lift;
    const float R = p.r * smooth01(p.power), low = p.pos.y + 0.02f, front = glm::dot(eye - mid, n) >= 0 ? 1.0f : -1.0f;
    auto at = [&](float a, float r) { return mid + (side * std::cos(a) + up * std::sin(a)) * r; };
    // the way through: darkness with amber light at its edge, cut off flat where the floor is
    constexpr int N = 48;
    if (!p.open) {
        const vec3 back = -n * front * 0.12f;
        MeshData& m = b.mesh();
        const uint32_t base = (uint32_t)m.v.size();
        for (int i = 0; i <= N; ++i) for (int k = 0; k < 3; ++k) {
            vec3 q = at(6.2831853f * i / N, k == 0 ? 0.0f : k == 1 ? R * 0.68f : R * 0.985f);
            q.y = std::max(q.y, low);
            const float low2 = std::clamp(1 - (q.y - low) / (R * 1.4f), 0.0f, 1.0f);
            const vec3 col = p.inside * (k == 0 ? 0.05f + 0.10f * low2 : k == 1 ? 0.12f + 0.45f * low2 : 0.55f + 0.7f * low2);
            Vertex v{};
            v.pos = q + back;
            v.n[1] = 127;
            v.uv = {0.5f, 0.5f};
            for (int c = 0; c < 3; ++c) v.color[c] = (uint8_t)std::clamp(std::sqrt(col[c]) * 0.6f * 255.0f, 0.0f, 255.0f);
            v.color[3] = 255;
            v.mat[0] = M_PLAIN;
            v.mat[1] = 64;
            m.v.push_back(v);
        }
        for (int i = 0; i < N; ++i) {
            const uint32_t q = base + i * 3;
            const uint32_t tri[3][3] = {{q, q + 1, q + 4}, {q + 1, q + 2, q + 5}, {q + 1, q + 5, q + 4}};
            for (const auto& f : tri) for (int s = 0; s < 2; ++s) for (int k = 0; k < 3; ++k) m.solid.push_back(f[s ? 2 - k : k]);
        }
        for (int i = 0; i < 26; ++i) {   // stars, far on the other side
            const float a = 6.28f * rnd(i, 21), r = R * 0.8f * std::sqrt(rnd(i, 22));
            const vec3 q = at(a, r);
            if (q.y > low + 0.05f) b.billboard(q - n * front * 0.07f, eye, 0.03f + 0.05f * rnd(i, 23), D_SOFT, glm::mix(p.hot, vec3(1), 0.4f), 0.5f + 0.4f * std::sin(t * 2 + i), 3);
        }
    }
    // the ring itself: bands of fire laid over each other, each a little off the circle and never quite still, so it looks thrown and not drawn
    const float spin = t * 0.55f;
    const vec3 lift = n * (front * 0.02f);
    auto band = [&](float off, float wide, float wob, float speed, const vec3& col, float alpha, int layers) {
        constexpr int K = 72;
        vec3 a0, a1;
        for (int i = 0; i <= K; ++i) {
            const float a = 6.2831853f * i / K, q = a + t * speed;
            const float r = R * (off + wob * (0.55f * std::sin(q * 3 + 1.3f) + 0.45f * std::sin(q * 7 - t * 2.1f))), w = R * wide * (0.80f + 0.20f * std::sin(q * 5 + t * 3.7f) + 0.15f * std::sin(q * 13 - t * 8));
            vec3 b0 = at(a, r - w * 0.5f) + lift, b1 = at(a, r + w * 0.5f) + lift;
            const bool under = b0.y < low - w * 0.3f && b1.y < low - w * 0.3f;
            b0.y = std::max(b0.y, low);
            b1.y = std::max(b1.y, low);
            if (i && !under) { const vec3 q4[4] = {a0, b0, b1, a1}; for (int l = 0; l < layers; ++l) b.decalQuad(q4, D_SOFT, col, alpha, 3, 0, {0.49f, 0, 0.51f, 1}); }
            a0 = b0;
            a1 = b1;
        }
    };
    band(1.00f, 0.95f, 0.000f, 0.0f, p.cool, 0.55f, 1);    // the glow it throws round itself
    band(1.00f, 0.34f, 0.012f, 0.5f, p.cool, 0.90f, 1);
    band(1.01f, 0.17f, 0.018f, -0.8f, p.hot, 0.85f, 1);
    band(0.99f, 0.10f, 0.012f, 1.3f, p.hot, 1.00f, 1);
    band(1.00f, 0.060f, 0.008f, -1.7f, vec3(1.0f, 0.96f, 0.86f), 1.0f, 2);
    b.decal(mid - lift, n * front, up, R * 1.0f, R * 1.0f, D_SOFT, p.cool, 0.10f, 3);
    // sparks flung off along the ring's turning, a third of a turn outwards
    for (int i = 0; i < p.sparks; ++i) {
        const float life = 0.35f + 0.55f * rnd(i, 1), clock = t / life + rnd(i, 2), age = frac(clock);
        const int gen = (int)std::floor(clock) & 1023;
        const float a = 6.2831853f * hashf(i, gen, 3) + spin, out = 0.18f + 0.55f * hashf(i, gen, 4), speed = R * (1.0f + 1.5f * hashf(i, gen, 5));
        const bool stray = i % 13 == 0, inner = i % 6 == 1;
        const vec3 radial = side * std::cos(a) + up * std::sin(a), tangent = -side * std::sin(a) + up * std::cos(a);
        vec3 v = (tangent * std::cos(out) + radial * std::sin(out)) * speed + n * (hashf(i, gen, 6) - 0.5f) * R * 0.35f;
        if (inner) v = (tangent * 0.6f - radial * 0.8f) * speed * 0.35f;
        float T = age * life;
        if (stray) { v *= 1.5f; T *= 1.7f; }
        const vec3 from = at(a, R * (1.0f + 0.02f * (rnd(i, 7) - 0.5f)));
        vec3 q = from + v * T - Y * (1.6f * T * T), dir = v - Y * (3.2f * T);
        if (from.y < low) continue;
        if (q.y < low) { q.y = low + (low - q.y) * 0.35f; dir.y = std::fabs(dir.y) * 0.3f; }
        const float len = (inner ? 0.045f : stray ? 0.035f : 0.115f) * (1 - age * 0.5f);
        streak(b, eye, q - dir * len, q, R * (stray ? 0.017f : 0.0135f), glm::mix(p.hot, p.cool, std::min(1.0f, age * 1.3f)), (1 - age * age) * (inner ? 0.75f : 0.95f));
    }
    // where the ring meets the floor it sprays
    const float foot = std::asin(std::clamp((low - mid.y) / R, -1.0f, 1.0f));
    if (p.lift < R) for (int e = 0; e < 2; ++e) {
        const vec3 q = at(e ? 3.14159265f - foot : foot, R);
        b.billboard(q + Y * 0.06f, eye, R * 0.75f, D_SOFT, p.hot, 0.8f, 3);
        for (int i = 0; i < 46; ++i) {
            const float life = 0.3f + 0.5f * rnd(i, 31 + e), clock = t / life + rnd(i, 33 + e), age = frac(clock) * life;
            const int gen = (int)std::floor(clock) & 1023;
            const float a = 6.2831853f * hashf(i, gen, 40 + e), up = 0.6f + 2.4f * hashf(i, gen, 42 + e), sp = 0.5f + 1.7f * hashf(i, gen, 44 + e);
            const vec3 v = side * std::cos(a) * sp + n * std::sin(a) * sp * 0.6f + Y * up;
            vec3 g = q + v * age - Y * (4.0f * age * age);
            if (g.y < low) g.y = low + 0.01f;
            const vec3 d = v - Y * (8.0f * age);
            streak(b, eye, g - d * 0.022f, g, 0.016f, glm::mix(p.hot, p.cool, age / life), 1 - age / life);
        }
    }
    if (!p.mirror || eye.y < low + 0.1f) return;
    // what the polished floor gives back: every bit of the ring, where its mirror image would be seen
    for (int i = 0; i < 64; ++i) {
        const vec3 q = at(6.2831853f * i / 64, R);
        const float h = q.y - low;
        if (h < 0) continue;
        const vec3 m(q.x, low - h, q.z), d = m - eye;
        const vec3 f = eye + d * ((eye.y - low) / (eye.y - m.y)), away = glm::normalize(flat(f - eye));
        const float far = glm::length(flat(f - eye));
        b.decal({f.x, low - 0.006f, f.z}, Y, away, R * 0.40f, R * 0.40f + 0.16f * far * (0.4f + h / R) / std::max(0.6f, eye.y), D_SOFT, p.hot, 0.20f, 3);
    }
    b.decal({p.pos.x, low - 0.008f, p.pos.z}, Y, n, R * 4.6f, R * 3.6f, D_SOFT, p.cool, 0.34f, 3);
}

// ---------------------------------------------------------------------------------------------- people
CharDraw stand(int model, int skin, const vec3& at, float yaw, float S, float t, RigPose& p, const vec3* lookAt) {
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), l(std::cos(yaw), 0, -std::sin(yaw));
    const Rig& rig = Rig::get(model);
    RigInput r;
    r.scale = S;
    r.yaw = yaw;
    r.lean = 0.06f;
    r.eye = at + f * (0.2f * S) + Y * (rig.eyeHeight() * S + 0.008f * S * std::sin(t * 1.5f + at.x));
    vec3 look = f + l * (0.15f * std::sin(t * 0.4f + at.z));
    if (lookAt) { const vec3 d = glm::normalize(*lookAt - r.eye); if (glm::dot(d, f) > 0.2f) look = d; }
    r.headRot = lookRot(look);
    for (int h = 0; h < 2; ++h) { r.hand[h] = at + l * ((h ? -0.38f : 0.38f) * S) + f * (0.25f * S) + Y * (0.11f * S); r.handBasis[h] = basisFT(f, l * (h ? 1.0f : -1.0f), h); }
    rig.pose(r, p);
    CharDraw c;
    c.model = model;
    rig.skin(p, c, PART_ALL);
    c.skin = skin;
    c.fuzz = 0.12f;
    c.radius = 1.6f * S;
    c.inMirror = false;
    return c;
}
CharDraw flyer(int model, int skin, const vec3& chest, const vec3& dir, const vec3& aim, bool shooting, float S, float t, RigPose& p) {
    const vec3 d = glm::normalize(dir), a = glm::normalize(aim), h0 = glm::length(flat(d)) > 0.05f ? glm::normalize(flat(d)) : Z;
    const float yaw = yawOf(h0);
    const vec3 l(std::cos(yaw), 0, -std::sin(yaw));
    const Rig& rig = Rig::get(model);
    RigInput r;
    r.scale = S;
    r.yaw = yaw;
    r.lean = 0.5f + 0.6f * glm::dot(d, h0) * (shooting ? 0.2f : 1.0f);
    r.eye = chest + Y * (0.35f * S) + h0 * (0.25f * S);
    r.headRot = lookRot(shooting ? a : d + Y * 0.15f);
    const vec3 fist = shooting ? a : d;
    r.hand[1] = r.eye - Y * (0.12f * S) - l * (0.22f * S) + fist * (0.62f * S);
    r.hand[0] = shooting ? r.eye - Y * (0.12f * S) + l * (0.22f * S) + fist * (0.60f * S) : chest + l * (0.50f * S) - Y * (0.18f * S) - h0 * (0.18f * S) + Y * (0.03f * S * std::sin(t * 3));
    for (int h = 0; h < 2; ++h) { const vec3 f = h || shooting ? fist : -Y; r.handBasis[h] = basisFT(f, l * (h ? 1.0f : -1.0f) + Y * 0.2f, h); r.curl[h] = shooting ? 0.1f : 0.9f; }
    rig.pose(r, p);
    CharDraw c;
    c.model = model;
    rig.skin(p, c, PART_ALL);
    c.skin = skin;
    c.fuzz = 0.12f;
    c.radius = 1.8f * S;
    c.inMirror = false;
    return c;
}
void tilt(CharDraw& c, const glm::mat4& m) { for (glm::mat4& j : c.joints) j = m * j; c.center = vec3(m * glm::vec4(c.center, 1)); }

void cape(Builder& b, const RigPose& p, const Rig& rig, float yaw, const vec3& vel, int style, float t, float seed) {
    if (style <= 0) return;
    static const vec3 cols[6] = {vec3(0), {0.62f, 0.03f, 0.04f}, {0.04f, 0.12f, 0.60f}, {0.02f, 0.42f, 0.16f}, {1.0f, 0.62f, 0.10f}, {0.05f, 0.03f, 0.14f}};
    const vec3 col = cols[std::min(style, 5)];
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), side(f.z, 0, -f.x), c = rig.point(p, rig.chest());
    const float S = glm::length(vec3(p.world[rig.chest()][0])), speed = glm::length(vel);
    const vec3 neck = c - f * (0.17f * S) + Y * (0.13f * S);
    const vec3 trail = glm::normalize(-Y - f * 0.35f - vel * 0.10f);
    vec3 prev[4];
    for (int k = 0; k < 4; ++k) prev[k] = neck + side * ((k - 1.5f) * 0.12f * S);
    for (int i = 1; i <= 7; ++i) {
        const float k = i / 7.0f;
        vec3 next[4];
        for (int j = 0; j < 4; ++j) {
            const float wave = std::sin(t * (3.5f + std::min(speed, 20.0f) * 0.3f) - i * 0.8f + j * 0.7f + seed) * 0.05f * k * (1 + std::min(speed, 12.0f) * 0.06f);
            next[j] = neck + side * ((j - 1.5f) * (0.12f + 0.075f * k) * S) + trail * (0.66f * k * S) - f * ((wave + 0.05f * k) * S);
        }
        for (int j = 0; j < 3; ++j) {
            const float fold = 0.75f + 0.25f * std::sin(j * 2.1f + i * 0.5f + t * 2 + seed);
            const Mat m = style == 4 ? Mat(M_PLAIN, col * fold, 0.3f, 1, 0.55f) : Mat(M_FABRIC, glm::min(col * 1.9f * fold, vec3(1)), 0, 0.4f, 0.10f);
            b.quad(prev[j], prev[j + 1], next[j + 1], next[j], m);
            b.quad(prev[j + 1], prev[j], next[j], next[j + 1], m.dim(0.8f));
            if (style == 5) for (int s = 0; s < 3; ++s) { const float u = rnd(i * 4 + j, s), v = rnd(i * 4 + j, s + 5); const vec3 q = glm::mix(glm::mix(prev[j], prev[j + 1], u), glm::mix(next[j], next[j + 1], u), v); for (int e = -1; e <= 1; e += 2) b.decal(q - f * (0.006f * S * e), f * (float)-e, Y, 0.022f * S, 0.022f * S, D_SPARK, glm::mix(vec3(0.6f, 0.8f, 1.0f), vec3(1.0f, 0.6f, 0.9f), u), 0.6f + 0.4f * std::sin(t * 3 + i + s), 3); }
        }
        for (int j = 0; j < 4; ++j) prev[j] = next[j];
    }
    for (int e = -1; e <= 1; e += 2) b.sphere(c + side * (0.17f * S * e) + Y * (0.14f * S) - f * (0.04f * S), vec3(0.03f * S), Mat(M_GOLD, vec3(1), 0.8f, 1, 0.15f), 5, 8);
}

// ---------------------------------------------------------------------------------------------- the six star shards
const vec3 kShard[6] = {{0.25f, 0.55f, 1.0f}, {1.0f, 0.82f, 0.15f}, {1.0f, 0.16f, 0.12f}, {0.72f, 0.22f, 1.0f}, {0.20f, 1.0f, 0.38f}, {1.0f, 0.48f, 0.08f}};
const char* const kShardNames[6] = {"TIDE", "DAWN", "EMBER", "GRAVITY", "BLOOM", "ECHO"};
void shard(Builder& b, const vec3& eye, const vec3& c, float s, int which, float t) {
    const vec3 col = kShard[which % 6];
    { auto q = b.at(c, t * 1.1f + which, 0.35f); b.gem({0, 0, 0}, s * 0.55f, s, 6, Glow(col, 2.4f)); b.gem({0, 0, 0}, s * 0.3f, s * 0.6f, 6, Glow(vec3(1), 3)); }
    b.billboard(c, eye, s * 6, D_SOFT, col, 0.75f, 3);
    b.billboard(c, eye, s * 3.4f, D_SPARK, glm::mix(col, vec3(1), 0.5f), 0.8f + 0.2f * std::sin(t * 7), 3);
}
}  // namespace cosmos
