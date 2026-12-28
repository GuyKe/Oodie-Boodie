#include "game/props.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::vec2;
using glm::vec3;

namespace prop {
const Mat Steel(M_METAL, vec3(0.78f), 0.7f, 1), Dark(M_METAL, vec3(0.32f, 0.34f, 0.36f), 0.5f, 1), Black(M_RUBBER, vec3(0.14f), 0, 0.5f), White(M_PLAIN, vec3(0.92f)), Rubber(M_RUBBER, vec3(0.22f), 0, 0.5f),
    Wood(M_WOOD, vec3(1), 0, 1), Rust(M_RUST, vec3(1), 0.2f, 1), Yellow(M_PLAIN, vec3(0.92f, 0.68f, 0.12f)), Red(M_PLAIN, vec3(0.75f, 0.12f, 0.1f)), Green(M_PLAIN, vec3(0.2f, 0.5f, 0.28f)), Blue(M_PLAIN, vec3(0.18f, 0.36f, 0.62f)),
    Card(M_CARDBOARD, vec3(1), 0, 0), Glass(M_PLAIN, vec3(0.6f, 0.8f, 0.85f), 0.2f);
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static vec3 hue(Rng& r) { static const vec3 c[8] = {{0.8f, 0.2f, 0.15f}, {0.2f, 0.45f, 0.7f}, {0.9f, 0.7f, 0.2f}, {0.25f, 0.6f, 0.35f}, {0.85f, 0.85f, 0.8f}, {0.5f, 0.3f, 0.55f}, {0.9f, 0.45f, 0.15f}, {0.3f, 0.32f, 0.35f}}; return c[r.i(8)]; }
static void glassBox(Builder& b, const vec3& c, const vec3& h, float alpha = 1.0f, bool collide = true) {
    b.decal(c + Z * h.z, Z, Y, h.x * 2, h.y * 2, D_GLASS, vec3(1), alpha, 4);
    b.decal(c - Z * h.z, -Z, Y, h.x * 2, h.y * 2, D_GLASS, vec3(1), alpha, 4);
    b.decal(c + X * h.x, X, Y, h.z * 2, h.y * 2, D_GLASS, vec3(1), alpha, 4);
    b.decal(c - X * h.x, -X, Y, h.z * 2, h.y * 2, D_GLASS, vec3(1), alpha, 4);
    if (collide) b.cbox(c, h);
}
static void shadow(Builder& b, float w, float d, float a = 0.9f) { b.decal({0, 0.006f, 0}, Y, -Z, w, d, D_SHADOW, vec3(1), a); }

void crate(Builder& b, float s, Rng& r) {
    const float h = s / 2;
    const Mat w(M_WOOD, vec3(0.85f, 0.8f, 0.72f), 0, 0.9f), e(M_WOOD, vec3(0.65f, 0.6f, 0.52f), 0, 0.7f);
    shadow(b, s * 1.7f, s * 1.7f);
    b.solid({0, h, 0}, vec3(h * 0.94f, h * 0.94f, h * 0.94f), w, 0.01f);
    const float t = s * 0.055f;
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) {
            b.box({i * (h - t), h, j * (h - t)}, {t, h, t}, e, 0.008f);
            b.box({i * (h - t), h + j * (h - t), 0}, {t, t, h - 2 * t}, e, 0.008f);
            b.box({0, h + j * (h - t), i * (h - t)}, {h - 2 * t, t, t}, e, 0.008f);
        }
    if (r.chance(0.5f)) { static const char* n[5] = {"FRAGILE", "SECTOR 9", "BANANAS", "TOY PARTS", "DO NOT SHAKE"}; b.text(n[r.i(5)], {0, h, h * 0.95f}, X, Y, s * 0.08f, vec3(0.12f, 0.1f, 0.08f), 0, 0, true); }
}
void boxes(Builder& b, Rng& r) {
    shadow(b, 1.6f, 1.4f);
    float x = -0.35f;
    for (int i = 0; i < 3; ++i) {
        const float w = r.range(0.2f, 0.32f), h = r.range(0.15f, 0.27f), d = r.range(0.2f, 0.28f);
        const vec3 p{i == 2 ? r.range(-0.12f, 0.12f) : x + w * 0.5f, i == 2 ? 0.0f : h, r.range(-0.08f, 0.08f)};
        static float top;
        if (i == 0) top = 0;
        auto s = b.at(i == 2 ? vec3(p.x, top + h, p.z) : p, r.range(-0.25f, 0.25f));
        b.solid({0, 0, 0}, {w, h, d}, Card, 0.01f);
        if (i < 2) top = std::max(top, h * 2);
        x += w * 2 + 0.05f;
    }
}
void barrel(Builder& b, const vec3& col, bool hazard) {
    shadow(b, 1.0f, 1.0f);
    const Mat m(hazard ? M_PLAIN : M_RUST, col, 0.3f, 1);
    b.lathe({0, 0, 0}, {{0.27f, 0}, {0.29f, 0.02f}, {0.29f, 0.28f}, {0.305f, 0.3f}, {0.29f, 0.32f}, {0.29f, 0.58f}, {0.305f, 0.6f}, {0.29f, 0.62f}, {0.29f, 0.88f}, {0.27f, 0.9f}, {0.26f, 0.88f}, {0.0f, 0.88f}}, 16, m);
    b.cyl({0.12f, 0.87f, 0.05f}, {0.12f, 0.905f, 0.05f}, 0.035f, 0.035f, 8, Dark);
    if (hazard) b.decal({0, 0.45f, 0.295f}, Z, Y, 0.26f, 0.26f, D_POSTER_BIO);
    b.cbox({0, 0.45f, 0}, {0.24f, 0.45f, 0.24f});
}
void pallet(Builder& b) {
    for (int i = 0; i < 5; ++i) b.box({0, 0.12f, -0.48f + i * 0.24f}, {0.6f, 0.012f, 0.09f}, Wood, 0.004f);
    for (int i = -1; i <= 1; ++i) b.box({i * 0.52f, 0.055f, 0}, {0.05f, 0.05f, 0.56f}, Wood, 0.006f);
    b.cbox({0, 0.066f, 0}, {0.6f, 0.066f, 0.57f});
}
void rack(Builder& b, float w, float h, Rng& r) {
    shadow(b, w * 1.15f, 2.0f, 0.8f);
    const Mat up(M_PLAIN, {0.16f, 0.3f, 0.52f}, 0.3f), beam(M_PLAIN, {0.85f, 0.42f, 0.1f}, 0.2f);
    for (int i = -1; i <= 1; i += 2)
        for (int j = -1; j <= 1; j += 2) b.solid({i * w / 2, h / 2, j * 0.5f}, {0.045f, h / 2, 0.045f}, up, 0.008f);
    for (int i = -1; i <= 1; i += 2) for (float y = 0.4f; y < h - 0.5f; y += 0.9f) b.tube({{i * w / 2, y, -0.48f}, {i * w / 2, y + 0.45f, 0.48f}}, 0.014f, 4, up);
    int lev = 0;
    for (float y = 1.25f; y < h; y += 1.35f, ++lev) {
        for (int j = -1; j <= 1; j += 2) b.box({0, y - 0.07f, j * 0.52f}, {w / 2, 0.06f, 0.025f}, beam, 0.008f);
        b.solid({0, y - 0.015f, 0}, {w / 2 - 0.03f, 0.018f, 0.5f}, Mat(M_WOOD, vec3(0.75f)), 0.004f);
        for (float x = -w / 2 + 0.55f; x < w / 2 - 0.4f; x += 1.0f) {
            if (r.chance(0.25f)) continue;
            const float px = x + r.range(-0.06f, 0.06f), turn = r.range(-0.12f, 0.12f);
            auto s = b.at({px, y, 0}, turn);
            const float hh = r.range(0.2f, 0.42f);
            if (r.chance(0.6f)) b.solid({0, hh, 0}, {0.4f, hh, 0.36f}, Card, 0.01f);
            else if (r.chance(0.5f)) crate(b, 0.75f, r);
            else { b.box({0, 0.22f, 0}, {0.38f, 0.22f, 0.3f}, Mat(M_PLAIN, hue(r)), 0.03f); b.box({0, 0.45f, 0}, {0.41f, 0.025f, 0.33f}, Dark, 0.01f); b.cbox({0, 0.23f, 0}, {0.4f, 0.24f, 0.32f}); }
        }
    }
    for (float x = -w / 2 + 0.6f; x < w / 2 - 0.4f; x += 1.1f) if (r.chance(0.7f)) { auto s = b.at({x, 0, 0}); if (r.chance(0.5f)) crate(b, 0.8f, r); else barrel(b, hue(r) * 0.8f); }
}
void shelf(Builder& b, float w, float h, Rng& r, int kind) {
    shadow(b, w * 1.2f, 0.9f);
    const Mat m = kind == 0 ? Mat(M_WOOD, vec3(0.7f), 0, 1) : Mat(M_METAL, vec3(0.55f, 0.58f, 0.6f), 0.5f);
    for (int i = -1; i <= 1; i += 2) b.box({i * w / 2, h / 2, 0}, {0.02f, h / 2, 0.19f}, m, 0.005f);
    b.box({0, h / 2, -0.18f}, {w / 2, h / 2, 0.008f}, m, 0.002f);
    b.cbox({0, h / 2, 0}, {w / 2, h / 2, 0.19f});
    for (float y = 0.08f; y < h; y += 0.42f) {
        b.box({0, y, 0}, {w / 2 - 0.02f, 0.015f, 0.185f}, m, 0.004f);
        if (y > h - 0.3f) break;
        for (float x = -w / 2 + 0.07f; x < w / 2 - 0.06f;) {
            if (kind == 0) {
                const float t = r.range(0.018f, 0.04f), bh = r.range(0.11f, 0.16f);
                if (r.chance(0.88f)) b.box({x, y + 0.015f + bh, 0.02f}, {t, bh, 0.11f}, Mat(M_PLAIN, hue(r) * r.range(0.5f, 0.9f)), 0.004f);
                x += t * 2 + 0.004f;
            } else if (kind == 1) {
                const vec3 c = r.chance(0.5f) ? vec3(0.4f, 0.8f, 0.3f) : r.chance(0.5f) ? vec3(0.9f, 0.5f, 0.15f) : vec3(0.3f, 0.6f, 0.8f);
                if (r.chance(0.8f)) { b.cyl({x, y + 0.02f, 0.03f}, {x, y + 0.2f, 0.03f}, 0.05f, 0.05f, 8, Mat(M_PLAIN, c, 0, 1, 0.35f)); b.cyl({x, y + 0.2f, 0.03f}, {x, y + 0.23f, 0.03f}, 0.053f, 0.053f, 8, Dark); }
                x += 0.13f;
            } else if (kind == 2) { if (r.chance(0.8f)) { auto s = b.at({x + 0.08f, y + 0.015f, 0.02f}, r.range(-0.4f, 0.4f)); plushie(b, hue(r), 0.28f, r); } x += 0.24f; }
            else {
                const int q = r.i(4);
                if (q == 0) b.box({x + 0.05f, y + 0.08f, 0.02f}, {0.07f, 0.06f, 0.12f}, Mat(M_PLAIN, hue(r)), 0.01f);
                else if (q == 1) b.cyl({x + 0.05f, y + 0.02f, 0}, {x + 0.05f, y + 0.24f, 0}, 0.06f, 0.06f, 8, Mat(M_PLAIN, hue(r), 0.2f));
                else if (q == 2) { auto s = b.at({x + 0.06f, y + 0.07f, 0.03f}, 0.3f, 1.57f); gear(b, 0.07f, Steel); }
                x += 0.19f;
            }
        }
    }
}
void monitor(Builder& b, const vec3& c, float w, bool broken) {
    const float h = w * 0.62f;
    b.box({0, 0.012f, 0}, {w * 0.24f, 0.012f, 0.09f}, Dark, 0.006f);
    b.box({0, 0.09f, -0.02f}, {0.025f, 0.09f, 0.015f}, Dark, 0.006f);
    b.box({0, 0.12f + h / 2, 0}, {w / 2, h / 2, 0.025f}, Mat(M_PLAIN, vec3(0.13f)), 0.01f);
    b.box({0, 0.12f + h / 2, 0.022f}, {w / 2 - 0.02f, h / 2 - 0.02f, 0.005f}, broken ? Mat(M_PLAIN, vec3(0.05f), 0.5f) : Mat(M_PLAIN, c * 0.35f, 0, 1, 1.6f), 0.002f);
    const vec3 o(0, 0.12f + h / 2, 0.0285f);
    if (broken) b.decal(o, Z, Y, w * 0.8f, h * 0.9f, D_CRACK, vec3(1), 1);
    else for (int i = 0; i < 6; ++i) b.decal(o + vec3(-w * 0.12f + (i % 3) * w * 0.05f, h * (0.3f - 0.12f * i), 0), Z, Y, w * (0.62f - 0.13f * (i % 3)), h * 0.05f, D_SOFT, c, 1, 1);
}
void desk(Builder& b, Rng& r) {
    shadow(b, 2.2f, 1.4f);
    b.solid({0, 0.72f, 0}, {0.8f, 0.025f, 0.38f}, Mat(M_WOOD, vec3(0.75f), 0, 1.2f), 0.01f);
    b.solid({-0.55f, 0.35f, 0}, {0.22f, 0.345f, 0.34f}, Mat(M_METAL, vec3(0.5f, 0.52f, 0.54f), 0.4f), 0.012f);
    for (int i = 0; i < 3; ++i) { b.box({-0.55f, 0.14f + i * 0.22f, 0.345f}, {0.2f, 0.1f, 0.01f}, Mat(M_METAL, vec3(0.6f), 0.4f), 0.006f); b.box({-0.55f, 0.18f + i * 0.22f, 0.36f}, {0.05f, 0.01f, 0.012f}, Dark, 0.004f); }
    for (int j = -1; j <= 1; j += 2) b.box({0.74f, 0.35f, j * 0.33f}, {0.025f, 0.35f, 0.025f}, Dark, 0.006f);
    b.box({0.1f, 0.45f, -0.35f}, {0.62f, 0.24f, 0.01f}, Mat(M_METAL, vec3(0.5f), 0.4f), 0.004f);
    { auto s = b.at({0.12f, 0.745f, -0.12f}, r.range(-0.2f, 0.2f)); const vec3 screen = r.chance(0.5f) ? vec3(0.3f, 0.9f, 0.5f) : vec3(0.35f, 0.65f, 1.0f); const bool broken = r.chance(0.4f); monitor(b, screen, 0.48f, broken); }
    b.box({0.12f, 0.755f, 0.17f}, {0.19f, 0.012f, 0.065f}, Mat(M_RUBBER, vec3(0.25f), 0, 0.3f), 0.005f);
    b.cyl({0.55f, 0.745f, 0.1f}, {0.55f, 0.84f, 0.1f}, 0.038f, 0.042f, 10, Mat(M_PLAIN, hue(r)));
    b.decal({-0.4f, 0.747f, 0.05f}, Y, vec3(0.3f, 0, -1), 0.42f, 0.42f, D_PAPER);
}
void chair(Builder& b, const vec3& col) {
    shadow(b, 0.9f, 0.9f);
    for (int i = 0; i < 5; ++i) { const float a = i * 1.2566f; b.tube({{0, 0.1f, 0}, {std::cos(a) * 0.26f, 0.06f, std::sin(a) * 0.26f}}, 0.018f, 5, Dark); b.sphere({std::cos(a) * 0.26f, 0.03f, std::sin(a) * 0.26f}, vec3(0.03f), Black, 4, 6); }
    b.cyl({0, 0.08f, 0}, {0, 0.42f, 0}, 0.025f, 0.025f, 8, Steel);
    b.box({0, 0.45f, 0}, {0.23f, 0.04f, 0.22f}, Mat(M_FABRIC, col, 0, 0.4f), 0.03f);
    b.box({0, 0.6f, -0.23f}, {0.03f, 0.14f, 0.012f}, Dark, 0.004f);
    b.box({0, 0.82f, -0.22f}, {0.21f, 0.2f, 0.035f}, Mat(M_FABRIC, col, 0, 0.4f), 0.03f);
    b.cbox({0, 0.3f, 0}, {0.22f, 0.2f, 0.22f});
    b.cbox({0, 0.8f, -0.22f}, {0.2f, 0.2f, 0.04f});
}
void stool(Builder& b, const vec3& col) {
    shadow(b, 0.7f, 0.7f);
    b.cyl({0, 0, 0}, {0, 0.03f, 0}, 0.17f, 0.15f, 12, Steel);
    b.cyl({0, 0.03f, 0}, {0, 0.5f, 0}, 0.025f, 0.025f, 8, Steel);
    b.cyl({0, 0.5f, 0}, {0, 0.56f, 0}, 0.17f, 0.17f, 14, Mat(M_FABRIC, col, 0, 0.4f));
    b.cbox({0, 0.28f, 0}, {0.14f, 0.28f, 0.14f});
}
void cabinet(Builder& b, Rng& r) {
    shadow(b, 0.9f, 1.1f);
    const vec3 c = r.chance(0.5f) ? vec3(0.5f, 0.55f, 0.5f) : vec3(0.6f, 0.58f, 0.52f);
    b.solid({0, 0.66f, 0}, {0.24f, 0.66f, 0.3f}, Mat(M_METAL, c, 0.4f), 0.012f);
    for (int i = 0; i < 4; ++i) {
        const float out = r.chance(0.2f) ? 0.16f : 0;
        b.box({0, 0.18f + i * 0.32f, 0.3f + out / 2}, {0.215f, 0.14f, 0.012f + out / 2}, Mat(M_METAL, c * 1.1f, 0.4f), 0.006f);
        b.box({0, 0.22f + i * 0.32f, 0.325f + out}, {0.06f, 0.012f, 0.014f}, Dark, 0.004f);
        b.box({0, 0.12f + i * 0.32f, 0.315f + out}, {0.05f, 0.025f, 0.003f}, White, 0.001f);
    }
}
void lockers(Builder& b, int n, const vec3& col, Rng& r) {
    const float w = 0.42f;
    { auto s = b.at({0, 0, 0}); shadow(b, n * w + 0.6f, 1.2f); }
    b.cbox({0, 0.95f, 0}, {n * w / 2, 0.95f, 0.25f});
    for (int i = 0; i < n; ++i) {
        const float x = (i - (n - 1) / 2.0f) * w;
        const bool open = r.chance(0.14f);
        const Mat m(M_METAL, col * r.range(0.85f, 1.05f), 0.3f);
        b.box({x, 0.95f, -0.01f}, {w / 2 - 0.004f, 0.95f, 0.24f}, open ? Dark : m, 0.01f);
        auto s = b.at({x - w / 2 + 0.01f, 0.95f, 0.24f}, open ? -1.25f : 0.0f);
        b.box({w / 2 - 0.01f, 0, 0}, {w / 2 - 0.014f, 0.92f, 0.012f}, m, 0.006f);
        b.box({w / 2 - 0.01f, 0.68f, 0.012f}, {0.12f, 0.1f, 0.004f}, Mat(M_VENT, col, 0.3f).fit(), 0.001f);
        b.box({w - 0.07f, 0, 0.022f}, {0.012f, 0.06f, 0.014f}, Steel, 0.004f);
        if (r.chance(0.25f)) b.decal({w / 2, 0.2f, 0.014f}, Z, Y, 0.24f, 0.24f, D_SOFT + 19 + r.i(8));
    }
}
void bench(Builder& b, float w) {
    shadow(b, w * 1.2f, 0.9f);
    for (int i = -1; i <= 1; ++i) b.box({0, 0.43f, i * 0.13f}, {w / 2, 0.02f, 0.055f}, Wood, 0.008f);
    for (int i = -1; i <= 1; i += 2) { b.box({i * (w / 2 - 0.2f), 0.2f, 0}, {0.025f, 0.2f, 0.15f}, Dark, 0.008f); b.box({i * (w / 2 - 0.2f), 0.02f, 0}, {0.04f, 0.02f, 0.2f}, Dark, 0.008f); }
    b.cbox({0, 0.225f, 0}, {w / 2, 0.225f, 0.19f});
}
void table(Builder& b, float w, float d, const Mat& top) {
    shadow(b, w * 1.3f, d * 1.5f);
    b.solid({0, 0.74f, 0}, {w / 2, 0.025f, d / 2}, top, 0.012f);
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) b.solid({i * (w / 2 - 0.07f), 0.36f, j * (d / 2 - 0.07f)}, {0.025f, 0.36f, 0.025f}, Dark, 0.006f);
}
void diner(Builder& b, Rng& r) {
    table(b, 2.0f, 0.8f, Mat(M_PLAIN, {0.78f, 0.8f, 0.76f}, 0.1f));
    for (int j = -1; j <= 1; j += 2) { auto s = b.at({0, 0, j * 0.72f}); bench(b, 1.8f); }
    for (int i = 0; i < 4; ++i) {
        if (r.chance(0.35f)) continue;
        auto s = b.at({-0.6f + (i % 2) * 1.2f, 0.765f, i < 2 ? 0.18f : -0.18f}, r.range(-0.3f, 0.3f));
        b.box({0, 0.01f, 0}, {0.2f, 0.01f, 0.14f}, Mat(M_PLAIN, hue(r) * 0.8f), 0.006f);
        b.lathe({-0.05f, 0.02f, 0}, {{0.03f, 0}, {0.08f, 0.012f}, {0.085f, 0.018f}, {0.0f, 0.008f}}, 12, White);
        b.sphere({-0.05f, 0.035f, 0}, {0.04f, 0.02f, 0.035f}, Mat(M_FLESH, vec3(0.8f), 0, 0.3f), 4, 7);
        b.cyl({0.12f, 0.02f, 0.03f}, {0.12f, 0.11f, 0.03f}, 0.026f, 0.032f, 8, Mat(M_PLAIN, hue(r)));
    }
}
void vending(Builder& b, const vec3& col, const std::string& name) {
    shadow(b, 1.4f, 1.3f);
    b.solid({0, 0.95f, 0}, {0.46f, 0.95f, 0.38f}, Mat(M_PLAIN, col * 0.8f, 0.2f), 0.03f);
    b.box({-0.08f, 1.05f, 0.375f}, {0.33f, 0.6f, 0.012f}, Mat(M_PLAIN, vec3(0.75f, 0.85f, 0.95f), 0, 1, 1.1f), 0.004f);
    Rng r(99);
    for (int y = 0; y < 5; ++y) {
        b.box({-0.08f, 0.53f + y * 0.23f, 0.39f}, {0.32f, 0.006f, 0.025f}, Steel, 0.002f);
        for (int x = 0; x < 6; ++x) { const vec3 c(-0.35f + x * 0.108f, 0.54f + y * 0.23f, 0.4f); const Mat m(M_PLAIN, hue(r), 0.2f, 1, 0.3f); if (y % 2) b.cyl(c, c + vec3(0, 0.12f, 0), 0.032f, 0.032f, 8, m); else b.box(c + vec3(0, 0.065f, 0), {0.037f, 0.06f, 0.012f}, m, 0.006f); }
    }
    b.box({0.36f, 1.1f, 0.385f}, {0.065f, 0.3f, 0.01f}, Dark, 0.004f);
    b.box({0.36f, 1.28f, 0.397f}, {0.045f, 0.04f, 0.004f}, Glow({0.3f, 1, 0.5f}, 2), 0.001f);
    for (int i = 0; i < 9; ++i) b.box({0.335f + (i % 3) * 0.025f, 1.17f - (i / 3) * 0.03f, 0.397f}, {0.008f, 0.01f, 0.004f}, White, 0.001f);
    b.box({-0.08f, 0.26f, 0.38f}, {0.26f, 0.09f, 0.01f}, Black, 0.004f);
    b.box({0, 1.77f, 0.385f}, {0.43f, 0.09f, 0.01f}, Mat(M_PLAIN, col, 0, 1, 0.9f), 0.004f);
    b.text(name, {0, 1.77f, 0.398f}, X, Y, 0.09f, vec3(1), 1.5f);
}
void arcade(Builder& b, const vec3& col, const std::string& name) {
    shadow(b, 1.2f, 1.4f);
    const Mat side(M_PLAIN, col * 0.7f, 0.1f);
    b.solid({0, 0.5f, 0}, {0.33f, 0.5f, 0.32f}, side, 0.02f);
    b.box({0, 1.3f, -0.12f}, {0.33f, 0.4f, 0.2f}, side, 0.02f);
    b.cbox({0, 1.3f, -0.1f}, {0.33f, 0.4f, 0.22f});
    b.box({0, 1.76f, 0.02f}, {0.33f, 0.09f, 0.3f}, side, 0.02f);
    b.box({0, 1.76f, 0.32f}, {0.31f, 0.075f, 0.006f}, Mat(M_PLAIN, col, 0, 1, 1.6f), 0.002f);
    b.text(name, {0, 1.76f, 0.33f}, X, Y, 0.065f, vec3(1), 2);
    { auto s = b.at({0, 1.3f, 0.085f}, 0, -0.18f); b.box({0, 0, 0}, {0.28f, 0.24f, 0.01f}, Mat(M_PLAIN, vec3(0.05f, 0.05f, 0.14f), 0, 1, 1.2f), 0.004f); Rng r((uint32_t)name.size() * 77u); for (int i = 0; i < 12; ++i) { const float sx = r.range(-0.22f, 0.22f), sy = r.range(-0.18f, 0.18f); b.decal({sx, sy, 0.012f}, Z, Y, 0.05f, 0.05f, D_SPARK, hue(r), 1, 1); } b.decal({0, 0, 0.013f}, Z, Y, 0.9f, 0.8f, D_SOFT, col, 0.35f, 1); }
    { auto s = b.at({0, 1.02f, 0.2f}, 0, 0.25f); b.box({0, 0, 0}, {0.32f, 0.02f, 0.17f}, Dark, 0.008f); b.cyl({-0.16f, 0.02f, 0}, {-0.16f, 0.1f, 0}, 0.008f, 0.008f, 6, Steel); b.sphere({-0.16f, 0.11f, 0}, vec3(0.025f), Red, 6, 8); for (int i = 0; i < 4; ++i) b.cyl({0.02f + (i % 2) * 0.09f, 0.02f, -0.04f + (i / 2) * 0.08f}, {0.02f + (i % 2) * 0.09f, 0.032f, -0.04f + (i / 2) * 0.08f}, 0.024f, 0.022f, 10, i % 2 ? Glow({1, 0.8f, 0.2f}, 0.8f) : Glow({0.3f, 0.7f, 1}, 0.8f)); }
    b.box({0, 0.5f, 0.325f}, {0.1f, 0.12f, 0.008f}, Dark, 0.004f);
    for (int i = -1; i <= 1; i += 2) b.box({i * 0.035f, 0.55f, 0.335f}, {0.012f, 0.03f, 0.004f}, Glow({1, 0.3f, 0.2f}, 2), 0.001f);
}
void counter(Builder& b, float w, const Mat& front) {
    shadow(b, w * 1.1f, 1.5f);
    b.solid({0, 0.44f, 0}, {w / 2, 0.44f, 0.32f}, front, 0.012f);
    b.solid({0, 0.91f, 0}, {w / 2 + 0.03f, 0.03f, 0.37f}, Mat(M_METAL, vec3(0.85f), 0.75f), 0.012f);
    b.box({0, 0.06f, 0.325f}, {w / 2, 0.06f, 0.008f}, Dark, 0.004f);
    for (float x = -w / 2 + 0.3f; x < w / 2; x += 0.6f) { b.box({x, 0.5f, 0.325f}, {0.27f, 0.33f, 0.008f}, front.dim(0.88f), 0.006f); b.box({x + 0.2f, 0.72f, 0.345f}, {0.012f, 0.06f, 0.012f}, Steel, 0.004f); }
}
void stove(Builder& b) {
    counter(b, 0.9f, Mat(M_METAL, vec3(0.6f), 0.7f));
    b.box({0, 0.4f, 0.335f}, {0.36f, 0.24f, 0.01f}, Black, 0.004f);
    b.box({0, 0.4f, 0.347f}, {0.28f, 0.16f, 0.004f}, Mat(M_PLAIN, vec3(1.0f, 0.4f, 0.1f), 0, 1, 0.4f), 0.001f);
    for (int i = 0; i < 4; ++i) { const vec3 c(-0.2f + (i % 2) * 0.4f, 0.95f, -0.14f + (i / 2) * 0.28f); b.torus(c, Y, 0.1f, 0.012f, 14, 5, Dark); b.torus(c, Y, 0.05f, 0.01f, 10, 5, Dark); }
    b.lathe({-0.2f, 0.96f, 0.14f}, {{0.0f, 0}, {0.13f, 0}, {0.14f, 0.16f}, {0.145f, 0.165f}, {0.13f, 0.16f}, {0.12f, 0.05f}, {0, 0.05f}}, 14, Steel);
}
void fridge(Builder& b) {
    shadow(b, 1.2f, 1.2f);
    b.solid({0, 0.95f, 0}, {0.42f, 0.95f, 0.36f}, Mat(M_METAL, vec3(0.86f), 0.5f), 0.025f);
    for (int i = -1; i <= 1; i += 2) { b.box({i * 0.205f, 0.98f, 0.365f}, {0.195f, 0.86f, 0.015f}, Mat(M_METAL, vec3(0.92f), 0.55f), 0.012f); b.box({i * 0.04f, 1.0f, 0.4f}, {0.012f, 0.3f, 0.015f}, Dark, 0.006f); }
    b.decal({0.2f, 1.2f, 0.383f}, Z, Y, 0.18f, 0.18f, D_POSTER_FRUIT);
}
void sink(Builder& b) {
    b.box({0, 0.8f, 0.02f}, {0.27f, 0.08f, 0.2f}, White, 0.04f);
    b.box({0, 0.875f, 0.04f}, {0.2f, 0.012f, 0.13f}, Mat(M_PLAIN, vec3(0.6f, 0.62f, 0.6f)), 0.008f);
    b.cyl({0, 0.05f, 0}, {0, 0.75f, 0}, 0.05f, 0.08f, 10, White);
    b.tube({{0, 0.88f, -0.13f}, {0, 1.02f, -0.13f}, {0, 1.02f, 0.0f}, {0, 0.97f, 0.0f}}, 0.014f, 6, Steel);
    b.box({0, 1.5f, -0.18f}, {0.26f, 0.34f, 0.01f}, Mat(M_PLAIN, vec3(0.55f, 0.62f, 0.64f), 0.9f), 0.006f);
    b.cbox({0, 0.45f, 0}, {0.27f, 0.45f, 0.2f});
}
void toilet(Builder& b) {
    b.lathe({0, 0, 0.05f}, {{0.13f, 0}, {0.1f, 0.12f}, {0.17f, 0.32f}, {0.2f, 0.4f}, {0.14f, 0.41f}, {0.1f, 0.25f}, {0.0f, 0.22f}}, 14, White);
    b.box({0, 0.62f, -0.2f}, {0.2f, 0.2f, 0.09f}, White, 0.03f);
    b.box({0, 0.84f, -0.2f}, {0.21f, 0.02f, 0.1f}, White, 0.01f);
    b.cbox({0, 0.35f, 0}, {0.2f, 0.35f, 0.25f});
}
void bin(Builder& b, const vec3& col) {
    shadow(b, 0.7f, 0.7f);
    b.lathe({0, 0, 0}, {{0.16f, 0}, {0.2f, 0.52f}, {0.22f, 0.53f}, {0.22f, 0.58f}, {0.12f, 0.66f}, {0, 0.67f}}, 12, Mat(M_PLAIN, col, 0.1f));
    b.cbox({0, 0.32f, 0}, {0.16f, 0.32f, 0.16f});
}
void bags(Builder& b, Rng& r) {
    shadow(b, 1.5f, 1.2f);
    for (int i = 0; i < 3; ++i) { const vec3 c(-0.32f + i * 0.32f, 0.2f, r.range(-0.12f, 0.12f)); b.rock(c, {0.25f, 0.24f, 0.23f}, r.next(), Mat(M_PLAIN, vec3(0.1f, 0.1f, 0.11f), 0.2f), 1); b.cyl(c + vec3(0, 0.2f, 0), c + vec3(0.02f, 0.3f, 0), 0.03f, 0.05f, 6, Mat(M_PLAIN, vec3(0.1f))); }
    b.cbox({0, 0.18f, 0}, {0.5f, 0.18f, 0.25f});
}
void server(Builder& b, Rng& r) {
    shadow(b, 1.1f, 1.5f);
    b.solid({0, 1.05f, 0}, {0.32f, 1.05f, 0.45f}, Mat(M_METAL, vec3(0.2f, 0.21f, 0.23f), 0.4f), 0.015f);
    for (int s = -1; s <= 1; s += 2) { auto f = b.at({0, 1.05f, s * 0.452f}, s > 0 ? 0.0f : 3.14159f); b.quad({-0.28f, -0.98f, 0}, {0.28f, -0.98f, 0}, {0.28f, 0.98f, 0}, {-0.28f, 0.98f, 0}, Mat(M_SERVER, vec3(1), 0.2f, 0, 0.55f)); }
    for (int i = 0; i < 3; ++i) { const float x = r.range(-0.2f, 0.2f), y = r.range(0.5f, 1.7f); const float ex = x + r.range(-0.15f, 0.15f), ey = y - r.range(0.3f, 0.45f); const Mat wire(M_PLAIN, hue(r)); b.tube({{x, y, 0.46f}, {x + 0.03f, y - 0.12f, 0.54f}, {ex, ey, 0.46f}}, 0.009f, 4, wire); }
}
void console(Builder& b, float w, Rng& r) {
    shadow(b, w * 1.15f, 1.7f);
    const Mat body(M_METAL, vec3(0.42f, 0.46f, 0.5f), 0.4f);
    b.solid({0, 0.36f, 0}, {w / 2, 0.36f, 0.32f}, body, 0.02f);
    { auto s = b.at({0, 0.8f, 0.08f}, 0, 0.42f); b.solid({0, 0, 0}, {w / 2, 0.03f, 0.32f}, body, 0.012f); b.box({0, 0.032f, 0}, {w / 2 - 0.05f, 0.006f, 0.27f}, Mat(M_CIRCUIT, vec3(1), 0.1f, 0.55f, 0.25f), 0.003f); }
    b.solid({0, 1.12f, -0.26f}, {w / 2, 0.28f, 0.07f}, body, 0.02f);
    const int n = std::max(1, (int)(w / 0.62f));
    for (int i = 0; i < n; ++i) {
        const vec3 c = r.chance(0.6f) ? vec3(0.25f, 0.9f, 0.55f) : r.chance(0.5f) ? vec3(1, 0.6f, 0.15f) : vec3(0.35f, 0.65f, 1);
        const vec3 p((i - (n - 1) / 2.0f) * (w / n), 1.13f, -0.185f);
        b.box(p, {w / n / 2 - 0.05f, 0.2f, 0.008f}, Mat(M_PLAIN, c * 0.25f, 0, 1, 1.6f), 0.003f);
        for (int k = 0; k < 5; ++k) { const float dx = r.range(-0.08f, 0.02f), len = r.range(0.12f, w / n * 0.7f); b.decal(p + vec3(dx, 0.13f - k * 0.065f, 0.011f), Z, Y, len, 0.025f, D_SOFT, c, 1, 1); }
    }
}
void generator(Builder& b) {
    shadow(b, 3.0f, 2.0f);
    b.solid({0, 0.12f, 0}, {1.2f, 0.12f, 0.6f}, Dark, 0.03f);
    b.solid({-0.3f, 0.7f, 0}, {0.7f, 0.42f, 0.45f}, Mat(M_PLAIN, {0.25f, 0.42f, 0.3f}, 0.3f), 0.05f);
    for (int i = 0; i < 6; ++i) b.box({-0.85f + i * 0.22f, 1.16f, 0}, {0.06f, 0.05f, 0.36f}, Dark, 0.02f);
    b.box({-0.3f, 0.7f, 0.455f}, {0.5f, 0.25f, 0.01f}, Mat(M_VENT, vec3(0.7f), 0.3f).fit(), 0.003f);
    b.cyl({0.4f, 0.72f, 0}, {1.05f, 0.72f, 0}, 0.38f, 0.38f, 20, Mat(M_METAL, vec3(0.75f, 0.45f, 0.15f), 0.6f));
    for (int i = 0; i < 4; ++i) b.torus({0.48f + i * 0.17f, 0.72f, 0}, X, 0.385f, 0.02f, 20, 5, Dark);
    b.cbox({0.72f, 0.72f, 0}, {0.35f, 0.36f, 0.36f});
    b.tube({{-0.7f, 1.12f, -0.2f}, {-0.7f, 1.9f, -0.2f}, {-0.7f, 1.9f, -0.7f}}, 0.07f, 8, Rust);
    b.box({-0.3f, 0.98f, 0.47f}, {0.16f, 0.08f, 0.02f}, Dark, 0.006f);
    b.decal({0.75f, 0.72f, 0.392f}, Z, Y, 0.3f, 0.3f, D_POSTER_VOLT);
    b.box({-0.4f, 0.98f, 0.492f}, {0.025f, 0.025f, 0.004f}, Glow({0.3f, 1, 0.4f}, 4), 0.002f);
}
void reactor(Builder& b, float h) {
    const vec3 c(0.35f, 0.85f, 1.0f);
    shadow(b, 6.5f, 6.5f);
    b.lathe({0, 0, 0}, {{2.3f, 0}, {2.3f, 0.35f}, {2.15f, 0.45f}, {1.6f, 0.45f}, {1.45f, 0.9f}, {1.15f, 1.1f}}, 32, Mat(M_PANEL, vec3(0.6f, 0.63f, 0.66f), 0.4f, 1.6f));
    b.cyl({0, 0.9f, 0}, {0, h - 1.2f, 0}, 0.62f, 0.62f, 24, Mat(M_PLAIN, c, 0, 1, 2.6f), false);
    b.lathe({0, h - 1.6f, 0}, {{1.1f, 0}, {1.3f, 0.3f}, {1.3f, 1.0f}, {1.7f, 1.6f}}, 32, Mat(M_PANEL, vec3(0.6f, 0.63f, 0.66f), 0.4f, 1.6f));
    for (float y = 1.4f; y < h - 1.6f; y += 0.85f) { b.torus({0, y, 0}, Y, 0.98f, 0.075f, 28, 8, Steel); b.torus({0, y, 0}, Y, 0.7f, 0.04f, 24, 6, Mat(M_METAL, {0.8f, 0.5f, 0.2f}, 0.8f)); }
    for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; const vec3 d(std::cos(a), 0, std::sin(a)); b.box(d * 1.02f + Y * (h / 2), {0.07f, h / 2 - 1.0f, 0.07f}, Dark, 0.02f); b.tube({d * 1.9f + Y * 0.4f, d * 1.9f + Y * 1.2f, d * 1.1f + Y * 1.6f}, 0.09f, 8, i % 2 ? Rust : Steel); }
    for (int i = 0; i < 12; ++i) { auto s = b.at({0, 0, 0}, i * 0.5236f); b.box({0, 0.2f, 2.3f}, {0.18f, 0.1f, 0.02f}, i % 3 ? Mat(M_HAZARD, vec3(1), 0, 0.5f) : Glow({1, 0.4f, 0.1f}, 2), 0.006f); }
    b.cbox({0, 0.22f, 0}, {2.1f, 0.22f, 1.0f});
    b.cbox({0, 0.22f, 0}, {1.0f, 0.22f, 2.1f});
    { auto s = b.at({0, 0, 0}, 0.7854f); b.cbox({0, 0.22f, 0}, {2.1f, 0.22f, 1.0f}); b.cbox({0, 0.22f, 0}, {1.0f, 0.22f, 2.1f}); b.cbox({0, h / 2, 0}, {0.95f, h / 2, 0.95f}); }
    b.cbox({0, h / 2, 0}, {0.95f, h / 2, 0.95f});
    for (int k = 0; k < 2; ++k) b.decal({0, h / 2, 0}, k ? X : Z, Y, 5.5f, h * 1.2f, D_SOFT, c, 0.35f, 1);
}
void tank(Builder& b, float r, float h, const vec3& liq, int content) {
    shadow(b, r * 4, r * 4);
    b.lathe({0, 0, 0}, {{r * 1.25f, 0}, {r * 1.25f, 0.2f}, {r * 1.08f, 0.3f}, {0, 0.3f}}, 18, Dark);
    b.lathe({0, h - 0.3f, 0}, {{0, 0}, {r * 1.08f, 0}, {r * 1.25f, 0.1f}, {r * 1.2f, 0.28f}, {r * 0.6f, 0.34f}, {0, 0.34f}}, 18, Dark);
    b.torus({0, 0.31f, 0}, Y, r * 1.02f, 0.03f, 18, 6, Glow(liq, 3));
    b.torus({0, h - 0.31f, 0}, Y, r * 1.02f, 0.03f, 18, 6, Glow(liq, 3));
    const int n = 10;
    for (int i = 0; i < n; ++i) {
        const float a0 = 6.2832f * i / n, a1 = 6.2832f * (i + 1) / n;
        const vec3 p0(std::cos(a0) * r, 0.3f, std::sin(a0) * r), p1(std::cos(a1) * r, 0.3f, std::sin(a1) * r), u(0, h - 0.6f, 0);
        const vec3 q[4] = {p1, p0, p0 + u, p1 + u};
        b.decalQuad(q, D_GLASS, glm::mix(liq, vec3(1), 0.3f), 0.8f, 2, 0.5f);
    }
    b.decal({0, h / 2, 0}, Z, Y, r * 2.6f, h * 1.1f, D_SOFT, liq, 0.4f, 1);
    b.decal({0, h / 2, 0}, X, Y, r * 2.6f, h * 1.1f, D_SOFT, liq, 0.4f, 1);
    if (content) {
        const Mat f(M_FLESH, vec3(0.75f, 0.7f, 0.65f), 0, 0.5f);
        b.sphere({0, h * 0.62f, 0}, vec3(r * 0.32f, r * 0.36f, r * 0.34f), f, 7, 10);
        b.sphere({0, h * 0.45f, 0}, vec3(r * 0.4f, h * 0.13f, r * 0.3f), f, 7, 10);
        for (int i = -1; i <= 1; i += 2) { b.tube({{i * r * 0.35f, h * 0.52f, 0}, {i * r * 0.55f, h * 0.42f, 0.05f}, {i * r * 0.4f, h * 0.3f, 0.12f}}, 0.035f, 6, f); b.tube({{i * r * 0.18f, h * 0.36f, 0}, {i * r * 0.28f, h * 0.26f, 0.08f}, {i * r * 0.2f, h * 0.18f, 0}}, 0.04f, 6, f); }
        b.tube({{0, h * 0.7f, 0}, {0.06f, h * 0.82f, 0}, {0, h - 0.3f, 0}}, 0.015f, 5, Black);
    }
    b.cbox({0, h / 2, 0}, {r * 0.95f, h / 2, r * 0.95f});
}
void labBench(Builder& b, float w, Rng& r) {
    counter(b, w, Mat(M_PLAIN, {0.7f, 0.76f, 0.78f}, 0.1f));
    for (float x = -w / 2 + 0.2f; x < w / 2 - 0.15f; x += r.range(0.2f, 0.38f)) {
        const vec3 p(x, 0.94f, r.range(-0.2f, 0.1f));
        const vec3 c = r.chance(0.4f) ? vec3(0.4f, 1, 0.35f) : r.chance(0.5f) ? vec3(1, 0.5f, 0.2f) : vec3(0.4f, 0.7f, 1);
        const int k = r.i(5);
        if (k == 0) b.lathe(p, {{0, 0}, {0.07f, 0.005f}, {0.075f, 0.03f}, {0.02f, 0.13f}, {0.02f, 0.18f}, {0.026f, 0.185f}}, 10, Mat(M_PLAIN, c, 0.1f, 1, 0.5f));
        else if (k == 1) { b.box(p + vec3(0, 0.04f, 0), {0.11f, 0.008f, 0.04f}, Wood, 0.003f); for (int i = 0; i < 5; ++i) b.cyl(p + vec3(-0.08f + i * 0.04f, 0.01f, 0), p + vec3(-0.08f + i * 0.04f, 0.13f, 0), 0.012f, 0.012f, 6, Mat(M_PLAIN, i % 2 ? c : c * 0.6f, 0, 1, 0.6f)); }
        else if (k == 2) { b.box(p + vec3(0, 0.015f, 0), {0.07f, 0.015f, 0.09f}, Dark, 0.006f); b.tube({p + vec3(0, 0.02f, -0.07f), p + vec3(0, 0.2f, -0.07f), p + vec3(0, 0.27f, 0)}, 0.018f, 6, White); b.cyl(p + vec3(0, 0.1f, 0.02f), p + vec3(0, 0.33f, -0.03f), 0.022f, 0.026f, 8, Dark); b.box(p + vec3(0, 0.08f, 0.01f), {0.045f, 0.006f, 0.045f}, Steel, 0.002f); }
        else if (k == 3) b.cyl(p, p + vec3(0, 0.12f, 0), 0.045f, 0.045f, 10, Mat(M_PLAIN, c * 0.8f, 0, 1, 0.3f));
        else b.decal(p + vec3(0, 0.003f, 0), Y, vec3(0.3f, 0, -1), 0.35f, 0.35f, D_PAPER);
    }
}
void surgery(Builder& b) {
    shadow(b, 2.6f, 1.6f);
    b.solid({0, 0.1f, 0}, {0.35f, 0.1f, 0.25f}, Dark, 0.03f);
    b.solid({0, 0.45f, 0}, {0.14f, 0.3f, 0.14f}, Steel, 0.02f);
    b.solid({0, 0.8f, 0}, {0.95f, 0.05f, 0.34f}, Mat(M_METAL, vec3(0.9f), 0.7f), 0.03f);
    b.box({0, 0.87f, 0}, {0.9f, 0.025f, 0.3f}, Mat(M_FABRIC, {0.35f, 0.5f, 0.45f}, 0, 0.5f), 0.02f);
    b.decal({0.1f, 0.898f, 0}, Y, -Z, 1.0f, 0.5f, D_BLOOD, vec3(1), 1, 4);
    for (int i = -1; i <= 1; i += 2) for (int k = -1; k <= 1; k += 2) b.box({i * 0.5f, 0.88f, k * 0.33f}, {0.035f, 0.03f, 0.012f}, Mat(M_WOOD, vec3(0.5f)), 0.004f);
    b.lathe({0.2f, 2.0f, 0}, {{0.38f, 0}, {0.3f, 0.12f}, {0.08f, 0.2f}, {0, 0.2f}}, 18, White);
    for (int i = 0; i < 5; ++i) { const float a = i * 1.2566f; b.cyl({0.2f + std::cos(a) * 0.2f, 1.995f, std::sin(a) * 0.2f}, {0.2f + std::cos(a) * 0.2f, 2.03f, std::sin(a) * 0.2f}, 0.07f, 0.07f, 10, Glow({0.9f, 1, 1}, 4)); }
    b.tube({{0.2f, 2.2f, 0}, {0.2f, 2.45f, 0}, {-0.5f, 2.45f, 0}, {-0.5f, 3.2f, 0}}, 0.03f, 8, Steel);
}
void bed(Builder& b, bool blood) {
    shadow(b, 1.4f, 2.6f);
    b.box({0, 0.4f, 0}, {0.42f, 0.03f, 0.95f}, Steel, 0.01f);
    b.box({0, 0.5f, 0}, {0.4f, 0.08f, 0.92f}, Mat(M_FABRIC, {0.85f, 0.87f, 0.85f}, 0, 0.5f), 0.05f);
    b.box({0, 0.6f, -0.72f}, {0.28f, 0.05f, 0.16f}, Mat(M_FABRIC, vec3(0.95f), 0, 0.5f), 0.045f);
    b.box({0, 0.56f, 0.3f}, {0.425f, 0.055f, 0.6f}, Mat(M_FABRIC, {0.35f, 0.5f, 0.55f}, 0, 0.5f), 0.04f);
    for (int j = -1; j <= 1; j += 2) { for (int i = -1; i <= 1; i += 2) b.cyl({i * 0.38f, 0, j * 0.92f}, {i * 0.38f, j < 0 ? 0.95f : 0.75f, j * 0.92f}, 0.018f, 0.018f, 6, Steel); b.box({0, j < 0 ? 0.8f : 0.65f, j * 0.92f}, {0.38f, 0.12f, 0.01f}, Mat(M_PLAIN, vec3(0.8f, 0.82f, 0.78f)), 0.006f); }
    if (blood) b.decal({0.05f, 0.618f, 0.1f}, Y, Z, 0.75f, 0.9f, D_BLOOD, vec3(1), 1, 4);
    b.cbox({0, 0.3f, 0}, {0.42f, 0.3f, 0.95f});
}
void ivStand(Builder& b) {
    for (int i = 0; i < 4; ++i) { const float a = i * 1.5708f; b.tube({{0, 0.08f, 0}, {std::cos(a) * 0.22f, 0.03f, std::sin(a) * 0.22f}}, 0.012f, 5, Steel); }
    b.cyl({0, 0.05f, 0}, {0, 1.75f, 0}, 0.012f, 0.012f, 6, Steel);
    b.tube({{-0.16f, 1.7f, 0}, {0, 1.76f, 0}, {0.16f, 1.7f, 0}}, 0.008f, 5, Steel);
    b.box({0.16f, 1.52f, 0}, {0.06f, 0.11f, 0.025f}, Mat(M_PLAIN, {0.7f, 0.12f, 0.12f}, 0.1f), 0.02f);
    b.tube({{0.16f, 1.41f, 0}, {0.18f, 1.0f, 0.05f}, {0.35f, 0.7f, 0.15f}}, 0.005f, 4, Mat(M_PLAIN, {0.6f, 0.1f, 0.1f}));
}
void forklift(Builder& b) {
    shadow(b, 2.2f, 3.4f);
    const Mat y(M_PLAIN, {0.9f, 0.6f, 0.08f}, 0.2f);
    b.solid({0, 0.45f, -0.35f}, {0.5f, 0.27f, 0.75f}, y, 0.06f);
    b.solid({0, 0.85f, -0.85f}, {0.48f, 0.2f, 0.28f}, y, 0.08f);
    b.box({0, 0.8f, -0.3f}, {0.24f, 0.05f, 0.22f}, Black, 0.03f);
    b.box({0, 1.05f, -0.52f}, {0.24f, 0.22f, 0.05f}, Black, 0.03f);
    for (int i = -1; i <= 1; i += 2) {
        for (float z : {-0.8f, 0.35f}) { b.cyl({i * 0.42f, 0.24f, z}, {i * 0.62f, 0.24f, z}, 0.24f, 0.24f, 16, Black); b.cyl({i * 0.6f, 0.24f, z}, {i * 0.63f, 0.24f, z}, 0.11f, 0.1f, 10, y); }
        b.tube({{i * 0.44f, 0.7f, 0.3f}, {i * 0.42f, 1.95f, 0.05f}, {i * 0.42f, 1.95f, -0.9f}, {i * 0.42f, 1.0f, -1.0f}}, 0.03f, 6, Dark);
        b.solid({i * 0.3f, 1.1f, 0.55f}, {0.05f, 1.1f, 0.05f}, Dark, 0.01f);
        b.box({i * 0.24f, 0.1f, 1.1f}, {0.06f, 0.02f, 0.55f}, Steel, 0.008f);
    }
    for (int k = 0; k < 4; ++k) b.box({0, 1.95f, -0.85f + k * 0.28f}, {0.42f, 0.015f, 0.03f}, Dark, 0.006f);
    b.box({0, 0.4f, 0.62f}, {0.4f, 0.25f, 0.03f}, Dark, 0.01f);
    b.tube({{0, 0.7f, 0.25f}, {0, 1.0f, 0.1f}}, 0.02f, 6, Dark);
    b.torus({0, 1.02f, 0.09f}, vec3(0, 0.8f, -0.5f), 0.14f, 0.015f, 14, 5, Black);
    b.cbox({0, 1.95f, -0.45f}, {0.45f, 0.04f, 0.5f});
}
void gear(Builder& b, float r, const Mat& m) {
    b.cyl({0, -r * 0.14f, 0}, {0, r * 0.14f, 0}, r * 0.82f, r * 0.82f, 16, m);
    for (int i = 0; i < 10; ++i) { auto s = b.at({0, 0, 0}, i * 0.62832f); b.box({0, 0, r * 0.88f}, {r * 0.13f, r * 0.14f, r * 0.14f}, m, r * 0.03f); }
    b.cyl({0, -r * 0.2f, 0}, {0, r * 0.2f, 0}, r * 0.25f, r * 0.25f, 10, Dark);
}
void toolbox(Builder& b) {
    b.box({0, 0.1f, 0}, {0.22f, 0.1f, 0.11f}, Red, 0.012f);
    b.box({0, 0.215f, 0}, {0.225f, 0.018f, 0.115f}, Mat(M_PLAIN, vec3(0.6f, 0.1f, 0.08f)), 0.008f);
    b.tube({{-0.1f, 0.23f, 0}, {-0.1f, 0.3f, 0}, {0.1f, 0.3f, 0}, {0.1f, 0.23f, 0}}, 0.012f, 5, Steel);
    b.cbox({0, 0.12f, 0}, {0.22f, 0.12f, 0.11f});
}
void workbench(Builder& b, Rng& r) {
    table(b, 1.9f, 0.7f, Mat(M_WOOD, vec3(0.8f), 0, 0.9f));
    b.box({0, 1.45f, -0.36f}, {0.95f, 0.45f, 0.015f}, Mat(M_PLAIN, {0.35f, 0.42f, 0.45f}), 0.004f);
    b.cbox({0, 1.45f, -0.36f}, {0.95f, 0.45f, 0.02f});
    b.box({0, 0.25f, 0}, {0.85f, 0.015f, 0.3f}, Mat(M_WOOD, vec3(0.6f)), 0.004f);
    for (int i = 0; i < 8; ++i) { const vec3 p(-0.8f + i * 0.22f, 1.5f + r.range(-0.12f, 0.1f), -0.335f); const int k = r.i(3); if (k == 0) { b.box(p, {0.012f, 0.13f, 0.01f}, Wood, 0.003f); b.box(p + vec3(0, 0.13f, 0), {0.05f, 0.022f, 0.02f}, Steel, 0.005f); } else if (k == 1) { b.box(p, {0.014f, 0.12f, 0.006f}, Steel, 0.003f); b.torus(p + vec3(0, 0.14f, 0), Z, 0.025f, 0.01f, 8, 4, Steel); } else { b.cyl(p - vec3(0, 0.1f, 0), p, 0.018f, 0.018f, 6, Red); b.cyl(p, p + vec3(0, 0.12f, 0), 0.006f, 0.004f, 5, Steel); } }
    { auto s = b.at({-0.55f, 0.765f, 0}, 0.2f); toolbox(b); }
    { auto s = b.at({0.3f, 0.8f, 0.05f}, 0.4f); gear(b, 0.12f, Rust); }
    b.box({0.75f, 0.84f, 0.2f}, {0.09f, 0.075f, 0.06f}, Dark, 0.012f);
    b.box({0.75f, 0.84f, 0.3f}, {0.09f, 0.06f, 0.02f}, Steel, 0.01f);
    { auto s = b.at({0.4f, 0.25f, 0}); boxes(b, r); }
}
void spool(Builder& b) {
    shadow(b, 1.5f, 1.5f);
    for (float y : {0.04f, 0.72f}) b.cyl({0, y - 0.035f, 0}, {0, y + 0.035f, 0}, 0.52f, 0.52f, 20, Mat(M_WOOD, vec3(0.85f), 0, 1));
    for (int i = 0; i < 7; ++i) b.torus({0, 0.13f + i * 0.085f, 0}, Y, 0.33f, 0.045f, 18, 6, Black);
    b.cbox({0, 0.38f, 0}, {0.45f, 0.38f, 0.45f});
}
void sofa(Builder& b, float w, const vec3& col) {
    shadow(b, w * 1.25f, 1.6f);
    const Mat f(M_FABRIC, col, 0, 0.5f);
    b.solid({0, 0.2f, 0}, {w / 2, 0.14f, 0.4f}, f, 0.05f);
    b.solid({0, 0.55f, -0.33f}, {w / 2, 0.32f, 0.11f}, f, 0.07f);
    for (int i = -1; i <= 1; i += 2) b.solid({i * (w / 2 - 0.08f), 0.4f, 0}, {0.11f, 0.22f, 0.4f}, f, 0.07f);
    const int n = std::max(1, (int)(w / 0.75f));
    for (int i = 0; i < n; ++i) b.box({(i - (n - 1) / 2.0f) * ((w - 0.4f) / n), 0.39f, 0.05f}, {(w - 0.4f) / n / 2 - 0.01f, 0.075f, 0.32f}, Mat(M_FABRIC, col * 1.1f, 0, 0.5f), 0.05f);
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) b.cyl({i * (w / 2 - 0.12f), 0, j * 0.3f}, {i * (w / 2 - 0.12f), 0.07f, j * 0.3f}, 0.03f, 0.03f, 6, Wood);
}
void plant(Builder& b, Rng& r) {
    shadow(b, 1.0f, 1.0f);
    b.lathe({0, 0, 0}, {{0.17f, 0}, {0.23f, 0.36f}, {0.26f, 0.37f}, {0.26f, 0.42f}, {0.21f, 0.42f}, {0.2f, 0.36f}, {0, 0.36f}}, 14, Mat(M_PLAIN, {0.72f, 0.38f, 0.25f}));
    b.cbox({0, 0.21f, 0}, {0.2f, 0.21f, 0.2f});
    for (int i = 0; i < 14; ++i) {
        const float a = i * 2.4f, l = r.range(0.35f, 0.6f), y = r.range(0.3f, 0.75f);
        const vec3 d(std::cos(a), 0, std::sin(a)), s(-d.z, 0, d.x), o(0, 0.38f, 0), m = o + d * l * 0.5f + Y * y * 1.1f, e = o + d * l + Y * y * 0.75f;
        const Mat g(M_PLAIN, vec3(0.2f, r.range(0.4f, 0.6f), 0.2f));
        for (int f = 0; f < 2; ++f) { const float k = f ? -1.0f : 1.0f; b.quad(o - s * 0.012f * k, o + s * 0.012f * k, m + s * 0.06f * k, m - s * 0.06f * k, g); b.quad(m - s * 0.06f * k, m + s * 0.06f * k, e + s * 0.004f * k, e - s * 0.004f * k, g); }
    }
}
void cone(Builder& b) {
    const Mat o(M_PLAIN, {0.95f, 0.38f, 0.08f});
    b.box({0, 0.015f, 0}, {0.17f, 0.015f, 0.17f}, o, 0.008f);
    b.lathe({0, 0.03f, 0}, {{0.13f, 0}, {0.095f, 0.14f}}, 12, o);
    b.lathe({0, 0.17f, 0}, {{0.095f, 0}, {0.065f, 0.12f}}, 12, White);
    b.lathe({0, 0.29f, 0}, {{0.065f, 0}, {0.025f, 0.17f}, {0, 0.175f}}, 12, o);
}
void barrier(Builder& b) {
    shadow(b, 2.2f, 1.0f);
    b.box({0, 0.75f, 0}, {0.85f, 0.11f, 0.03f}, Mat(M_HAZARD, vec3(1), 0, 0.6f), 0.008f);
    b.box({0, 0.42f, 0}, {0.85f, 0.07f, 0.03f}, Mat(M_HAZARD, vec3(1), 0, 0.6f), 0.008f);
    for (int i = -1; i <= 1; i += 2) { for (int j = -1; j <= 1; j += 2) b.tube({{i * 0.7f, 0.9f, 0}, {i * 0.7f, 0, j * 0.25f}}, 0.022f, 5, Dark); b.sphere({i * 0.7f, 0.96f, 0}, vec3(0.055f), Glow({1, 0.55f, 0.1f}, 2.5f), 6, 8); }
    b.cbox({0, 0.45f, 0}, {0.85f, 0.45f, 0.06f});
}
void sandbags(Builder& b, Rng& r) {
    shadow(b, 2.4f, 1.1f);
    for (int y = 0; y < 4; ++y) for (int i = 0; i < 4 - (y & 1); ++i) { const float dz = r.range(-0.04f, 0.04f), turn = r.range(-0.12f, 0.12f); auto s = b.at({-0.75f + i * 0.5f + (y & 1) * 0.25f, 0.09f + y * 0.16f, dz}, turn); b.box({0, 0, 0}, {0.26f, 0.09f, 0.17f}, Mat(M_FABRIC, vec3(0.62f, 0.54f, 0.38f), 0, 0.35f), 0.075f); }
    b.cbox({0, 0.33f, 0}, {1.0f, 0.33f, 0.16f});
}
void extinguisher(Builder& b) {   // hangs on a wall: origin is the wall point at its middle
    b.box({0, 0.02f, 0.02f}, {0.1f, 0.2f, 0.01f}, Mat(M_PLAIN, vec3(0.85f)), 0.004f);
    b.lathe({0, -0.22f, 0.1f}, {{0, 0}, {0.065f, 0.01f}, {0.07f, 0.04f}, {0.07f, 0.32f}, {0.05f, 0.38f}, {0.02f, 0.4f}, {0.02f, 0.44f}}, 12, Red);
    b.box({0, 0.23f, 0.12f}, {0.015f, 0.02f, 0.05f}, Black, 0.005f);
    b.tube({{0.02f, 0.2f, 0.1f}, {0.1f, 0.12f, 0.12f}, {0.08f, -0.12f, 0.13f}}, 0.01f, 5, Black);
}
void fuseBox(Builder& b, Rng& r) {
    b.box({0, 0, 0.06f}, {0.24f, 0.34f, 0.06f}, Mat(M_METAL, {0.5f, 0.55f, 0.5f}, 0.4f), 0.012f);
    b.box({0, 0.02f, 0.122f}, {0.2f, 0.27f, 0.004f}, Mat(M_CIRCUIT, vec3(0.8f), 0.1f, 0.4f, 0.2f), 0.001f);
    { auto s = b.at({-0.24f, 0, 0.12f}, -1.9f); b.box({0.23f, 0, 0}, {0.23f, 0.33f, 0.01f}, Mat(M_METAL, {0.5f, 0.55f, 0.5f}, 0.4f), 0.004f); b.decal({0.23f, 0.05f, -0.012f}, -Z, Y, 0.26f, 0.26f, D_POSTER_VOLT); }
    for (int i = 0; i < 3; ++i) b.tube({{-0.12f + i * 0.12f, 0.34f, 0.06f}, {-0.12f + i * 0.12f, 1.0f + r.f() * 0.4f, 0.03f}}, 0.018f, 5, i ? Black : Steel);
}
void camera(Builder& b) {   // origin at the wall point
    b.box({0, 0, 0.02f}, {0.05f, 0.05f, 0.02f}, Dark, 0.01f);
    b.tube({{0, 0, 0.03f}, {0, 0.02f, 0.14f}, {0, -0.06f, 0.18f}}, 0.012f, 5, Dark);
    auto s = b.at({0, -0.1f, 0.22f}, 0.35f, 0.45f);
    b.box({0, 0, 0.03f}, {0.045f, 0.04f, 0.11f}, White, 0.012f);
    b.cyl({0, 0, 0.13f}, {0, 0, 0.165f}, 0.028f, 0.032f, 10, Black);
    b.sphere({0.028f, 0.026f, 0.14f}, vec3(0.007f), Glow({1, 0.1f, 0.05f}, 7), 4, 6);
}
void beacon(Builder& b, const vec3& col) {
    b.cyl({0, 0, 0}, {0, 0.04f, 0}, 0.09f, 0.09f, 12, Dark);
    b.lathe({0, 0.04f, 0}, {{0.07f, 0}, {0.07f, 0.08f}, {0.045f, 0.13f}, {0, 0.14f}}, 12, Glow(col, 3));
}
void rubble(Builder& b, float s, Rng& r) {
    shadow(b, s * 3, s * 3, 0.7f);
    for (int i = 0; i < 9; ++i) { const float a = r.range(0, 6.28f), d = s * r.f(), k = s * r.range(0.12f, 0.42f) * (1.2f - d / s); b.rock({std::cos(a) * d, k * 0.4f, std::sin(a) * d}, {k, k * 0.7f, k}, r.next(), Mat(M_CONCRETE, vec3(0.8f), 0, 1.5f), 0); }
    for (int i = 0; i < 3; ++i) { const float a = r.range(0, 6.28f); b.tube({{0, 0.1f, 0}, {std::cos(a) * s * 0.6f, s * r.range(0.4f, 0.9f), std::sin(a) * s * 0.6f}}, 0.012f, 4, Rust); }
    b.cbox({0, s * 0.18f, 0}, {s * 0.5f, s * 0.18f, s * 0.5f});
}
void bones(Builder& b, Rng& r) {
    const Mat w(M_ROCK, vec3(1.0f, 0.96f, 0.86f), 0, 1.2f);
    for (int i = 0; i < 6; ++i) { const float a = r.range(0, 6.28f), l = r.range(0.12f, 0.24f); const vec3 c{r.range(-0.35f, 0.35f), 0.025f, r.range(-0.35f, 0.35f)}, d(std::cos(a) * l, 0, std::sin(a) * l); b.cyl(c - d, c + d, 0.018f, 0.018f, 6, w); for (int k = -1; k <= 1; k += 2) b.sphere(c + d * (float)k, vec3(0.032f, 0.026f, 0.032f), w, 4, 6); }
    b.sphere({0.05f, 0.1f, 0}, {0.1f, 0.1f, 0.12f}, w, 7, 9);
    b.box({0.05f, 0.04f, 0.09f}, {0.055f, 0.035f, 0.045f}, w, 0.02f);
    for (int k = -1; k <= 1; k += 2) b.sphere({0.05f + k * 0.04f, 0.115f, 0.1f}, vec3(0.026f), Mat(M_PLAIN, vec3(0.04f)), 5, 6);
    for (int k = 0; k < 4; ++k) b.torus({-0.2f, 0.02f, -0.1f + k * 0.06f}, Z, 0.09f, 0.01f, 8, 4, w, 3.1416f);
}
void growth(Builder& b, float s, Rng& r) {
    const Mat f(M_FLESH, vec3(0.9f), 0, 0.8f);
    b.decal({0, 0.008f, 0}, Y, Z, s * 3, s * 3, D_BLOOD, vec3(0.8f), 0.95f, 4);
    for (int i = 0; i < 6; ++i) { const float a = r.range(0, 6.28f), d = r.f() * s, k = s * r.range(0.15f, 0.45f); b.sphere({std::cos(a) * d, k * 0.2f, std::sin(a) * d}, {k, k * r.range(0.4f, 1.0f), k}, f, 6, 9); }
    for (int i = 0; i < 5; ++i) { const float a = r.range(0, 6.28f); std::vector<vec3> p; for (int k = 0; k < 6; ++k) { const float t = k / 5.0f; p.push_back({std::cos(a + t * 0.8f) * s * (0.3f + 1.6f * t), 0.06f * s + 0.12f * s * std::sin(t * 9), std::sin(a + t * 0.8f) * s * (0.3f + 1.6f * t)}); } b.tube(p, 0.05f * s, 6, f); }
    for (int i = 0; i < 3; ++i) b.sphere({r.range(-s, s) * 0.5f, s * 0.35f, r.range(-s, s) * 0.5f}, vec3(s * 0.12f), Mat(M_PLAIN, {1.0f, 0.55f, 0.2f}, 0, 1, 0.9f), 6, 8);
}
void crystals(Builder& b, float s, const vec3& col, Rng& r) {
    for (int i = 0; i < 7; ++i) {
        const float a = r.range(0, 6.28f), t = r.range(0.1f, 0.6f), l = s * r.range(0.5f, 1.2f), w = l * 0.17f;
        auto k = b.at({std::cos(a) * s * 0.35f, 0, std::sin(a) * s * 0.35f}, -a, 0, -t);
        const Mat m(M_PLAIN, col * r.range(0.7f, 1.0f), 0.3f, 1, 0.7f);
        b.cyl({0, -0.05f, 0}, {0, l * 0.75f, 0}, w, w * 0.9f, 6, m, false);
        b.cyl({0, l * 0.75f, 0}, {0, l, 0}, w * 0.9f, 0, 6, m, false);
    }
    b.decal({0, 0.01f, 0}, Y, Z, s * 4, s * 4, D_SOFT, col, 0.5f, 1);
    b.cbox({0, s * 0.35f, 0}, {s * 0.35f, s * 0.35f, s * 0.35f});
}
void plushie(Builder& b, const vec3& col, float s, Rng& r) {
    if (s < 0.29f) {   // the ones on shelves: a tenth of the triangles
        const Mat f(M_FABRIC, col, 0, 0.35f), l(M_FABRIC, glm::mix(col, vec3(1), 0.45f), 0, 0.35f), k(M_PLAIN, vec3(0.05f));
        b.sphere({0, s * 0.3f, 0}, vec3(0.24f, 0.28f, 0.2f) * s, f, 4, 6);
        b.sphere({0, s * 0.7f, 0}, vec3(0.25f, 0.23f, 0.22f) * s, f, 4, 7);
        b.sphere({0, s * 0.64f, s * 0.17f}, vec3(0.11f, 0.08f, 0.08f) * s, l, 3, 5);
        for (int i = -1; i <= 1; i += 2) {
            b.sphere({i * s * 0.18f, s * 0.89f, 0}, vec3(0.09f, 0.09f, 0.05f) * s, f, 2, 4);
            b.sphere({i * s * 0.14f, s * 0.07f, s * 0.17f}, vec3(0.1f, 0.08f, 0.16f) * s, f, 2, 4);
            if (i > 0 || r.chance(0.7f)) b.box({i * s * 0.09f, s * 0.76f, s * 0.20f}, vec3(0.022f) * s, k, 0);
        }
        return;
    }
    const Mat f(M_FABRIC, col, 0, 0.35f), l(M_FABRIC, glm::mix(col, vec3(1), 0.45f), 0, 0.35f), k(M_PLAIN, vec3(0.05f));
    b.sphere({0, s * 0.3f, 0}, vec3(0.24f, 0.28f, 0.2f) * s, f, 6, 9);
    b.sphere({0, s * 0.28f, s * 0.07f}, vec3(0.16f, 0.19f, 0.15f) * s, l, 6, 8);
    b.sphere({0, s * 0.7f, 0}, vec3(0.25f, 0.23f, 0.22f) * s, f, 6, 9);
    b.sphere({0, s * 0.63f, s * 0.17f}, vec3(0.11f, 0.08f, 0.08f) * s, l, 5, 7);
    for (int i = -1; i <= 1; i += 2) {
        b.sphere({i * s * 0.18f, s * 0.89f, 0}, vec3(0.09f, 0.09f, 0.05f) * s, f, 5, 7);
        b.sphere({i * s * 0.27f, s * 0.36f, s * 0.08f}, vec3(0.08f, 0.16f, 0.09f) * s, f, 5, 6);
        b.sphere({i * s * 0.14f, s * 0.07f, s * 0.17f}, vec3(0.1f, 0.08f, 0.16f) * s, f, 5, 6);
        if (i > 0 || r.chance(0.7f)) b.sphere({i * s * 0.09f, s * 0.74f, s * 0.195f}, vec3(0.03f) * s, k, 4, 6);
    }
}
void conveyor(Builder& b, float len, Rng& r) {
    shadow(b, 1.6f, len * 1.05f, 0.8f);
    b.solid({0, 0.62f, 0}, {0.42f, 0.05f, len / 2}, Mat(M_RUBBER, vec3(0.25f), 0, 0.5f), 0.02f);
    for (int i = -1; i <= 1; i += 2) b.solid({i * 0.47f, 0.62f, 0}, {0.05f, 0.1f, len / 2}, Mat(M_PLAIN, {0.85f, 0.6f, 0.15f}, 0.2f), 0.012f);
    for (float z = -len / 2 + 0.3f; z < len / 2; z += 1.2f) for (int i = -1; i <= 1; i += 2) b.box({i * 0.45f, 0.27f, z}, {0.035f, 0.27f, 0.035f}, Dark, 0.008f);
    for (int e = -1; e <= 1; e += 2) b.cyl({-0.42f, 0.62f, e * len / 2}, {0.42f, 0.62f, e * len / 2}, 0.06f, 0.06f, 10, Steel);
    for (float z = -len / 2 + 0.4f; z < len / 2 - 0.2f; z += r.range(0.5f, 0.9f)) {
        const float px = r.range(-0.15f, 0.15f), turn = r.range(0, 6.28f);
        auto s = b.at({px, 0.67f, z}, turn);
        if (r.chance(0.6f)) { const vec3 col = r.chance(0.6f) ? vec3(0.6f, 0.12f, 0.14f) : hue(r); const float size = r.range(0.3f, 0.42f); plushie(b, col, size, r); }
        else b.solid({0, 0.12f, 0}, {0.18f, 0.12f, 0.16f}, Card, 0.008f);
    }
}
void clawMachine(Builder& b, Rng& r) {
    shadow(b, 1.6f, 1.6f);
    const vec3 pk(0.9f, 0.3f, 0.5f);
    b.solid({0, 0.42f, 0}, {0.5f, 0.42f, 0.5f}, Mat(M_PLAIN, pk * 0.8f, 0.1f), 0.03f);
    b.solid({0, 2.0f, 0}, {0.5f, 0.14f, 0.5f}, Mat(M_PLAIN, pk * 0.8f, 0.1f), 0.03f);
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) b.box({i * 0.46f, 1.35f, j * 0.46f}, {0.035f, 0.52f, 0.035f}, Steel, 0.01f);
    glassBox(b, {0, 1.35f, 0}, {0.44f, 0.5f, 0.44f});
    for (int i = 0; i < 9; ++i) { auto s = b.at({-0.27f + (i % 3) * 0.27f, 0.84f + (i % 2) * 0.05f, -0.27f + (i / 3) * 0.27f}, r.range(0, 6.28f)); plushie(b, hue(r), 0.3f, r); }
    b.cyl({0.08f, 1.45f, 0}, {0.08f, 1.87f, 0}, 0.01f, 0.01f, 5, Steel);
    for (int i = 0; i < 3; ++i) { const float a = i * 2.094f; b.tube({{0.08f, 1.46f, 0}, {0.08f + std::cos(a) * 0.1f, 1.4f, std::sin(a) * 0.1f}, {0.08f + std::cos(a) * 0.04f, 1.3f, std::sin(a) * 0.04f}}, 0.01f, 5, Steel); }
    b.text("CLAW OF FATE", {0, 2.0f, 0.505f}, X, Y, 0.09f, vec3(1, 0.95f, 0.6f), 2.5f);
    b.box({0, 0.78f, 0.55f}, {0.3f, 0.03f, 0.1f}, Dark, 0.01f);
    b.cyl({-0.12f, 0.8f, 0.56f}, {-0.12f, 0.92f, 0.56f}, 0.01f, 0.01f, 5, Steel);
    b.sphere({-0.12f, 0.93f, 0.56f}, vec3(0.03f), Red, 6, 8);
}
void valvePipe(Builder& b, float h, Rng& r) {
    const bool rusty = r.chance(0.5f), plain = r.chance(0.5f);
    const Mat m(rusty ? M_RUST : M_METAL, plain ? vec3(0.8f) : vec3(0.7f, 0.3f, 0.2f), 0.4f);
    for (int i = 0; i < 3; ++i) {
        const float x = -0.28f + i * 0.28f, rad = 0.05f + 0.025f * (i == 1);
        b.tube({{x, 0, 0.12f}, {x, h, 0.12f}}, rad, 9, m);
        for (float y : {0.3f, h * 0.5f, h - 0.4f}) b.cyl({x, y - 0.03f, 0.12f}, {x, y + 0.03f, 0.12f}, rad + 0.025f, rad + 0.025f, 9, Dark);
    }
    b.torus({0, 1.1f, 0.3f}, Z, 0.14f, 0.017f, 16, 6, Red);
    for (int i = 0; i < 3; ++i) { const float a = i * 1.047f; b.cyl({std::cos(a) * -0.14f, 1.1f + std::sin(a) * -0.14f, 0.3f}, {std::cos(a) * 0.14f, 1.1f + std::sin(a) * 0.14f, 0.3f}, 0.01f, 0.01f, 4, Red, false); }
    b.cyl({0, 1.1f, 0.18f}, {0, 1.1f, 0.31f}, 0.02f, 0.02f, 6, Steel);
    b.cyl({-0.28f, 1.5f, 0.16f}, {-0.28f, 1.5f, 0.22f}, 0.07f, 0.07f, 12, Steel);
    b.cyl({-0.28f, 1.5f, 0.221f}, {-0.28f, 1.5f, 0.224f}, 0.058f, 0.058f, 12, White);
    b.cbox({0, h / 2, 0.12f}, {0.38f, h / 2, 0.09f});
}
void cage(Builder& b, float w, float d, float h, Rng& r) {   // bars on three sides, the wall is behind; the gate hangs open
    const Mat bar(M_METAL, vec3(0.5f), 0.6f);
    for (float y : {0.06f, h}) { b.box({0, y, d / 2}, {w / 2, 0.05f, 0.05f}, Dark, 0.012f); for (int i = -1; i <= 1; i += 2) b.box({i * w / 2, y, 0}, {0.05f, 0.05f, d / 2}, Dark, 0.012f); }
    const float gate = 1.2f;
    for (float x = -w / 2; x <= w / 2 + 0.01f; x += 0.18f) if (std::fabs(x) > gate / 2) b.cyl({x, 0.05f, d / 2}, {x, h, d / 2}, 0.018f, 0.018f, 6, bar, false);
    for (int i = -1; i <= 1; i += 2) { for (float z = -d / 2; z < d / 2; z += 0.18f) b.cyl({i * w / 2, 0.05f, z}, {i * w / 2, h, z}, 0.018f, 0.018f, 6, bar, false); b.cbox({i * w / 2, h / 2, 0}, {0.03f, h / 2, d / 2}); b.cbox({i * (w / 4 + gate / 4), h / 2, d / 2}, {w / 4 - gate / 4, h / 2, 0.03f}); }
    auto s = b.at({-gate / 2, 0, d / 2}, r.range(-1.9f, -1.2f));
    for (float x = 0; x <= gate + 0.01f; x += 0.15f) b.cyl({x, 0.12f, 0}, {x, h - 0.1f, 0}, 0.018f, 0.018f, 6, bar, false);
    for (float y : {0.12f, h * 0.5f, h - 0.1f}) b.box({gate / 2, y, 0}, {gate / 2, 0.03f, 0.025f}, Dark, 0.008f);
}
void cart(Builder& b, Rng& r) {
    shadow(b, 1.3f, 1.0f);
    for (float y : {0.25f, 0.55f, 0.85f}) { b.box({0, y, 0}, {0.42f, 0.012f, 0.25f}, Steel, 0.005f); }
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) { b.cyl({i * 0.4f, 0.1f, j * 0.23f}, {i * 0.4f, 0.92f, j * 0.23f}, 0.014f, 0.014f, 6, Steel); b.sphere({i * 0.4f, 0.05f, j * 0.23f}, vec3(0.05f), Black, 5, 7); }
    for (int i = 0; i < 5; ++i) b.box({r.range(-0.3f, 0.3f), 0.885f, r.range(-0.15f, 0.15f)}, {0.06f, 0.012f, 0.012f}, Steel, 0.004f);
    b.box({0.1f, 0.62f, 0}, {0.16f, 0.055f, 0.12f}, White, 0.015f);
    b.cbox({0, 0.46f, 0}, {0.42f, 0.42f, 0.25f});
}
void railing(Builder& b, float w) {
    for (float y : {0.5f, 0.95f}) b.tube({{-w / 2, y, 0}, {w / 2, y, 0}}, 0.025f, 6, Yellow);
    const int n = std::max(1, (int)(w / 1.2f));
    for (int i = 0; i <= n; ++i) b.cyl({-w / 2 + w * i / n, 0, 0}, {-w / 2 + w * i / n, 0.95f, 0}, 0.022f, 0.022f, 6, Yellow);
    b.box({0, 0.06f, 0}, {w / 2, 0.06f, 0.012f}, Yellow, 0.004f);
    b.cbox({0, 0.48f, 0}, {w / 2, 0.48f, 0.03f});
}
void platform(Builder& b, float w, float d, float h, bool legs) {
    b.solid({0, h - 0.04f, 0}, {w / 2, 0.04f, d / 2}, Mat(M_GRATE, vec3(0.85f), 0.5f, 1.0f), 0.01f);
    for (int i = -1; i <= 1; i += 2) { b.box({i * w / 2, h - 0.07f, 0}, {0.03f, 0.08f, d / 2}, Yellow, 0.01f); b.box({0, h - 0.07f, i * d / 2}, {w / 2, 0.08f, 0.03f}, Yellow, 0.01f); }
    if (!legs) return;
    for (float x = -w / 2 + 0.12f; x <= w / 2; x += std::max(1.0f, (w - 0.24f) / std::max(1, (int)(w / 3)))) for (int j = -1; j <= 1; j += 2) b.solid({x, h / 2 - 0.04f, j * (d / 2 - 0.12f)}, {0.05f, h / 2 - 0.04f, 0.05f}, Dark, 0.012f);
}
void screenWall(Builder& b, int cols, int rows, Rng& r) {
    const float w = 0.62f, h = 0.44f;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < cols; ++x) {
            const vec3 p((x - (cols - 1) / 2.0f) * w, (y - (rows - 1) / 2.0f) * h, 0.1f);
            const bool on = r.chance(0.75f);
            b.box(p, {w / 2 - 0.012f, h / 2 - 0.012f, 0.1f}, Mat(M_PLAIN, vec3(0.12f)), 0.012f);
            const vec3 c = r.chance(0.6f) ? vec3(0.35f, 0.55f, 0.6f) : vec3(0.45f, 0.6f, 0.4f);
            b.box(p + vec3(0, 0, 0.1f), {w / 2 - 0.04f, h / 2 - 0.04f, 0.006f}, on ? Mat(r.chance(0.5f) ? M_CONCRETE : M_TILE, c * 0.5f, 0, 0, 1.55f) : Mat(M_PLAIN, vec3(0.03f), 0.4f), 0.002f);
            if (on) { b.text("CAM " + std::to_string(1 + y * cols + x), p + vec3(-w / 2 + 0.06f, h / 2 - 0.08f, 0.108f), X, Y, 0.028f, vec3(1), 1, 1); b.decal(p + vec3(0, 0, 0.11f), Z, Y, w * 1.6f, h * 1.6f, D_SOFT, c, 0.2f, 1); }
        }
}
void board(Builder& b, float w, float h, const std::string& title, const std::vector<std::string>& lines) {
    b.box({0, 0, 0.02f}, {w / 2, h / 2, 0.02f}, Mat(M_PLAIN, {0.1f, 0.13f, 0.15f}, 0.1f), 0.008f);
    for (int i = -1; i <= 1; i += 2) { b.box({0, i * h / 2, 0.03f}, {w / 2 + 0.03f, 0.03f, 0.035f}, Steel, 0.01f); b.box({i * w / 2, 0, 0.03f}, {0.03f, h / 2, 0.035f}, Steel, 0.01f); }
    b.text(title, {0, h / 2 - 0.17f, 0.045f}, X, Y, std::min(0.12f, (w - 0.2f) / Builder::textWidth(title, 1.0f)), vec3(1.0f, 0.78f, 0.25f), 1.0f);
    float y = h / 2 - 0.4f;
    const float lh = std::min(0.17f, (h - 0.5f) / std::max<size_t>(1, lines.size()));
    for (const std::string& s : lines) { b.text(s, {-w / 2 + 0.1f, y, 0.045f}, X, Y, std::min(lh * 0.42f, (w - 0.2f) / std::max(0.1f, Builder::textWidth(s, 1.0f))), vec3(0.9f, 0.92f, 0.9f), 0.5f, 1); y -= lh; }
}
void clock(Builder& b) {
    b.cyl({0, 0, 0}, {0, 0, 0.05f}, 0.2f, 0.2f, 20, Dark);
    b.cyl({0, 0, 0.05f}, {0, 0, 0.055f}, 0.18f, 0.18f, 20, White);
    for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f; b.box({std::sin(a) * 0.15f, std::cos(a) * 0.15f, 0.058f}, vec3(0.006f), Black, 0.001f); }
    b.box({0.03f, 0.03f, 0.06f}, {0.04f, 0.006f, 0.002f}, Black, 0.001f);
    b.box({0, 0.06f, 0.062f}, {0.004f, 0.06f, 0.002f}, Black, 0.001f);
}
void rug(Builder& b, float w, float d, const vec3& a, const vec3& c) {
    b.box({0, 0.008f, 0}, {w / 2, 0.01f, d / 2}, Mat(M_FABRIC, a, 0, 0.5f), 0.006f);
    b.box({0, 0.013f, 0}, {w / 2 - 0.15f, 0.007f, d / 2 - 0.15f}, Mat(M_FABRIC, c, 0, 0.5f), 0.004f);
    b.box({0, 0.017f, 0}, {w / 2 - 0.25f, 0.005f, d / 2 - 0.25f}, Mat(M_FABRIC, a, 0, 0.5f), 0.003f);
}
void hatStand(Builder& b) {
    shadow(b, 0.9f, 0.9f);
    b.lathe({0, 0, 0}, {{0.24f, 0}, {0.24f, 0.05f}, {0.2f, 0.09f}, {0.17f, 0.7f}, {0.22f, 0.78f}, {0.22f, 0.82f}, {0, 0.82f}}, 20, Mat(M_PANEL, vec3(0.9f, 0.88f, 0.82f), 0.1f, 1));
    b.torus({0, 0.8f, 0}, Y, 0.225f, 0.012f, 20, 5, Glow({1, 0.75f, 0.3f}, 3));
    b.cbox({0, 0.41f, 0}, {0.18f, 0.41f, 0.18f});
}
void spotRig(Builder& b, float w) {
    b.tube({{-w / 2, 0, 0}, {w / 2, 0, 0}}, 0.03f, 6, Dark);
    const int n = std::max(2, (int)(w / 0.8f));
    for (int i = 0; i < n; ++i) { auto s = b.at({-w / 2 + w * (i + 0.5f) / n, -0.12f, 0}, 0, 0.5f); b.cyl({0, 0.05f, 0}, {0, -0.14f, 0}, 0.05f, 0.075f, 10, Black, false); b.cyl({0, -0.13f, 0}, {0, -0.125f, 0}, 0.068f, 0.068f, 10, Glow({1, 0.92f, 0.75f}, 5)); }
}
void minecart(Builder& b, Rng& r) {
    shadow(b, 1.6f, 2.0f);
    b.solid({0, 0.55f, 0}, {0.45f, 0.3f, 0.65f}, Rust, 0.05f);
    b.box({0, 0.86f, 0}, {0.48f, 0.03f, 0.68f}, Dark, 0.012f);
    b.box({0, 0.875f, 0}, {0.4f, 0.02f, 0.6f}, Mat(M_ROCK, vec3(0.7f)), 0.01f);
    for (int i = 0; i < 8; ++i) { const float px = r.range(-0.28f, 0.28f), pz = r.range(-0.45f, 0.45f), size = r.range(0.1f, 0.17f); const uint32_t seed = r.next(); b.rock({px, 0.93f, pz}, vec3(size), seed, Mat(M_ROCK, vec3(0.9f)), 0); }
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) b.cyl({i * 0.36f, 0.17f, j * 0.4f}, {i * 0.42f, 0.17f, j * 0.4f}, 0.14f, 0.14f, 14, Dark);
}
void rails(Builder& b, float len) {
    for (float z = -len / 2 + 0.3f; z < len / 2; z += 0.7f) b.box({0, 0.025f, z}, {0.65f, 0.025f, 0.09f}, Mat(M_WOOD, vec3(0.55f)), 0.008f);
    for (int i = -1; i <= 1; i += 2) b.box({i * 0.4f, 0.08f, 0}, {0.025f, 0.035f, len / 2}, Rust, 0.008f);
}
void web(Builder& b, float s) {
    const vec3 q[4] = {{s, -s, 0.02f}, {0.02f, -s, s * 0.6f}, {0.02f, 0, 0.02f}, {s, 0, 0.02f}};
    b.decalQuad(q, D_WEB, vec3(1), 0.9f, 0, 0, {1, 0, 0, 1});
    const vec3 p[4] = {{0.02f, -s, s}, {0.02f, -s, 0.02f}, {0.02f, 0, 0.02f}, {0.02f, 0, s}};
    b.decalQuad(p, D_WEB, vec3(1), 0.8f, 0, 0, {1, 0, 0, 1});
}
void lantern(Builder& b) {
    b.cyl({0, 0, 0}, {0, 0.05f, 0}, 0.075f, 0.065f, 10, Dark);
    b.cyl({0, 0.05f, 0}, {0, 0.17f, 0}, 0.045f, 0.045f, 10, Glow({1, 0.7f, 0.3f}, 4));
    b.cyl({0, 0.17f, 0}, {0, 0.22f, 0}, 0.065f, 0.03f, 10, Dark);
    b.torus({0, 0.22f, 0}, Z, 0.07f, 0.006f, 12, 4, Steel);
    b.decal({0, 0.1f, 0}, Z, Y, 0.9f, 0.9f, D_SOFT, {1, 0.65f, 0.3f}, 0.5f, 1);
    b.decal({0, 0.1f, 0}, X, Y, 0.9f, 0.9f, D_SOFT, {1, 0.65f, 0.3f}, 0.5f, 1);
}
void bodyBag(Builder& b, Rng& r) {
    const Mat bag(M_RUBBER, r.chance(0.5f) ? vec3(0.13f, 0.14f, 0.15f) : vec3(0.34f, 0.36f, 0.30f), 0.15f, 0.8f);
    shadow(b, 0.9f, 2.0f, 0.7f);
    b.sphere({0, 0.11f, -0.62f}, {0.17f, 0.13f, 0.19f}, bag, 8, 12);
    b.sphere({0, 0.13f, -0.18f}, {0.27f, 0.17f, 0.42f}, bag, 9, 14);
    b.sphere({0.02f, 0.10f, 0.35f}, {0.22f, 0.13f, 0.40f}, bag, 8, 12);
    for (int e = -1; e <= 1; e += 2) b.sphere({e * 0.21f, 0.08f, 0.0f}, {0.08f, 0.07f, 0.40f}, bag, 6, 9);
    std::vector<vec3> z;
    for (int i = 0; i <= 14; ++i) { const float t = i / 14.0f; z.push_back({0.012f * std::sin(i * 2.0f), 0.18f + 0.115f * std::sin(3.14f * std::min(1.0f, 0.15f + t * 0.95f)), -0.72f + t * 1.35f}); }
    b.tube(z, 0.008f, 4, Steel, false);
    b.box({0.10f, 0.24f, 0.32f}, {0.035f, 0.002f, 0.022f}, White, 0);
    b.decal({0.1f, 0.008f, 0.1f}, Y, Z, 1.2f, 1.5f, D_POOL, vec3(0.8f), 0.95f, 4);
    b.cbox({0, 0.1f, -0.1f}, {0.2f, 0.1f, 0.6f});
}
void drain(Builder& b) {
    b.decal({0, 0.004f, 0}, Y, Z, 1.6f, 1.6f, D_STAIN, vec3(0.7f), 0.8f);
    b.box({0, 0.004f, 0}, {0.19f, 0.006f, 0.19f}, Dark, 0.003f);
    b.box({0, 0.0075f, 0}, {0.16f, 0.004f, 0.16f}, Black, 0);
    for (int i = -4; i <= 4; ++i) b.box({i * 0.036f, 0.010f, 0}, {0.008f, 0.004f, 0.16f}, Steel, 0.001f);
}
void litter(Builder& b, Rng& r) {
    const vec3 cols[5] = {{0.7f, 0.1f, 0.1f}, {0.1f, 0.3f, 0.65f}, {0.2f, 0.5f, 0.2f}, {0.85f, 0.7f, 0.2f}, {0.7f, 0.7f, 0.72f}};
    const vec3 c = cols[r.i(5)];
    switch (r.i(9)) {
    case 0: { b.cyl({-0.055f, 0.032f, 0}, {0.055f, 0.032f, 0}, 0.032f, 0.032f, 10, Mat(M_PLAIN, c, 0.5f)); b.cyl({0.055f, 0.032f, 0}, {0.060f, 0.032f, 0}, 0.030f, 0.026f, 10, Steel); break; }   // a can
    case 1: { auto s = b.at({0, 0.034f, 0}, 0, 1.5708f); b.lathe({0, -0.1f, 0}, {{0.034f, 0}, {0.034f, 0.13f}, {0.013f, 0.18f}, {0.013f, 0.23f}, {0, 0.23f}}, 9, Mat(M_PLAIN, r.chance(0.5f) ? vec3(0.08f, 0.22f, 0.08f) : vec3(0.25f, 0.12f, 0.03f), 0.25f)); break; }   // a bottle
    case 2: for (int i = 0; i < 3; ++i) { const float px = r.range(-0.12f, 0.12f), pz = r.range(-0.12f, 0.12f); const uint32_t seed = r.next(); b.rock({px, 0.02f, pz}, vec3(0.028f), seed, Mat(M_PLAIN, vec3(0.78f, 0.76f, 0.68f)), 0); } break;   // crumpled paper
    case 3: for (int i = 0; i < 8; ++i) { const vec3 p{r.range(-0.16f, 0.16f), 0.004f, r.range(-0.16f, 0.16f)}; const float a = r.range(0, 6.28f), l = r.range(0.015f, 0.05f); b.quad(p, p + vec3(std::cos(a + 1.1f), 0.1f, std::sin(a + 1.1f)) * l, p + vec3(std::cos(a + 0.5f), 0.15f, std::sin(a + 0.5f)) * l * 1.3f, p + vec3(std::cos(a), 0, std::sin(a)) * l, Mat(M_PLAIN, vec3(0.55f, 0.68f, 0.68f), 0.4f)); } break;   // glass
    case 4: { std::vector<vec3> p; float a = r.range(0, 6.28f); vec3 q(0, 0.01f, 0); for (int i = 0; i < 9; ++i) { p.push_back(q); a += r.range(-0.8f, 0.8f); q += vec3(std::cos(a), 0, std::sin(a)) * 0.11f; } b.tube(p, 0.009f, 4, Mat(M_RUBBER, r.chance(0.6f) ? vec3(0.1f) : c * 0.6f), false); break; }   // cable
    case 5: b.decal({0, 0.005f, 0}, Y, Z, 0.6f, 0.6f, D_PAPER); break;
    case 6: { b.lathe({0, 0, 0}, {{0.028f, 0}, {0.038f, 0.085f}, {0.036f, 0.085f}, {0.026f, 0.004f}, {0, 0.004f}}, 10, Mat(M_PLAIN, vec3(0.85f, 0.83f, 0.78f))); b.decal({0.08f, 0.004f, 0.02f}, Y, Z, 0.3f, 0.22f, D_STAIN); break; }   // a cup
    case 7: for (int i = 0; i < 5; ++i) b.box({r.range(-0.14f, 0.14f), 0.006f, r.range(-0.14f, 0.14f)}, {0.012f, 0.006f, 0.007f}, Mat(M_METAL, vec3(0.7f, 0.6f, 0.4f), 0.7f), 0.002f); break;   // bolts
    default: { auto s = b.at({0, 0.012f, 0}, r.range(0, 6)); b.box({0, 0, 0}, {0.075f, 0.010f, 0.105f}, Wood, 0.003f); b.box({0, 0.011f, 0.005f}, {0.066f, 0.002f, 0.09f}, White, 0); for (int i = 0; i < 5; ++i) b.box({-0.01f, 0.0135f, -0.06f + i * 0.026f}, {0.045f, 0.0005f, 0.002f}, Dark, 0); break; }   // a clipboard
    }
}
void fixture(Builder& b, int kind, Rng& r) {
    switch (kind) {
    case 0: {   // a junction box with conduits that run up and away
        b.box({0, 0, 0.05f}, {0.13f, 0.17f, 0.05f}, Mat(M_METAL, vec3(0.5f, 0.54f, 0.52f), 0.4f), 0.01f);
        for (int i = -1; i <= 1; ++i) { b.tube({{i * 0.06f, 0.17f, 0.04f}, {i * 0.06f, 0.55f, 0.03f}, {i * 0.06f + 0.02f, 0.62f, 0.03f}, {i * 0.06f + 0.5f, 0.64f - i * 0.05f, 0.03f}}, 0.012f, 5, Steel, false); b.box({i * 0.06f, 0.36f, 0.025f}, {0.022f, 0.010f, 0.025f}, Dark, 0.003f); }
        b.sphere({0.08f, 0.1f, 0.103f}, vec3(0.010f), Glow({1, 0.2f, 0.1f}, 3), 4, 7);
        b.decal({-0.02f, -0.02f, 0.102f}, Z, Y, 0.12f, 0.12f, D_POSTER_VOLT);
        break;
    }
    case 1: {   // pressure gauges on a pipe
        b.tube({{-0.55f, -0.10f, 0.07f}, {0.55f, -0.10f, 0.07f}}, 0.035f, 9, Rust, false);
        for (int i = -1; i <= 1; ++i) { const float x = i * 0.33f; b.cyl({x, -0.08f, 0.07f}, {x, 0.03f, 0.07f}, 0.014f, 0.014f, 6, Mat(M_GOLD, vec3(0.8f), 0.8f)); b.cyl({x, 0.09f, 0.05f}, {x, 0.09f, 0.09f}, 0.068f, 0.068f, 16, Mat(M_GOLD, vec3(0.75f), 0.8f)); b.cyl({x, 0.09f, 0.09f}, {x, 0.09f, 0.0915f}, 0.058f, 0.058f, 16, White); const float a = r.range(-2, 2); b.box({x + std::sin(a) * 0.02f, 0.09f + std::cos(a) * 0.02f, 0.094f}, {0.003f, 0.003f, 0.001f}, Red, 0); b.tube({{x, 0.09f, 0.094f}, {x + std::sin(a) * 0.045f, 0.09f + std::cos(a) * 0.045f, 0.094f}}, 0.0025f, 3, Red, false); }
        for (int e = -1; e <= 1; e += 2) b.torus({e * 0.5f, -0.10f, 0.07f}, X, 0.042f, 0.012f, 10, 5, Dark);
        break;
    }
    case 2:   // a vent with bent slats
        b.box({0, 0, 0.015f}, {0.36f, 0.24f, 0.015f}, Steel, 0.006f);
        b.box({0, 0, 0.028f}, {0.32f, 0.20f, 0.004f}, Black, 0);
        for (int i = 0; i < 7; ++i) { auto s = b.at({0, -0.17f + i * 0.057f, 0.035f}, 0, 0.6f, i == 3 ? 0.10f : 0); b.box({0, 0, 0}, {0.32f, 0.003f, 0.022f}, Steel, 0.001f); }
        b.decal({0, -0.5f, 0.004f}, Z, Y, 0.7f, 0.7f, D_GRIME, vec3(1), 0.8f);
        break;
    case 3: {   // an enamel sign
        static const char* t[8] = {"SECTOR 9", "NO EXIT", "KEEP QUIET", "LEVEL -4", "WASH HANDS", "WAY OUT ->", "DO NOT RUN", "IT LISTENS"};
        const vec3 c = r.chance(0.5f) ? vec3(0.62f, 0.12f, 0.10f) : r.chance(0.5f) ? vec3(0.75f, 0.58f, 0.12f) : vec3(0.12f, 0.28f, 0.42f);
        auto s = b.at({0, 0, 0}, 0, 0, r.chance(0.3f) ? 0.12f : 0);
        b.box({0, 0, 0.012f}, {0.44f, 0.15f, 0.008f}, Mat(M_PLAIN, c, 0.15f), 0.006f);
        b.text(t[r.i(8)], {0, 0, 0.022f}, X, Y, 0.115f, vec3(0.95f), 0, 0, true);
        for (int i = 0; i < 4; ++i) b.sphere({i & 1 ? 0.41f : -0.41f, i & 2 ? 0.12f : -0.12f, 0.02f}, vec3(0.009f), Steel, 3, 6);
        b.decal({0, 0, 0.0225f}, Z, Y, 0.86f, 0.28f, D_GRIME, vec3(1), 0.6f);
        break;
    }
    case 4:   // a loudspeaker horn
        b.box({0, 0, 0.03f}, {0.07f, 0.09f, 0.03f}, Dark, 0.01f);
        b.cyl({0, 0, 0.06f}, {0, -0.02f, 0.14f}, 0.03f, 0.045f, 10, Mat(M_PLAIN, vec3(0.6f, 0.6f, 0.55f), 0.2f));
        b.cyl({0, -0.02f, 0.14f}, {0, -0.05f, 0.30f}, 0.045f, 0.14f, 14, Mat(M_PLAIN, vec3(0.6f, 0.6f, 0.55f), 0.2f), false);
        b.cyl({0, -0.05f, 0.30f}, {0, -0.02f, 0.14f}, 0.135f, 0.04f, 14, Black, false);
        break;
    case 5: {   // a cable tray with sagging cables
        b.box({0, 0, 0.08f}, {0.9f, 0.012f, 0.08f}, Mat(M_GRATE, vec3(0.6f), 0.5f), 0.003f);
        b.box({0, 0.03f, 0.155f}, {0.9f, 0.03f, 0.004f}, Steel, 0.001f);
        for (int i = 0; i < 4; ++i) { std::vector<vec3> p; for (int k = 0; k <= 7; ++k) p.push_back({-0.9f + k * 0.257f, 0.022f + 0.008f * std::sin(k * 1.3f + i), 0.03f + i * 0.03f}); b.tube(p, 0.011f, 5, Mat(M_RUBBER, i == 1 ? vec3(0.45f, 0.08f, 0.06f) : i == 2 ? vec3(0.08f, 0.16f, 0.35f) : vec3(0.1f)), false); }
        b.tube({{0.3f, 0.01f, 0.15f}, {0.33f, -0.12f, 0.19f}, {0.31f, -0.34f, 0.17f}, {0.36f, -0.42f, 0.20f}}, 0.010f, 5, Rubber);
        break;
    }
    case 6:   // a hose reel
        b.torus({0, 0, 0.09f}, Z, 0.17f, 0.035f, 20, 7, Mat(M_RUBBER, vec3(0.5f, 0.12f, 0.08f)));
        b.torus({0, 0, 0.09f}, Z, 0.12f, 0.03f, 18, 6, Mat(M_RUBBER, vec3(0.45f, 0.10f, 0.07f)));
        b.cyl({0, 0, 0.02f}, {0, 0, 0.035f}, 0.23f, 0.23f, 20, Red);
        b.cyl({0, 0, 0.0f}, {0, 0, 0.17f}, 0.04f, 0.04f, 10, Steel);
        b.tube({{0.17f, -0.05f, 0.10f}, {0.2f, -0.35f, 0.12f}, {0.14f, -0.62f, 0.10f}, {0.17f, -0.75f, 0.10f}}, 0.018f, 6, Mat(M_RUBBER, vec3(0.5f, 0.12f, 0.08f)));
        b.cyl({0.17f, -0.75f, 0.10f}, {0.18f, -0.87f, 0.10f}, 0.018f, 0.010f, 7, Mat(M_GOLD, vec3(0.8f), 0.8f));
        break;
    case 7:   // an old telephone, off the hook
        b.box({0, 0, 0.04f}, {0.09f, 0.14f, 0.04f}, Mat(M_PLAIN, {0.55f, 0.10f, 0.08f}, 0.15f), 0.015f);
        for (int i = 0; i < 12; ++i) b.box({-0.035f + (i % 3) * 0.035f, 0.02f - (i / 3) * 0.032f, 0.082f}, {0.011f, 0.010f, 0.004f}, White, 0.002f);
        { std::vector<vec3> p; for (int i = 0; i <= 26; ++i) { const float t = i / 26.0f; p.push_back({0.07f + 0.014f * std::cos(i * 2.2f) + 0.05f * t, -0.12f - 0.55f * t, 0.05f + 0.014f * std::sin(i * 2.2f)}); } b.tube(p, 0.004f, 4, Dark, false); }
        { auto s = b.at({0.125f, -0.76f, 0.05f}, 0.4f, 0.2f, 0.15f); b.box({0, 0, 0}, {0.022f, 0.10f, 0.018f}, Mat(M_PLAIN, {0.55f, 0.10f, 0.08f}, 0.15f), 0.012f); for (int e = -1; e <= 1; e += 2) b.cyl({0, e * 0.085f, 0.0f}, {0, e * 0.085f, 0.045f}, 0.030f, 0.034f, 9, Mat(M_PLAIN, {0.55f, 0.10f, 0.08f}, 0.15f)); }
        break;
    case 8:   // a keypad that still blinks
        b.box({0, 0, 0.02f}, {0.07f, 0.11f, 0.02f}, Dark, 0.008f);
        b.box({0, 0.07f, 0.041f}, {0.05f, 0.022f, 0.002f}, Glow(r.chance(0.5f) ? vec3(0.2f, 1.0f, 0.4f) : vec3(1.0f, 0.2f, 0.1f), 1.5f), 0);
        for (int i = 0; i < 12; ++i) b.box({-0.035f + (i % 3) * 0.035f, 0.025f - (i / 3) * 0.034f, 0.043f}, {0.012f, 0.011f, 0.004f}, Steel, 0.002f);
        break;
    case 9:   // a stretch of pipe with a valve wheel and a leak
        for (float x : {-0.32f, 0.0f, 0.30f}) { b.tube({{x, 0.7f, 0.08f}, {x, -0.2f, 0.08f}, {x + 0.03f, -0.28f, 0.08f}, {x + 0.12f, -0.32f, 0.06f}, {x + 0.14f, -0.33f, -0.02f}}, x == 0 ? 0.045f : 0.028f, 8, x == 0 ? Rust : Mat(M_METAL, vec3(0.42f, 0.5f, 0.5f), 0.4f)); b.torus({x, 0.35f, 0.08f}, Y, x == 0 ? 0.055f : 0.036f, 0.010f, 10, 5, Dark); }
        b.cyl({0, 0.1f, 0.08f}, {0, 0.1f, 0.2f}, 0.012f, 0.012f, 6, Steel);
        b.torus({0, 0.1f, 0.2f}, Z, 0.085f, 0.011f, 16, 6, Red);
        for (int i = 0; i < 3; ++i) { const float a = i * 1.047f; b.cyl({std::cos(a) * -0.08f, 0.1f + std::sin(a) * -0.08f, 0.2f}, {std::cos(a) * 0.08f, 0.1f + std::sin(a) * 0.08f, 0.2f}, 0.007f, 0.007f, 5, Red); }
        b.decal({0, -0.8f, 0.004f}, Z, Y, 0.6f, 1.0f, D_RUST, vec3(1), 0.9f);
        break;
    default: {   // a notice board full of missing apes
        b.box({0, 0, 0.015f}, {0.55f, 0.36f, 0.015f}, Mat(M_CARDBOARD, vec3(0.75f, 0.55f, 0.35f)), 0.004f);
        for (int e = -1; e <= 1; e += 2) { b.box({e * 0.56f, 0, 0.02f}, {0.015f, 0.38f, 0.02f}, Wood, 0.004f); b.box({0, e * 0.37f, 0.02f}, {0.57f, 0.015f, 0.02f}, Wood, 0.004f); }
        for (int i = 0; i < 5; ++i) { const float x = -0.40f + i * 0.2f; auto s = b.at({x, i % 2 ? 0.10f : -0.08f, 0.032f}, 0, 0, r.range(-0.16f, 0.16f)); b.box({0, 0, 0}, {0.085f, 0.115f, 0.001f}, White, 0); b.box({0, 0.03f, 0.0015f}, {0.05f, 0.05f, 0.0005f}, Mat(M_PLAIN, vec3(0.3f, 0.2f, 0.14f)), 0); b.sphere({0, 0.03f, 0.002f}, {0.028f, 0.032f, 0.002f}, Mat(M_PLAIN, vec3(0.62f, 0.45f, 0.34f)), 4, 9); b.text("MISSING", {0, -0.05f, 0.002f}, X, Y, 0.028f, {0.7f, 0.08f, 0.05f}, 0, 0, true); b.box({0, -0.085f, 0.0015f}, {0.05f, 0.002f, 0.0005f}, Dark, 0); b.sphere({0, 0.105f, 0.004f}, vec3(0.007f), Red, 3, 5); if (i == 3) b.decal({0, 0.02f, 0.003f}, Z, Y, 0.18f, 0.2f, D_HAND, vec3(1), 0.95f, 4); }
        break;
    }
    }
}
void hooks(Builder& b, float drop, Rng& r) {
    b.box({0, -0.04f, 0}, {0.95f, 0.03f, 0.04f}, Dark, 0.006f);
    for (int i = -1; i <= 1; ++i) {
        const float x = i * 0.65f, L = drop * r.range(0.75f, 1.0f);
        for (int k = 0; k * 0.055f < L; ++k) b.torus({x, -0.08f - k * 0.055f, 0}, k & 1 ? X : Z, 0.022f, 0.006f, 6, 4, Steel);
        b.tube({{x, -0.08f - L, 0}, {x, -0.2f - L, 0}, {x + 0.03f, -0.29f - L, 0}, {x + 0.09f, -0.29f - L, 0}, {x + 0.11f, -0.21f - L, 0}}, 0.010f, 6, Steel);
        if (r.chance(0.6f)) { b.sphere({x + 0.05f, -0.45f - L, 0}, {0.09f, 0.20f, 0.08f}, Mat(M_FLESH, vec3(0.8f), 0, 0.4f), 7, 10); b.cyl({x + 0.05f, -0.62f - L, 0}, {x + 0.05f, -0.75f - L, 0}, 0.025f, 0.02f, 7, Mat(M_PLAIN, vec3(0.8f, 0.72f, 0.56f))); }
    }
}
void altar(Builder& b, Rng& r) {
    const Mat f(M_FLESH, vec3(0.8f, 0.6f, 0.6f), 0, 0.6f), rk(M_ROCK, vec3(0.5f), 0, 1.6f);
    b.rock({0, 0.18f, 0}, {0.55f, 0.35f, 0.5f}, r.next(), rk, 1);
    b.cyl({0, 0.1f, 0}, {0, 0.60f, 0}, 0.34f, 0.24f, 9, rk);
    b.sphere({0, 0.60f, 0}, {0.25f, 0.06f, 0.25f}, f, 6, 12);
    for (int i = 0; i < 9; ++i) { const float a = i * 0.698f; std::vector<vec3> p; for (int k = 0; k <= 7; ++k) { const float t = k / 7.0f, w = a + 0.4f * std::sin(t * 3 + i); p.push_back({std::cos(w) * (0.18f + 1.1f * t * t), 0.62f * (1 - t) * (1 - t) + 0.04f + 0.10f * std::sin(t * 6.28f) * (1 - t), std::sin(w) * (0.18f + 1.1f * t * t)}); } b.tube(p, 0.030f - 0.002f * (i % 4), 6, f); }
    for (int i = 0; i < 6; ++i) { const float a = i * 1.047f + 0.4f; b.cyl({std::cos(a) * 0.27f, 0.52f, std::sin(a) * 0.27f}, {std::cos(a) * 0.38f, 0.86f, std::sin(a) * 0.38f}, 0.022f, 0.004f, 6, Mat(M_PLAIN, vec3(0.8f, 0.72f, 0.56f))); }
    b.decal({0, 0.012f, 0}, Y, Z, 3.2f, 3.2f, D_POOL, vec3(0.8f), 0.95f, 4);
    b.cbox({0, 0.31f, 0}, {0.22f, 0.31f, 0.22f});
}
}  // namespace prop
