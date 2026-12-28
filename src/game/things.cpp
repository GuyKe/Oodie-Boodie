#include "game/things.h"

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/husk.h"
#include "game/props.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

const LootDef kLoot[L_COUNT] = {{"ROCK", 1, 0.075f, 1.0f, 15}, {"BONE", 4, 0.07f, 0.6f, 9}, {"SCRAP GEAR", 9, 0.10f, 1.2f, 18}, {"BATTERY", 14, 0.08f, 0.9f, 13}, {"STUFFED TOY", 12, 0.11f, 0.3f, 3}, {"COIN BAG", 25, 0.09f, 0.8f, 14}, {"SPECIMEN JAR", 34, 0.09f, 0.7f, 17},
                                {"GOLD BAR", 40, 0.09f, 1.8f, 16}, {"RUBY", 60, 0.06f, 0.4f, 9}, {"EMERALD", 80, 0.06f, 0.4f, 9}, {"DIAMOND", 120, 0.065f, 0.4f, 9}, {"GOLDEN APE", 220, 0.12f, 2.2f, 19}, {"ALARM CLOCK", 16, 0.08f, 0.6f, 12}, {"BEATING HEART", 300, 0.11f, 1.4f, 5}, {"GLOW STICK", 2, 0.05f, 0.2f, 5}, {"FUSE", 0, 0.08f, 0.9f, 12}};

int rollLoot(int tier, Rng& r) {
    static const float w[4][L_COUNT] = {{30, 10, 18, 14, 14, 9, 3, 2, 0, 0, 0, 0, 9, 0}, {14, 5, 14, 12, 8, 14, 12, 13, 5, 3, 0, 0, 8, 0}, {5, 3, 4, 4, 3, 10, 10, 30, 14, 10, 7, 0, 5, 0}, {0, 0, 0, 0, 0, 5, 3, 34, 18, 16, 20, 4, 0, 0}};
    const float* q = w[std::clamp(tier, 0, 3)];
    float s = 0;
    for (int i = 0; i < L_COUNT; ++i) s += q[i];
    float k = r.f() * s;
    for (int i = 0; i < L_COUNT; ++i) if ((k -= q[i]) < 0) return i;
    return L_ROCK;
}

void drawLoot(Builder& b, int type, float t, uint32_t seed) {
    const Mat gold(M_GOLD, vec3(1), 0.9f, 0.5f), steel(M_METAL, vec3(0.75f), 0.7f, 0.5f);
    Rng r(seed);
    auto gem = [&](const vec3& c, float s) {
        b.gem({0, 0, 0}, 0.055f * s, 0.10f * s, 8, Mat(M_PLAIN, c, 0.35f, 1, 0.55f));
        const float k = 0.5f + 0.5f * std::sin(t * 2.4f + seed % 17);
        b.decal({0, 0, 0}, Y, Z, 0.34f, 0.34f, D_SOFT, c, 0.10f + 0.10f * k, 1);
        b.decal({0, 0, 0}, X, Y, 0.34f, 0.34f, D_SOFT, c, 0.10f + 0.10f * k, 1);
    };
    switch (type) {
    case L_ROCK: b.rock({0, 0, 0}, {0.085f, 0.065f, 0.075f}, seed, Mat(M_ROCK, vec3(0.8f), 0, 0.5f), 1); break;
    case L_BONE:
        b.cyl({-0.09f, 0, 0}, {0.09f, 0, 0}, 0.016f, 0.018f, 8, Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f));
        for (int i = -1; i <= 1; i += 2) for (int k = -1; k <= 1; k += 2) b.sphere({i * 0.1f, k * 0.014f, 0}, vec3(0.024f), Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f), 6, 8);
        break;
    case L_SCRAP: prop::gear(b, 0.10f, steel); break;
    case L_BATTERY:
        b.box({0, 0, 0}, {0.07f, 0.05f, 0.045f}, Mat(M_PLAIN, {0.12f, 0.13f, 0.15f}), 0.01f);
        b.box({0, 0, 0}, {0.071f, 0.022f, 0.046f}, Mat(M_HAZARD, vec3(1), 0, 0.2f), 0.002f);
        for (int i = -1; i <= 1; i += 2) b.cyl({i * 0.04f, 0.05f, 0}, {i * 0.04f, 0.068f, 0}, 0.012f, 0.012f, 8, steel);
        b.box({0.05f, 0.03f, 0.046f}, {0.008f, 0.008f, 0.002f}, Glow({0.3f, 1, 0.4f}, 4), 0.001f);
        break;
    case L_TOY: { auto s = b.at({0, -0.10f, 0}); static const vec3 c[4] = {{0.6f, 0.12f, 0.14f}, {0.35f, 0.3f, 0.55f}, {0.75f, 0.55f, 0.3f}, {0.25f, 0.5f, 0.45f}}; prop::plushie(b, c[seed % 4], 0.26f, r); break; }
    case L_COINS:
        b.lathe({0, -0.08f, 0}, {{0.05f, 0}, {0.085f, 0.03f}, {0.08f, 0.08f}, {0.035f, 0.13f}, {0.05f, 0.165f}, {0, 0.15f}}, 12, Mat(M_FABRIC, {0.55f, 0.4f, 0.2f}, 0, 0.2f));
        b.torus({0, 0.05f, 0}, Y, 0.038f, 0.007f, 12, 5, Mat(M_PLAIN, {0.5f, 0.1f, 0.08f}));
        for (int i = 0; i < 4; ++i) { const float a = i * 1.6f; b.cyl(vec3(std::cos(a) * 0.02f, 0.07f + i * 0.004f, std::sin(a) * 0.02f), vec3(std::cos(a) * 0.022f, 0.078f + i * 0.004f, std::sin(a) * 0.02f), 0.022f, 0.022f, 12, gold); }
        break;
    case L_JAR:
        b.cyl({0, -0.09f, 0}, {0, 0.06f, 0}, 0.055f, 0.055f, 14, Mat(M_PLAIN, {0.2f, 0.75f, 0.35f}, 0.1f, 1, 0.45f));
        b.cyl({0, 0.06f, 0}, {0, 0.09f, 0}, 0.058f, 0.058f, 14, steel);
        b.cyl({0, -0.1f, 0}, {0, -0.085f, 0}, 0.06f, 0.06f, 14, steel);
        b.box({0, -0.01f, 0.055f}, {0.03f, 0.025f, 0.004f}, Mat(M_PLAIN, {0.9f, 0.87f, 0.75f}), 0.002f);
        b.text("04", {0, -0.01f, 0.061f}, X, Y, 0.022f, {0.1f, 0.1f, 0.1f}, 0, 0, true);
        break;
    case L_GOLD: {
        const vec3 lo(0.095f, -0.035f, 0.048f), hi(0.075f, 0.035f, 0.032f);
        for (int i = 0; i < 4; ++i) {
            auto s = b.at({0, 0, 0}, i * 1.5707963f);
            const vec3 l = i % 2 ? vec3(lo.z, lo.y, lo.x) : lo, h = i % 2 ? vec3(hi.z, hi.y, hi.x) : hi;
            b.quad({-l.x, l.y, l.z}, {l.x, l.y, l.z}, {h.x, h.y, h.z}, {-h.x, h.y, h.z}, gold);
        }
        b.quad({-hi.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, -hi.z}, {-hi.x, hi.y, -hi.z}, gold);
        b.quad({-lo.x, lo.y, -lo.z}, {lo.x, lo.y, -lo.z}, {lo.x, lo.y, lo.z}, {-lo.x, lo.y, lo.z}, gold);
        b.text("999.9", {0, hi.y + 0.0015f, 0}, X, -Z, 0.024f, {0.35f, 0.22f, 0.04f}, 0, 0, true);
        break;
    }
    case L_RUBY: gem({1.0f, 0.12f, 0.18f}, 0.95f); break;
    case L_EMERALD: gem({0.15f, 0.95f, 0.35f}, 1.0f); break;
    case L_DIAMOND: gem({0.6f, 0.92f, 1.0f}, 1.15f); break;
    case L_ALARM: {
        const Mat red(M_PLAIN, {0.75f, 0.1f, 0.08f}, 0.25f);
        b.cyl({0, 0, -0.028f}, {0, 0, 0.028f}, 0.062f, 0.062f, 20, red);
        b.torus({0, 0, 0.028f}, Z, 0.058f, 0.007f, 20, 5, steel);
        b.cyl({0, 0, 0.028f}, {0, 0, 0.0295f}, 0.054f, 0.054f, 20, Mat(M_PLAIN, vec3(0.92f, 0.9f, 0.8f)));
        for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f; b.box(vec3(std::sin(a) * 0.045f, std::cos(a) * 0.045f, 0.0305f), {0.0022f, 0.0022f, 0.001f}, Mat(M_PLAIN, vec3(0.05f)), 0); }
        for (int i = 0; i < 2; ++i) { const float a = i ? t * 0.8f : t * 0.07f + 2, l = i ? 0.042f : 0.028f; b.tube({{0, 0, 0.032f}, {std::sin(a) * l, std::cos(a) * l, 0.032f}}, 0.0022f, 4, Mat(M_PLAIN, vec3(0.05f))); }
        for (int i = -1; i <= 1; i += 2) { b.sphere({i * 0.036f, 0.066f, 0}, {0.026f, 0.022f, 0.026f}, steel, 6, 10); b.cyl({i * 0.036f, -0.05f, 0}, {i * 0.05f, -0.078f, 0}, 0.007f, 0.009f, 6, steel); }
        b.tube({{-0.03f, 0.085f, 0}, {0, 0.108f, 0}, {0.03f, 0.085f, 0}}, 0.004f, 5, steel);
        b.cyl({0, 0.06f, 0}, {0, 0.082f, 0}, 0.004f, 0.008f, 6, steel);
        break;
    }
    case L_HEART: {   // it never stopped
        const float k = std::fmod(t, 0.95f), p = 1 + 0.09f * std::exp(-k * 9) + 0.06f * std::exp(-std::fabs(k - 0.24f) * 14);
        const Mat f(M_FLESH, vec3(0.85f, 0.35f, 0.35f), 0, 0.2f), v(M_FLESH, vec3(0.4f, 0.3f, 0.5f), 0, 0.12f), art(M_FLESH, vec3(1, 0.55f, 0.45f), 0, 0.12f);
        b.sphere({0, 0, 0}, vec3(0.078f, 0.088f, 0.066f) * p, f, 10, 14);
        b.sphere({0.022f, -0.05f, 0.012f}, vec3(0.05f, 0.056f, 0.046f) * p, f, 8, 12);
        for (int i = -1; i <= 1; i += 2) b.sphere({i * 0.042f, 0.058f, 0}, vec3(0.04f, 0.034f, 0.036f) * p, v, 7, 10);
        b.tube({{0, 0.06f, 0}, {0.004f, 0.12f, 0}, {0.04f, 0.145f, 0}, {0.075f, 0.12f, -0.01f}}, 0.018f, 8, art);
        b.tube({{-0.03f, 0.07f, 0.01f}, {-0.045f, 0.12f, 0.015f}, {-0.075f, 0.14f, 0.02f}}, 0.013f, 7, v);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; std::vector<vec3> c; for (int j = 0; j <= 5; ++j) { const float u = j / 5.0f, w = a + 0.5f * std::sin(u * 4 + i); c.push_back(vec3(std::cos(w) * 0.081f * std::sin(0.5f + u * 1.9f), 0.075f - u * 0.13f, std::sin(w) * 0.07f * std::sin(0.5f + u * 1.9f)) * p); } b.tube(c, 0.0035f, 4, i % 2 ? v : art); }
        b.decal({0, 0, 0}, Y, Z, 0.55f, 0.55f, D_SOFT, {1, 0.12f, 0.08f}, 0.35f * (p - 0.95f) * 5, 1);
        b.decal({0, 0, 0}, X, Y, 0.55f, 0.55f, D_SOFT, {1, 0.12f, 0.08f}, 0.35f * (p - 0.95f) * 5, 1);
        break;
    }
    case L_GLOW: {
        const Mat cap(M_PLAIN, {0.05f, 0.09f, 0.06f}, 0.2f);
        b.cyl({-0.085f, 0, 0}, {0.085f, 0, 0}, 0.014f, 0.014f, 10, Mat(M_PLAIN, {0.35f, 1.0f, 0.45f}, 0, 0.7f, 0.5f));
        for (int i = -1; i <= 1; i += 2) b.cyl({i * 0.085f, 0, 0}, {i * 0.105f, 0, 0}, 0.017f, 0.017f, 10, cap);
        break;
    }
    case L_FUSE: {   // as long as a hand, warm, and humming
        b.cyl({-0.085f, 0, 0}, {0.085f, 0, 0}, 0.036f, 0.036f, 14, Mat(M_PLAIN, {1.0f, 0.62f, 0.2f}, 0, 1, 0.9f + 0.35f * std::sin(t * 9)));
        for (int i = -1; i <= 1; i += 2) { b.cyl({i * 0.075f, 0, 0}, {i * 0.115f, 0, 0}, 0.045f, 0.045f, 14, Mat(M_GOLD, vec3(0.9f), 0.8f, 0.4f)); b.box({i * 0.135f, 0, 0}, {0.022f, 0.006f, 0.024f}, steel, 0.003f); }
        b.torus({0, 0, 0}, X, 0.039f, 0.006f, 14, 5, Mat(M_HAZARD, vec3(1), 0, 0.1f));
        const float k = 0.75f + 0.25f * std::sin(t * 5);
        b.decal({0, 0, 0}, Y, Z, 0.9f, 0.9f, D_SOFT, {1.0f, 0.5f, 0.12f}, 0.42f * k, 1);
        b.decal({0, 0, 0}, X, Y, 0.6f, 0.6f, D_SOFT, {1.0f, 0.5f, 0.12f}, 0.35f * k, 1);
        break;
    }
    default:   // a small golden ape on a block
        b.box({0, -0.105f, 0}, {0.07f, 0.02f, 0.06f}, Mat(M_WOOD, vec3(0.4f), 0, 0.3f), 0.006f);
        b.sphere({0, 0, 0}, {0.05f, 0.065f, 0.04f}, gold, 8, 12);
        b.sphere({0, 0.085f, 0.008f}, {0.037f, 0.036f, 0.034f}, gold, 7, 10);
        for (int i = -1; i <= 1; i += 2) { b.tube({{i * 0.045f, 0.035f, 0}, {i * 0.085f, -0.02f, 0.01f}, {i * 0.06f, -0.08f, 0.035f}}, 0.017f, 7, gold); b.sphere({i * 0.036f, 0.09f, 0}, vec3(0.012f), gold, 5, 7); b.sphere({i * 0.013f, 0.092f, 0.04f}, vec3(0.006f), Glow({1, 0.2f, 0.1f}, 4), 4, 6); }
        break;
    }
}

void drawHat(Builder& b, int hat, float t) {
    const Mat gold(M_GOLD, vec3(1), 0.9f, 0.5f), steel(M_METAL, vec3(0.8f), 0.7f, 0.5f), black(M_PLAIN, vec3(0.05f));
    switch (hat) {
    case 1:
        b.lathe({0, -0.05f, 0}, {{0.155f, 0}, {0.15f, 0.05f}, {0.115f, 0.10f}, {0.06f, 0.13f}, {0, 0.135f}}, 18, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f));
        b.lathe({0, -0.052f, 0}, {{0.0f, 0.0f}, {0.185f, 0.0f}, {0.185f, 0.012f}, {0.15f, 0.018f}}, 18, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f));
        b.box({0, 0.045f, 0}, {0.018f, 0.045f, 0.12f}, Mat(M_PLAIN, {0.85f, 0.55f, 0.05f}, 0.1f), 0.015f);
        b.box({0, -0.045f, 0.175f}, {0.09f, 0.008f, 0.05f}, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f), 0.008f);
        break;
    case 2:
        b.cyl({0, -0.03f, 0}, {0, 0.26f, 0}, 0.095f, 0.004f, 18, Mat(M_PLAIN, {0.95f, 0.2f, 0.45f}), false);
        for (int i = 0; i < 3; ++i) b.torus({0, 0.0f + i * 0.075f, 0}, Y, 0.087f - i * 0.024f, 0.008f, 18, 5, Mat(M_PLAIN, i % 2 ? vec3(1, 0.9f, 0.3f) : vec3(0.3f, 0.85f, 1.0f), 0, 1, 0.4f));
        b.sphere({0, 0.265f, 0}, vec3(0.026f), Glow({1, 0.9f, 0.4f}, 1.5f), 6, 8);
        break;
    case 3:
        b.torus({0, -0.10f, 0}, Z, 0.165f, 0.016f, 20, 7, black, 3.1416f);
        for (int i = -1; i <= 1; i += 2) { b.cyl({i * 0.145f, -0.11f, 0}, {i * 0.195f, -0.11f, 0}, 0.062f, 0.055f, 16, black); b.torus({i * 0.196f, -0.11f, 0}, X, 0.04f, 0.006f, 16, 5, Glow({0.2f, 0.8f, 1.0f}, 3)); }
        break;
    case 4:
        b.cyl({0, -0.05f, 0}, {0, 0.05f, 0}, 0.115f, 0.115f, 18, Mat(M_FABRIC, vec3(1), 0, 0.3f), false);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; b.sphere({std::cos(a) * 0.075f, 0.1f, std::sin(a) * 0.075f}, vec3(0.075f, 0.065f, 0.075f), Mat(M_FABRIC, vec3(1), 0, 0.3f), 6, 9); }
        b.sphere({0, 0.13f, 0}, vec3(0.08f), Mat(M_FABRIC, vec3(1), 0, 0.3f), 6, 9);
        break;
    case 5:
        b.lathe({0, -0.04f, 0}, {{0, 0}, {0.2f, 0}, {0.21f, 0.014f}, {0.125f, 0.016f}, {0.12f, 0.12f}, {0.135f, 0.24f}, {0, 0.24f}}, 22, Mat(M_FABRIC, vec3(0.09f), 0, 0.3f));
        b.torus({0, 0.0f, 0}, Y, 0.122f, 0.017f, 20, 6, Mat(M_FABRIC, {0.6f, 0.05f, 0.08f}, 0, 0.3f));
        break;
    case 6:
        b.torus({0, -0.06f, 0}, Y, 0.145f, 0.018f, 20, 6, Mat(M_FABRIC, {0.75f, 0.35f, 0.1f}, 0, 0.3f));
        b.cyl({0, -0.05f, 0.14f}, {0, -0.045f, 0.2f}, 0.05f, 0.058f, 14, steel);
        b.cyl({0, -0.0448f, 0.2f}, {0, -0.0446f, 0.203f}, 0.047f, 0.047f, 14, Glow({1, 0.95f, 0.75f}, 6));
        break;
    case 7: { const float y = 0.13f + 0.012f * std::sin(t * 2.0f); b.torus({0, y, 0}, glm::normalize(vec3(0.08f, 1, -0.12f)), 0.12f, 0.013f, 26, 7, Glow({1.0f, 0.88f, 0.45f}, 4)); b.decal({0, y, 0}, Y, Z, 0.5f, 0.5f, D_SOFT, {1.0f, 0.85f, 0.4f}, 0.25f, 1); break; }
    case 8:
        b.lathe({0, -0.04f, 0}, {{0.115f, 0}, {0.125f, 0.03f}, {0.128f, 0.07f}}, 20, gold);
        b.lathe({0, -0.04f, 0}, {{0.12f, 0.07f}, {0.115f, 0.03f}, {0.107f, 0}}, 20, gold);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.0472f; const vec3 d(std::sin(a), 0, std::cos(a)); auto s = b.at(d * 0.122f, a); b.cyl({0, 0.02f, 0}, {0, 0.115f, 0.004f}, 0.03f, 0.004f, 5, gold); b.sphere({0, 0.12f, 0.004f}, vec3(0.012f), gold, 5, 7); b.gem({0, -0.005f, 0.01f}, 0.015f, 0.026f, 6, Glow(i % 2 ? vec3(1, 0.1f, 0.2f) : vec3(0.2f, 0.6f, 1.0f), 0.8f)); }
        break;
    case 9:
        b.torus({0, -0.09f, 0}, Z, 0.155f, 0.012f, 20, 6, black, 3.1416f);
        for (int i = -1; i <= 1; i += 2) { b.sphere({i * 0.115f, 0.07f, 0}, {0.062f, 0.066f, 0.03f}, Mat(M_FABRIC, {0.55f, 0.08f, 0.1f}, 0, 0.2f), 8, 12); b.sphere({i * 0.115f, 0.068f, 0.016f}, {0.036f, 0.04f, 0.02f}, Mat(M_FABRIC, {0.8f, 0.45f, 0.4f}, 0, 0.2f), 6, 9); }
        break;
    case 10: {   // the early access cap
        const Mat teal(M_FABRIC, {0.05f, 0.5f, 0.52f}, 0, 0.3f);
        b.lathe({0, -0.055f, 0}, {{0.15f, 0}, {0.147f, 0.05f}, {0.11f, 0.105f}, {0.05f, 0.13f}, {0, 0.135f}}, 20, teal);
        b.torus({0, -0.052f, 0}, Y, 0.15f, 0.011f, 22, 6, gold);
        b.box({0, -0.05f, 0.18f}, {0.09f, 0.008f, 0.06f}, gold, 0.008f);
        b.sphere({0, 0.14f, 0}, vec3(0.018f), gold, 6, 8);
        b.box({0, 0.01f, 0.142f}, {0.07f, 0.03f, 0.006f}, black, 0.004f);
        b.text("EARLY", {0, 0.01f, 0.151f}, X, Y, 0.038f, {1.0f, 0.8f, 0.25f}, 2.0f);
        break;
    }
    case 11: {   // a mask cut from bone, worn on the forehead: only for those who lived through night five
        auto s = b.at({0, -0.055f, 0.105f}, 0, -0.55f);
        const Mat bone(M_PLAIN, {0.86f, 0.8f, 0.64f}, 0.05f), pit(M_PLAIN, vec3(0.01f));
        b.sphere({0, 0, 0}, {0.095f, 0.115f, 0.045f}, bone, 9, 14);
        for (int i = -1; i <= 1; i += 2) { b.sphere({i * 0.038f, 0.012f, 0.032f}, {0.026f, 0.032f, 0.018f}, pit, 7, 10); b.sphere({i * 0.038f, 0.010f, 0.047f}, vec3(0.006f), Glow({1.0f, 0.25f, 0.1f}, 5), 5, 7); }
        b.box({0, -0.062f, 0.036f}, {0.045f, 0.005f, 0.012f}, pit, 0.002f);
        for (int i = -3; i <= 3; ++i) b.box({i * 0.012f, -0.062f, 0.046f}, {0.0022f, 0.014f, 0.003f}, pit, 0);
        b.tube({{0.02f, 0.10f, 0.03f}, {0.028f, 0.06f, 0.044f}, {0.015f, 0.035f, 0.046f}}, 0.0025f, 4, Mat(M_PLAIN, {0.3f, 0.02f, 0.02f}));
        break;
    }
    default: break;
    }
}
void drawBadge(Builder& b) {
    b.cyl({0, 0, -0.01f}, {0, 0, 0.008f}, 0.048f, 0.048f, 20, Mat(M_GOLD, vec3(1), 0.9f, 0.5f));
    b.cyl({0, 0, 0.008f}, {0, 0, 0.011f}, 0.037f, 0.037f, 20, Mat(M_PLAIN, {0.04f, 0.3f, 0.34f}));
    b.text("EA", {0, 0.004f, 0.013f}, X, Y, 0.034f, {1.0f, 0.85f, 0.3f}, 2.2f);
    b.text("EARLY ACCESS", {0, -0.066f, 0.014f}, X, Y, 0.017f, {1.0f, 0.85f, 0.3f}, 1.8f);
}

// ---------------------------------------------------------------------------------------------- items
void Items::fill(const Map& m, Rng& r) {
    list.clear();
    for (size_t i = 0; i < m.loot.size(); ++i) {
        if (!r.chance(0.85f)) continue;
        Item it;
        it.type = rollLoot(m.loot[i].tier, r);
        it.pos = m.loot[i].pos + vec3(0, kLoot[it.type].radius + 0.02f, 0);
        it.rot = glm::angleAxis(r.range(0, 6.28f), Y);
        it.spot = (int)i;
        it.seed = r.next() | 1u;
        it.room = m.roomAt(it.pos);
        it.rest = false;
        list.push_back(it);
    }
}
void Items::update(float dt, const CollisionWorld& w, const Map& m, std::vector<Bang>& bangs, std::vector<GameEvent>* ev) {
    for (size_t i = 0; i < list.size(); ++i) {
        Item& it = list[i];
        if (it.ring > 0) {   // wound up
            const float was = it.ring;
            it.ring = std::max(0.0f, it.ring - dt);
            const bool loud = it.ring < kRing;
            if (std::floor(was / 0.45f) != std::floor(it.ring / 0.45f)) {
                if (loud) bangs.push_back({it.pos, 30, true});
                if (ev) sfx(*ev, loud ? SND_BELL : SND_CLICK, it.pos, loud ? 0.9f : 0.35f, loud ? 2.1f : 1.8f);
            }
        }
        if (it.type == L_ALARM && it.ring <= 0 && it.spent) it.type = L_SCRAP;   // it rang itself to pieces
        if (it.held >= 0 || it.rest) continue;
        const float hit = ballStep(dt, w, it.pos, it.vel, kLoot[it.type].radius, 0.35f, it.rest);
        if (hit > 1.0f && it.thrown) bangs.push_back({it.pos, kLoot[it.type].noise * std::min(1.4f, 0.35f + hit * 0.16f)});
        if (it.rest) it.thrown = false;
        const float s = glm::length(it.spin);
        if (s > 1e-3f) { it.rot = glm::normalize(glm::angleAxis(s * dt, it.spin / s) * it.rot); it.spin *= hit > 0 ? 0.6f : 0.995f; }
        if (it.pos.y < -3) { it.pos.y = 0.3f; it.vel = vec3(0); it.rest = true; }
        it.room = m.roomAt(it.pos);
    }
}
int Items::nearest(const vec3& p, float reach) const {
    int best = -1;
    float bd = reach;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].held >= 0) continue;
        const float d = glm::length(list[i].pos - p) - kLoot[list[i].type].radius;
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}
void Items::draw(Builder& b, const std::vector<uint8_t>& vis, const vec3& eye, float t) const {
    for (const Item& it : list) {
        if (it.held < 0 && it.room >= 0 && it.room < (int)vis.size() && !vis[it.room]) continue;
        const float d = glm::length(it.pos - eye);
        if (it.held < 0 && d > 26) continue;
        auto s = b.with(glm::translate(glm::mat4(1), it.pos) * glm::mat4_cast(it.rot));
        drawLoot(b, it.type, t, it.seed);
        if (it.held < 0 && it.type >= L_COINS && d < 12) {   // valuables twinkle
            const float k = std::pow(std::max(0.0f, std::sin(t * 1.7f + it.seed % 23)), 14.0f);
            if (k > 0.02f) { auto q = b.with(glm::inverse(b.xf)); b.billboard(it.pos + vec3(0, 0.05f, 0), eye, 0.16f * k, D_SPARK, {1, 0.95f, 0.8f}, 0.9f, 1); }
        }
    }
}
