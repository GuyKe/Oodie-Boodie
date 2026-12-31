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
    m.mark("sandbox", {44.0f, 0, 43.6f}, -2.33f);
    portalFrame(b, m.marker("sandbox")->pos, -2.33f, 2.0f, {1.0f, 0.3f, 0.45f});
    m.mark("horizon", {45.8f, 0, 28.4f}, -1.125f);
    portalFrame(b, m.marker("horizon")->pos, -1.125f, 2.3f, {0.55f, 0.80f, 1.0f});
    m.lampAt({44.4f, 1.8f, 29.1f}, {0.55f, 0.75f, 1.0f}, 3.0f, 13, 0.7f);
    m.lampAt({43.0f, 1.6f, 42.6f}, {1.0f, 0.30f, 0.45f}, 4.4f, 11, 0.6f);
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
    crate(b, {36.6f, 0, 47.6f}, 0.4f, {0.7f, 0.5f, 0.7f}, {0.45f, 0.5f, 0.6f}, gold);
    crate(b, {38.2f, 0, 47.0f}, 0.9f, {0.8f, 0.85f, 0.6f}, {0.35f, 0.4f, 0.55f}, blue);
    crate(b, {36.8f, 1.0f, 47.5f}, 0.1f, {0.4f, 0.35f, 0.4f}, {0.5f, 0.4f, 0.3f}, gold);
    crate(b, {24.4f, 0, 25.2f}, 2.3f, {0.9f, 0.45f, 0.6f}, {0.4f, 0.45f, 0.55f}, blue);
    crate(b, {25.7f, 0, 23.9f}, 2.1f, {0.6f, 0.75f, 0.6f}, {0.5f, 0.42f, 0.35f}, gold);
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

// ---------------------------------------------------------------------------------------------- the sandbox: a balcony with a view
void buildOrbit(Map& m) {
    m.name = "Orbit Deck";
    m.lightFile = "orbit.olv";
    m.rng = Rng(9003);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.25f;
    m.room("ORBIT DECK", 0, 0, 2 * Orbit::kMid, 2 * Orbit::kMid, 8, space(), true);
    m.room("NEW WORLD", Orbit::kNewX - 13, Orbit::kMid - 13, Orbit::kNewX + 13, Orbit::kMid + 13, 8, space(), true);
    m.shell();
    m.inRoom(0);
    Builder& b = m.b;
    const vec3 c(Orbit::kMid, 0, Orbit::kMid), rose(1.0f, 0.32f, 0.45f), amber(1.0f, 0.60f, 0.22f);
    deck(m, c, Orbit::kDeckR, rose, {{3.1415926f, 1.0f}}, 7, 4.6f);   // no claws and no rail in front: that is where you look
    for (int i = 0; i < 22; ++i) {   // glass instead
        const float a = 3.1415926f + (i - 10.5f) * 0.0982f;
        auto q = b.at(c, a);
        b.box({0, 0.05f, Orbit::kDeckR - 0.02f}, {0.64f, 0.05f, 0.07f}, kGold, 0.015f);
        b.box({0, 0.60f, Orbit::kDeckR - 0.02f}, {0.64f, 0.018f, 0.04f}, Glow(rose, 2.4f), 0);
        b.cbox({0, 0.32f, Orbit::kDeckR}, {0.65f, 0.32f, 0.10f});
        if (i % 3 == 0) b.box({0, 0.32f, Orbit::kDeckR - 0.02f}, {0.03f, 0.30f, 0.04f}, kHull, 0.01f);
    }
    m.mark("console", c + vec3(-4.9f, 1.32f, -2.6f), 1.02f);
    { const Marker k = *m.marker("console"); auto q = b.at({k.pos.x, 0, k.pos.z}, k.yaw); for (int e = -1; e <= 1; e += 2) b.solid({e * 0.9f, 0.18f, -0.16f}, {0.30f, 0.18f, 0.18f}, kHull, 0.03f); b.box({0, 0.36f, -0.14f}, {1.35f, 0.03f, 0.06f}, Glow(amber, 2.4f), 0); }
    m.lampAt(c + vec3(-3.4f, 2.0f, -1.6f), amber, 2.6f, 9, 0.4f);
    for (int i = 0; i < 3; ++i) {   // seats, for a long evening
        const float a = 3.1415926f + (i - 1) * 0.55f;
        auto q = b.at(polar(c, a, 7.6f), a);
        b.solid({0, 0.24f, 0}, {1.3f, 0.07f, 0.34f}, kPlate, 0.03f);
        b.box({0, 0.165f, 0}, {1.25f, 0.012f, 0.30f}, Glow(rose, 2.2f), 0);
        for (int e = -1; e <= 1; e += 2) b.box({e * 0.95f, 0.09f, 0}, {0.09f, 0.10f, 0.24f}, kGold, 0.02f);
    }
    crate(b, c + vec3(7.6f, 0, 2.2f), 0.5f, {0.8f, 0.5f, 0.6f}, {0.42f, 0.40f, 0.45f}, amber);
    crate(b, c + vec3(8.6f, 0, 0.8f), 0.9f, {0.6f, 0.95f, 0.6f}, {0.35f, 0.33f, 0.40f}, rose);
    for (int i = 0; i < 4; ++i) obelisk(b, polar(c, -1.35f + i * 0.9f, 10.6f), i, i % 2 ? amber : rose, 2.4f);
    m.mark("back", c + vec3(0, 0, 9.4f), 3.1415926f);
    portalFrame(b, m.marker("back")->pos, 3.1415926f, 1.7f, {0.3f, 0.7f, 1.0f});
    m.lampAt(c + vec3(0, 1.5f, 8.0f), {0.3f, 0.7f, 1.0f}, 3.0f, 9, 0.5f);
    rocks(m, c + Z * 22.0f, 34, 56, 18, {1.0f, 0.4f, 0.5f}, 91);
    m.mark("spawn", c + vec3(0, 0, 3.0f), 3.1415926f);
    for (int i = 0; i < 3; ++i) {   // the pads where a hero can be tried
        const vec3 p = c + vec3(4.6f + i * 0.5f, 0, -4.4f + i * 2.2f);
        m.mark("trial", p);
        b.cyl(p, p + Y * 0.04f, 0.62f, 0.58f, 32, Mat(M_METAL, vec3(0.20f, 0.20f, 0.26f), 0.6f, 1));
    }
    // ---- a world made by hand, far off to one side: flat enough to walk, broken into pieces
    {
        const vec3 o = Orbit::newWorld();
        m.inRoom(1);
        const float prof[5][2] = {{11.0f, 0}, {10.2f, -1.6f}, {8.0f, -3.6f}, {4.5f, -5.2f}, {0.2f, -6.0f}};
        for (int k = 0; k + 1 < 5; ++k) for (int i = 0; i < 40; ++i) {
            const float a = i * 0.15708f, d = (i + 1) * 0.15708f;
            const vec3 p0 = polar(o, a, prof[k][0], prof[k][1]), p1 = polar(o, d, prof[k][0], prof[k][1]), q0 = polar(o, a, prof[k + 1][0], prof[k + 1][1]), q1 = polar(o, d, prof[k + 1][0], prof[k + 1][1]);
            b.quad(q0, q1, p1, p0, Mat(M_ROCK, vec3(0.34f, 0.28f, 0.26f), 0, 0.5f));
        }
        for (int i = 0; i < 40; ++i) {
            const float a = i * 0.15708f, d = (i + 1) * 0.15708f;
            b.quad(o, polar(o, a, 11.0f), polar(o, d, 11.0f), o, Mat(M_ROCK, i % 8 < 4 ? vec3(0.85f, 0.74f, 0.64f) : vec3(0.70f, 0.78f, 0.56f), 0, 0.6f));
        }
        b.cbox(o - Y * 0.5f, {11.0f, 0.5f, 11.0f});
        for (int i = 0; i < 26; ++i) {   // mountains round the edge, so nobody walks off it
            const float a = i * 0.24166f, r = 0.9f + 0.5f * std::sin(i * 5.3f);
            b.rock(polar(o, a, 11.0f, r * 0.5f), {1.3f, r * 1.3f, 1.3f}, (uint32_t)i + 41, Mat(M_ROCK, vec3(0.30f, 0.25f, 0.24f), 0, 0.8f), 1);
            auto q = b.at(polar(o, a, 11.0f), a);
            b.cbox({0, 1.6f, 0}, {1.45f, 1.6f, 0.5f});
        }
        m.mark("newleave", o + vec3(0, 0, 9.4f));
        m.lampAt(o + vec3(-4, 4, 3), amber, 7.0f, 18, 0.5f);
        m.lampAt(o + vec3(0, 5, 0), {1.0f, 0.92f, 0.82f}, 7.0f, 18, 0.5f);
        m.lampAt(o + vec3(4, 4, -3), rose, 6.0f, 18, 0.5f);
    }
    sunAndFill(m, c, glm::normalize(vec3(0.442f, 0.589f, 0.638f)), {1.0f, 0.90f, 0.80f}, 0.22f, {0.60f, 0.35f, 0.55f}, 0.12f);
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

// ---- the city. Every other building has a way up outside: a ramp that winds round it from the street to the roof
constexpr float kPitch = 10.6f, kLot = 3.2f, kStorey = 2.6f;   // from one street to the next; half a building; what the ramp climbs on each side
void facade(Builder& b, float half, float y0, float y1, const Skin& k, Rng& g, bool shops, bool night) {   // glass and lit rooms on the four sides of a block
    const int floors = std::max(1, (int)((y1 - y0) / 1.3f)), style = g.i(3);
    const float step = (y1 - y0) / floors, w = half - 0.42f;
    const Mat glass(M_PLAIN, night ? vec3(0.07f, 0.09f, 0.14f) : vec3(0.20f, 0.33f, 0.46f), 0.75f, 1), frame(M_METAL, vec3(0.20f, 0.21f, 0.25f), 0.4f, 1.6f);
    const float share = night ? 0.50f : 0.26f, lit = night ? 1.0f : 0.72f;
    static const vec3 cloths[5] = {{0.70f, 0.14f, 0.12f}, {0.12f, 0.36f, 0.62f}, {0.85f, 0.60f, 0.14f}, {0.14f, 0.45f, 0.26f}, {0.45f, 0.18f, 0.52f}};
    for (int side = 0; side < 4; ++side) {
        auto s = b.at({0, 0, 0}, side * 1.5707963f);
        auto pane = [&](float x0, float x1, float lo, float hi, float out, const Mat& m) { b.quad({x0, lo, half + out}, {x1, lo, half + out}, {x1, hi, half + out}, {x0, hi, half + out}, m); };
        for (int f = 0; f < floors; ++f) {
            const float lo = y0 + f * step + 0.34f, hi = y0 + (f + 1) * step - 0.20f;
            if (shops && f == 0) {   // a shop: dark glass, a warm room behind it, a cloth over it
                const vec3 cloth = cloths[g.i(5)];
                pane(-w, w, 0.12f, step - 0.36f, 0.008f, glass.dim(0.45f));
                for (int i = 0; i < 3; ++i) if (g.f() < 0.8f) { const float x = -w + (i + 0.5f) * 2 * w / 3; pane(x - w * 0.27f, x + w * 0.27f, 0.42f, step - 0.44f, 0.012f, Glow(vec3(1.0f, 0.72f, 0.40f) * (0.55f * lit), 1.6f)); pane(x - w * 0.27f, x + w * 0.27f, 0.20f, 0.42f, 0.013f, Mat(M_WOOD, vec3(0.55f, 0.38f, 0.24f), 0, 0.6f, 0.2f)); }
                for (int i = 0; i <= 3; ++i) { const float x = -w + i * 2 * w / 3; pane(x - 0.045f, x + 0.045f, 0.10f, step - 0.34f, 0.016f, frame); }
                const float y = step - 0.36f, out = half + 0.42f;
                b.quad({-w, y - 0.16f, out}, {w, y - 0.16f, out}, {w, y + 0.10f, half + 0.01f}, {-w, y + 0.10f, half + 0.01f}, Mat(M_FABRIC, cloth, 0, 0.6f, 0.05f));
                b.quad({-w, y - 0.17f, half + 0.01f}, {w, y - 0.17f, half + 0.01f}, {w, y - 0.17f, out}, {-w, y - 0.17f, out}, Mat(M_FABRIC, cloth * 0.45f, 0, 0.6f));
                b.quad({-w, y - 0.26f, out}, {w, y - 0.26f, out}, {w, y - 0.16f, out}, {-w, y - 0.16f, out}, Mat(M_FABRIC, vec3(0.90f, 0.88f, 0.82f), 0, 0.6f, 0.05f));
                continue;
            }
            pane(-w, w, lo, hi, 0.008f, glass);
            for (int i = 0; i < 5; ++i) {
                const float luck = g.f(), tone = g.f(), x = -w + (i + 0.5f) * 2 * w / 5;
                if (luck < share) pane(x - w * 0.17f, x + w * 0.17f, lo + 0.04f, hi - 0.04f, 0.012f, Glow((tone > 0.85f ? k.glow : glm::mix(vec3(1.0f, 0.66f, 0.32f), vec3(0.85f, 0.90f, 1.0f), tone * 0.8f)) * lit, 1.55f));
            }
            for (int i = 1; i < 5; ++i) { const float x = -w + i * 2 * w / 5; pane(x - 0.025f, x + 0.025f, lo, hi, 0.016f, frame); }
            if (style == 0) b.quad({-half, hi + 0.02f, half + 0.07f}, {half, hi + 0.02f, half + 0.07f}, {half, hi + 0.12f, half + 0.02f}, {-half, hi + 0.12f, half + 0.02f}, frame);   // a line under every floor
        }
        if (style == 1) for (int i = 0; i <= 5; ++i) { const float x = -w + i * 2 * w / 5, lo = shops ? y0 + step : y0; b.box({x, (lo + y1) / 2, half + 0.05f}, {0.05f, (y1 - lo) / 2 - 0.03f, 0.05f}, k.plate.dim(0.8f), 0); }   // fins
        if (style == 2) pane(-w * 0.9f, w * 0.9f, y1 - 0.10f, y1 - 0.05f, 0.02f, Glow(k.glow, 2.2f));
    }
}
void rampUp(Builder& b, float half, int sides, const Skin& k) {   // winds round a building; the corner after the last side is level with the roof
    const float mid = half + 0.62f, run = 2 * half, len = std::sqrt(run * run + kStorey * kStorey), tilt = std::atan2(kStorey, run);
    const Mat tread(M_TREAD, vec3(0.62f, 0.64f, 0.70f), 0.4f, 1.0f);
    for (int s = 0; s < sides; ++s) {
        auto q = b.at({0, s * kStorey, 0}, s * 1.5707963f);
        {
            auto r = b.at({0, kStorey / 2, mid}, 0, 0, tilt);
            b.box({0, -0.06f, 0}, {len / 2 + 0.03f, 0.06f, 0.60f}, tread, 0.01f, true);
            b.box({0, 0.12f, 0.57f}, {len / 2, 0.12f, 0.035f}, k.plate.dim(0.7f), 0.01f, true);
            b.box({0, 0.255f, 0.57f}, {len / 2, 0.018f, 0.045f}, Glow(k.glow, 2.4f), 0);
        }
        b.box({mid, kStorey - 0.06f, mid}, {0.62f, 0.06f, 0.62f}, tread, 0.01f, true);   // the landing on the corner
        b.box({mid, kStorey + 0.12f, mid + 0.57f}, {0.62f, 0.12f, 0.035f}, k.plate.dim(0.7f), 0.01f, true);
        if (s + 1 == sides) b.box({mid + 0.57f, kStorey + 0.12f, mid}, {0.035f, 0.12f, 0.62f}, k.plate.dim(0.7f), 0.01f, true);
        const float post = (s + 1) * kStorey;
        b.box({mid + 0.4f, kStorey - 0.12f - post / 2, mid + 0.4f}, {0.06f, post / 2, 0.06f}, kDark, 0);
        b.cbox({mid + 0.4f, kStorey - 0.12f - post / 2, mid + 0.4f}, {0.06f, post / 2, 0.06f});
    }
}
void city(Map& m, const vec3& c, const Skin& k, Rng& g, int look) {
    Builder& b = m.b;
    static const char* const signs[12] = {"BOLT COLA", "GEAR AND SON", "ROBO DINER", "HOTEL ORBIT", "PLANET NEWS", "FIX-IT", "OIL BAR", "THE WRENCH", "STAR BANK", "CIRCUIT CITY", "MOON MART", "TIN TAILOR"};
    struct Lot { vec3 p; int sides; bool climb; };
    std::vector<Lot> lots;
    const Skin s = k;
    const bool night = look == cosmos::LOOK_DARK || look == cosmos::LOOK_LAVA;
    int sign = look * 3;
    for (int i = -5; i < 5; ++i) for (int j = -5; j < 5; ++j) {
        const vec3 at((i + 0.5f) * kPitch, 0, (j + 0.5f) * kPitch);
        const vec3 a = glm::abs(at);
        if (std::hypot(a.x + kLot + 1.3f, a.z + kLot + 1.3f) > kCity - 0.8f || std::hypot(std::max(0.0f, a.x - kLot - 1.3f), std::max(0.0f, a.z - kLot - 1.3f)) < kBase + 1.4f) continue;
        lots.push_back({c + at, 1 + g.i(4), (i + j) % 2 == 0});
    }
    // two of them carry the heavy guns: the ones that look down on the silos
    int heavy[2] = {-1, -1};
    for (int e = 0; e < 2; ++e) { float near = 1e9f; for (size_t i = 0; i < lots.size(); ++i) { const float d = xzDist(lots[i].p, c + vec3(e ? 24.0f : -24.0f, 0, -27)); if (lots[i].climb && d < near) { near = d; heavy[e] = (int)i; } } lots[heavy[e]].sides = 3; }
    for (size_t i = 0; i < lots.size(); ++i) {
        const Lot& l = lots[i];
        const float yaw = 1.5707963f * g.i(4), tone = g.range(0.72f, 1.12f);
        auto q = b.at(l.p, yaw);
        Mat wall = s.wall.dim(tone);
        const float kind = g.f();
        if (kind < 0.25f) wall = Mat(M_CONCRETE, s.tint * (1.2f * tone), 0, 3);
        else if (kind < 0.55f) wall = Mat(M_BRICK, (look == cosmos::LOOK_EARTH ? vec3(0.85f, 0.62f, 0.52f) : s.tint * 1.3f) * tone, 0, 1.6f);
        else if (kind < 0.70f) wall = Mat(M_PANEL, glm::mix(s.tint, vec3(0.80f, 0.74f, 0.62f), 0.6f) * tone, 0.2f, 2.2f);
        const bool big = std::max(std::fabs(l.p.x - c.x), std::fabs(l.p.z - c.z)) > 40;
        const float grow = g.f(), top = l.climb ? l.sides * kStorey : 7.0f + (big ? 10.0f : 6.0f) * grow;
        b.box({0, 0.04f, 0}, {kLot + (l.climb ? 0.05f : 0.9f), 0.04f, kLot + (l.climb ? 0.05f : 0.9f)}, k.plate.dim(0.8f), 0.02f);   // the pavement
        const float body = l.climb ? top : top * 0.62f;
        b.solid({0, body / 2, 0}, {kLot, body / 2, kLot}, wall, 0.05f);
        facade(b, kLot, 0, body, k, g, true, night);
        for (int e = 0; e < 4; ++e) b.box({(e & 1 ? 1 : -1) * (kLot - 0.12f), body / 2, (e & 2 ? 1 : -1) * (kLot - 0.12f)}, {0.17f, body / 2 - 0.02f, 0.17f}, e % 3 ? kDark : k.plate.dim(0.7f), 0.03f);
        if (!l.climb) {   // it steps back, and goes on
            const float h2 = kLot * 0.70f, rest = top - body;
            b.solid({0, body + rest / 2, 0}, {h2, rest / 2, h2}, wall.dim(0.92f), 0.05f);
            facade(b, h2, body, top, k, g, false, night);
            b.torus({0, body + 0.10f, 0}, Y, kLot * 0.92f, 0.04f, 4, 4, Glow(k.glow, 2.2f));
            const int hat = g.i(3);
            if (hat == 0) { b.cyl({0, top, 0}, {0, top + 3.4f, 0}, 0.10f, 0.02f, 6, kDark, false); b.sphere({0, top + 3.4f, 0}, vec3(0.13f), Glow({1.0f, 0.2f, 0.15f}, 4), 5, 6); b.torus({0, top + 1.6f, 0}, Y, 0.5f, 0.04f, 18, 4, Glow(k.glow, 2.6f)); }
            else if (hat == 1) { b.box({0, top + 0.45f, 0}, {h2 * 0.55f, 0.45f, h2 * 0.55f}, kDark, 0.04f); b.box({0, top + 0.95f, 0}, {h2 * 0.58f, 0.05f, h2 * 0.58f}, Glow(k.glow, 2.4f), 0); }
            else { b.lathe({0, top, 0}, {{h2 * 0.8f, 0}, {h2 * 0.75f, 0.5f}, {h2 * 0.45f, 1.1f}, {0, 1.35f}}, 20, k.plate); b.sphere({0, top + 1.5f, 0}, vec3(0.16f), Glow(k.glow, 3), 5, 8); }
        } else {
            rampUp(b, kLot, l.sides, k);
            const vec3 roof(0, top, 0);
            b.box(roof + Y * 0.012f, {kLot - 0.02f, 0.012f, kLot - 0.02f}, k.plate.dim(0.6f), 0);
            for (int e = 0; e < 4; ++e) {   // a low edge, open where the ramp arrives
                auto r = b.at(roof, e * 1.5707963f);
                b.box({-0.35f, 0.13f, kLot - 0.10f}, {kLot - 0.55f, 0.13f, 0.10f}, k.plate.dim(0.75f), 0.02f, true);
                b.box({-0.35f, 0.27f, kLot - 0.10f}, {kLot - 0.60f, 0.015f, 0.05f}, Glow(k.glow, 2.0f), 0);
            }
            const bool gun = (int)i == heavy[0] || (int)i == heavy[1];
            const vec3 world = l.p + Y * top;
            if (gun) {
                b.lathe(roof, {{1.6f, 0}, {1.6f, 0.25f}, {1.3f, 0.4f}, {0, 0.4f}}, 28, kPlate);
                for (int e = 0; e < 4; ++e) { auto r = b.at(roof, e * 0.785f); b.cbox({0, 0.2f, 0}, {0.6f, 0.2f, 1.4f}); }
                b.torus(roof + Y * 0.38f, Y, 1.42f, 0.03f, 32, 5, Glow({1.0f, 0.35f, 0.2f}, 2.6f));
                b.cyl(roof + Y * 0.4f, roof + Y * 1.0f, 0.28f, 0.18f, 12, kDark);
                b.cbox(roof + Y * 0.7f, {0.2f, 0.3f, 0.2f});
                m.mark("turret", world + Y * 1.15f, 3.1415926f);
            } else {   // a stand for a gun you can carry
                b.lathe(roof, {{0.62f, 0}, {0.62f, 0.10f}, {0.40f, 0.18f}, {0.30f, 0.42f}, {0.42f, 0.50f}, {0, 0.50f}}, 20, kHull);
                b.cbox(roof + Y * 0.25f, {0.32f, 0.25f, 0.32f});
                b.torus(roof + Y * 0.50f, Y, 0.40f, 0.02f, 24, 5, Glow(k.glow, 3));
                m.mark("gun", world + Y * 0.86f, yaw);
            }
            m.mark("roof", world, (float)l.sides);
            b.solid(roof + vec3(-2.1f, 0.30f, 1.9f), {0.55f, 0.30f, 0.40f}, kDark, 0.03f);   // machines that hum
            b.box(roof + vec3(-2.1f, 0.62f, 1.9f), {0.42f, 0.02f, 0.28f}, Mat(M_GRATE, vec3(0.5f), 0.5f, 0.6f), 0);
            b.solid(roof + vec3(-2.0f, 0.45f, -2.1f), {0.35f, 0.45f, 0.35f}, Mat(M_CORRUGATED, vec3(0.6f, 0.62f, 0.66f), 0.4f, 1), 0.03f);
            m.lampAt(world + Y * 2.2f, glm::mix(k.glow, vec3(1, 0.9f, 0.75f), 0.6f), 1.6f, 7, 0.3f);
        }
        if (g.chance(0.6f)) {   // a name in lights, over the street towards the middle
            const vec3 in = c - l.p;
            const float face = std::fabs(in.x) > std::fabs(in.z) ? (in.x > 0 ? 1.5707963f : -1.5707963f) : in.z > 0 ? 0.0f : 3.1415926f;
            auto r = b.at({0, 0, 0}, face - yaw);
            const vec3 col = g.chance(0.5f) ? k.glow : g.chance(0.5f) ? vec3(1.0f, 0.35f, 0.55f) : vec3(1.0f, 0.75f, 0.3f);
            const float y = l.climb ? std::min(top - 0.55f, 1.58f) : 3.2f, out = kLot + 0.05f;
            b.box({0, y, out}, {2.2f, 0.30f, 0.04f}, Mat(M_PLAIN, vec3(0.03f, 0.03f, 0.05f)), 0.01f);
            b.text(signs[sign++ % 12], {0, y, out + 0.05f}, X, Y, 0.30f, col, 2.6f);
        }
        if (l.climb && i % 3 == 0 && l.sides > 1) {   // a plate that throws you up there
            const vec3 d(std::round(std::sin(yaw)), 0, std::round(std::cos(yaw))), p = l.p + d * (kLot + 2.35f);   // on the side where the ramp is still low
            auto r = b.with(glm::inverse(b.xf));
            b.lathe(p, {{0.80f, 0}, {0.80f, 0.05f}, {0.62f, 0.08f}, {0, 0.08f}}, 24, kDark);
            b.torus(p + Y * 0.07f, Y, 0.66f, 0.03f, 28, 5, Glow({0.35f, 1.0f, 0.55f}, 3.2f));
            m.mark("pad", p, 0);
            m.mark("padto", l.p + d * (kLot - 1.3f) + Y * top, 0);
        }
    }
    for (size_t i = 0; i < lots.size(); ++i) for (size_t j = i + 1; j < lots.size(); ++j) {   // bridges from roof to roof (diagonal neighbours carry ramps, so they are two streets away)
        const vec3 d = lots[j].p - lots[i].p;
        if (!lots[i].climb || !lots[j].climb || lots[i].sides != lots[j].sides || lots[i].sides < 2 || glm::length(d) > kPitch * 1.5f) continue;
        const float y = lots[i].sides * kStorey, len = glm::length(d) / 2 - kLot * 1.05f;
        auto q = b.at((lots[i].p + lots[j].p) * 0.5f + Y * y, std::atan2(d.x, d.z));
        b.box({0, -0.05f, 0}, {0.70f, 0.05f, len}, Mat(M_GRATE, vec3(0.62f, 0.66f, 0.74f), 0.5f, 1.0f), 0.01f, true);
        for (int e = -1; e <= 1; e += 2) { b.box({e * 0.70f, 0.10f, 0}, {0.04f, 0.13f, len - 1.5f}, kHull, 0.01f, true); b.box({e * 0.70f, 0.24f, 0}, {0.05f, 0.015f, len - 1.5f}, Glow(k.glow, 2.4f), 0); }   // no rail across the ramps
    }
    // the streets: lines, crossings, green in boxes, lamps, cars left where they stood
    for (int i = -4; i <= 4; ++i) for (int j = -4; j <= 4; ++j) {
        const vec3 x = c + vec3(i, 0, j) * kPitch;
        const float d = xzDist(x, c);
        if (d < kBase + 5 || d > kCity - 4) continue;
        for (int e = 0; e < 2; ++e) for (int s2 = -3; s2 <= 3; ++s2) { const vec3 p = x + (e ? vec3(2.35f, 0.004f, s2 * 0.42f) : vec3(s2 * 0.42f, 0.004f, 2.35f)), h = e ? vec3(0.42f, 0, 0.13f) : vec3(0.13f, 0, 0.42f); b.quad(p + vec3(-h.x, 0, h.z), p + vec3(h.x, 0, h.z), p + vec3(h.x, 0, -h.z), p + vec3(-h.x, 0, -h.z), Mat(M_PLAIN, vec3(0.80f, 0.79f, 0.74f), 0, 1, 0.05f)); }
    }
    b.fine = true;
    for (size_t i = 0; i < lots.size(); ++i) for (int e = 0; e < 4; ++e) {
        if (lots[i].climb || g.f() > 0.55f) continue;
        const vec3 p = lots[i].p + vec3(e & 1 ? 3.75f : -3.75f, 0, e & 2 ? 3.75f : -3.75f);
        b.box(p + Y * 0.20f, {0.34f, 0.20f, 0.34f}, k.plate.dim(0.7f), 0.03f, true);
        for (int s2 = 0; s2 < 3; ++s2) {
            const float ox = g.range(-0.14f, 0.14f), oz = g.range(-0.14f, 0.14f), size = g.range(0.22f, 0.34f);
            if (look == cosmos::LOOK_EARTH) b.rock(p + vec3(ox, 0.52f + s2 * 0.22f, oz), vec3(size), g.next(), Mat(M_SOIL, vec3(0.22f, 0.52f + 0.06f * s2, 0.17f), 0, 0.8f), 1);
            else b.gem(p + vec3(ox, 0.62f + s2 * 0.08f, oz), size * 0.4f, size * 2.2f, 5, Glow(k.glow * 0.8f, 1.7f));
        }
    }
    b.fine = false;
    for (int i = -5; i <= 5; ++i) for (int e = 0; e < 2; ++e) for (float t = -kCity + 1; t < kCity - 1; t += 2.4f) {
        const vec3 p = c + (e ? vec3(i * kPitch, 0, t) : vec3(t, 0, i * kPitch));
        const float d = xzDist(p, c), off = std::fabs(std::remainder(t, kPitch));
        if (d < kBase + 3.6f || d > kCity - 1.5f || off < 1.6f) continue;
        b.box(p + Y * 0.004f, e ? vec3(0.05f, 0.003f, 0.55f) : vec3(0.55f, 0.003f, 0.05f), i == 0 ? Glow(k.glow, 1.7f) : Mat(M_PLAIN, vec3(0.85f, 0.80f, 0.62f), 0, 1, 0.25f), 0);
    }
    for (int i = -4; i <= 4; ++i) for (int j = -4; j <= 4; ++j) {
        const vec3 p = c + vec3(i * kPitch + 1.55f, 0, j * kPitch + 1.55f);
        const float d = xzDist(p, c);
        if (d < kBase + 3 || d > kCity - 3 || (i + j) % 2) continue;
        b.cyl(p, p + Y * 2.7f, 0.07f, 0.05f, 6, kDark);
        b.cbox(p + Y * 1.3f, {0.06f, 1.3f, 0.06f});
        b.box(p + vec3(-0.30f, 2.72f, -0.30f), {0.32f, 0.03f, 0.32f}, kDark, 0.01f);
        b.box(p + vec3(-0.30f, 2.68f, -0.30f), {0.24f, 0.015f, 0.24f}, Glow({1.0f, 0.84f, 0.56f}, 3), 0);
        if ((i - j) % 4 == 0) m.lampAt(p + vec3(-0.3f, 2.5f, -0.3f), {1.0f, 0.84f, 0.6f}, 2.6f, 9, 0.3f);
    }
    for (int i = 0, made = 0; i < 200 && made < 16; ++i) {
        const int line = g.i(9) - 4;
        const float t = g.range(-kCity + 6, kCity - 6), turn = g.range(-0.25f, 0.25f), lean = g.chance(0.5f) ? 1.35f : -1.35f;
        const bool along = g.chance(0.5f);
        const vec3 p = c + (along ? vec3(line * kPitch + lean, 0, t) : vec3(t, 0, line * kPitch + lean));
        const float d = xzDist(p, c), off = std::fabs(std::remainder(t, kPitch));
        if (d < kBase + 5 || d > kCity - 3 || off < 2.6f || off > 4.6f || (line == 0 && along)) continue;
        bool close = false;
        for (const Marker& q : m.markers) close |= (q.name == "car" || q.name == "pad") && xzDist(q.pos, p) < 2.6f;
        if (close) continue;
        ++made;
        m.mark("car", p);
        const float hue = g.f();
        const vec3 col = hue < 0.25f ? vec3(0.75f, 0.16f, 0.14f) : hue < 0.5f ? vec3(0.16f, 0.36f, 0.75f) : hue < 0.75f ? vec3(0.85f, 0.66f, 0.18f) : vec3(0.70f, 0.72f, 0.76f);
        auto q = b.at(p, (along ? 0.0f : 1.5707963f) + turn);
        b.solid({0, 0.34f, 0}, {0.48f, 0.17f, 1.05f}, Mat(M_PLAIN, col, 0.5f, 1), 0.07f);
        b.solid({0, 0.60f, -0.10f}, {0.40f, 0.14f, 0.55f}, Mat(M_PLAIN, vec3(0.05f, 0.07f, 0.10f), 0.7f, 1), 0.06f);
        for (int e = 0; e < 4; ++e) b.cyl({(e & 1 ? 0.50f : -0.50f), 0.18f, (e & 2 ? 0.68f : -0.68f)}, {(e & 1 ? 0.38f : -0.38f), 0.18f, (e & 2 ? 0.68f : -0.68f)}, 0.18f, 0.18f, 10, Mat(M_RUBBER, vec3(0.12f), 0, 0.5f));
        for (int e = -1; e <= 1; e += 2) { b.box({e * 0.32f, 0.36f, 1.055f}, {0.09f, 0.05f, 0.01f}, Glow({1.0f, 0.95f, 0.8f}, 3), 0); b.box({e * 0.32f, 0.36f, -1.055f}, {0.09f, 0.04f, 0.01f}, Glow({1.0f, 0.12f, 0.08f}, 2.6f), 0); }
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
    m.lightStep = 1.0f;
    m.room("BASE", 0, 0, 2 * kBaseMid, 2 * kBaseMid, 18, space(), true);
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
    ringFlat(b, c, kBase + 0.6f, kBase + 3.2f, 72, k.plate.dim(0.62f), true);   // the road round the square
    ringFlat(b, c, kBase + 3.2f, kCity + 0.6f, 72, k.plate.dim(0.50f), true);
    ringFlat(b, c + Y * 0.005f, kBase + 0.5f, kBase + 0.62f, 72, Glow(k.glow, 1.8f));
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
    constexpr int rings = 7, segs = 64;
    const float sunny = look == cosmos::LOOK_DARK ? 0.30f : look == cosmos::LOOK_LAVA ? 0.40f : 0.62f;   // out there the baked light has ended: it brings its own daylight
    auto fall = [](float d) { return -(kPlanetR - std::sqrt(kPlanetR * kPlanetR - d * d)) * smooth01((d - kCity) / 34); };   // the city lies on a flat hill; from its edge the ground goes down to the curve of the planet
    vec3 hill[rings + 1][segs];
    for (int r = 0; r <= rings; ++r) for (int i = 0; i < segs; ++i) {
        const float d = r == 0 ? kCity + 0.5f : kCity + 1.5f + std::pow((float)r / rings, 1.3f) * 41.0f, rough = r == 0 ? 0.0f : g.range(-0.5f, 1.0f) * std::min(1.0f, r * 0.4f) * (1.4f + r * 0.35f);
        hill[r][i] = polar(c, kTau * i / segs, d, r == 0 ? 0.0f : fall(d) - 0.3f + rough);
    }
    for (int r = 0; r < rings; ++r) for (int i = 0; i < segs; ++i) {
        const int j = (i + 1) % segs;
        const vec3 p[3] = {hill[r][i], hill[r + 1][i], hill[r + 1][j]}, q[3] = {hill[r][i], hill[r + 1][j], hill[r][j]};
        for (const vec3* t : {p, q}) { const vec3 n = glm::normalize(glm::cross(t[1] - t[0], t[2] - t[0])); const vec3 ns[3] = {n, n, n}; const vec2 uv[3] = {{t[0].x / 3, t[0].z / 3}, {t[1].x / 3, t[1].z / 3}, {t[2].x / 3, t[2].z / 3}}; Mat far = k.ground.dim(0.85f); far.glow = sunny * std::max(0.42f, glm::dot(n, glm::normalize(vec3(0.442f, 0.589f, 0.638f)))); b.tri(t, ns, uv, far); }
    }
    // a parapet round the city (who jumps over it is brought back)
    for (int i = 0; i < 96; ++i) {
        const float a = kTau * (i + 0.5f) / 96, w = kCity * kTau / 96 / 2 + 0.03f;
        auto q = b.at(c, a);
        b.box({0, 0.42f, kCity + 0.2f}, {w, 0.42f, 0.30f}, k.wall.dim(0.8f), 0.05f);
        b.box({0, 0.60f, kCity - 0.11f}, {w, 0.03f, 0.02f}, Glow(k.glow, 2.4f), 0);
        b.cbox({0, 0.42f, kCity + 0.2f}, {w, 0.42f, 0.30f});
        if (i % 8 == 0) { b.box({0, 0.95f, kCity + 0.2f}, {0.30f, 0.95f, 0.36f}, kHull, 0.05f); b.box({0, 1.6f, kCity - 0.17f}, {0.14f, 0.18f, 0.02f}, Glow({1.0f, 0.75f, 0.35f}, 3), 0); m.lampAt(polar(c, a, kCity - 1.2f, 2.2f), {1.0f, 0.80f, 0.55f}, 2.2f, 10, 0.3f); }
    }
    for (int i = 0; i < 16; ++i) {   // lights round the square
        const float a = kTau * (i + 0.5f) / 16;
        auto q = b.at(polar(c, a, kBase + 0.1f), a);
        b.solid({0, 0.95f, 0}, {0.13f, 0.95f, 0.13f}, kHull, 0.03f);
        b.box({0, 1.96f, 0}, {0.20f, 0.07f, 0.20f}, Glow({1.0f, 0.80f, 0.48f}, 3), 0.02f);
        if (i % 2) m.lampAt(polar(c, a, kBase - 0.8f, 2.0f), {1.0f, 0.80f, 0.55f}, 2.0f, 9, 0.3f);
    }
    city(m, c, k, g, look);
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
        const float a = kTau * i / 64 + g.range(-0.04f, 0.04f), south = 0.5f + 0.5f * std::cos(a), d = kCity + g.range(4.5f, 26);
        const float hx = g.range(1.0f, 2.4f), hy = g.range(1.4f, 3.4f), hs = g.range(1.0f, 7.0f), hz = g.range(1.0f, 2.4f);   // one at a time: compilers differ in the order of arguments
        const vec3 h(hx, hy + south * south * hs, hz);
        Skin lit = k;
        lit.wall.glow = sunny * 0.35f;
        house(m, polar(c, a, d, fall(d) - 1.2f), a + g.range(-0.3f, 0.3f), h, lit, g, false);
    }
    // where the energy cells lie
    for (int i = 0; i < kCells; ++i) { const float a = kTau * (i + 0.5f) / kCells; vec3 p = polar(c, a, i % 2 ? 18.1f : 13.6f, 0.45f); for (int s = 0; s < 40 && !free({p.x, 0, p.z}, 0.3f) && i % 2 == 0; ++s) p = polar(c, a + s * 0.05f, 13.6f, 0.45f); m.mark("cell", p); }
    for (int i = -5; i <= 5; ++i) for (int j = -5; j <= 5; ++j) {   // more of them at the crossings, for whoever goes exploring
        const vec3 p = c + vec3(i, 0, j) * kPitch + Y * 0.45f;
        const float d = xzDist(p, c);
        if ((i + j) % 2 && d > kBase + 4 && d < kCity - 3) m.mark("cell", p);
    }
    m.mark("spawn", c + vec3(0, 0, 45.5f), 3.1415926f);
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

// ---------------------------------------------------------------------------------------------- the road past the black hole
// Every piece of the course is a room of its own, a band across the map: that is how the hole can take it away with all that floats beside it.
void buildHorizon(Map& m) {
    m.name = "Event Horizon";
    m.lightFile = "horizon.olv";
    m.rng = Rng(7707);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.25f;
    m.lightStep = 1.0f;
    using H = Horizon;
    const std::vector<H::Slab>& q = H::course();
    const int n = (int)q.size();
    float x0 = 1e9f, x1 = -1e9f;
    for (const H::Slab& s : q) { x0 = std::min(x0, s.c.x - s.hx - s.hz); x1 = std::max(x1, s.c.x + s.hx + s.hz); }
    x0 = std::floor(x0 - 4);
    x1 = std::ceil(x1 + 4);
    float hi = std::ceil(q[0].c.z + q[0].hz + 6);
    for (int i = 0; i < n; ++i) {
        const float lo = i + 1 < n ? std::min(hi - 1, std::round((q[i].out().z + q[i + 1].in().z) / 2)) : std::floor(q[i].farEnd() - 5);
        m.room("PIECE " + std::to_string(i), x0, lo, x1, hi, 12, space(), true);
        hi = lo;
    }
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 blue(0.30f, 0.75f, 1.0f), amber(1.0f, 0.62f, 0.22f), lava(1.0f, 0.30f, 0.03f), ice(0.45f, 0.88f, 1.0f), warm(1.0f, 0.74f, 0.42f);
    const Mat rust(M_RUST, vec3(0.75f), 0.4f, 0.5f), stone(M_ROCK, vec3(0.36f, 0.27f, 0.26f), 0, 2.4f), under(M_ROCK, vec3(0.42f, 0.38f, 0.37f), 0, 2.2f), snow(M_P_ICE, vec3(0.76f, 0.83f, 0.90f), 0.10f, 7), deepIce(M_ROCK, vec3(0.42f, 0.66f, 0.88f), 0.25f, 2.2f);
    // what hangs under a piece: broken rock, longer in the middle
    auto roots = [&](float hx, float hz, float top, const Mat& mt, float deep) {
        const int k = std::max(1, (int)(hz / 1.3f));
        for (int i = 0; i < k; ++i) {
            const float z = -hz + (i + 0.5f) * 2 * hz / k, d = deep * (0.55f + 0.45f * std::sin(3.14159f * (i + 0.5f) / k)) * g.range(0.75f, 1.15f), sx = hx * g.range(0.62f, 0.88f), x = g.range(-0.15f, 0.15f) * hx;
            b.rock({x, top - d * 0.66f, z}, {sx, d * 0.62f, hz / k * 1.35f}, g.next(), mt, hx > 2 ? 2 : 1);
            if (deep > 1.5f) { const float y = g.range(-0.3f, 0.3f); b.rock({x * 1.5f, top - d * 1.15f, z + y}, {sx * 0.45f, d * 0.55f, hz / k * 0.8f}, g.next(), mt, 1); }
        }
    };
    auto bars = [&](float hx, float hz, float y) {   // steel sticking out where it broke off
        for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 6; ++i) { const float x = g.range(-hx * 0.9f, hx * 0.9f), l = g.range(0.2f, 0.7f), dy = g.range(-0.35f, 0.15f), dx = g.range(-0.2f, 0.2f); b.cyl({x, y, e * (hz - 0.1f)}, {x + dx, y + dy, e * (hz + l)}, 0.025f, 0.02f, 5, rust); }
    };
    auto car = [&](const vec3& p, float yaw, float roll, const vec3& col, bool on) {
        auto s = b.at(p, yaw, 0, roll);
        b.box({0, 0.42f, 0}, {0.85f, 0.24f, 1.95f}, Mat(M_PLAIN, col * 0.7f, 0.5f, 1), 0.10f);
        b.box({0, 0.80f, -0.15f}, {0.70f, 0.20f, 1.0f}, Mat(M_PLAIN, vec3(0.06f, 0.08f, 0.11f), 0.6f, 1), 0.10f);
        b.box({0, 1.01f, -0.15f}, {0.62f, 0.03f, 0.8f}, Mat(M_PLAIN, col * 0.7f, 0.5f, 1), 0.02f);
        for (int e = -1; e <= 1; e += 2) for (int f = -1; f <= 1; f += 2) b.cyl({e * 0.72f, 0.28f, f * 1.2f}, {e * 0.90f, 0.28f, f * 1.2f}, 0.28f, 0.28f, 12, Mat(M_RUBBER, vec3(0.3f)));
        for (int e = -1; e <= 1; e += 2) { b.box({e * 0.55f, 0.46f, 1.96f}, {0.18f, 0.06f, 0.02f}, Glow({1.0f, 0.92f, 0.7f}, on ? 3.0f : 0.2f), 0); b.box({e * 0.55f, 0.46f, -1.96f}, {0.18f, 0.05f, 0.02f}, Glow({1.0f, 0.1f, 0.08f}, on ? 2.4f : 0.4f), 0); }
    };
    const vec3 cols[6] = {{0.85f, 0.18f, 0.12f}, {0.95f, 0.72f, 0.12f}, {0.2f, 0.4f, 0.8f}, {0.8f, 0.8f, 0.82f}, {0.15f, 0.5f, 0.35f}, {0.3f, 0.3f, 0.34f}};
    auto crystal = [&](const vec3& p, float s, bool solid) {
        for (int k = 0; k < 5; ++k) { const float a = g.range(0, kTau), lean = k ? g.range(0.25f, 0.6f) : 0.05f, l = s * (k ? g.range(0.45f, 0.85f) : 1.3f), w = s * (k ? 0.13f : 0.21f); const vec3 d = glm::normalize(vec3(std::sin(a) * lean, 1, std::cos(a) * lean)); b.cyl(p - d * 0.1f, p + d * l * 0.72f, w, w * 0.8f, 6, k % 2 ? Mat(M_PLAIN, vec3(0.42f, 0.78f, 0.95f), 0.6f, 1, 0.35f) : deepIce); b.cyl(p + d * l * 0.72f, p + d * l, w * 0.8f, 0.0f, 6, Glow(ice, 1.1f), false); }
        if (solid) b.cbox(p + Y * s * 0.5f, {s * 0.24f, s * 0.5f, s * 0.24f});
    };
    for (int i = 0; i < n; ++i) {
        const H::Slab& s = q[i];
        m.inRoom(i);
        const bool big = s.hz > 3, thin = s.hx < 1.2f;
        auto at = b.at(s.c, -s.turn);      // here -z is ahead
        const float hx = s.hx, hz = s.hz;
        if (s.kind == H::DECK) {
            const vec3 tone = i ? vec3(0.30f, 1.0f, 0.55f) : blue;
            b.box({0, -0.20f, 0}, {hx, 0.20f, hz}, Mat(M_TILE, vec3(0.20f, 0.22f, 0.32f), 0.5f, 2.6f), 0.04f, true);
            for (int e = -1; e <= 1; e += 2) {
                b.box({e * (hx - 0.9f), 0.003f, 0}, {0.45f, 0.003f, hz - 0.6f}, Mat(M_TREAD, vec3(0.34f, 0.36f, 0.44f), 0.5f, 1.4f), 0);
                b.box({e * (hx - 1.45f), 0.004f, 0}, {0.04f, 0.004f, hz - 0.6f}, Glow(tone, 2.4f), 0);
                b.box({e * (hx - 0.05f), 0.32f, 0}, {0.05f, 0.28f, hz}, kPlate, 0.02f);
                b.box({e * (hx - 0.05f), 0.63f, 0}, {0.08f, 0.035f, hz}, kGold, 0.015f);
                b.cbox({e * hx, 0.34f, 0}, {0.12f, 0.34f, hz});
                b.box({e * (hx + 0.06f), -0.22f, 0}, {0.03f, 0.05f, hz}, Glow(tone, 3), 0);
                for (int k = 0; k < 4; ++k) {   // ribs that lean in over it
                    const float z = -hz + 1.5f + k * (2 * hz - 3) / 3;
                    vec3 last(e * (hx + 0.2f), -1.2f, z);
                    for (int j = 1; j <= 7; ++j) { const float u = j / 7.0f; const vec3 p(e * (hx + 0.2f + 1.5f * std::sin(u * 2.7f) - 0.9f * u * u), -1.2f + u * 6.4f, z); b.cyl(last, p, 0.30f - j * 0.03f, 0.27f - j * 0.03f, 8, j % 3 == 2 ? kGold : kHull, false); last = p; }
                    b.sphere(last, vec3(0.13f), Glow(tone, 4), 6, 8);
                }
            }
            for (int k = 0; k < 4; ++k) b.box({0, 0.002f, -hz + (k + 0.5f) * hz / 2}, {hx * 0.34f, 0.002f, hz / 4 - 0.35f}, Mat(M_METAL, vec3(0.34f, 0.37f, 0.48f), 0.5f, 2.2f), 0);
            for (int k = 0; k < 6; ++k) { const float z = -hz + 1.2f + k * (2 * hz - 2.4f) / 5; b.box({0, 0.003f, z}, {hx - 1.6f, 0.003f, 0.03f}, kGold, 0); }
            for (int k = 0; k < 5; ++k) for (int e = -1; e <= 1; e += 2) { auto r = b.at({e * 0.33f, 0.006f, -hz + 1.6f + k * 1.3f}, e * 0.7f); b.box({0, 0, 0}, {0.46f, 0.004f, 0.05f}, Glow(tone, 2.4f), 0); }   // this way
            b.box({0, -0.9f, 0}, {hx * 0.8f, 0.5f, hz * 0.85f}, kDark, 0.2f);
            b.box({0, -1.7f, 0}, {hx * 0.5f, 0.5f, hz * 0.6f}, kHull, 0.2f);
            for (int k = -1; k <= 1; ++k) { b.cyl({0, -2.1f, k * hz * 0.4f}, {0, -3.4f, k * hz * 0.4f}, hx * 0.16f, hx * 0.24f, 20, kDark); b.torus({0, -3.4f, k * hz * 0.4f}, Y, hx * 0.23f, 0.08f, 24, 5, Glow(tone, 3.5f)); }
            m.lampAt(s.c + vec3(0, 3.4f, 0), glm::mix(tone, vec3(1), 0.5f), 5, 16, 0.6f);
            m.lampAt(s.c + s.ahead() * (hz * 0.7f) + Y * 2.6f, glm::mix(tone, vec3(1), 0.3f), 3.5f, 13, 0.5f);
            m.lampAt(s.c - s.ahead() * (hz * 0.7f) + Y * 2.6f, glm::mix(tone, vec3(1), 0.3f), 3.5f, 13, 0.5f);
            if (!i) {
                for (int e = -1; e <= 1; e += 2) { b.cyl({e * 3.0f, 0, -hz + 0.8f}, {e * 3.0f, 2.9f, -hz + 0.8f}, 0.10f, 0.10f, 8, kHull); b.cbox({e * 3.0f, 1.4f, -hz + 0.8f}, {0.1f, 1.4f, 0.1f}); }
                b.box({0, 3.0f, -hz + 0.8f}, {3.2f, 0.22f, 0.12f}, kDark, 0.04f);
                b.text("EVENT HORIZON", {0, 3.0f, -hz + 0.93f}, X, Y, 0.24f, amber, 2.6f);
                for (int k = 0; k < 14; ++k) b.box({-2.6f + k * 0.4f, 0.005f + 0.001f * (k % 2), -hz + 0.8f}, {0.2f, 0.004f, 0.2f}, Mat(M_PLAIN, vec3(k % 2 ? 0.85f : 0.03f)), 0);
            }
        } else if (s.kind == H::ROAD) {
            const Mat road(M_CONCRETE, vec3(0.26f, 0.26f, 0.30f), 0, 3.5f), side(M_CONCRETE, vec3(0.58f, 0.56f, 0.55f), 0, 2);
            b.box({0, -0.22f, 0}, {hx, 0.22f, hz}, road, 0.05f, true);
            b.box({0, -0.62f, 0}, {hx * 0.86f, 0.20f, hz * 0.97f}, side, 0.05f);
            roots(hx * 0.8f, hz, -0.8f, under, big ? 2.6f : 1.4f);
            bars(hx, hz, -0.25f);
            if (big) {
                for (int k = 0; k < (int)(hz * 0.9f); ++k) b.box({0, 0.003f, -hz + 0.9f + k * 2.2f}, {0.07f, 0.003f, 0.6f}, Mat(M_PLAIN, vec3(0.85f, 0.80f, 0.60f)), 0);
                for (int e = -1; e <= 1; e += 2) b.box({e * (hx - 0.35f), 0.003f, 0}, {0.05f, 0.003f, hz - 0.2f}, Mat(M_PLAIN, vec3(0.80f)), 0);
                for (int e = -1; e <= 1; e += 2) {   // a barrier, with pieces missing
                    const int k = (int)(hz * 2 / 1.9f);
                    for (int j = 0; j < k; ++j) { if (g.f() < 0.35f) continue; const float z = -hz + (j + 0.5f) * 2 * hz / k; b.box({e * (hx - 0.12f), 0.30f, z}, {0.10f, 0.30f, hz / k * 0.94f}, side, 0.05f, true); if (j % 2) b.box({e * (hx - 0.23f), 0.42f, z}, {0.012f, 0.05f, 0.12f}, Glow({1.0f, 0.55f, 0.1f}, 2.2f), 0); }
                }
                const float e = i % 2 ? 1.0f : -1.0f;
                const vec3 lp(-e * (hx - 0.3f), 0, hz * 0.35f), top = lp + vec3(e * 0.2f, 3.8f, 0), head = top + vec3(e * 1.3f, 0.1f, 0);   // a street lamp, leaning
                b.cyl(lp, top, 0.07f, 0.05f, 8, kDark);
                b.cbox(lp + Y * 1.8f, {0.07f, 1.8f, 0.07f});
                b.cyl(top, head, 0.04f, 0.04f, 6, kDark);
                b.sphere(head - Y * 0.08f, {0.22f, 0.08f, 0.12f}, Glow(warm, 4.5f), 6, 10);
                m.lampAt(vec3(b.xf * glm::vec4(head - Y * 0.35f, 1)), warm, 7, 13, 0.3f);
                if (hx > 2.4f) {
                    car({e * (hx - 0.85f), 0.0f, -hz * 0.15f}, e * 0.12f, 0, cols[i % 6], true);
                    b.cbox({e * (hx - 0.85f), 0.5f, -hz * 0.15f}, {0.86f, 0.5f, 1.9f});
                    const float a = g.range(0.4f, 1.2f);
                    b.decal({-e * 1.0f, 0.004f, -hz * 0.4f}, Y, {std::sin(a), 0, std::cos(a)}, 3.0f, 3.0f, D_CRACK, vec3(1), 0.9f);
                    b.decal({e * 0.6f, 0.004f, hz * 0.5f}, Y, {std::cos(a), 0, std::sin(a)}, 2.6f, 2.6f, D_SCORCH, vec3(1), 0.7f);
                }
                if (i == 1 || i == 10) {   // a sign over the road, still lit
                    for (int f = -1; f <= 1; f += 2) { b.cyl({f * (hx - 0.12f), 0, -hz + 2}, {f * (hx - 0.12f), 4.0f, -hz + 2}, 0.09f, 0.08f, 8, kHull); b.cbox({f * (hx - 0.12f), 2, -hz + 2}, {0.09f, 2, 0.09f}); }
                    b.box({0, 4.0f, -hz + 2}, {hx, 0.08f, 0.08f}, kHull, 0.02f);
                    b.box({0, 3.5f, -hz + 2}, {1.9f, 0.48f, 0.05f}, Mat(M_PLAIN, vec3(0.02f, 0.22f, 0.12f), 0.2f, 1), 0.03f);
                    b.text(i == 1 ? "END OF THE WORLD" : "CINDER", {0, 3.62f, -hz + 2.06f}, X, Y, i == 1 ? 0.20f : 0.28f, vec3(1), 1.2f);
                    b.text(i == 1 ? "right behind you" : "next exit", {0, 3.26f, -hz + 2.06f}, X, Y, 0.14f, vec3(1), 1.0f);
                }
            }
        } else if (s.kind == H::ROOF) {
            const float deep = g.range(8, 12);
            const Mat wall(M_BRICK, i % 2 ? vec3(0.62f, 0.42f, 0.36f) : vec3(0.50f, 0.52f, 0.60f), 0, 2.4f), top(M_CONCRETE, vec3(0.50f, 0.50f, 0.55f), 0, 3);
            b.box({0, -0.15f, 0}, {hx, 0.15f, hz}, top, 0.03f, true);
            b.box({0, -0.3f - deep / 2, 0}, {hx - 0.06f, deep / 2, hz - 0.06f}, wall, 0.02f);
            b.cbox({0, -1.3f, 0}, {hx - 0.06f, 1.0f, hz - 0.06f});
            for (int e = -1; e <= 1; e += 2) { b.box({e * (hx - 0.1f), 0.09f, 0}, {0.12f, 0.09f, hz}, wall.dim(0.8f), 0.02f, true); b.box({e * (hx + 0.02f), -0.28f, 0}, {0.10f, 0.08f, hz + 0.1f}, top.dim(0.8f), 0.02f); }
            for (int side = 0; side < 4; ++side) {   // windows, some still lit
                const float w = side % 2 ? hz : hx, d = side % 2 ? hx : hz;
                auto r = b.at({0, 0, 0}, side * 1.5707963f);
                const int nx = std::max(2, (int)(w / 0.75f)), ny = (int)(deep / 1.7f);
                for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) {
                    const float cx = -w + (x + 0.5f) * 2 * w / nx, cy = -1.45f - y * 1.7f, l = g.f();
                    b.quad({cx - 0.42f, cy - 0.5f, d + 0.0f}, {cx + 0.42f, cy - 0.5f, d + 0.0f}, {cx + 0.42f, cy + 0.5f, d + 0.0f}, {cx - 0.42f, cy + 0.5f, d + 0.0f}, l < 0.4f ? Glow(l < 0.08f ? blue : warm, 1.0f + 2.0f * l) : Mat(M_PLAIN, vec3(0.05f, 0.07f, 0.10f), 0.7f, 1));
                }
            }
            roots(hx * 0.85f, hz, -deep - 0.1f, under, 3.5f);
            const float e = i % 2 ? 1.0f : -1.0f;   // what stands about on roofs
            b.solid({e * (hx - 1.0f), 0.42f, hz * 0.30f}, {0.6f, 0.42f, 0.8f}, Mat(M_VENT, vec3(0.7f), 0.4f, 1.2f), 0.04f);
            b.cyl({e * (hx - 1.0f), 0.85f, hz * 0.30f}, {e * (hx - 1.0f), 0.90f, hz * 0.30f}, 0.42f, 0.42f, 20, kDark);
            for (int k = 0; k < 4; ++k) b.cyl({-e * (hx - 0.9f) + (k % 2 ? 0.55f : -0.55f), 0, -hz * 0.3f + (k / 2 ? 0.55f : -0.55f)}, {-e * (hx - 0.9f) + (k % 2 ? 0.4f : -0.4f), 1.5f, -hz * 0.3f + (k / 2 ? 0.4f : -0.4f)}, 0.05f, 0.05f, 6, rust);
            b.lathe({-e * (hx - 0.9f), 1.45f, -hz * 0.3f}, {{0.72f, 0}, {0.74f, 1.3f}, {0.80f, 1.32f}, {0.1f, 1.85f}, {0, 1.85f}}, 18, Mat(M_WOOD, vec3(0.62f, 0.44f, 0.32f), 0, 1.4f));
            b.cbox({-e * (hx - 0.9f), 1.2f, -hz * 0.3f}, {0.62f, 1.2f, 0.62f});
            b.cyl({e * (hx - 0.5f), 0, -hz + 0.8f}, {e * (hx - 0.5f), 3.2f, -hz + 0.8f}, 0.04f, 0.02f, 6, kDark);
            b.sphere({e * (hx - 0.5f), 3.25f, -hz + 0.8f}, vec3(0.08f), Glow({1.0f, 0.15f, 0.10f}, 5), 6, 8);
            {   // a neon sign that has outlived everybody
                const vec3 neon = i % 2 ? vec3(1.0f, 0.25f, 0.55f) : vec3(0.25f, 0.95f, 1.0f);
                static const char* const names[4] = {"HOTEL", "LAST CALL", "OPEN 24H", "NO VACANCY"};
                const float w = 1.3f;
                b.box({e * (hx - 0.2f), 1.25f, -hz * 0.35f}, {0.04f, 0.36f, w}, kDark, 0.02f, true);
                b.text(names[i % 4], {e * (hx - 0.25f), 1.25f, -hz * 0.35f}, {0, 0, e}, Y, 0.28f, neon, 3);
                for (int f = -1; f <= 1; f += 2) b.cyl({e * (hx - 0.2f), 0, -hz * 0.35f + f * w * 0.8f}, {e * (hx - 0.2f), 0.95f, -hz * 0.35f + f * w * 0.8f}, 0.03f, 0.03f, 5, kDark);
                m.lampAt(vec3(b.xf * glm::vec4(e * (hx - 0.9f), 1.3f, -hz * 0.35f, 1)), neon, 4.5f, 9, 0.4f);
            }
        } else if (s.kind == H::STONE) {
            b.box({0, -0.30f, 0}, {hx, 0.30f, hz}, stone, 0.10f, true);
            roots(hx * 0.95f, hz, -0.35f, stone, big ? 3.6f : 1.9f);
            const int k = big ? (int)(hz * 1.1f) : 3;   // glowing seams in its flanks
            for (int j = 0; j < k; ++j) for (int e = -1; e <= 1; e += 2) { const float z = -hz + (j + 0.5f) * 2 * hz / k, y = g.range(-0.5f, -0.1f), l = g.range(0.4f, 1.1f), dy = g.range(-0.8f, -0.2f); b.cyl({e * (hx + 0.02f), y, z}, {e * (hx - 0.05f), y + dy, z + l * 0.6f}, 0.05f, 0.02f, 5, Glow(lava, 1.5f)); }
            if (big) for (int j = 0; j < (int)(hz * (thin ? 0.5f : 1.0f)); ++j) { const float x = g.range(-hx * 0.75f, hx * 0.75f), z = g.range(-hz * 0.9f, hz * 0.9f), a = g.range(0, kTau), l = g.range(0.8f, 1.8f); b.decal({x, 0.006f, z}, Y, {std::sin(a), 0, std::cos(a)}, l * 1.4f, l * 1.4f, D_CRACK, lava, 1, 2, 3.0f); }
            if (big && !thin) {
                const float e = i % 2 ? 1.0f : -1.0f;
                {   // a pool that is still boiling, behind a rim
                    const vec3 p(e * (hx - 0.9f), 0, -hz * 0.25f);
                    b.lathe(p, {{0.95f, 0}, {0.85f, 0.20f}, {0.68f, 0.24f}, {0.62f, 0.12f}}, 18, stone.dim(0.8f));
                    b.cyl(p + Y * 0.10f, p + Y * 0.13f, 0.66f, 0.66f, 18, Glow({1.0f, 0.36f, 0.04f}, 1.8f));
                    b.cbox(p + Y * 0.11f, {0.75f, 0.11f, 0.75f});
                    m.lampAt(vec3(b.xf * glm::vec4(p + Y * 0.9f, 1)), lava, 6, 11, 0.5f);
                }
                for (int j = 0; j < 6; ++j) { const float x = -e * (hx - 0.45f - 0.38f * (j % 2)), z = hz * 0.45f - j * 0.48f, h = 0.5f + 1.7f * g.f(); b.cyl({x, -0.4f, z}, {x, h, z}, 0.30f, 0.28f, 6, j % 3 ? stone : stone.dim(1.3f)); b.cbox({x, h / 2, z}, {0.24f, h / 2, 0.24f}); }   // basalt
                m.lampAt(vec3(b.xf * glm::vec4(-e * hx, -0.6f, -hz * 0.4f, 1)), lava, 5, 10, 0.5f);
            } else if (!big) m.lampAt(s.c - Y * 0.9f, lava, 2.4f, 7, 0.4f);
            if (thin) {   // a natural bridge over a river of fire that goes nowhere
                for (int j = 0; j < 3; ++j) m.lampAt(vec3(b.xf * glm::vec4((j - 1) * 1.8f, -1.2f, -hz * 0.7f + j * hz * 0.7f, 1)), lava, 6, 11, 0.6f);
                for (int j = 0; j < 14; ++j) { const float z = -hz + (j + 0.5f) * hz / 7; b.box({0.6f * std::sin(j * 0.9f), -4.2f, z}, {2.3f + 0.4f * std::sin(j * 1.7f), 0.14f, hz / 13}, Glow({1.0f, 0.28f + 0.08f * (j % 2), 0.03f}, 1.5f), 0.05f); for (int e = -1; e <= 1; e += 2) b.rock({e * 2.9f + 0.5f * std::sin(j * 0.9f), -4.3f, z}, {0.8f, 0.7f, 0.7f}, g.next(), stone, 1); }
            }
        } else {   // ice
            b.box({0, -0.26f, 0}, {hx, 0.26f, hz}, snow, 0.12f, true);
            roots(hx * 0.95f, hz, -0.32f, deepIce, big ? 3.2f : 1.7f);
            for (int j = 0; j < (int)(hz * 2.4f); ++j) for (int e = -1; e <= 1; e += 2) { const float z = g.range(-hz, hz), l = g.range(0.3f, 1.3f), w = g.range(0.04f, 0.10f); b.cyl({e * (hx - 0.10f), -0.42f, z}, {e * (hx - 0.14f), -0.42f - l, z}, w, 0.0f, 5, deepIce, false); }   // icicles
            if (big && !thin) {
                const float e = i % 2 ? 1.0f : -1.0f;
                crystal({e * (hx - 0.55f), 0, -hz * 0.2f}, 1.5f, true);
                crystal({-e * (hx - 0.5f), 0, hz * 0.35f}, 1.0f, true);
                crystal({-e * (hx - 0.6f), 0, -hz * 0.55f}, 0.8f, true);
                for (int j = 0; j < 5; ++j) { const float x = g.range(-hx * 0.8f, hx * 0.8f), z = g.range(-hz * 0.8f, hz * 0.8f), a = g.range(0, kTau); b.decal({x, 0.005f, z}, Y, {std::sin(a), 0, std::cos(a)}, 2.0f, 2.0f, D_CRACK, vec3(0.35f, 0.75f, 1.0f), 0.8f, 2, 0.7f); }
                m.lampAt(vec3(b.xf * glm::vec4(e * (hx - 1.0f), 1.2f, -hz * 0.2f, 1)), ice, 5, 11, 0.5f);
                m.lampAt(vec3(b.xf * glm::vec4(-e * hx, -0.5f, hz * 0.4f, 1)), {0.5f, 0.55f, 1.0f}, 4, 10, 0.5f);
            } else m.lampAt(s.c + (thin ? s.ahead() * 3.0f : vec3(0)) - Y * 1.0f, ice, thin ? 5.0f : 2.2f, thin ? 13.0f : 7.0f, 0.5f);
            if (thin) for (int j = 0; j < 3; ++j) {   // arches of ice over the bridge
                const float z = -hz * 0.65f + j * hz * 0.65f;
                vec3 last(-1.9f, -1.0f, z);
                for (int k = 1; k <= 12; ++k) { const float a = 3.14159f * k / 12; const vec3 p(-std::cos(a) * 1.9f, -1.0f + std::sin(a) * 3.9f, z + 0.12f * std::sin(k * 1.9f)); b.cyl(last, p, 0.24f, 0.24f, 7, deepIce, false); last = p; }
                m.lampAt(vec3(b.xf * glm::vec4(0, 2.2f, z, 1)), ice, 3.2f, 9, 0.3f);
            }
        }
        if (s.pad) {   // it throws you over the gap
            const vec3 p(0, 0, -hz + 1.6f);
            b.lathe(p, {{1.15f, 0}, {1.10f, 0.05f}, {0.95f, 0.07f}, {0, 0.07f}}, 32, kHull);
            b.torus(p + Y * 0.06f, Y, 1.0f, 0.035f, 36, 5, Glow(blue, 3.5f));
            for (int k = 0; k < 3; ++k) for (int e = -1; e <= 1; e += 2) { auto r = b.at(p + vec3(e * 0.22f, 0.078f, 0.40f - k * 0.38f), e * 0.75f); b.box({0, 0, 0}, {0.32f, 0.006f, 0.05f}, Glow(blue, 3), 0); }
            m.mark("throw", s.c + s.ahead() * (hz - 1.6f));
            m.mark("throwto", q[i + 1].in() + q[i + 1].ahead() * std::min(2.2f, q[i + 1].hz * 0.5f));
            m.lampAt(s.c + s.ahead() * (hz - 1.6f) + Y * 0.8f, blue, 4, 8, 0.4f);
        }
        if (i && hz >= 7.4f && hx > 2.4f && !s.pad && s.kind != H::DECK) m.mark("hoop", s.c - s.ahead() * (hz * 0.12f) + Y * 1.15f, 3.1415926f - s.turn);
    }
    // ---- what floats beside the road: the rest of those worlds
    for (int i = 0; i < n; ++i) {
        const H::Slab& s = q[i];
        m.inRoom(i);
        const int look = H::biomeOf(i);
        const float room = m.rooms[i].r.d();
        const Skin k = skinFor(look == 0 ? cosmos::LOOK_EARTH : look == 1 ? cosmos::LOOK_LAVA : cosmos::LOOK_ICE);
        for (int e = -1; e <= 1; e += 2) {
            const int cnt = std::max(1, (int)(room / 5.5f));
            for (int j = 0; j < cnt; ++j) {
                const float far = g.range(11, 34), z = m.rooms[i].r.z0 + (j + g.f()) * room / cnt, y = g.range(-13, 7), yaw = g.range(0, kTau), pitch = g.range(-0.35f, 0.35f), roll = g.range(-0.4f, 0.4f);
                const vec3 p(s.c.x + e * (s.hx + far), s.c.y + y, z);
                auto r = b.at(p, yaw, pitch, roll);
                const float kind = g.f();
                if (look == 0) {
                    if (kind < 0.62f) {   // a tower with the ground it stood on
                        const float w = g.range(1.8f, 3.2f), h = g.range(4, 9);
                        b.rock({0, -1.0f, 0}, {w * 1.7f, 1.5f, w * 1.6f}, g.next(), under, 2);
                        house(m, {0, 0, 0}, 0, {w, h * 0.7f, w * 0.9f}, k, g, false);
                    } else if (kind < 0.85f) { b.rock({0, -0.9f, 0}, {3.0f, 1.0f, 3.6f}, g.next(), under, 1); b.box({0, 0, 0}, {2.6f, 0.12f, 3.3f}, Mat(M_CONCRETE, vec3(0.26f, 0.26f, 0.30f), 0, 3.5f), 0.04f); car({0.6f, 0.12f, 0}, 0.4f, 0, cols[g.i(6)], true); }
                    else { const float over = g.range(-1.5f, 1.5f); car({0, 0, 0}, 0, over, cols[g.i(6)], true); }
                } else if (look == 1) {
                    const float w = g.range(1.2f, 3.6f);
                    b.rock({0, 0, 0}, {w, w * 0.8f, w * 0.9f}, g.next(), stone, 2);
                    if (kind < 0.35f) {   // a small volcano, with a tongue of fire that falls off the edge
                        b.lathe({0, w * 0.35f, 0}, {{w * 0.95f, 0}, {w * 0.55f, w * 0.6f}, {w * 0.34f, w * 1.1f}, {w * 0.25f, w * 1.0f}}, 14, stone.dim(0.85f));
                        b.cyl({0, w * 1.36f, 0}, {0, w * 1.40f, 0}, w * 0.27f, w * 0.27f, 12, Glow(lava, 1.5f));
                        b.tube({{w * 0.28f, w * 1.42f, 0}, {w * 0.62f, w * 0.9f, 0}, {w * 1.02f, w * 0.30f, 0}, {w * 1.10f, -w * 0.8f, 0}, {w * 1.10f, -w * 3.2f, 0}}, w * 0.12f, 6, Glow(lava, 1.5f));
                    } else for (int c = 0; c < 4; ++c) { const vec3 d = g.unit(); const vec3 h = d * vec3(w, w * 0.8f, w * 0.9f); b.cyl(h * 0.93f, h * 0.90f + g.unit() * w * 0.5f, 0.09f * w, 0.02f, 5, Glow(lava, 1.5f)); }
                } else {
                    const float w = g.range(1.2f, 3.4f);
                    b.rock({0, 0, 0}, {w, w * 0.7f, w * 0.9f}, g.next(), kind < 0.5f ? snow : deepIce, 2);
                    if (kind < 0.7f) crystal({0, w * 0.55f, 0}, w * 0.9f, false);
                    b.cyl({0, -w * 0.4f, 0}, {0.1f, -w * 1.9f, 0}, w * 0.5f, 0, 7, deepIce, false);
                }
            }
        }
    }
    m.inRoom(0);
    const vec3 c = q[0].c;
    m.mark("spawn", c + Z * 3.0f, 3.1415926f);
    m.mark("console", c + vec3(-3.4f, 1.35f, 0.4f), std::atan2(3.4f, 2.6f));
    { const Marker& k = *m.marker("console"); auto r = b.at({k.pos.x, c.y, k.pos.z}, k.yaw); b.solid({0, 0.18f, -0.14f}, {0.8f, 0.18f, 0.18f}, kHull, 0.03f); b.box({0, 0.42f, -0.14f}, {0.10f, 0.16f, 0.07f}, kGold, 0.02f); }
    m.mark("back", c + vec3(5.2f, 0, 5.2f), -1.95f);
    portalFrame(b, m.marker("back")->pos, -1.95f, 1.7f, blue);
    for (int i = 1; i < n; ++i) if (H::biomeOf(i) != H::biomeOf(i - 1)) m.mark("ring", q[i].in() + q[i].ahead() * 1.6f, -q[i].turn);
    m.inRoom(n - 1);
    m.mark("gate", q[n - 1].c + q[n - 1].ahead() * (q[n - 1].hz - 4.0f), -q[n - 1].turn);
    portalFrame(b, m.marker("gate")->pos, m.marker("gate")->yaw, 3.3f, {0.3f, 1.0f, 0.55f});
    // the sun is so far away that it shines alike on all of it
    const vec3 mid = (q[0].c + q[n - 1].c) * 0.5f;
    m.lampAt(mid + glm::normalize(vec3(0.442f, 0.589f, 0.638f)) * 900.0f, {1.0f, 0.90f, 0.78f}, 0.34f * 810000, 4000, 40);
    m.lampAt(mid + glm::normalize(vec3(-0.6f, 0.45f, -0.7f)) * 900.0f, {0.42f, 0.48f, 0.95f}, 0.17f * 810000, 4000, 80);
    m.finish();
}
}  // namespace rift
