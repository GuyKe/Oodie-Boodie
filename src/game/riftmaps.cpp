// The platforms in space, the four home worlds and the city of the last stand.
#include <algorithm>
#include <cmath>

#include "game/props.h"
#include "game/rift.h"

using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace rift {
const Pair kPairs[kVotes] = {
    {"TWIN EARTHS", "the same world, twice", cosmos::LOOK_EARTH, cosmos::LOOK_EARTH},
    {"FIRE AND ICE", "neither will survive the other", cosmos::LOOK_LAVA, cosmos::LOOK_ICE},
    {"THE DARK MIRROR", "it has your face, and no sun", cosmos::LOOK_EARTH, cosmos::LOOK_DARK},
};
const char* const kWorldNames[kLooks] = {"TERRA", "CINDER", "GLACIA", "UMBRA"};

namespace {
constexpr float kTau = 6.2831853f;
vec3 polar(const vec3& c, float a, float r, float y = 0) { return {c.x + std::sin(a) * r, c.y + y, c.z + std::cos(a) * r}; }   // a = yaw: 0 is +z

// a flat ring (r0 = 0: a disc) whose texture runs in world space
void ringFlat(Builder& b, const vec3& c, float r0, float r1, int n, const Mat& m, bool collide = false, float a0 = 0, float arc = kTau) {
    b.worldUv = m.scale > 0;
    for (int i = 0; i < n; ++i) {
        const float a = a0 + arc * i / n, d = a0 + arc * (i + 1) / n;
        const vec3 p0 = polar(c, a, r0), p1 = polar(c, d, r0), q0 = polar(c, a, r1), q1 = polar(c, d, r1);
        b.quad(p0, q0, q1, p1, m);
        if (collide) b.cquad(p0, q0, q1, p1);
    }
    b.worldUv = false;
}
void ringWall(Builder& b, const vec3& c, float r, float y0, float y1, int n, const Mat& m, bool out, float a0 = 0, float arc = kTau) {
    for (int i = 0; i < n; ++i) {
        const float a = a0 + arc * i / n, d = a0 + arc * (i + 1) / n;
        const vec3 p0 = polar(c, a, r, y0), p1 = polar(c, d, r, y0), q0 = polar(c, a, r, y1), q1 = polar(c, d, r, y1);
        if (out) b.quad(p0, p1, q1, q0, m); else b.quad(p1, p0, q0, q1, m);
    }
}
Style space() {
    Style s;
    s.ceiling = CEIL_SPACE;
    s.lamp = LAMP_NONE;
    s.ribs = 0;
    s.dirt = 0;
    return s;
}
const Mat kHull(M_METAL, vec3(0.44f, 0.48f, 0.58f), 0.55f, 2.2f), kDark(M_METAL, vec3(0.17f, 0.18f, 0.25f), 0.5f, 1.6f), kGold(M_GOLD, vec3(1.0f, 0.78f, 0.52f), 0.85f, 1.2f), kPlate(M_METAL, vec3(0.56f, 0.61f, 0.74f), 0.35f, 3.0f);

// a round deck: plates in rings, inlaid gold, grooves of light, a rim you cannot walk off by accident, claws of metal reaching up round it
void deck(Map& m, const vec3& c, float R, const vec3& glow, const std::vector<vec2>& gaps, int claws, float clawH) {   // gaps: (yaw, half angle) without a rail
    Builder& b = m.b;
    const int n = 64;
    auto open = [&](float a) { for (const vec2& g : gaps) if (std::fabs(std::remainder(a - g.x, kTau)) < g.y) return true; return false; };
    // the floor
    const float rings[6] = {0, R * 0.16f, R * 0.36f, R * 0.60f, R * 0.82f, R};
    const Mat tone[5] = {Mat(M_TILE, vec3(0.22f, 0.25f, 0.36f), 0.5f, 2.2f), Mat(M_METAL, vec3(0.50f, 0.54f, 0.66f), 0.5f, 2.6f), Mat(M_TILE, vec3(0.20f, 0.22f, 0.32f), 0.5f, 3.2f), Mat(M_METAL, vec3(0.40f, 0.44f, 0.56f), 0.5f, 2.6f), Mat(M_TREAD, vec3(0.34f, 0.36f, 0.44f), 0.5f, 1.4f)};
    for (int i = 0; i < 5; ++i) ringFlat(b, c, rings[i], rings[i + 1], n, tone[i], true);
    for (int i = 1; i < 5; ++i) {
        ringFlat(b, c + Y * 0.004f, rings[i] - 0.07f, rings[i] + 0.07f, n, Mat(M_GOLD, vec3(1.0f, 0.82f, 0.48f), 0.8f, 0.8f));
        ringFlat(b, c + Y * 0.005f, rings[i] + 0.12f, rings[i] + 0.16f, n, Glow(glow, 2.4f));
    }
    for (int i = 0; i < 16; ++i) {   // spokes: gold, and every other one a line of light
        const float a = kTau * i / 16;
        auto q = b.at(c, a);
        const float r0 = i % 2 ? rings[3] : rings[1], r1 = R - 0.5f;
        b.box({0, 0.003f, (r0 + r1) / 2}, {0.03f, 0.003f, (r1 - r0) / 2}, i % 2 ? Glow(glow, 1.8f) : kGold, 0);
        b.box({0, 0.012f, rings[4] + 0.55f}, {0.42f, 0.012f, 0.20f}, kDark, 0.006f);
        b.box({0, 0.026f, rings[4] + 0.55f}, {0.30f, 0.004f, 0.035f}, Glow(i % 4 ? glow : vec3(1.0f, 0.7f, 0.25f), 2.2f), 0);
    }
    // the edge: a lip, a glowing groove below it, and a rail
    for (int i = 0; i < n; ++i) {
        const float a = kTau * (i + 0.5f) / n, w = R * kTau / n / 2 + 0.02f;
        auto q = b.at(c, a);
        b.box({0, -0.22f, R + 0.10f}, {w, 0.25f, 0.24f}, kHull, 0.03f);
        b.box({0, -0.24f, R + 0.36f}, {w, 0.05f, 0.03f}, Glow(glow, 3.0f), 0);
        if (open(a)) continue;
        b.box({0, 0.30f, R - 0.02f}, {w, 0.26f, 0.05f}, kPlate, 0.02f);
        b.box({0, 0.60f, R - 0.02f}, {w, 0.035f, 0.075f}, kGold, 0.015f);
        b.cbox({0, 0.32f, R}, {w, 0.32f, 0.10f});
        if (i % 4 == 0) { b.box({0, 0.36f, R - 0.02f}, {0.09f, 0.36f, 0.10f}, kHull, 0.02f); b.box({0, 0.36f, R - 0.13f}, {0.035f, 0.24f, 0.012f}, Glow(glow, 2.6f), 0); }
    }
    // under it: three steps of hull, ribs, and a long spike with a burning heart
    ringWall(b, c, R + 0.1f, -1.2f, -0.45f, n, kHull, true);
    const float prof[6][2] = {{R + 0.1f, -1.2f}, {R * 0.80f, -2.6f}, {R * 0.78f, -3.3f}, {R * 0.42f, -5.6f}, {R * 0.20f, -7.0f}, {R * 0.10f, -9.5f}};
    for (int k = 0; k + 1 < 6; ++k) for (int i = 0; i < 40; ++i) {
        const float a = kTau * i / 40, d = kTau * (i + 1) / 40;
        const vec3 p0 = polar(c, a, prof[k][0], prof[k][1]), p1 = polar(c, d, prof[k][0], prof[k][1]), q0 = polar(c, a, prof[k + 1][0], prof[k + 1][1]), q1 = polar(c, d, prof[k + 1][0], prof[k + 1][1]);
        b.quad(q0, q1, p1, p0, k % 2 ? kDark : kHull);
    }
    b.torus(c - Y * 2.95f, Y, R * 0.80f, 0.12f, 56, 6, Glow(glow, 2.6f));
    b.torus(c - Y * 5.6f, Y, R * 0.43f, 0.10f, 40, 6, Glow({1.0f, 0.65f, 0.25f}, 2.6f));
    b.cyl(c - Y * 9.4f, c - Y * 12.5f, R * 0.09f, 0.02f, 10, Glow(glow, 2.2f));
    for (int i = 0; i < 12; ++i) { auto q = b.at(c, kTau * i / 12); b.box({0, -2.6f, R * 0.90f}, {0.16f, 0.9f, 0.5f}, kDark, 0.04f); b.box({0, -4.6f, R * 0.62f}, {0.12f, 1.0f, 0.35f}, kHull, 0.04f); }
    // the claws
    for (int i = 0; i < claws; ++i) {
        const float a = kTau * (i + 0.5f) / claws;
        if (open(a)) continue;
        std::vector<vec3> path;
        for (int k = 0; k <= 8; ++k) { const float u = k / 8.0f; path.push_back(polar(c, a, R + 0.5f + std::sin(u * 3.1f) * 2.2f - u * u * 1.4f, -1.6f + u * (clawH + 1.6f))); }
        for (int k = 0; k < 8; ++k) b.cyl(path[k], path[k + 1], 0.42f - k * 0.045f, 0.42f - (k + 1) * 0.045f, 8, k % 3 == 2 ? kGold : kHull, false);
        b.sphere(path[8], vec3(0.16f), Glow(glow, 4), 6, 8);
        for (int k = 2; k < 8; k += 2) b.torus(path[k], glm::normalize(path[k + 1] - path[k]), 0.44f - k * 0.045f, 0.035f, 16, 5, Glow(glow, 2.8f));
        m.lampAt(polar(c, a, R - 1.4f, 2.2f), glm::mix(glow, vec3(1), 0.45f), 1.1f, 11, 0.3f);
    }
}
void rocks(Map& m, const vec3& c, float r0, float r1, int n, const vec3& crystal, uint32_t seed) {   // what drifts about, too far to reach
    Rng g(seed);
    for (int i = 0; i < n; ++i) {
        const float a = g.range(0, kTau), r = g.range(r0, r1), y = g.range(-11, 9), s = g.range(0.5f, 3.2f), sq = g.range(0.6f, 0.9f);
        const vec3 p = polar(c, a, r, y);
        m.b.rock(p, {s, s * sq, s * 0.9f}, g.next(), Mat(M_ROCK, vec3(0.42f, 0.38f, 0.48f), 0, 1.6f, 0.06f), s > 1.6f ? 2 : 1);
        if (i % 3 == 0) for (int k = 0; k < 4; ++k) { const vec3 d = g.unit(); const float l = s * g.range(0.5f, 1.0f); m.b.cyl(p + d * s * 0.6f, p + d * (s * 0.7f + l), s * 0.13f, 0.0f, 5, Glow(crystal, 1.9f), false); }
    }
}
void obelisk(Builder& b, const vec3& p, float yaw, const vec3& glow, float h) {
    auto q = b.at(p, yaw);
    b.solid({0, 0.12f, 0}, {0.42f, 0.12f, 0.42f}, kHull, 0.03f);
    b.cyl({0, 0.24f, 0}, {0, h, 0}, 0.26f, 0.13f, 6, kDark);
    b.cbox({0, h / 2, 0}, {0.2f, h / 2, 0.2f});
    b.torus({0, 0.42f, 0}, Y, 0.30f, 0.03f, 20, 5, kGold);
    for (int i = 0; i < 3; ++i) b.torus({0, h * (0.35f + 0.22f * i), 0}, Y, 0.235f - 0.03f * i, 0.018f, 18, 4, Glow(glow, 3));
    b.gem({0, h + 0.25f, 0}, 0.13f, 0.4f, 6, Glow(glow, 3));
}
void crate(Builder& b, const vec3& p, float yaw, const vec3& s, const vec3& col, const vec3& glow) {
    auto q = b.at(p, yaw);
    b.solid({0, s.y, 0}, s, Mat(M_METAL, col, 0.35f, 1.2f), 0.04f);
    b.box({0, s.y, s.z + 0.005f}, {s.x * 0.7f, 0.025f, 0.008f}, Glow(glow, 2.4f), 0);
    b.box({0, s.y, -s.z - 0.005f}, {s.x * 0.7f, 0.025f, 0.008f}, Glow(glow, 2.4f), 0);
    for (int e = -1; e <= 1; e += 2) b.box({e * s.x * 0.86f, s.y, 0}, {s.x * 0.08f, s.y * 1.04f, s.z * 1.04f}, kDark, 0.01f);
}
void sunAndFill(Map& m, const vec3& c, const vec3& dir, const vec3& col, float power, const vec3& fill, float fillPower) {   // a sun is a lamp very far away
    m.lampAt(c + dir * 90.0f, col, power * 8100, 260, 5.0f);
    m.lampAt(c + vec3(-dir.x * 60, 55, -dir.z * 60), fill, fillPower * 6000, 260, 12.0f);
}
void portalFrame(Builder& b, const vec3& p, float yaw, float r, const vec3& glow) {   // a low step in front of the place where the ring burns
    auto q = b.at(p, yaw);
    ringFlat(b, {0, 0.013f, 0}, r * 0.98f, r * 1.12f, 40, kGold);
    ringFlat(b, {0, 0.013f, 0}, r * 1.16f, r * 1.19f, 40, Glow(glow, 2.4f));
    for (int e = -1; e <= 1; e += 2) {
        b.solid({e * (r + 0.55f), 0.22f, 0}, {0.30f, 0.22f, 0.30f}, kHull, 0.05f);
        b.cyl({e * (r + 0.55f), 0.44f, 0}, {e * (r + 0.72f), 1.25f, -0.15f}, 0.17f, 0.05f, 8, kGold);
        b.sphere({e * (r + 0.72f), 1.32f, -0.15f}, vec3(0.09f), Glow(glow, 4), 6, 8);
    }
}
}  // namespace

// ---------------------------------------------------------------------------------------------- the lobby in space
void buildNexus(Map& m) {
    m.name = "Nexus Station";
    m.lightFile = "nexus.olv";
    m.rng = Rng(9001);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.25f;
    m.room("NEXUS", 0, 0, 84, 68, 8, space(), true);
    m.shell();
    m.inRoom(0);
    Builder& b = m.b;
    const vec3 c(kDeckMid, 0, kDeckMid), blue(0.25f, 0.72f, 1.0f), gold(1.0f, 0.62f, 0.2f), violet(0.72f, 0.35f, 1.0f);
    deck(m, c, kDeck, blue, {{1.5707963f, 0.09f}}, 10, 5.5f);
    deck(m, kWardrobeAt, kWardrobe, violet, {{-1.5707963f, 0.17f}}, 8, 4.2f);
    // the bridge between them: glass over light
    const float x0 = kDeckMid + kDeck - 0.1f, x1 = kWardrobeAt.x - kWardrobe + 0.1f, mid = (x0 + x1) / 2, half = (x1 - x0) / 2;
    b.box({mid, -0.09f, c.z}, {half, 0.08f, 1.25f}, Mat(M_PLAIN, vec3(0.05f, 0.09f, 0.15f), 0.6f, 1), 0.01f, true);
    for (int i = 0; i < 9; ++i) b.box({x0 + (i + 0.5f) * (x1 - x0) / 9, -0.005f, c.z}, {0.03f, 0.008f, 1.2f}, Glow(blue, 1.8f), 0);
    for (int e = -1; e <= 1; e += 2) {
        b.box({mid, -0.02f, c.z + e * 1.28f}, {half, 0.10f, 0.07f}, kGold, 0.02f);
        b.box({mid, 0.62f, c.z + e * 1.28f}, {half, 0.03f, 0.05f}, Glow(blue, 2.2f), 0.01f);
        b.cbox({mid, 0.32f, c.z + e * 1.30f}, {half, 0.34f, 0.08f});
        for (int i = 0; i <= 6; ++i) b.box({x0 + i * (x1 - x0) / 6, 0.30f, c.z + e * 1.28f}, {0.04f, 0.32f, 0.04f}, kHull, 0.01f);
    }
    for (int i = 0; i < 3; ++i) { auto q = b.at({x0 + 2 + i * 2.5f, 0, c.z}); b.torus({0, 0.1f, 0}, X, 1.85f, 0.07f, 32, 6, kHull, 3.1415926f); b.torus({0.08f, 0.1f, 0}, X, 1.78f, 0.025f, 32, 4, Glow(violet, 2.6f), 3.1415926f); }
    m.lampAt({mid, 1.6f, c.z}, blue, 1.6f, 9, 0.4f);

    // where the portals burn: incursion ahead of you, the last stand to the left, the old games behind
    m.mark("incursion", {c.x, 0, 21.2f}, 0);
    m.mark("laststand", {21.6f, 0, 30.6f}, 1.31f);
    m.mark("archive", {24.6f, 0, 44.6f}, 2.42f);
    portalFrame(b, m.marker("incursion")->pos, 0, 2.9f, gold);
    portalFrame(b, m.marker("laststand")->pos, 1.31f, 2.3f, violet);
    portalFrame(b, m.marker("archive")->pos, 2.42f, 1.5f, {0.3f, 1.0f, 0.6f});
    m.lampAt({c.x, 1.9f, 23.0f}, gold, 9.0f, 16, 0.8f);
    m.lampAt({23.4f, 1.8f, 31.2f}, violet, 6.0f, 13, 0.7f);
    m.lampAt({25.4f, 1.3f, 43.8f}, {0.3f, 1.0f, 0.6f}, 2.6f, 9, 0.5f);

    // in the middle: a well of light with a model of everything that is at stake over it
    b.solid({c.x, 0.18f, c.z}, {0.0f, 0.0f, 0.0f}, kHull, 0);
    b.lathe({c.x, 0, c.z}, {{2.1f, 0.0f}, {2.1f, 0.16f}, {1.85f, 0.30f}, {1.55f, 0.34f}, {1.45f, 0.24f}, {0, 0.22f}}, 40, kHull);
    for (int i = 0; i < 12; ++i) { auto q = b.at(c, kTau * i / 12); b.cbox({0, 0.16f, 1.0f}, {0.55f, 0.16f, 1.05f}); }
    b.torus({c.x, 0.31f, c.z}, Y, 1.72f, 0.035f, 48, 6, Glow(blue, 3));
    b.torus({c.x, 0.17f, c.z}, Y, 2.12f, 0.03f, 48, 6, kGold);
    m.mark("holo", {c.x, 1.75f, c.z});
    m.lampAt({c.x, 1.5f, c.z}, {0.5f, 0.8f, 1.0f}, 3.0f, 11, 0.5f);

    for (int i = 0; i < 6; ++i) obelisk(b, polar(c, 0.62f + i * kTau / 6, 13.6f), i, i % 2 ? gold : blue, 2.5f);
    // things to climb: crates and a lookout
    crate(b, {43.5f, 0, 25.6f}, 0.4f, {0.7f, 0.5f, 0.7f}, {0.45f, 0.5f, 0.6f}, gold);
    crate(b, {44.9f, 0, 26.8f}, 0.9f, {0.8f, 0.85f, 0.6f}, {0.35f, 0.4f, 0.55f}, blue);
    crate(b, {43.9f, 1.0f, 25.8f}, 0.1f, {0.4f, 0.35f, 0.4f}, {0.5f, 0.4f, 0.3f}, gold);
    crate(b, {42.6f, 0, 44.6f}, 2.3f, {0.9f, 0.45f, 0.6f}, {0.4f, 0.45f, 0.55f}, blue);
    crate(b, {44.0f, 0, 43.4f}, 2.1f, {0.6f, 0.75f, 0.6f}, {0.5f, 0.42f, 0.35f}, gold);
    for (int i = 0; i < 4; ++i) {   // benches round the well
        auto q = b.at(polar(c, 0.785f + i * 1.5707963f, 5.2f), 0.785f + i * 1.5707963f);
        b.solid({0, 0.24f, 0}, {1.0f, 0.07f, 0.28f}, kPlate, 0.03f);
        for (int e = -1; e <= 1; e += 2) b.box({e * 0.75f, 0.09f, 0}, {0.09f, 0.10f, 0.22f}, kGold, 0.02f);
        b.box({0, 0.165f, 0}, {0.95f, 0.012f, 0.24f}, Glow(blue, 2.2f), 0);
    }
    // the board with the news
    m.mark("news", {41.6f, 1.45f, 24.0f}, -0.62f);
    for (int e = -1; e <= 1; e += 2) { auto q = b.at({41.6f, 0, 24.0f}, -0.62f); b.box({e * 0.95f, 0.5f, -0.08f}, {0.07f, 0.5f, 0.07f}, kHull, 0.02f); }

    // ---- the cosmetics deck
    const vec3 w = kWardrobeAt;
    for (int i = 0; i < kPaints; ++i) {   // six robots in six colours, facing the middle
        const float a = 0.55f + i * (kTau - 2.2f) / (kPaints - 1) - 1.5707963f + 0.55f;
        const vec3 p = polar(w, a, 6.7f);
        b.lathe(p, {{0.85f, 0}, {0.85f, 0.12f}, {0.70f, 0.22f}, {0, 0.22f}}, 28, kHull);
        b.torus(p + Y * 0.18f, Y, 0.80f, 0.025f, 32, 5, Glow(violet, 3));
        b.cbox(p + Y * 0.11f, {0.6f, 0.11f, 0.6f});
        m.mark("paint", p + Y * 0.22f, a + 3.1415926f);
        m.spotAt(p + vec3(0, 3.6f, 0) - (p - w) * 0.18f, glm::normalize(-Y + (p - w) * 0.05f), 0.80f, {1.0f, 0.95f, 0.88f}, 11, 8);
    }
    b.lathe(w, {{1.35f, 0}, {1.35f, 0.14f}, {1.15f, 0.26f}, {0, 0.26f}}, 36, kGold);   // you, in the middle
    b.torus(w + Y * 0.2f, Y, 1.30f, 0.03f, 40, 5, Glow(blue, 3));
    b.cbox(w + Y * 0.13f, {0.95f, 0.13f, 0.95f});
    m.mark("you", w + Y * 0.26f, -1.5707963f);
    m.spotAt(w + vec3(-1.6f, 4.0f, 0), glm::normalize(vec3(0.35f, -1, 0)), 0.75f, vec3(1), 13, 9);
    m.mark("shopA", {w.x - 2.6f, 1.25f, w.z - 5.2f}, 0.35f);
    m.mark("shopB", {w.x - 2.6f, 1.25f, w.z + 5.2f}, 3.1415926f - 0.35f);
    for (const char* k : {"shopA", "shopB"}) { const Marker& s = *m.marker(k); auto q = b.at({s.pos.x, 0, s.pos.z}, s.yaw); b.solid({0, 0.16f, -0.12f}, {0.8f, 0.16f, 0.16f}, kHull, 0.03f); b.box({0, 0.45f, -0.12f}, {0.10f, 0.2f, 0.07f}, kGold, 0.02f); }
    m.mark("sign", {w.x - kWardrobe + 0.6f, 3.3f, w.z}, -1.5707963f);

    rocks(m, c + vec3(12, 0, 0), 38, 62, 34, {0.3f, 0.7f, 1.0f}, 51);
    m.mark("spawn", {c.x, 0, 40.5f}, 3.1415926f);
    sunAndFill(m, c, glm::normalize(vec3(0.442f, 0.589f, 0.638f)), {1.0f, 0.93f, 0.82f}, 0.24f, {0.35f, 0.45f, 0.85f}, 0.13f);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- the same platform, where an incursion is chosen
void buildStage(Map& m) {
    m.name = "Incursion Deck";
    m.lightFile = "stage.olv";
    m.rng = Rng(9002);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.25f;
    m.room("INCURSION DECK", 0, 0, 68, 68, 8, space(), true);
    m.shell();
    m.inRoom(0);
    Builder& b = m.b;
    const vec3 c(kDeckMid, 0, kDeckMid), amber(1.0f, 0.55f, 0.16f), red(1.0f, 0.22f, 0.12f);
    deck(m, c, kDeck, amber, {}, 10, 5.5f);
    // the great screen, held by two arms
    const vec3 s(c.x, 6.0f, 20.3f);
    m.mark("screen", s, 0);
    b.box(s - Z * 0.22f, {4.7f, 2.05f, 0.18f}, kHull, 0.06f);
    b.box(s - Z * 0.03f, {4.5f, 1.86f, 0.02f}, Glow({0.02f, 0.025f, 0.045f}, 1.6f), 0);
    for (int e = -1; e <= 1; e += 2) {
        b.box(s + vec3(0, e * 1.95f, 0.0f), {4.6f, 0.035f, 0.05f}, Glow(amber, 3), 0);
        b.box(s + vec3(e * 4.6f, 0, 0.0f), {0.035f, 1.95f, 0.05f}, Glow(amber, 3), 0);
        b.solid({s.x + e * 3.9f, 2.15f, s.z - 0.5f}, {0.24f, 2.15f, 0.24f}, kGold, 0.05f);
        b.solid({s.x + e * 3.9f, 0.12f, s.z - 0.4f}, {0.6f, 0.12f, 0.6f}, kHull, 0.04f);
    }
    b.cbox(s - Z * 0.2f, {4.7f, 2.05f, 0.2f});
    m.lampAt(s + vec3(0, -0.4f, 2.2f), amber, 5.0f, 14, 1.2f);
    // three pads to vote on
    for (int i = 0; i < kVotes; ++i) {
        const vec3 p(c.x + (i - 1) * 4.6f, 0, 27.2f + (i == 1 ? 0.0f : 0.9f));
        b.lathe(p, {{1.55f, 0}, {1.55f, 0.06f}, {1.40f, 0.12f}, {0, 0.12f}}, 36, kHull);
        for (int k = 0; k < 6; ++k) { auto q = b.at(p, k * 1.0472f); b.cbox({0, 0.06f, 0.6f}, {0.72f, 0.06f, 0.75f}); }
        b.torus(p + Y * 0.11f, Y, 1.46f, 0.03f, 44, 5, kGold);
        m.mark("vote", p + Y * 0.12f, 0);
        m.lampAt(p + Y * 1.9f, i == 0 ? vec3(0.4f, 0.75f, 1.0f) : i == 1 ? vec3(1.0f, 0.5f, 0.3f) : vec3(0.7f, 0.35f, 1.0f), 1.8f, 7, 0.4f);
    }
    // the ring in the middle where the way opens when the count is over
    ringFlat(b, c + Y * 0.006f, 2.95f, 3.10f, 56, Glow(amber, 2.4f));
    ringFlat(b, c + Y * 0.006f, 3.25f, 3.45f, 56, kGold);
    for (int i = 0; i < 24; ++i) { auto q = b.at(c, kTau * i / 24); b.box({0, 0.008f, 3.75f}, {0.06f, 0.004f, 0.14f}, Glow(i % 6 ? amber : red, 2.2f), 0); }
    m.mark("back", {c.x, 0, 47.0f}, 3.1415926f);
    portalFrame(b, m.marker("back")->pos, 3.1415926f, 1.7f, {0.3f, 0.7f, 1.0f});
    m.lampAt({c.x, 1.5f, 45.6f}, {0.3f, 0.7f, 1.0f}, 3.4f, 10, 0.5f);
    for (int i = 0; i < 6; ++i) obelisk(b, polar(c, 0.52f + i * kTau / 6, 13.8f), i, i % 2 ? red : amber, 2.7f);
    for (int e = -1; e <= 1; e += 2) {   // seats for the ones who wait
        for (int i = 0; i < 3; ++i) { auto q = b.at(polar(c, 1.5707963f * e + (i - 1) * 0.42f, 9.0f), 1.5707963f * e + (i - 1) * 0.42f); b.solid({0, 0.24f, 0}, {1.2f, 0.07f, 0.30f}, kPlate, 0.03f); b.box({0, 0.165f, 0}, {1.15f, 0.012f, 0.26f}, Glow(amber, 2.2f), 0); for (int k = -1; k <= 1; k += 2) b.box({k * 0.9f, 0.09f, 0}, {0.09f, 0.10f, 0.22f}, kGold, 0.02f); }
        crate(b, {c.x + e * 12.0f, 0, 41.5f}, e * 0.6f, {0.8f, 0.55f, 0.6f}, {0.42f, 0.40f, 0.45f}, amber);
        crate(b, {c.x + e * 11.0f, 0, 43.0f}, e * 0.9f, {0.6f, 0.95f, 0.6f}, {0.35f, 0.33f, 0.40f}, red);
    }
    rocks(m, c, 34, 60, 30, {1.0f, 0.4f, 0.15f}, 77);
    m.mark("spawn", {c.x, 0, 41.5f}, 3.1415926f);
    sunAndFill(m, c, glm::normalize(vec3(0.442f, 0.589f, 0.638f)), {1.0f, 0.88f, 0.76f}, 0.22f, {0.65f, 0.35f, 0.42f}, 0.11f);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- a base on one of the worlds
namespace {
struct Skin { Mat ground, plate, wall; vec3 tint, glow, sun, fill, lava; };
Skin skinFor(int look) {
    switch (look) {
    case cosmos::LOOK_LAVA: return {Mat(M_ROCK, vec3(0.34f, 0.22f, 0.20f), 0, 3), Mat(M_CONCRETE, vec3(0.44f, 0.38f, 0.38f), 0, 3), Mat(M_PANEL, vec3(0.42f, 0.32f, 0.32f), 0.3f, 2.4f), {0.5f, 0.32f, 0.28f}, {1.0f, 0.45f, 0.10f}, {1.0f, 0.72f, 0.52f}, {0.85f, 0.30f, 0.15f}, {1.0f, 0.36f, 0.04f}};
    case cosmos::LOOK_ICE: return {Mat(M_ROCK, vec3(0.80f, 0.90f, 1.0f), 0.1f, 3), Mat(M_CONCRETE, vec3(0.66f, 0.74f, 0.82f), 0, 3), Mat(M_PANEL, vec3(0.70f, 0.80f, 0.92f), 0.3f, 2.4f), {0.75f, 0.88f, 1.0f}, {0.35f, 0.85f, 1.0f}, {0.86f, 0.94f, 1.0f}, {0.35f, 0.55f, 0.90f}, {0.4f, 0.85f, 1.0f}};
    case cosmos::LOOK_DARK: return {Mat(M_ROCK, vec3(0.30f, 0.22f, 0.40f), 0, 3), Mat(M_CONCRETE, vec3(0.36f, 0.33f, 0.46f), 0, 3), Mat(M_PANEL, vec3(0.32f, 0.27f, 0.44f), 0.3f, 2.4f), {0.35f, 0.25f, 0.5f}, {0.78f, 0.25f, 1.0f}, {0.72f, 0.60f, 1.0f}, {0.45f, 0.18f, 0.70f}, {0.8f, 0.15f, 1.0f}};
    default: return {Mat(M_SOIL, vec3(0.42f, 0.62f, 0.34f), 0, 3), Mat(M_CONCRETE, vec3(0.62f, 0.63f, 0.66f), 0, 3), Mat(M_PANEL, vec3(0.62f, 0.68f, 0.78f), 0.3f, 2.4f), {0.6f, 0.72f, 0.85f}, {0.25f, 0.72f, 1.0f}, {1.0f, 0.92f, 0.80f}, {0.38f, 0.50f, 0.85f}, {0.1f, 0.5f, 0.9f}};
    }
}
void house(Map& m, const vec3& p, float yaw, const vec3& half, const Skin& k, Rng& g, bool collide) {   // a tower with lit windows; stands on p
    Builder& b = m.b;
    auto q = b.at(p, yaw);
    b.box({0, half.y, 0}, half, k.wall.dim(g.range(0.75f, 1.1f)), 0.05f, collide);
    b.box({0, half.y * 2 + 0.12f, 0}, {half.x * 0.86f, 0.12f, half.z * 0.86f}, kDark, 0.03f);
    const int kind = g.i(3);
    if (kind == 0) { b.cyl({0, half.y * 2, 0}, {0, half.y * 2 + half.y * 0.7f, 0}, 0.07f, 0.02f, 5, kDark, false); b.sphere({0, half.y * 2.7f, 0}, vec3(0.10f), Glow({1.0f, 0.2f, 0.15f}, 4), 4, 6); }
    else if (kind == 1) b.box({half.x * 0.2f, half.y * 2 + 0.5f, 0}, {half.x * 0.45f, 0.5f, half.z * 0.5f}, k.wall.dim(0.7f), 0.03f);
    else b.torus({0, half.y * 2 + 0.3f, 0}, Y, half.x * 0.6f, 0.05f, 16, 4, Glow(k.glow, 2.4f));
    const int rows = std::max(1, (int)(half.y * 2 / 0.95f));
    for (int side = 0; side < 4; ++side) {
        auto s = b.at({0, 0, 0}, side * 1.5707963f);
        const float w = side % 2 ? half.z : half.x, d = side % 2 ? half.x : half.z;
        for (int r = 0; r < rows; ++r) {
            const float share = g.f(), off = g.range(-0.5f, 0.5f), bright = g.range(1.6f, 2.6f);
            if (share < 0.35f) continue;
            const float len = w * (0.25f + 0.55f * share);
            b.box({off * (w - len) * 0.9f, 0.7f + r * 0.95f, d + 0.006f}, {len, 0.13f, 0.012f}, Glow(share > 0.8f ? k.glow : vec3(1.0f, 0.80f, 0.48f), bright), 0);
        }
    }
}
}  // namespace

void buildWorld(Map& m, int look) {
    static const char* names[kLooks] = {"Terra Base", "Cinder Base", "Glacia Base", "Umbra Base"};
    static const char* files[kLooks] = {"world0.olv", "world1.olv", "world2.olv", "world3.olv"};
    m.name = names[look];
    m.lightFile = files[look];
    m.rng = Rng(7100 + look);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.2f;
    m.room("BASE", 0, 0, 2 * kBaseMid, 2 * kBaseMid, 9, space(), true);
    m.shell();
    m.inRoom(0);
    Builder& b = m.b;
    Rng& g = m.rng;
    const Skin k = skinFor(look);
    const vec3 c(kBaseMid, 0, kBaseMid);
    // ---- the ground: a paved heart, the soil of the world round it, and the curve of the planet beyond
    ringFlat(b, c, 0, 9, 40, k.plate, true);
    ringFlat(b, c, 9, 17, 48, k.ground, true);
    ringFlat(b, c, 17, 19.2f, 48, k.plate, true);
    ringFlat(b, c, 19.2f, kBase + 0.6f, 56, k.ground, true);
    ringFlat(b, c + Y * 0.005f, 8.8f, 9.0f, 56, kGold);
    ringFlat(b, c + Y * 0.005f, 17.0f, 17.1f, 64, Glow(k.glow, 2.0f));
    ringFlat(b, c + Y * 0.005f, 19.1f, 19.2f, 64, Glow(k.glow, 2.0f));
    for (int i = 0; i < 6; ++i) { auto q = b.at(c, i * kTau / 6); b.worldUv = true; b.quad({-1.2f, 0.004f, 17.2f}, {1.2f, 0.004f, 17.2f}, {1.2f, 0.004f, 8.8f}, {-1.2f, 0.004f, 8.8f}, k.plate.dim(0.92f)); b.worldUv = false; }
    ringFlat(b, c + Y * 0.006f, 2.3f, 2.5f, 48, kGold);
    ringFlat(b, c + Y * 0.006f, 2.62f, 2.68f, 48, Glow(k.glow, 2.2f));
    for (int i = 0; i < 8; ++i) {   // a compass of light in the paving, pointing at the silos
        auto q = b.at(c, i * 0.7853982f);
        b.box({0, 0.005f, 4.9f}, {i % 2 ? 0.05f : 0.10f, 0.004f, i % 2 ? 0.9f : 1.7f}, i % 2 ? kGold : Glow(k.glow, 1.8f), 0);
        b.box({0, 0.004f, 7.6f}, {1.3f, 0.004f, 0.05f}, kDark, 0);
        b.quad({-0.55f, 0.007f, 1.4f}, {0.55f, 0.007f, 1.4f}, {0, 0.007f, 0.1f}, {0, 0.007f, 0.1f}, i % 2 ? kDark : kGold);
    }
    for (int i = 0; i < 6; ++i) {   // banners of your side along the ring road
        auto q = b.at(polar(c, (i + 0.5f) * kTau / 6, 19.9f), (i + 0.5f) * kTau / 6 + 3.1415926f);
        b.cyl({0, 0, 0}, {0, 3.7f, 0}, 0.07f, 0.045f, 8, kGold);
        b.cbox({0, 1.8f, 0}, {0.07f, 1.8f, 0.07f});
        b.box({0, 3.55f, 0}, {0.62f, 0.035f, 0.035f}, kGold, 0.01f);
        for (int f = 0; f < 2; ++f) { const float z = f ? -0.03f : 0.03f; const vec3 p0(-0.55f, 3.5f, z), p1(0.55f, 3.5f, z), p2(0.55f, 2.1f, z), p3(-0.55f, 2.1f, z), tip(0, 1.75f, z); const Mat cloth(M_FABRIC, vec3(0.10f, 0.34f, 0.80f), 0, 0.5f, 0.08f); if (f) { b.quad(p0, p1, p2, p3, cloth); b.quad(p3, p2, tip, tip, cloth); } else { b.quad(p3, p2, p1, p0, cloth); b.quad(tip, tip, p2, p3, cloth); } }
        b.torus({0, 2.85f, 0.04f}, Z, 0.26f, 0.025f, 24, 5, Glow(k.glow, 2));
        b.gem({0, 2.85f, 0.045f}, 0.11f, 0.26f, 4, Glow({1.0f, 0.85f, 0.5f}, 2));
    }
    constexpr int rings = 7, segs = 56;
    const float sunny = look == cosmos::LOOK_DARK ? 0.30f : look == cosmos::LOOK_LAVA ? 0.40f : 0.62f;   // out there the baked light has ended: it brings its own daylight
    vec3 hill[rings + 1][segs];
    for (int r = 0; r <= rings; ++r) for (int i = 0; i < segs; ++i) {
        const float d = r == 0 ? kBase + 0.5f : kBase + 1.5f + std::pow((float)r / rings, 1.5f) * 52.0f, rough = r == 0 ? 0.0f : g.range(-0.5f, 1.0f) * std::min(1.0f, r * 0.4f) * (1.4f + r * 0.35f);
        hill[r][i] = polar(c, kTau * i / segs, d, r == 0 ? 0.0f : -(kPlanetR - std::sqrt(kPlanetR * kPlanetR - d * d)) - 0.3f + rough);
    }
    for (int r = 0; r < rings; ++r) for (int i = 0; i < segs; ++i) {
        const int j = (i + 1) % segs;
        const vec3 p[3] = {hill[r][i], hill[r + 1][i], hill[r + 1][j]}, q[3] = {hill[r][i], hill[r + 1][j], hill[r][j]};
        for (const vec3* t : {p, q}) { const vec3 n = glm::normalize(glm::cross(t[1] - t[0], t[2] - t[0])); const vec3 ns[3] = {n, n, n}; const vec2 uv[3] = {{t[0].x / 3, t[0].z / 3}, {t[1].x / 3, t[1].z / 3}, {t[2].x / 3, t[2].z / 3}}; Mat far = k.ground.dim(0.85f); far.glow = sunny * std::max(0.42f, glm::dot(n, glm::normalize(vec3(0.442f, 0.589f, 0.638f)))); b.tri(t, ns, uv, far); }
    }
    // a parapet you can climb on but not fall over
    for (int i = 0; i < 56; ++i) {
        const float a = kTau * (i + 0.5f) / 56, w = kBase * kTau / 56 / 2 + 0.03f;
        auto q = b.at(c, a);
        b.box({0, 0.42f, kBase + 0.2f}, {w, 0.42f, 0.30f}, k.wall.dim(0.8f), 0.05f);
        b.box({0, 0.60f, kBase - 0.11f}, {w, 0.03f, 0.02f}, Glow(k.glow, 2.4f), 0);
        b.cbox({0, 0.42f, kBase + 0.2f}, {w, 0.42f, 0.30f});
        b.cbox({0, 5.0f, kBase + 1.2f}, {w, 5.0f, 0.4f});   // and this one is only felt
        if (i % 7 == 0) { b.box({0, 0.95f, kBase + 0.2f}, {0.30f, 0.95f, 0.36f}, kHull, 0.05f); b.box({0, 1.6f, kBase - 0.17f}, {0.14f, 0.18f, 0.02f}, Glow({1.0f, 0.75f, 0.35f}, 3), 0); m.lampAt(polar(c, a, kBase - 1.2f, 2.2f), {1.0f, 0.80f, 0.55f}, 2.0f, 9, 0.3f); }
    }
    // ---- three silos in the north, towards the other world
    for (int i = 0; i < kSilos; ++i) {
        const float a = 3.1415926f + (i - 1) * 0.62f;
        const vec3 p = polar(c, a, 22.4f);
        m.mark("silo", p, a + 3.1415926f);
        b.lathe(p, {{3.1f, 0}, {3.1f, 0.35f}, {2.7f, 0.75f}, {1.75f, 0.80f}, {1.55f, 0.75f}, {1.55f, 0.02f}}, 32, k.plate.dim(0.85f));
        for (int s = 0; s < 14; ++s) { auto q = b.at(p, kTau * s / 14); b.cbox({0, 0.38f, 2.35f}, {0.62f, 0.38f, 0.75f}); if (s % 2) b.box({0, 0.70f, 2.72f}, {0.42f, 0.10f, 0.10f}, Mat(M_HAZARD, vec3(1), 0, 0.6f), 0.01f); }
        b.torus(p + Y * 0.82f, Y, 1.68f, 0.07f, 40, 6, Glow(k.glow, 3));
        ringFlat(b, p + Y * 0.02f, 0, 1.56f, 24, Mat(M_GRATE, vec3(0.4f), 0.5f, 1));
        b.cbox(p + Y * 0.05f, {1.5f, 0.06f, 1.5f});
        auto q = b.at(p, a + 3.1415926f);   // its gantry leans over it from behind
        for (int e = -1; e <= 1; e += 2) { b.solid({e * 0.75f, 3.1f, -3.0f}, {0.14f, 3.1f, 0.14f}, kDark, 0.03f); for (int s = 0; s < 6; ++s) b.box({0, 0.6f + s * 1.0f, -3.0f}, {0.75f, 0.05f, 0.05f}, kHull, 0.01f); }
        for (int s = 0; s < 2; ++s) { b.box({0, 3.0f + s * 2.4f, -1.9f}, {0.20f, 0.12f, 1.1f}, Mat(M_PLAIN, vec3(0.95f, 0.62f, 0.10f), 0.2f, 1), 0.03f); b.torus({0, 3.0f + s * 2.4f, -0.0f}, Y, 0.85f, 0.09f, 24, 6, kHull); }
        b.sphere({0, 6.4f, -3.0f}, vec3(0.15f), Glow({1.0f, 0.2f, 0.12f}, 4), 5, 8);
        b.box({0, 0.55f, 3.75f}, {0.50f, 0.55f, 0.16f}, kHull, 0.04f, true);   // the desk its panel hangs on
        m.mark("silopanel", vec3(b.xf * glm::vec4(0, 1.32f, 3.85f, 1)), a + 3.1415926f);
        b.text(std::string("SILO ") + (char)('A' + i), {0, 0.55f, 3.92f}, X, Y, 0.22f, k.glow, 1.8f);
        m.lampAt(vec3(b.xf * glm::vec4(0, 2.3f, 4.2f, 1)), glm::mix(k.glow, vec3(1), 0.5f), 2.2f, 9, 0.3f);
    }
    // ---- the shop: a pavilion with an armour of light in it
    {
        const vec3 p = c + vec3(-13.0f, 0, 3.0f);
        const float yaw = 1.5707963f;
        auto q = b.at(p, yaw);
        b.lathe({0, 0, -0.4f}, {{2.6f, 0}, {2.6f, 0.14f}, {2.4f, 0.20f}, {0, 0.20f}}, 32, kPlate);
        b.cbox({0, 0.10f, -0.4f}, {2.3f, 0.10f, 2.1f});
        for (int e = -1; e <= 1; e += 2) { b.solid({e * 2.0f, 1.6f, -1.8f}, {0.18f, 1.6f, 0.18f}, kGold, 0.04f); b.solid({e * 2.0f, 1.6f, 0.7f}, {0.14f, 1.6f, 0.14f}, kHull, 0.04f); }
        b.box({0, 3.3f, -0.55f}, {2.5f, 0.12f, 1.7f}, kHull, 0.05f);
        b.box({0, 3.45f, 1.18f}, {2.3f, 0.34f, 0.06f}, Mat(M_PLAIN, vec3(0.03f, 0.03f, 0.05f)), 0.02f);
        b.text("HERO SHOP", {0, 3.45f, 1.25f}, X, Y, 0.38f, {1.0f, 0.78f, 0.30f}, 2.6f);
        b.lathe({1.35f, 0.2f, -0.9f}, {{0.65f, 0}, {0.65f, 0.12f}, {0.5f, 0.2f}, {0, 0.2f}}, 24, kGold);
        m.mark("herostand", vec3(b.xf * glm::vec4(1.35f, 0.4f, -0.9f, 1)), yaw);
        m.mark("shop", vec3(b.xf * glm::vec4(-0.75f, 1.32f, -1.35f, 1)), yaw);
        b.box({-0.75f, 0.45f, -1.5f}, {0.9f, 0.3f, 0.12f}, kDark, 0.03f);
        m.lampAt(vec3(b.xf * glm::vec4(0, 2.6f, 0.2f, 1)), {1.0f, 0.86f, 0.62f}, 4.0f, 8, 0.4f);
    }
    // ---- the generator: what the shop's upgrades go into
    {
        const vec3 p = c + vec3(13.0f, 0, 3.0f);
        b.lathe(p, {{2.2f, 0}, {2.2f, 0.3f}, {1.7f, 0.5f}, {1.5f, 0.5f}, {1.5f, 0}}, 32, kHull);
        for (int i = 0; i < 10; ++i) { auto q = b.at(p, kTau * i / 10); b.cbox({0, 0.25f, 1.6f}, {0.58f, 0.25f, 0.6f}); }
        for (int i = 0; i < 4; ++i) { auto q = b.at(p, 0.785f + i * 1.5707963f); b.solid({0, 1.7f, 1.75f}, {0.16f, 1.7f, 0.22f}, kGold, 0.04f); b.box({0, 3.3f, 1.1f}, {0.12f, 0.12f, 0.75f}, kHull, 0.03f); }
        b.torus(p + Y * 3.3f, Y, 0.75f, 0.10f, 28, 6, kHull);
        m.mark("core", p + Y * 1.8f);
        m.lampAt(p + Y * 1.9f, k.glow, 5.0f, 12, 0.5f);
    }
    // ---- two guns against what comes down
    for (int e = -1; e <= 1; e += 2) {
        const vec3 p = c + vec3(e * 9.0f, 0, -9.8f);
        b.lathe(p, {{1.6f, 0}, {1.6f, 0.25f}, {1.3f, 0.4f}, {0, 0.4f}}, 28, kPlate);
        for (int i = 0; i < 4; ++i) { auto q = b.at(p, i * 0.785f); b.cbox({0, 0.2f, 0}, {0.6f, 0.2f, 1.4f}); }
        b.torus(p + Y * 0.38f, Y, 1.42f, 0.03f, 32, 5, Glow({1.0f, 0.35f, 0.2f}, 2.6f));
        b.cyl(p + Y * 0.4f, p + Y * 1.0f, 0.28f, 0.18f, 12, kDark);
        b.cbox(p + Y * 0.7f, {0.2f, 0.3f, 0.2f});
        m.mark("turret", p + Y * 1.15f, 3.1415926f);
    }
    // ---- the command dome in the south, behind where you arrive
    {
        const vec3 p = c + vec3(0, 0, 21.5f);
        b.lathe(p, {{4.2f, 0}, {4.2f, 0.9f}, {4.0f, 1.0f}, {3.7f, 2.0f}, {2.9f, 3.1f}, {1.6f, 3.9f}, {0, 4.2f}}, 32, k.wall);
        b.cbox(p + Y * 1.2f, {3.0f, 1.2f, 3.0f});
        for (int i = 0; i < 8; ++i) { auto q = b.at(p, kTau * i / 8 + 0.39f); b.cbox({0, 0.8f, 3.2f}, {1.5f, 0.8f, 0.8f}); b.box({0, 0.55f, 4.16f}, {0.7f, 0.22f, 0.08f}, Glow({1.0f, 0.82f, 0.5f}, 2.2f), 0.01f); b.box({0, 1.0f, 4.12f}, {1.4f, 0.07f, 0.12f}, kGold, 0.02f); }
        b.cyl(p + Y * 4.1f, p + Y * 7.0f, 0.12f, 0.04f, 8, kDark);
        b.torus(p + Y * 5.6f, Y, 0.7f, 0.05f, 24, 5, Glow(k.glow, 3));
        b.sphere(p + Y * 7.1f, vec3(0.16f), Glow({1.0f, 0.2f, 0.12f}, 4), 5, 8);
    }
    // ---- the world itself: what grows here
    auto free = [&](const vec3& p, float r) { for (const Marker& mk : m.markers) if (mk.name != "spot" && xzDist(mk.pos, p) < r + (mk.name == "silo" ? 3.6f : mk.name == "core" ? 2.6f : 1.9f)) return false; return xzDist(p, c) > 9.6f + r && (xzDist(p, c + vec3(0, 0, 21.5f)) > 5.0f + r) && !(xzDist(p, c) > 16.0f - r && xzDist(p, c) < 20.0f + r) && std::fabs(p.x - c.x) > 1.6f + r; };
    for (int i = 0, made = 0; i < 400 && made < 30; ++i) {
        const float a = g.range(0, kTau), d = g.range(10, kBase - 1.2f), size = g.range(0.6f, 1.2f), turn = g.range(0, kTau);
        const vec3 p = polar(c, a, d);
        if (!free(p, 0.9f)) continue;
        ++made;
        m.mark("spot", p);
        auto q = b.at(p, turn);
        if (look == cosmos::LOOK_EARTH) {
            if (made % 3) {
                b.cyl({0, 0, 0}, {0, 1.1f * size, 0}, 0.12f * size, 0.08f * size, 7, Mat(M_WOOD, vec3(0.55f, 0.40f, 0.26f), 0, 0.5f));
                b.cbox({0, 0.9f * size, 0}, {0.11f, 0.9f * size, 0.11f});
                for (int s = 0; s < 4; ++s) b.rock({g.range(-0.35f, 0.35f) * size, (1.3f + s * 0.36f) * size, 0.2f * size * (s % 2 ? 1 : -1)}, vec3(0.72f - s * 0.12f) * size, g.next(), Mat(M_SOIL, vec3(0.24f, 0.55f + 0.05f * s, 0.18f), 0, 0.8f), 1);
            } else b.rock({0, 0.22f * size, 0}, {0.8f * size, 0.5f * size, 0.6f * size}, g.next(), Mat(M_ROCK, vec3(0.6f), 0, 1), 1), b.cbox({0, 0.2f * size, 0}, {0.55f * size, 0.3f * size, 0.42f * size});
        } else if (look == cosmos::LOOK_LAVA) {
            if (made % 3) { b.rock({0, 0.35f * size, 0}, {0.6f * size, 1.1f * size, 0.6f * size}, g.next(), Mat(M_ROCK, vec3(0.26f, 0.18f, 0.17f), 0, 1), 1); b.cbox({0, 0.5f * size, 0}, {0.4f * size, 0.6f * size, 0.4f * size}); b.torus({0, 0.03f, 0}, Y, 0.75f * size, 0.05f, 14, 4, Glow(k.lava, 2.4f)); }
            else { ringFlat(b, {0, 0.012f, 0}, 0, 1.1f * size, 14, Glow({1.0f, 0.42f, 0.05f}, 2.0f)); for (int s = 0; s < 9; ++s) b.rock({std::sin(s * 0.7f) * 1.15f * size, 0.05f, std::cos(s * 0.7f) * 1.15f * size}, vec3(0.28f, 0.18f, 0.24f) * size, g.next(), Mat(M_ROCK, vec3(0.2f, 0.14f, 0.13f)), 1); m.lampAt(p + Y * 0.8f, k.lava, 1.6f, 6, 0.4f); }
        } else {
            const bool dark = look == cosmos::LOOK_DARK;
            for (int s = 0; s < 5; ++s) { const float ha = g.range(0, kTau), l = g.range(0.6f, 1.9f) * size * (s ? 0.7f : 1.0f), t0 = g.range(0.1f, 0.45f); b.cyl(vec3(std::sin(ha), -0.05f, std::cos(ha)) * 0.25f * size, {std::sin(ha) * (0.25f + l * t0) * size, l, std::cos(ha) * (0.25f + l * t0) * size}, 0.20f * size, 0.0f, 6, s % 2 && dark ? Glow(k.glow, 2.0f) : Mat(dark ? M_ROCK : M_PLAIN, dark ? vec3(0.22f, 0.14f, 0.32f) : vec3(0.60f, 0.85f, 1.0f), 0.3f, 1, dark ? 0.0f : 0.35f), false); }
            b.cbox({0, 0.45f * size, 0}, {0.3f * size, 0.45f * size, 0.3f * size});
        }
    }
    for (int e = -1; e <= 1; e += 2) {   // crates to climb, by the middle
        crate(b, c + vec3(e * 6.4f, 0, 5.2f), e * 0.5f, {0.8f, 0.5f, 0.6f}, k.tint * 0.8f, k.glow);
        crate(b, c + vec3(e * 6.0f, 1.0f, 5.3f), e * 0.2f, {0.45f, 0.35f, 0.45f}, k.tint * 0.6f, {1.0f, 0.7f, 0.25f});
        crate(b, c + vec3(e * 5.4f, 0, -6.2f), e * 0.8f, {0.6f, 0.8f, 0.6f}, k.tint * 0.7f, k.glow);
    }
    // ---- the town beyond the wall, higher behind you than in front
    for (int i = 0; i < 64; ++i) {
        const float a = kTau * i / 64 + g.range(-0.04f, 0.04f), south = 0.5f + 0.5f * std::cos(a), d = kBase + g.range(4.5f, 24);
        const float hx = g.range(1.0f, 2.4f), hy = g.range(1.4f, 3.4f), hs = g.range(1.0f, 7.0f), hz = g.range(1.0f, 2.4f);   // one at a time: compilers differ in the order of arguments
        const vec3 h(hx, hy + south * south * hs, hz);
        const float drop = kPlanetR - std::sqrt(kPlanetR * kPlanetR - d * d);
        Skin lit = k;
        lit.wall.glow = sunny * 0.35f;
        house(m, polar(c, a, d, -drop - 1.2f), a + g.range(-0.3f, 0.3f), h, lit, g, false);
    }
    // where the energy cells lie
    for (int i = 0; i < kCells; ++i) { const float a = kTau * (i + 0.5f) / kCells; vec3 p = polar(c, a, i % 2 ? 18.1f : 13.6f, 0.45f); for (int s = 0; s < 40 && !free({p.x, 0, p.z}, 0.3f) && i % 2 == 0; ++s) p = polar(c, a + s * 0.05f, 13.6f, 0.45f); m.mark("cell", p); }
    m.mark("spawn", c + vec3(0, 0, 7.0f), 3.1415926f);
    sunAndFill(m, c, glm::normalize(vec3(0.442f, 0.589f, 0.638f)), k.sun, look == cosmos::LOOK_DARK ? 0.42f : look == cosmos::LOOK_LAVA ? 0.55f : 0.80f, k.fill, look == cosmos::LOOK_DARK ? 0.34f : 0.30f);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- the city of the last stand
void buildCity(Map& m) {
    m.name = "Last Stand";
    m.lightFile = "city.olv";
    m.rng = Rng(7300);
    m.fog = {0.030f, 0.018f, 0.045f, 0.0045f};
    m.exposure = 1.25f;
    m.room("PLAZA", 0, 0, 64, 64, 10, space(), true);
    m.shell();
    m.inRoom(0);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 c(32, 0, 32), warm(1.0f, 0.72f, 0.40f);
    Skin k = skinFor(cosmos::LOOK_EARTH);
    k.wall = Mat(M_CONCRETE, vec3(0.42f, 0.44f, 0.52f), 0, 3);
    const Mat road(M_CONCRETE, vec3(0.24f, 0.24f, 0.27f), 0, 3.5f), walk(M_TILE, vec3(0.30f, 0.30f, 0.34f), 0.1f, 2);
    auto slab = [&](float x0, float z0, float x1, float z1, float y, const Mat& mt) { b.worldUv = true; b.quad({x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, mt); b.worldUv = false; };
    slab(-24, -24, 88, 88, -0.01f, road);
    b.cquad({-2, 0, 66}, {66, 0, 66}, {66, 0, -2}, {-2, 0, -2});
    // the plaza: a round of paving with the beacon in the middle
    ringFlat(b, c + Y * 0.004f, 0, 11, 48, walk);
    ringFlat(b, c + Y * 0.006f, 10.8f, 11.05f, 56, kGold);
    ringFlat(b, c + Y * 0.006f, 5.0f, 5.12f, 48, Glow({0.35f, 0.8f, 1.0f}, 2.2f));
    for (int i = 0; i < 4; ++i) for (int e = 0; e < 7; ++e) { auto q = b.at(c, i * 1.5707963f); b.box({0, 0.004f, 12.6f + e * 2.6f}, {0.09f, 0.004f, 0.75f}, Mat(M_PLAIN, vec3(0.75f, 0.70f, 0.50f)), 0); }
    b.lathe(c, {{2.0f, 0}, {2.0f, 0.3f}, {1.6f, 0.6f}, {0.9f, 0.8f}, {0.7f, 2.4f}, {0.95f, 2.7f}, {0.5f, 2.8f}, {0, 2.8f}}, 32, kHull);
    for (int i = 0; i < 4; ++i) { auto q = b.at(c, i * 0.785f); b.cbox({0, 0.3f, 0}, {0.8f, 0.3f, 1.85f}); }
    b.cbox(c + Y * 1.6f, {0.62f, 1.2f, 0.62f});
    b.torus(c + Y * 0.34f, Y, 1.95f, 0.05f, 40, 6, kGold);
    for (int i = 0; i < 3; ++i) b.torus(c + Y * (1.1f + i * 0.5f), Y, 0.84f - i * 0.04f, 0.03f, 28, 5, Glow({0.35f, 0.8f, 1.0f}, 3));
    m.mark("beacon", c + Y * 3.4f);
    m.lampAt(c + Y * 3.6f, {0.45f, 0.8f, 1.0f}, 9.0f, 17, 0.6f);
    // the blocks round it: real walls low down, towers behind them against the sky. Streets lead off north, east, south and west and are blocked with wrecks
    for (int side = 0; side < 4; ++side) {
        const float yaw = side * 1.5707963f;
        for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 3; ++i) {
            const float w = 3.4f, along = e * (6.4f + i * 6.9f + w - 1.0f), h = g.range(4.0f, 8.0f);
            if (std::fabs(along) > 26) continue;
            const vec3 p = c + glm::angleAxis(yaw, Y) * vec3(along, 0, 28.6f);
            house(m, p, yaw + 3.1415926f, {w, h, 3.2f}, k, g, false);
            { auto q = b.at(p, yaw); b.cbox({0, 5.0f, 0}, {w + 0.1f, 5.0f, 3.2f}); }
            auto q = b.at(p, yaw + 3.1415926f);   // shop fronts
            const vec3 col = g.chance(0.5f) ? warm : g.chance(0.5f) ? vec3(0.3f, 0.9f, 0.9f) : vec3(1.0f, 0.35f, 0.5f);
            static const char* const names[12] = {"NOVA NOODLES", "BOLT & SONS", "COMET CAFE", "GEAR UP", "ORBIT BOOKS", "THE LAST SLICE", "LUNAR LAUNDRY", "ROCKET REPAIRS", "STAR DINER", "CAPES 4 LESS", "TIN CAN BAR", "OIL & GO"};
            b.box({0, 1.45f, 3.24f}, {2.7f, 0.26f, 0.05f}, Mat(M_PLAIN, vec3(0.03f)), 0.01f);
            b.text(names[(side * 6 + (e + 1) * 3 / 2 + i) % 12], {0, 1.45f, 3.30f}, X, Y, 0.27f, col, 2.4f);
            b.box({-1.0f, 0.65f, 3.22f}, {1.3f, 0.45f, 0.02f}, Glow(warm * 0.8f, g.chance(0.4f) ? 0.1f : 1.6f), 0);
            b.box({1.6f, 0.60f, 3.22f}, {0.45f, 0.60f, 0.03f}, kDark, 0.01f);
            if (i == 0) m.lampAt(c + glm::angleAxis(yaw, Y) * vec3(along, 1.9f, 24.0f), col, 2.4f, 9, 0.4f);
        }
        {   // a wall of wrecks across the street
            auto q = b.at(c, yaw);
            b.cbox({0, 5.0f, 27.4f}, {6.0f, 5.0f, 0.5f});
            for (int i = 0; i < 9; ++i) { const float x = -4.6f + i * 1.15f, y = g.range(0.2f, 0.6f), s = g.range(0.6f, 1.2f); b.rock({x, y, 26.6f + g.range(-0.3f, 0.5f)}, {s, s * 0.9f, s * 0.8f}, g.next(), Mat(M_CONCRETE, vec3(0.42f, 0.40f, 0.42f)), 1); }
            for (int i = 0; i < 5; ++i) { const float x = g.range(-4, 4), l = g.range(1.2f, 2.6f), t = g.range(-0.8f, 0.8f); b.cyl({x, 0.3f, 26.5f}, {x + t, l, 26.0f}, 0.05f, 0.05f, 5, Mat(M_RUST, vec3(0.8f), 0.4f, 0.5f)); }
        }
    }
    for (int i = 0; i < 4; ++i) { const vec3 p = c + glm::angleAxis(0.7853982f + i * 1.5707963f, Y) * vec3(0, 0, 36.5f); auto q = b.at(p, 0.7853982f + i * 1.5707963f); b.cbox({0, 5, 0}, {5.6f, 5, 5.6f}); }
    for (int i = 0; i < 46; ++i) {   // the skyline; some of it burns, some is broken off
        const float a = kTau * i / 46 + g.range(-0.05f, 0.05f), d = g.range(41, 74);
        const float hx = g.range(2.4f, 4.6f), hy = g.range(6, 17), hz = g.range(2.4f, 4.6f);
        const vec3 h(hx, hy, hz);
        house(m, polar(c, a, d), a + g.range(-0.2f, 0.2f), h, k, g, false);
        if (i % 6 == 0) m.mark("fire", polar(c, a, d - 5, h.y * 1.7f));
    }
    // cars, barricades, rubble: cover
    auto car = [&](const vec3& p, float yaw, const vec3& col, bool wreck) {
        auto q = b.at(p, yaw, 0, wreck ? 0.12f : 0);
        b.box({0, 0.42f, 0}, {0.85f, 0.24f, 1.95f}, Mat(M_PLAIN, col * 0.7f, 0.5f, 1), 0.10f);
        b.box({0, 0.80f, -0.15f}, {0.70f, 0.20f, 1.0f}, Mat(M_PLAIN, vec3(0.06f, 0.08f, 0.11f), 0.6f, 1), 0.10f);
        b.box({0, 1.01f, -0.15f}, {0.62f, 0.03f, 0.8f}, Mat(M_PLAIN, col * 0.7f, 0.5f, 1), 0.02f);
        for (int e = -1; e <= 1; e += 2) for (int f = -1; f <= 1; f += 2) b.cyl({e * 0.72f, 0.28f, f * 1.2f}, {e * 0.90f, 0.28f, f * 1.2f}, 0.28f, 0.28f, 12, Mat(M_RUBBER, vec3(0.3f)));
        for (int e = -1; e <= 1; e += 2) { b.box({e * 0.55f, 0.46f, 1.96f}, {0.18f, 0.06f, 0.02f}, Glow({1.0f, 0.92f, 0.7f}, wreck ? 0.2f : 3.0f), 0); b.box({e * 0.55f, 0.46f, -1.96f}, {0.18f, 0.05f, 0.02f}, Glow({1.0f, 0.1f, 0.08f}, 2.0f), 0); }
        b.cbox({0, 0.45f, 0}, {0.88f, 0.45f, 1.95f});
        b.cbox({0, 0.92f, -0.15f}, {0.68f, 0.12f, 1.0f});
    };
    const vec3 cols[6] = {{0.85f, 0.18f, 0.12f}, {0.95f, 0.72f, 0.12f}, {0.2f, 0.4f, 0.8f}, {0.8f, 0.8f, 0.82f}, {0.15f, 0.5f, 0.35f}, {0.3f, 0.3f, 0.34f}};
    for (int i = 0; i < 10; ++i) { const float a = kTau * (i + 0.35f) / 10, d = i % 2 ? 19.5f : 15.0f, turn = g.range(0, kTau); car(polar(c, a, d), turn, cols[i % 6], i % 3 == 0); if (i % 3 == 0) m.mark("smoke", polar(c, a, d, 1.0f)); }
    for (int i = 0; i < 6; ++i) {   // low walls facing out from the beacon
        auto q = b.at(polar(c, kTau * i / 6 + 0.3f, 7.6f), kTau * i / 6 + 0.3f);
        b.solid({0, 0.38f, 0}, {1.3f, 0.38f, 0.22f}, Mat(M_CONCRETE, vec3(0.6f, 0.58f, 0.56f), 0, 1.5f), 0.05f);
        b.box({0, 0.60f, 0.225f}, {1.1f, 0.06f, 0.01f}, Mat(M_HAZARD, vec3(1), 0, 0.5f), 0);
        m.mark("post", polar(c, kTau * i / 6 + 0.3f, 6.4f));
    }
    for (int i = 0; i < 14; ++i) { const float a = g.range(0, kTau), d = g.range(12.5f, 24), s = g.range(0.4f, 0.9f); const vec3 p = polar(c, a, d); if (std::fabs(p.x - c.x) < 2 || std::fabs(p.z - c.z) < 2) continue; b.rock(p + Y * s * 0.2f, {s, s * 0.6f, s}, g.next(), Mat(M_CONCRETE, vec3(0.45f, 0.43f, 0.45f)), 1); b.cbox(p + Y * s * 0.2f, {s * 0.65f, s * 0.35f, s * 0.65f}); }
    for (int i = 0; i < 8; ++i) {   // street lamps, two of them out
        const vec3 p = polar(c, kTau * i / 8 + 0.39f, 12.2f);
        b.cyl(p, p + Y * 3.6f, 0.07f, 0.05f, 8, kDark);
        b.cbox(p + Y * 1.8f, {0.07f, 1.8f, 0.07f});
        const vec3 q = p + Y * 3.6f + glm::normalize(c - p) * 0.8f;
        b.cyl(p + Y * 3.55f, q, 0.04f, 0.04f, 6, kDark);
        const bool on = i % 4 != 1;
        b.sphere(q - Y * 0.1f, {0.16f, 0.09f, 0.16f}, on ? Glow({1.0f, 0.85f, 0.6f}, 4) : kDark, 6, 10);
        if (on) m.lampAt(q - Y * 0.3f, {1.0f, 0.82f, 0.55f}, 4.5f, 11, 0.3f);
        b.decal(p + vec3(0.6f, 0.01f, 0.4f), Y, Z, 2.4f, 2.4f, D_SCORCH, vec3(1), 0.7f);
    }
    for (int i = 0; i < 9; ++i) { const float a = g.range(0, kTau), d = g.range(8, 23), s = g.range(2, 4.5f), t = g.range(0, kTau); b.decal(polar(c, a, d, 0.012f), Y, {std::sin(t), 0, std::cos(t)}, s, s, i % 2 ? D_CRACK : D_SCORCH, vec3(1), 0.9f); }
    m.mark("rift", c + vec3(0, 46, -66));
    m.mark("leave", {32, 0, 52.6f}, 3.1415926f);
    portalFrame(b, m.marker("leave")->pos, 3.1415926f, 1.5f, {0.3f, 0.7f, 1.0f});
    m.mark("spawn", {32, 0, 41.0f}, 3.1415926f);
    sunAndFill(m, c, glm::normalize(vec3(-0.1f, 0.6f, -0.9f)), {0.62f, 0.42f, 1.0f}, 0.20f, {0.40f, 0.36f, 0.62f}, 0.12f);
    m.finish();
}
}  // namespace rift
