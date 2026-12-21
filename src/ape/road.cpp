#include "ape/road.h"

#include <cmath>
#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/mode.h"

using glm::vec3;

namespace {
constexpr float kPi = 3.14159265f;

glm::mat4 xfOf(const vec3& o, const vec3& pos, float yaw) { return glm::translate(glm::mat4(1.0f), o + pos) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)); }
vec3 rotY(const vec3& v, float yaw) { const float c = std::cos(yaw), s = std::sin(yaw); return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z}; }

// Everything one building needs to remember about where it stands.
struct Site {
    Geo& g;
    RoadInfo& info;
    vec3 O;            // zone origin (not part of the info coordinates)
    vec3 pos;          // local
    float yaw = 0;
    int poi = -1;
    vec3 world(const vec3& local) const { return pos + rotY(local, yaw); }
    void begin() { g.b.setTransform(xfOf(O, pos, yaw)); }
    void end() { g.b.setTransform(glm::translate(glm::mat4(1.0f), O)); }
    void lamp(const vec3& local, float radius, const vec3& col, float intensity, float flicker = 0) { g.lamp(world(local), radius, col, intensity, 0, flicker); }
    void loot(const vec3& local, int tier) { RoadLoot l; l.pos = world(local); l.poi = poi; l.tier = tier; info.loot.push_back(l); }
    void disc(const vec3& local, float r) { const vec3 w = world(local); info.obstacles.push_back({w.x, w.z, r}); }
};

// a plain four-walled building, door in the +z wall
void shell(Site& s, float W, float D, float H, int wallc, int roofc, int trim, float doorW = 2.2f, bool gable = true) {
    Geo& g = s.g;
    g.deco({0, 0.02f, 0}, {W * 0.5f, 0.02f, D * 0.5f}, DC_WOOD);
    for (float x = -W * 0.5f + 0.5f; x < W * 0.5f; x += 0.5f) g.deco({x, 0.04f, 0}, {0.008f, 0.002f, D * 0.5f}, DC_WOOD_DARK);
    g.wall({-W * 0.5f, 0, -D * 0.5f}, {W * 0.5f, 0, -D * 0.5f}, H, 0.3f, wallc, {}, trim);
    g.wall({-W * 0.5f, 0, -D * 0.5f}, {-W * 0.5f, 0, D * 0.5f}, H, 0.3f, wallc, {}, trim);
    g.wall({W * 0.5f, 0, -D * 0.5f}, {W * 0.5f, 0, D * 0.5f}, H, 0.3f, wallc, {}, trim);
    g.wall({-W * 0.5f, 0, D * 0.5f}, {W * 0.5f, 0, D * 0.5f}, H, 0.3f, wallc, {{0.5f - doorW * 0.5f / W, 0.5f + doorW * 0.5f / W, 2.5f}}, trim);
    // door frame and windows
    g.deco({-doorW * 0.5f - 0.06f, 1.25f, D * 0.5f}, {0.06f, 1.25f, 0.18f}, trim);
    g.deco({doorW * 0.5f + 0.06f, 1.25f, D * 0.5f}, {0.06f, 1.25f, 0.18f}, trim);
    g.deco({0, 2.55f, D * 0.5f}, {doorW * 0.5f + 0.12f, 0.06f, 0.18f}, trim);
    for (int sd = -1; sd <= 1; sd += 2) {
        g.deco({sd * (W * 0.5f + 0.01f), 1.7f, 0}, {0.03f, 0.55f, 0.9f}, DC_GLASS_TEAL);
        g.deco({sd * (W * 0.5f + 0.02f), 1.7f, 0}, {0.02f, 0.62f, 1.0f}, trim);
        g.deco({sd * (W * 0.5f - 0.2f), 1.7f, -D * 0.25f}, {0.03f, 0.55f, 0.5f}, DC_GLASS_TEAL);
    }
    for (float x : {-W * 0.3f, W * 0.3f}) {
        g.deco({x, 1.7f, D * 0.5f + 0.01f}, {0.7f, 0.5f, 0.03f}, DC_GLASS_TEAL);
        g.deco({x, 1.7f, D * 0.5f + 0.02f}, {0.78f, 0.58f, 0.02f}, trim);
    }
    // the roof
    if (gable) {
        const float rise = 1.9f, ang = std::atan2(rise, W * 0.5f), len = std::hypot(rise, W * 0.5f) * 0.5f + 0.3f;
        for (int sd = -1; sd <= 1; sd += 2) {
            const glm::mat4 M = glm::translate(glm::mat4(1.0f), vec3(sd * W * 0.25f, H + rise * 0.5f, 0)) * glm::rotate(glm::mat4(1.0f), -sd * ang, vec3(0, 0, 1));
            g.b.boxM(M, {len, 0.1f, D * 0.5f + 0.35f}, roofc);
        }
        for (float z : {-D * 0.5f, D * 0.5f}) {
            const vec3 n(0, 0, z > 0 ? 1.0f : -1.0f);
            g.b.tri({-W * 0.5f, H, z}, {W * 0.5f, H, z}, {0, H + rise, z}, n, n, n, wallc);
            g.b.tri({W * 0.5f, H, z}, {-W * 0.5f, H, z}, {0, H + rise, z}, -n, -n, -n, wallc);
        }
        g.deco({W * 0.3f, H + 1.7f, -D * 0.2f}, {0.35f, 0.9f, 0.35f}, DC_BRICK);   // chimney
    } else {
        g.deco({0, H + 0.1f, 0}, {W * 0.5f + 0.25f, 0.12f, D * 0.5f + 0.25f}, roofc);
        g.deco({0, H + 0.28f, D * 0.5f + 0.2f}, {W * 0.5f + 0.25f, 0.1f, 0.06f}, trim);
    }
    s.disc({-W * 0.3f, 0, 0}, std::min(D, W) * 0.55f);
    s.disc({W * 0.3f, 0, 0}, std::min(D, W) * 0.55f);
    s.disc({0, 0, 0}, std::min(D, W) * 0.55f);
}

void furniture(Site& s, float W, float D, Rng& rng) {
    Geo& g = s.g;
    g.desk({W * 0.25f, 0, 0.5f}, 0.3f, 1.4f, 0.8f);
    g.solid({-W * 0.3f, 0.3f, -D * 0.25f}, {0.5f, 0.3f, 1.0f}, rng.chance(0.5f) ? DC_RED : DC_TEAL, 0);   // a bed
    g.deco({-W * 0.3f, 0.64f, -D * 0.25f - 0.6f}, {0.4f, 0.06f, 0.25f}, DC_WHITE);
}

void crates(Site& s, float W, float D, int n, int tierBase, Rng& rng) {
    for (int i = 0; i < n; ++i) {
        const float x = -W * 0.5f + 1.0f + (W - 2.0f) * (i + 0.5f) / n, z = -D * 0.5f + 0.8f;
        const float sz = rng.range(0.7f, 0.95f);
        s.g.crate({x, 0, z}, sz, rng.range(-0.3f, 0.3f), i % 2 ? DC_WOOD : DC_BROWN);
        s.loot({x, sz + 0.05f, z}, tierBase + (rng.chance(0.2f) ? 1 : 0));
    }
}

void sign(Geo& g, const vec3& c, const vec3& n, const std::string& text, float px, int bg, int fg, bool glow = true) {
    g.sign(c, glm::normalize(glm::cross(vec3(0, 1, 0), n)), text, px, bg, fg, glow);
}

// ------------------------------------------------------------------------------------------------------------------------------
void buildHouse(Site& s, Rng& rng) {
    static const int walls[5] = {DC_CREAM, DC_SKY, DC_MINT, DC_TAN, DC_PINK}, roofs[5] = {DC_RED, DC_BROWN, DC_BRICK, DC_NAVY, DC_RUST};
    const int v = rng.i(5);
    s.begin();
    shell(s, 9, 7, 3.0f, walls[v], roofs[v], DC_WHITE);
    furniture(s, 9, 7, rng);
    crates(s, 9, 7, 2, 0, rng);
    // a fridge to rummage in
    s.g.solid({3.6f, 0.9f, -2.7f}, {0.4f, 0.9f, 0.4f}, DC_WHITE, 0);
    s.loot({3.6f, 1.3f, -2.1f}, 0);
    // porch, mailbox and a fence post or two
    s.g.deco({0, 0.05f, 4.4f}, {2.0f, 0.05f, 1.0f}, DC_WOOD_DARK);
    s.g.deco({4.2f, 0.7f, 4.5f}, {0.06f, 0.7f, 0.06f}, DC_WOOD_DARK);
    s.g.deco({4.2f, 1.45f, 4.5f}, {0.25f, 0.18f, 0.18f}, DC_RED);
    s.lamp({0, 2.4f, 0}, 9.0f, {1.0f, 0.82f, 0.5f}, 1.0f);
    s.end();
}

void buildGas(Site& s, Rng& rng) {
    Geo& g = s.g;
    s.begin();
    // the shop behind
    g.b.setTransform(xfOf(s.O, s.world({0, 0, -4.5f}), s.yaw));
    Site shop = s;
    shop.pos = s.world({0, 0, -4.5f});
    shell(shop, 8, 5, 3.2f, DC_CREAM, DC_RED, DC_RED, 2.4f, false);
    crates(shop, 8, 5, 2, 1, rng);
    g.shelf({-2.5f, 0, 0.3f}, 0, 2.0f, 1.8f, DC_METAL_DK, true);
    sign(g, {0, 3.4f, 2.62f}, {0, 0, 1}, "MART", 0.05f, DC_RED, DC_WHITE);
    shop.lamp({0, 2.6f, 0}, 9.0f, {1.0f, 0.95f, 0.8f}, 1.0f);
    s.begin();
    // canopy over two pump islands, towards the road
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = 0; sz < 2; ++sz) g.solid({sx * 3.5f, 2.3f, 3.0f + sz * 4.0f}, {0.15f, 2.3f, 0.15f}, DC_WHITE);
    g.deco({0, 4.7f, 5.0f}, {4.2f, 0.18f, 3.4f}, DC_RED);
    g.deco({0, 4.52f, 5.0f}, {4.0f, 0.04f, 3.2f}, DC_WHITE, 0, true);
    s.lamp({0, 4.2f, 5.0f}, 14.0f, {1.0f, 0.97f, 0.85f}, 1.2f);
    for (int sx = -1; sx <= 1; sx += 2) {
        const vec3 p(sx * 1.6f, 0, 5.0f);
        g.solid(p + vec3(0, 0.9f, 0), {0.35f, 0.9f, 0.3f}, DC_RED);
        g.deco(p + vec3(0, 1.5f, 0.31f), {0.22f, 0.15f, 0.01f}, DC_GREEN, 0, true);
        g.deco(p + vec3(sx * 0.37f, 1.1f, 0), {0.03f, 0.25f, 0.06f}, DC_BLACK);
        g.deco({sx * 1.6f, 0.03f, 5.0f}, {1.0f, 0.03f, 1.4f}, DC_CONCRETE);
        RoadStation st;
        st.pos = s.world(p);
        st.n = rotY({0, 0, 1}, s.yaw);
        s.info.pumps.push_back(st);
        s.disc(p, 0.7f);
    }
    // a tall lit price sign by the road
    g.solid({6.5f, 4.0f, 7.0f}, {0.15f, 4.0f, 0.15f}, DC_METAL);
    sign(g, {6.5f, 8.3f, 7.1f}, {0, 0, 1}, "FUEL", 0.14f, DC_BLACK, DC_YELLOW);
    g.barrel({-4.2f, 0, 6.5f}, 0.35f, 0.9f, DC_RED);
    g.barrel({-4.8f, 0, 6.3f}, 0.35f, 0.9f, DC_RED);
    s.loot({-4.2f, 0.95f, 6.5f}, 1);
    s.lamp({6.5f, 8.0f, 8.0f}, 16.0f, {1.0f, 0.9f, 0.4f}, 0.9f);
    s.end();
}

void buildFacility(Site& s, Rng& rng) {
    Geo& g = s.g;
    s.begin();
    shell(s, 14, 9, 4.0f, DC_CONCRETE, DC_METAL_DK, DC_METAL, 3.4f, false);
    crates(s, 14, 9, 3, 1, rng);
    g.deco({0, 0.06f, 0}, {5.0f, 0.02f, 2.0f}, DC_SLIME, 0, true);
    for (float x = -6.0f; x <= 6.0f; x += 3.0f) g.deco({x, 3.6f, 4.56f}, {0.9f, 0.05f, 0.02f}, DC_SLIME, 0, true);
    sign(g, {0, 3.2f, 4.7f}, {0, 0, 1}, "SECTOR 7", 0.06f, DC_BLACK, DC_SLIME);
    s.lamp({0, 3.2f, 0}, 12.0f, {0.4f, 1.0f, 0.5f}, 1.2f, 0.12f);
    s.lamp({0, 3.0f, 7.0f}, 12.0f, {0.4f, 1.0f, 0.5f}, 0.8f);
    // dish on the roof, fence posts, hazard barrels, a crashed saucer
    g.b.taper({4.5f, 4.2f, -2.0f}, {4.5f, 5.4f, -2.0f}, 0.1f, 0.1f, 6, DC_METAL, false, true);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(4.5f, 5.8f, -2.0f)) * glm::rotate(glm::mat4(1.0f), 0.7f, vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), vec3(1.4f, 0.25f, 1.4f)), DC_WHITE, false, 5, 10);
    for (int i = -4; i <= 4; ++i) g.solid({i * 2.2f, 0.8f, 10.5f}, {0.07f, 0.8f, 0.07f}, DC_METAL_DK);
    g.wall({-9.0f, 0, 10.5f}, {-3.0f, 0, 10.5f}, 1.6f, 0.05f, DC_METAL, {}, -1);
    g.wall({3.0f, 0, 10.5f}, {9.0f, 0, 10.5f}, 1.6f, 0.05f, DC_METAL, {}, -1);
    for (int i = 0; i < 4; ++i) g.barrel({-8.0f + i * 0.8f, 0, 6.5f}, 0.33f, 0.9f, i % 2 ? DC_SLIME : DC_YELLOW);
    const glm::mat4 sc = glm::translate(glm::mat4(1.0f), vec3(-12.0f, 0.9f, 3.0f)) * glm::rotate(glm::mat4(1.0f), 0.25f, vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), vec3(2.6f, 0.55f, 2.6f));
    g.b.sphereM(sc, DC_METAL, false, 6, 12);
    g.b.sphereM(glm::translate(sc, vec3(0, 0.9f, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.5f, 0.9f, 0.5f)), DC_GLASS_TEAL, true, 5, 8);
    s.lamp({-12.0f, 1.5f, 3.0f}, 8.0f, {0.4f, 1.0f, 0.6f}, 1.0f, 0.1f);
    s.disc({-12.0f, 0, 3.0f}, 2.4f);
    s.loot({-12.0f, 1.5f, 4.6f}, 2);
    s.end();
}

void buildFarm(Site& s, Rng& rng) {
    Geo& g = s.g;
    s.begin();
    shell(s, 12, 9, 4.6f, DC_RED, DC_METAL_DK, DC_WHITE, 4.4f, true);
    // white X on the barn front
    for (int sd = -1; sd <= 1; sd += 2) g.deco({sd * 3.1f, 2.0f, 4.56f}, {0.08f, 2.0f, 0.03f}, DC_WHITE);
    crates(s, 12, 9, 3, 0, rng);
    for (int i = 0; i < 6; ++i) g.deco({-4.5f + (i % 3) * 1.0f, 0.4f + (i / 3) * 0.8f, 1.5f}, {0.45f, 0.4f, 0.4f}, DC_GOLD);   // hay bales
    g.b.cylinder(glm::translate(glm::mat4(1.0f), vec3(8.5f, 4.0f, -1.0f)), 1.8f, 4.0f, 14, DC_CONCRETE);      // the silo
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(8.5f, 8.0f, -1.0f)) * glm::scale(glm::mat4(1.0f), vec3(1.85f, 1.0f, 1.85f)), DC_METAL, false, 4, 12);
    g.collider({8.5f, 4.0f, -1.0f}, {1.8f, 4.0f, 1.8f});
    s.disc({8.5f, 0, -1.0f}, 2.2f);
    // a tractor-ish wreck and a scarecrow
    g.solid({-8.0f, 0.7f, 5.0f}, {0.9f, 0.5f, 1.4f}, DC_GREEN);
    g.deco({-8.0f, 1.6f, 4.4f}, {0.5f, 0.5f, 0.5f}, DC_GLASS_TEAL);
    s.disc({-8.0f, 0, 5.0f}, 1.7f);
    g.deco({5.0f, 1.2f, 8.0f}, {0.05f, 1.2f, 0.05f}, DC_WOOD_DARK);
    g.deco({5.0f, 1.8f, 8.0f}, {0.8f, 0.05f, 0.05f}, DC_WOOD_DARK);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(5.0f, 2.3f, 8.0f)) * glm::scale(glm::mat4(1.0f), vec3(0.22f)), DC_GOLD, false, 4, 8);
    s.lamp({0, 3.5f, 0}, 11.0f, {1.0f, 0.8f, 0.45f}, 1.0f);
    s.end();
}

void buildDiner(Site& s, Rng& rng) {
    Geo& g = s.g;
    s.begin();
    shell(s, 10, 6, 3.4f, DC_CREAM, DC_RED, DC_RED, 2.4f, false);
    g.deco({0, 2.6f, 3.02f}, {5.05f, 0.25f, 0.03f}, DC_RED);
    for (float x = -4.6f; x <= 4.6f; x += 1.0f) g.deco({x, 2.6f, 3.04f}, {0.25f, 0.24f, 0.02f}, DC_WHITE);
    sign(g, {0, 4.6f, 0.0f}, {0, 0, 1}, "DINER", 0.18f, DC_BLACK, DC_PINK);
    g.solid({0, 0.5f, -0.8f}, {3.0f, 0.5f, 0.3f}, DC_METAL);   // counter
    for (int i = -2; i <= 2; ++i) g.deco({i * 1.1f, 0.55f, 0.3f}, {0.2f, 0.55f, 0.2f}, DC_RED);
    crates(s, 10, 6, 2, 0, rng);
    s.loot({0, 1.1f, -0.8f}, 1);
    for (int i = 0; i < 3; ++i) g.deco({-3.2f + i * 3.2f, 0.6f, 4.0f}, {0.5f, 0.05f, 0.5f}, DC_WHITE);   // outdoor tables
    s.lamp({0, 2.6f, 0}, 10.0f, {1.0f, 0.7f, 0.8f}, 1.0f);
    s.lamp({0, 4.4f, 3.0f}, 12.0f, {1.0f, 0.4f, 0.7f}, 0.9f);
    s.end();
}

// ------------------------------------------------------------------------------------------------------------------------------
void rock(Geo& g, RoadInfo& info, const vec3& p, float s, int c, Rng& rng, bool obstacle) {
    g.solid(p + vec3(0, s * 0.5f, 0), {s, s * 0.5f, s * 0.8f}, c, rng.range(0, 3.0f));
    g.solid(p + vec3(s * 0.5f, s * 0.3f, s * 0.9f), {s * 0.5f, s * 0.3f, s * 0.5f}, DC_BROWN, rng.range(0, 3.0f));
    if (obstacle) info.obstacles.push_back({p.x + 0.2f * s, p.z + 0.3f * s, s * 1.1f});
}

void cactus(Geo& g, const vec3& p, Rng& rng) {
    const float h = rng.range(2.0f, 4.0f);
    g.b.taper(p, p + vec3(0, h, 0), 0.26f, 0.2f, 8, DC_MOSS, false, true);
    for (int arm = 0; arm < 2; ++arm) {
        const float s = arm ? 1.0f : -1.0f, y = h * rng.range(0.4f, 0.65f);
        g.b.taper(p + vec3(0, y, 0), p + vec3(s * 0.7f, y, 0), 0.13f, 0.12f, 6, DC_MOSS, false, true);
        g.b.taper(p + vec3(s * 0.7f, y, 0), p + vec3(s * 0.7f, y + h * 0.35f, 0), 0.12f, 0.1f, 6, DC_MOSS, false, true);
    }
}

// ---- small dressing props shared by the road and the outpost -----------------------------------------------------------------
void tumbleweed(Geo& g, const vec3& p, Rng& rng) {
    const float r = rng.range(0.25f, 0.5f);
    for (int k = 0; k < 3; ++k) {
        const float a = rng.range(0, 3.14f);
        g.b.ellipsoid(p + vec3(0, r, 0), {r, r * 0.9f, r * 0.55f}, k % 2 ? DC_TAN : DC_BROWN, a + k * 1.05f, false, 3, 6);
    }
}
void tires(Geo& g, const vec3& p, int n, Rng& rng) {
    for (int i = 0; i < n; ++i) {
        const vec3 q = p + vec3(0, 0.15f + 0.3f * (i / 2), 0) + (i % 2 ? vec3(0.55f, 0, 0.1f) : vec3(0));
        g.b.cylinder(glm::translate(glm::mat4(1.0f), q), 0.42f, 0.15f, 10, DC_BLACK);
        g.b.cylinder(glm::translate(glm::mat4(1.0f), q + vec3(0, 0.02f, 0)), 0.22f, 0.16f, 8, DC_METAL_DK);
    }
    (void)rng;
}
void hayBale(Geo& g, const vec3& p, float yaw) {
    g.solid(p + vec3(0, 0.45f, 0), {0.75f, 0.45f, 0.45f}, DC_GOLD, yaw);
    g.b.box(p + vec3(0, 0.45f, 0), {0.77f, 0.04f, 0.47f}, yaw, DC_BROWN);
    g.b.box(p + vec3(0, 0.45f, 0), {0.77f, 0.47f, 0.04f}, yaw, DC_BROWN);
}
void fence(Geo& g, const vec3& a, const vec3& b) {
    const vec3 d = b - a;
    const float len = glm::length(d), yaw = std::atan2(d.x, d.z);
    const int n = std::max(1, (int)(len / 2.0f));
    for (int i = 0; i <= n; ++i) g.b.box(a + d * (float)i / (float)n + vec3(0, 0.6f, 0), {0.06f, 0.6f, 0.06f}, 0, DC_WOOD_DARK);
    for (float y : {0.55f, 1.0f}) g.b.box((a + b) * 0.5f + vec3(0, y, 0), {0.03f, 0.05f, len * 0.5f}, yaw, DC_WOOD);
}
void billboard(Geo& g, const vec3& p, float yaw, const char* line1, const char* line2, int bg, int fg) {
    const vec3 n(std::sin(yaw), 0, std::cos(yaw)), r = glm::normalize(glm::cross(vec3(0, 1, 0), n));
    g.b.box(p + r * 2.2f + vec3(0, 2.4f, 0), {0.1f, 2.4f, 0.1f}, 0, DC_METAL_DK);
    g.b.box(p - r * 2.2f + vec3(0, 2.4f, 0), {0.1f, 2.4f, 0.1f}, 0, DC_METAL_DK);
    g.b.box(p + vec3(0, 5.4f, 0) - n * 0.08f, {2.8f, 1.2f, 0.07f}, yaw, DC_BLACK);
    g.b.box(p + vec3(0, 5.4f, 0), {2.7f, 1.1f, 0.05f}, yaw, bg);
    g.b.textCentered(line1, p + vec3(0, 5.75f, 0) + n * 0.07f, r, vec3(0, 1, 0), 0.075f, fg, false);
    g.b.textCentered(line2, p + vec3(0, 5.0f, 0) + n * 0.07f, r, vec3(0, 1, 0), 0.04f, fg, false);
    g.collider(p + vec3(2.2f, 2.5f, 0), {0.2f, 2.5f, 0.3f});
    g.collider(p + vec3(-2.2f, 2.5f, 0), {0.2f, 2.5f, 0.3f});
}
void scarecrow(Geo& g, const vec3& p, float yaw) {
    g.b.box(p + vec3(0, 1.0f, 0), {0.05f, 1.0f, 0.05f}, 0, DC_WOOD_DARK);
    g.b.box(p + vec3(0, 1.5f, 0), {0.7f, 0.05f, 0.05f}, yaw, DC_WOOD_DARK);
    g.b.box(p + vec3(0, 1.3f, 0), {0.2f, 0.3f, 0.12f}, yaw, DC_BRICK);
    g.b.ellipsoid(p + vec3(0, 1.85f, 0), {0.17f, 0.2f, 0.17f}, DC_CREAM, yaw, false, 4, 8);
    g.b.box(p + vec3(0, 2.05f, 0), {0.3f, 0.03f, 0.3f}, yaw, DC_BROWN);
    g.b.box(p + vec3(0, 2.15f, 0), {0.16f, 0.12f, 0.16f}, yaw, DC_BROWN);
}
void skull(Geo& g, const vec3& p, float yaw) {
    g.b.ellipsoid(p + vec3(0, 0.15f, 0), {0.22f, 0.17f, 0.25f}, DC_BONE, yaw, false, 4, 8);
    g.b.box(p + vec3(0, 0.05f, 0.2f), {0.13f, 0.06f, 0.1f}, yaw, DC_BONE);
    g.b.box(p + vec3(0.08f, 0.17f, 0.2f), {0.05f, 0.05f, 0.02f}, yaw, DC_BLACK);
    g.b.box(p + vec3(-0.08f, 0.17f, 0.2f), {0.05f, 0.05f, 0.02f}, yaw, DC_BLACK);
}
void oilStain(Geo& g, const vec3& p, Rng& rng) {
    for (int k = 0; k < 3; ++k) g.deco(p + vec3(rng.range(-0.5f, 0.5f), 0.022f, rng.range(-0.5f, 0.5f)), {rng.range(0.4f, 1.0f), 0.002f, rng.range(0.3f, 0.8f)}, DC_BLACK, rng.range(0, 3.0f));
}
void dryBush(Geo& g, const vec3& p, Rng& rng) {
    for (int k = 0; k < 5; ++k) {
        const float a = k * 1.26f + rng.range(0, 0.5f);
        g.b.taper(p, p + vec3(std::cos(a) * 0.5f, 0.5f + rng.range(0, 0.25f), std::sin(a) * 0.5f), 0.03f, 0.01f, 4, k % 2 ? DC_BROWN : DC_MOSS, false, true);
    }
}
void crateStack(Geo& g, const vec3& p, float yaw, Rng& rng) {
    g.solid(p + vec3(0, 0.4f, 0), {0.4f, 0.4f, 0.4f}, DC_WOOD, yaw);
    g.b.box(p + vec3(0, 0.4f, 0), {0.42f, 0.04f, 0.42f}, yaw, DC_WOOD_DARK);
    if (rng.chance(0.6f)) g.solid(p + vec3(0.1f, 1.2f, 0), {0.3f, 0.4f, 0.3f}, DC_WOOD, yaw + 0.4f);
    if (rng.chance(0.5f)) g.barrel(p + vec3(0.9f, 0, 0.1f), 0.33f, 0.9f, rng.chance(0.5f) ? DC_RUST : DC_HAZARD);
}
// one random dressing prop; returns the radius a vehicle should avoid (0 = none)
float dressing(Geo& g, const vec3& p, Rng& rng, bool solidOnes) {
    const int k = rng.i(12);
    switch (k) {
    case 0: case 1: tumbleweed(g, p, rng); return 0;
    case 2: tires(g, p, 2 + rng.i(4), rng); if (solidOnes) g.collider(p + vec3(0.3f, 0.5f, 0), {0.8f, 0.5f, 0.6f}); return solidOnes ? 1.0f : 0;
    case 3: hayBale(g, p, rng.range(0, 3.0f)); if (solidOnes) g.collider(p + vec3(0, 0.45f, 0), {0.8f, 0.45f, 0.8f}); return solidOnes ? 1.1f : 0;
    case 4: scarecrow(g, p, rng.range(0, 6.0f)); return 0;
    case 5: skull(g, p, rng.range(0, 6.0f)); return 0;
    case 6: oilStain(g, p, rng); return 0;
    case 7: case 8: dryBush(g, p, rng); return 0;
    case 9: crateStack(g, p, rng.range(0, 3.0f), rng); if (solidOnes) g.collider(p + vec3(0.3f, 0.7f, 0), {1.2f, 0.7f, 0.6f}); return solidOnes ? 1.3f : 0;
    default: { // a patch of cracked dry ground
        for (int i = 0; i < 4; ++i) g.deco(p + vec3(rng.range(-0.8f, 0.8f), 0.02f, rng.range(-0.8f, 0.8f)), {rng.range(0.3f, 1.2f), 0.002f, 0.015f}, DC_BROWN, rng.range(0, 3.0f));
        return 0;
    }
    }
}

}  // namespace
float roadDressing(Geo& g, const vec3& p, Rng& rng, bool solidOnes) { return dressing(g, p, rng, solidOnes); }
namespace {

// ---- strange terrain: the further north, the less this looks like Earth ----
void alienFlora(Geo& g, RoadInfo& info, const vec3& p, Rng& rng) {
    const int k = rng.i(9);
    const int glowA = rng.chance(0.5f) ? DC_NEON_BLUE : DC_MINT, glowB = rng.chance(0.5f) ? DC_VIOLET : DC_SLIME;
    if (k < 3) {   // giant mushrooms
        const float h = rng.range(1.5f, 6.0f);
        g.b.taper(p, p + vec3(0, h, 0), 0.3f, 0.18f, 6, DC_BONE, false, true);
        g.b.ellipsoid(p + vec3(0, h, 0), vec3(h * 0.45f + 0.6f, h * 0.18f + 0.3f, h * 0.45f + 0.6f), glowB, 0, true, 4, 10);
        g.b.ellipsoid(p + vec3(0, h - 0.1f, 0), vec3(h * 0.38f + 0.4f, h * 0.1f + 0.1f, h * 0.38f + 0.4f), DC_FLESH, 0, false, 3, 10);
        for (int i = 0; i < 4; ++i) g.b.ellipsoid(p + vec3(std::sin(i * 1.57f) * h * 0.3f, h + 0.15f * h * 0.2f, std::cos(i * 1.57f) * h * 0.3f), vec3(0.12f), DC_WHITE, 0, true, 3, 5);
        g.collider(p + vec3(0, 1.0f, 0), {0.3f, 1.0f, 0.3f});
        info.obstacles.push_back({p.x, p.z, 0.5f});
    } else if (k < 5) {   // crystal spires
        const int n = 3 + rng.i(4);
        for (int i = 0; i < n; ++i) {
            const vec3 q = p + vec3(rng.range(-1.5f, 1.5f), 0, rng.range(-1.5f, 1.5f));
            const float h = rng.range(1.5f, 7.0f);
            g.b.pyramid(glm::translate(glm::mat4(1.0f), q) * glm::rotate(glm::mat4(1.0f), rng.range(0, 3.14f), vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), rng.range(-0.25f, 0.25f), vec3(0, 0, 1)), {0.3f + 0.05f * h, 0.3f + 0.05f * h}, h, i % 2 ? glowA : glowB, true);
        }
        g.lamp(p + vec3(0, 2.0f, 0), 12.0f, glowA == DC_NEON_BLUE ? glm::vec3(0.3f, 0.5f, 1.0f) : glm::vec3(0.3f, 1.0f, 0.8f), 0.9f);
        g.collider(p + vec3(0, 1.5f, 0), {1.4f, 1.5f, 1.4f});
        info.obstacles.push_back({p.x, p.z, 1.8f});
    } else if (k < 6) {   // a ribcage arch of some enormous thing
        const float w = rng.range(3.0f, 5.0f);
        for (int i = -2; i <= 2; ++i) {
            const vec3 b0 = p + vec3(-w, 0, i * 1.4f), b1 = p + vec3(w, 0, i * 1.4f), top = p + vec3(0, w * 1.3f, i * 1.4f);
            g.b.capsule(b0, top, 0.22f, DC_BONE, 5, false);
            g.b.capsule(top, b1, 0.22f, DC_BONE, 5, false);
        }
        info.obstacles.push_back({p.x - w, p.z, 0.7f});
        info.obstacles.push_back({p.x + w, p.z, 0.7f});
    } else if (k < 8) {   // egg-like pods, some glowing
        const int n = 2 + rng.i(4);
        for (int i = 0; i < n; ++i) {
            const vec3 q = p + vec3(rng.range(-2.0f, 2.0f), 0, rng.range(-2.0f, 2.0f));
            const float r = rng.range(0.4f, 1.0f);
            g.b.ellipsoid(q + vec3(0, r, 0), vec3(r, r * 1.3f, r), i % 2 ? DC_FLESH : DC_DEEP_PURPLE, 0, false, 4, 8);
            g.b.ellipsoid(q + vec3(0, r * 1.1f, 0), vec3(r * 0.5f), glowB, 0, true, 3, 6);
        }
    } else {   // twisted stalks with glowing tips
        for (int i = 0; i < 5; ++i) {
            const vec3 q = p + vec3(rng.range(-1.0f, 1.0f), 0, rng.range(-1.0f, 1.0f));
            const float h = rng.range(2.0f, 5.0f), lean = rng.range(-1.2f, 1.2f);
            g.b.capsule(q, q + vec3(lean, h, rng.range(-0.8f, 0.8f)), 0.06f, DC_MOSS, 4, false);
            g.b.ellipsoid(q + vec3(lean, h, 0), vec3(0.18f), glowA, 0, true, 3, 5);
        }
    }
}

void wreck(Geo& g, RoadInfo& info, const vec3& p, float yaw, Rng& rng) {
    static const int cols[4] = {DC_RUST, DC_TEAL, DC_BRICK, DC_GOLD};
    const int c = cols[rng.i(4)];
    const glm::mat4 base = g.b.collisionPositions().empty() ? glm::mat4(1.0f) : glm::mat4(1.0f);
    (void)base;
    g.solid(p + vec3(0, 0.6f, 0), {1.0f, 0.4f, 2.2f}, c, yaw);
    g.solid(p + rotY({0, 1.05f, 0.2f}, yaw), {0.85f, 0.4f, 1.0f}, DC_METAL_DK, yaw);
    g.deco(p + rotY({0, 1.12f, 1.22f}, yaw), {0.7f, 0.22f, 0.02f}, DC_GLASS_TEAL, yaw);
    for (int k = 0; k < 4; ++k) {
        const vec3 w = p + rotY({k % 2 ? 1.02f : -1.02f, 0.35f, k < 2 ? 1.4f : -1.4f}, yaw);
        g.b.cylinder(glm::translate(glm::mat4(1.0f), w) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1)), 0.36f, 0.12f, 10, DC_BLACK);
    }
    info.obstacles.push_back({p.x, p.z, 1.9f});
    info.obstacles.push_back({p.x + std::sin(yaw) * 1.3f, p.z + std::cos(yaw) * 1.3f, 1.4f});
    info.obstacles.push_back({p.x - std::sin(yaw) * 1.3f, p.z - std::cos(yaw) * 1.3f, 1.4f});
}

// ------------------------------------------------------------------------------------------------------------------------------
void buildTown(Geo& g, RoadInfo& info, const vec3& O, Rng& rng) {
    const float x0 = info.townMinX, x1 = info.townMaxX, z0 = info.townMinZ, z1 = info.townMaxZ;
    // packed dirt inside the walls
    g.deco({0, 0.012f, (z0 + z1) * 0.5f}, {(x1 - x0) * 0.5f, 0.006f, (z1 - z0) * 0.5f}, DC_TAN);
    // the fence: wooden planks all round, open where the road leaves
    auto fence = [&](vec3 a, vec3 b) { g.wall(a, b, 1.8f, 0.2f, DC_WOOD, {}, -1); g.wall(a + vec3(0, 0, 0), b, 2.2f, 0.05f, DC_WOOD_DARK, {}, -1); };
    fence({x0, 0, z1}, {x1, 0, z1});
    fence({x0, 0, z1}, {x0, 0, z0});
    fence({x1, 0, z1}, {x1, 0, z0});
    fence({x0, 0, z0}, {-9.0f, 0, z0});
    fence({9.0f, 0, z0}, {x1, 0, z0});
    for (float t = x0; t <= x1; t += 3.0f) g.deco({t, 1.2f, z1}, {0.1f, 1.2f, 0.1f}, DC_WOOD_DARK);
    // the north gate: where the safe spot ends
    for (int sd = -1; sd <= 1; sd += 2) {
        g.solid({sd * 9.0f, 3.5f, z0}, {0.4f, 3.5f, 0.4f}, DC_WOOD_DARK);
        g.deco({sd * 9.0f, 7.15f, z0}, {0.6f, 0.15f, 0.6f}, DC_METAL_DK);
    }
    g.deco({0, 6.6f, z0}, {9.4f, 0.35f, 0.3f}, DC_WOOD);
    sign(g, {0, 6.6f, z0 + 0.35f}, {0, 0, 1}, "DUSTY GAP  -  LAST SAFE SPOT", 0.06f, DC_BLACK, DC_YELLOW);
    sign(g, {0, 6.6f, z0 - 0.35f}, {0, 0, -1}, "AREA 51 - 2.4 KM", 0.07f, DC_BLACK, DC_SLIME);
    sign(g, {0, 5.2f, z0 - 0.35f}, {0, 0, -1}, "FUEL UP BEFORE YOU GO", 0.035f, DC_BLACK, DC_RED);
    info.obstacles.push_back({x0 - 2.0f, 0, 1.0f});

    auto town = [&](const vec3& pos, float yaw, float W, float D, float H, int wc, int rc, int trim, bool flat) {
        Site s{g, info, O, pos, yaw, -1};
        s.begin();
        shell(s, W, D, H, wc, rc, trim, 2.4f, !flat);
        s.end();
        return s;
    };
    // General Store, west side, door to the road (+x)
    {
        Site s = town({-25.0f, 0, -22.0f}, kPi * 0.5f, 14, 9, 3.4f, DC_SKY, DC_NAVY, DC_WHITE, false);
        s.begin();
        sign(g, {0, 3.9f, 4.65f}, {0, 0, 1}, "GENERAL STORE", 0.05f, DC_NAVY, DC_WHITE);
        g.shelf({-3.0f, 0, -3.0f}, 0, 4.0f, 2.0f, DC_WOOD, true);
        g.shelf({3.0f, 0, -3.0f}, 0, 4.0f, 2.0f, DC_WOOD, true);
        s.lamp({0, 3.0f, 0}, 11.0f, {1.0f, 0.9f, 0.7f}, 1.1f);
        g.deco({0, 0.05f, 5.3f}, {3.0f, 0.05f, 1.2f}, DC_WOOD_DARK);
        s.end();
        info.store = {{-16.8f, 0, -22.0f}, {1, 0, 0}};
    }
    // Sell Depot, east side, door to the road (-x)
    {
        Site s = town({25.0f, 0, -22.0f}, -kPi * 0.5f, 14, 9, 3.4f, DC_GOLD, DC_BROWN, DC_WHITE, false);
        s.begin();
        sign(g, {0, 3.9f, 4.65f}, {0, 0, 1}, "SELL DEPOT", 0.06f, DC_BROWN, DC_YELLOW);
        for (int i = 0; i < 4; ++i) g.crate({-4.5f + i * 1.0f, 0, -3.2f}, 0.9f, 0.1f * i, i % 2 ? DC_WOOD : DC_BROWN);
        g.deco({3.5f, 0.6f, -3.0f}, {1.5f, 0.6f, 0.6f}, DC_METAL_DK);
        g.deco({3.5f, 1.25f, -3.0f}, {1.4f, 0.04f, 0.55f}, DC_GREEN, 0, true);
        s.lamp({0, 3.0f, 0}, 11.0f, {1.0f, 0.85f, 0.5f}, 1.1f);
        g.deco({0, 0.05f, 5.3f}, {3.0f, 0.05f, 1.2f}, DC_WOOD_DARK);
        s.end();
        info.sell = {{16.8f, 0, -22.0f}, {-1, 0, 0}};
    }
    // Garage, west, further north
    {
        Site s = town({-25.0f, 0, -58.0f}, kPi * 0.5f, 12, 9, 4.0f, DC_METAL, DC_RUST, DC_YELLOW, true);
        s.begin();
        sign(g, {0, 4.9f, 4.65f}, {0, 0, 1}, "GARAGE", 0.07f, DC_BLACK, DC_ORANGE);
        g.barrel({-4.0f, 0, 2.0f}, 0.35f, 0.9f, DC_RUST);
        g.barrel({-4.7f, 0, 1.6f}, 0.35f, 0.9f, DC_METAL_DK);
        for (int k = 0; k < 4; ++k) g.b.taper({4.5f, 0.12f + k * 0.28f, -2.5f}, {4.5f, 0.28f + k * 0.28f, -2.5f}, 0.45f, 0.45f, 12, DC_BLACK, false, true);
        s.lamp({0, 3.4f, 0}, 11.0f, {1.0f, 0.95f, 0.8f}, 1.1f);
        s.end();
        info.garage = {{-16.8f, 0, -58.0f}, {1, 0, 0}};
    }
    // The town pump on the road by the parked truck
    {
        const vec3 p(-7.5f, 0, -50.0f);
        g.solid(p + vec3(0, 0.9f, 0), {0.35f, 0.9f, 0.3f}, DC_RED);
        g.deco(p + vec3(0.36f, 1.5f, 0), {0.01f, 0.15f, 0.22f}, DC_GREEN, 0, true);
        g.deco(p + vec3(0, 0.03f, 0), {1.0f, 0.03f, 1.2f}, DC_CONCRETE);
        g.deco(p + vec3(0, 2.2f, 0), {0.5f, 0.2f, 0.4f}, DC_WHITE);
        sign(g, p + vec3(0.46f, 2.2f, 0), {1, 0, 0}, "FUEL", 0.05f, DC_RED, DC_WHITE);
        g.lamp(p + vec3(1.0f, 3.0f, 0), 10.0f, {1.0f, 0.9f, 0.7f}, 1.0f);
        info.townPump = {p, {1, 0, 0}};
        info.pumps.push_back(info.townPump);
        info.obstacles.push_back({p.x, p.z, 0.8f});
    }
    // Houses, a saloon and the sheriff in the corners
    town({27.0f, 0, -60.0f}, -kPi * 0.5f, 9, 7, 3.0f, DC_PINK, DC_RED, DC_WHITE, false);
    town({-28.0f, 0, 2.0f}, kPi * 0.5f, 9, 7, 3.0f, DC_MINT, DC_BROWN, DC_WHITE, false);
    {
        Site s = town({26.0f, 0, 5.0f}, -kPi * 0.5f, 12, 8, 3.6f, DC_BRICK, DC_BROWN, DC_CREAM, true);
        s.begin();
        sign(g, {0, 4.5f, 4.15f}, {0, 0, 1}, "SALOON", 0.08f, DC_BLACK, DC_AMBER);
        for (int i = 0; i < 3; ++i) g.deco({-3.0f + i * 3.0f, 0.5f, 1.5f}, {0.45f, 0.05f, 0.45f}, DC_WOOD);
        g.solid({0, 0.55f, -2.5f}, {4.0f, 0.55f, 0.4f}, DC_WOOD_DARK);
        s.lamp({0, 3.0f, 0}, 11.0f, {1.0f, 0.65f, 0.35f}, 1.1f);
        s.end();
    }
    // a water tower, a watchtower, lamp posts, crates, a well
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) g.solid({-34.0f + sx * 1.6f, 4.0f, 14.0f + sz * 1.6f}, {0.12f, 4.0f, 0.12f}, DC_WOOD_DARK);
    g.b.cylinder(glm::translate(glm::mat4(1.0f), vec3(-34.0f, 9.6f, 14.0f)), 2.4f, 1.6f, 14, DC_WOOD);
    g.b.cylinder(glm::translate(glm::mat4(1.0f), vec3(-34.0f, 11.3f, 14.0f)), 2.5f, 0.18f, 14, DC_METAL_DK);
    sign(g, {-34.0f, 9.6f, 16.5f}, {0, 0, 1}, "DUSTY GAP", 0.06f, DC_WOOD, DC_WHITE, false);
    info.obstacles.push_back({-34.0f, 14.0f, 2.6f});
    for (int sd = -1; sd <= 1; sd += 2) g.solid({sd * 40.0f, 3.5f, z1 - 2.0f}, {1.0f, 3.5f, 1.0f}, DC_WOOD_DARK);
    g.deco({40.0f, 7.4f, z1 - 2.0f}, {1.6f, 0.2f, 1.6f}, DC_WOOD);
    g.lamp({40.0f, 6.5f, z1 - 2.0f}, 16.0f, {1.0f, 0.9f, 0.6f}, 0.9f);
    for (float z = 22.0f; z > z0 + 4.0f; z -= 15.0f)
        for (int sd = -1; sd <= 1; sd += 2) {
            g.solid({sd * 8.0f, 2.0f, z}, {0.08f, 2.0f, 0.08f}, DC_METAL_DK);
            g.deco({sd * 7.6f, 4.05f, z}, {0.5f, 0.05f, 0.05f}, DC_METAL_DK);
            g.deco({sd * 7.2f, 3.95f, z}, {0.15f, 0.08f, 0.15f}, DC_AMBER, 0, true);
            g.lamp({sd * 7.2f, 3.8f, z}, 12.0f, {1.0f, 0.82f, 0.5f}, 0.8f);
        }
    g.b.cylinder(glm::translate(glm::mat4(1.0f), vec3(15.0f, 0.5f, 12.0f)), 1.0f, 0.5f, 12, DC_STONE);
    g.collider({15.0f, 0.5f, 12.0f}, {1.0f, 0.5f, 1.0f});
    info.obstacles.push_back({15.0f, 12.0f, 1.3f});
    for (int i = 0; i < 6; ++i) g.crate({-8.0f + rng.range(0, 3.0f), 0, 22.0f + rng.range(-2, 2)}, rng.range(0.7f, 1.1f), rng.range(0, 3.0f), DC_WOOD);
    info.obstacles.push_back({-6.5f, 22.0f, 2.5f});
    // a welcome sign at the south end and the spawn crate
    sign(g, {0, 5.0f, z1 - 0.5f}, {0, 0, -1}, "WELCOME TO DUSTY GAP", 0.07f, DC_WOOD_DARK, DC_CREAM, false);
    g.solid({0, 2.5f, z1 - 0.4f}, {0.001f, 0.001f, 0.001f}, DC_WOOD);
    // the wall of the safe zone's north gate is lit
    g.lamp({0, 5.5f, z0 + 3.0f}, 16.0f, {1.0f, 0.95f, 0.8f}, 1.0f);
    // town obstacles for the truck: building footprints were added by shell()
}


// ---- the complex ----------------------------------------------------------------------------------------------------------
void buildComplex(Geo& g, RoadInfo& info) {
    RaidInfo& R = info.raid;
    const float z0 = info.areaZ, zA = z0 - 30.0f, zB = zA - 40.0f, zC = zB - 35.0f, zD = zC - 60.0f;   // yard end, atrium end, lab end, core end
    R.yardZ0 = z0; R.yardZ1 = zA; R.atriumZ1 = zB; R.labZ1 = zC; R.coreZ1 = zD;
    R.doorA = {0, 0, zA}; R.doorB = {0, 0, zB}; R.doorC = {0, 0, zC};
    R.reader = {5.0f, 0, zB + 0.6f};
    R.nodes[0] = {-20.0f, 0, z0 - 12.0f}; R.nodes[1] = {20.0f, 0, z0 - 14.0f}; R.nodes[2] = {0.0f, 0, z0 - 24.0f};
    R.restock.pos = {-29.4f, 0, (zA + zB) * 0.5f}; R.restock.n = {1, 0, 0};
    R.console.pos = {0.0f, 0, zC + 1.0f}; R.console.n = {0, 0, 1};
    R.coreCentre = {0, 9.0f, zD + 26.0f};
    R.wardenAt = {0, 0, zB + 12.0f};
    const int conc = DC_CONCRETE, dark = DC_CONCRETE_DK;
    // yard: concrete floor, side walls, guard towers, floodlights, sandbags, barrels
    g.deco({0, 0.05f, (z0 + zA) * 0.5f}, {30.0f, 0.05f, 15.0f}, dark);
    g.wall({-30.0f, 0, z0}, {-30.0f, 0, zA}, 8.0f, 1.0f, conc, {}, DC_HAZARD);
    g.wall({30.0f, 0, z0}, {30.0f, 0, zA}, 8.0f, 1.0f, conc, {}, DC_HAZARD);
    for (int sd = -1; sd <= 1; sd += 2) {
        g.solid({sd * 26.0f, 6.0f, z0 - 3.0f}, {1.6f, 6.0f, 1.6f}, DC_METAL_DK);
        g.solid({sd * 26.0f, 12.4f, z0 - 3.0f}, {3.0f, 0.4f, 3.0f}, DC_METAL);
        g.deco({sd * 26.0f, 13.4f, z0 - 3.0f}, {3.2f, 0.5f, 3.2f}, DC_CONCRETE, 0);
        g.lamp({sd * 26.0f, 11.0f, z0 - 6.0f}, 26.0f, {1.0f, 0.95f, 0.8f}, 1.0f);
        for (int k = 0; k < 6; ++k) g.solid({sd * (9.0f + 4.0f * k), 0.5f, z0 - 7.0f - 0.9f * (k % 2)}, {1.2f, 0.5f, 0.45f}, DC_SAND, 0);
    }
    for (int k = 0; k < 8; ++k) g.barrel({-27.0f + 7.5f * k, 0, zA + 2.2f}, 0.4f, 1.0f, k % 2 ? DC_HAZARD : DC_RUST);
    // the three power nodes: tall pylons with a glowing core
    for (int i = 0; i < 3; ++i) {
        const vec3 n = R.nodes[i];
        g.solid(n + vec3(0, 0.3f, 0), {1.0f, 0.3f, 1.0f}, DC_METAL_DK);
        g.solid(n + vec3(0, 1.8f, 0), {0.22f, 1.2f, 0.22f}, DC_METAL);
        g.lamp(n + vec3(0, 2.7f, 0), 10.0f, {1.0f, 0.25f, 0.2f}, 0.9f);
        info.obstacles.push_back({n.x, n.z, 1.2f});
    }
    // the front of the complex: a big concrete building the yard backs onto
    const int skin = DC_CONCRETE;
    g.wall({-34.0f, 0, zA}, {34.0f, 0, zA}, 14.0f, 1.4f, skin, {{0.4f, 0.6f, 6.4f}}, DC_HAZARD);                   // door A is dynamic
    g.wall({-34.0f, 0, zB}, {34.0f, 0, zB}, 12.0f, 1.4f, skin, {{0.41f, 0.59f, 6.4f}}, DC_HAZARD);                  // door B
    g.wall({-26.0f, 0, zC}, {26.0f, 0, zC}, 12.0f, 1.4f, skin, {{0.42f, 0.58f, 7.2f}}, DC_HAZARD);                   // door C
    g.wall({-34.0f, 0, zD}, {34.0f, 0, zD}, 26.0f, 1.4f, skin, {}, DC_HAZARD);
    g.wall({-34.0f, 0, zA}, {-34.0f, 0, zD}, 14.0f, 1.4f, skin, {}, DC_HAZARD);
    g.wall({34.0f, 0, zA}, {34.0f, 0, zD}, 14.0f, 1.4f, skin, {}, DC_HAZARD);
    // sealed-off sides of the narrower lab (it is 26 wide, the atrium 34)
    g.wall({-26.0f, 0, zB}, {-26.0f, 0, zC}, 12.0f, 1.0f, dark, {}, DC_HAZARD);
    g.wall({26.0f, 0, zB}, {26.0f, 0, zC}, 12.0f, 1.0f, dark, {}, DC_HAZARD);
    g.floorSlab(-34.0f, zD, 34.0f, zA, 0.03f, DC_CONCRETE_DK, 0.3f);
    g.ceilingSlab(-34.0f, zB, 34.0f, zA, 12.0f, dark);          // atrium roof (first bay)
    g.ceilingSlab(-34.0f, zC, 34.0f, zB, 12.0f, dark);          // lab roof
    g.ceilingSlab(-34.0f, zD, 34.0f, zC, 26.0f, dark);          // core roof
    // atrium: columns, hazard floor lines, cargo, a gantry, red alarm lamps
    for (int k = 0; k < 4; ++k) for (int sd = -1; sd <= 1; sd += 2) g.pillar({sd * 16.0f, 0, zA - 6.0f - 9.0f * k}, 12.0f, 0.9f, DC_METAL_DK, DC_HAZARD);
    for (int k = 0; k < 7; ++k) g.deco({0, 0.07f, zA - 4.0f - 5.0f * k}, {0.2f, 0.01f, 1.4f}, DC_HAZARD);
    for (int k = 0; k < 5; ++k) { g.crate({-27.0f + 0.2f * k, 0, zA - 8.0f - 6.0f * k}, 1.4f, 0.1f * k, DC_METAL_DK); g.crate({28.0f, 0, zA - 8.0f - 6.0f * k}, 1.6f, -0.2f * k, DC_WOOD_DARK); }
    for (int k = 0; k < 4; ++k) g.lamp({(k % 2 ? 9.0f : -9.0f), 10.5f, zA - 8.0f - 9.0f * k}, 22.0f, {1.0f, 0.3f, 0.25f}, 0.8f, 7, 0.0f);
    // the restock bay in the west side of the atrium: shelves of ammo and a counter
    g.wall({-34.0f, 0, R.restock.pos.z - 9.0f}, {-34.0f, 0, R.restock.pos.z + 9.0f}, 12.0f, 1.4f, DC_METAL_DK, {}, DC_HAZARD);
    g.solid({-31.6f, 0.55f, R.restock.pos.z}, {0.5f, 0.55f, 5.5f}, DC_METAL);
    g.sign({-30.9f, 3.6f, R.restock.pos.z}, {0, 0, -1}, "RESTOCK BAY", 0.06f, DC_BLACK, DC_SKY);
    for (int k = 0; k < 6; ++k) {
        g.shelf({-33.0f, 0, R.restock.pos.z - 7.5f + 3.0f * k}, 1.5708f, 2.4f, 2.2f, DC_METAL_DK);
        g.crate({-32.6f, 2.0f, R.restock.pos.z - 7.5f + 3.0f * k}, 0.5f, 0.0f, DC_HAZARD, false);
    }
    g.lamp({-30.0f, 4.0f, R.restock.pos.z}, 14.0f, {0.4f, 0.8f, 1.0f}, 1.0f);
    // the keycard reader beside door B
    g.solid({R.reader.x, 1.2f, R.reader.z}, {0.25f, 0.5f, 0.2f}, DC_METAL_DK);
    g.deco({R.reader.x, 1.5f, R.reader.z - 0.21f}, {0.14f, 0.2f, 0.01f}, DC_NEON_RED, 0, true);
    g.sign({R.reader.x, 2.4f, R.reader.z - 0.3f}, {0, 0, -1}, "RED KEYCARD", 0.03f, DC_BLACK, DC_RED);
    // lab: tanks with specimens, consoles, cables
    for (int k = 0; k < 6; ++k) for (int sd = -1; sd <= 1; sd += 2) {
        const vec3 p(sd * 18.0f, 0, zB - 6.0f - 5.0f * k);
        g.solid(p + vec3(0, 0.3f, 0), {1.1f, 0.3f, 1.1f}, DC_METAL_DK);
        g.b.cylinder(glm::translate(glm::mat4(1.0f), p + vec3(0, 2.1f, 0)), 0.95f, 1.8f, 10, DC_GLASS_TEAL, true);
        g.b.ellipsoid(p + vec3(0, 1.8f, 0), vec3(0.45f, 0.8f, 0.4f), k % 2 ? DC_SLIME : DC_VIOLET, 0, true, 4, 8);
        g.solid(p + vec3(0, 4.05f, 0), {1.1f, 0.25f, 1.1f}, DC_METAL_DK);
        g.collider(p + vec3(0, 2.0f, 0), {1.0f, 2.0f, 1.0f});
        g.lamp(p + vec3(0, 2.0f, 0), 8.0f, k % 2 ? glm::vec3(0.3f, 1.0f, 0.4f) : glm::vec3(0.6f, 0.3f, 1.0f), 0.8f);
    }
    for (int k = 0; k < 4; ++k) { g.solid({-6.0f + 4.0f * k, 0.5f, zB - 14.0f}, {1.4f, 0.5f, 0.6f}, DC_METAL); g.deco({-6.0f + 4.0f * k, 1.1f, zB - 14.0f - 0.2f}, {1.2f, 0.01f, 0.4f}, k % 2 ? DC_GREEN : DC_CYAN, 0, true); }
    g.solid({0, 0.5f, zC + 1.0f}, {1.8f, 0.5f, 0.6f}, DC_METAL_DK);
    g.sign({0, 3.2f, zC + 0.9f}, {0, 0, 1}, "CORE ACCESS", 0.05f, DC_BLACK, DC_ORANGE);
    // core chamber: a circular dais, cables, glowing ring, dome and a saucer overhead
    const vec3 cc(0, 0, zD + 26.0f);
    g.b.cylinder(glm::translate(glm::mat4(1.0f), cc + vec3(0, 0.2f, 0)), 9.0f, 0.2f, 24, DC_METAL_DK);
    g.collider(cc + vec3(0, 0.2f, 0), {9.0f, 0.2f, 9.0f});
    for (int i = 0; i < 24; ++i) { const float a = i * kPi / 12.0f; g.deco(cc + vec3(std::sin(a) * 8.2f, 0.42f, std::cos(a) * 8.2f), {0.5f, 0.03f, 0.1f}, -a + kPi * 0.5f, DC_NEON_RED, true); }
    for (int i = 0; i < 8; ++i) { const float a = i * kPi / 4.0f; g.pillar(cc + vec3(std::sin(a) * 22.0f, 0, std::cos(a) * 22.0f), 26.0f, 1.1f, DC_METAL_DK, DC_HAZARD); }
    for (int i = 0; i < 10; ++i) { const float a = i * 0.628f; g.b.capsule(cc + vec3(std::sin(a) * 9.0f, 0.4f, std::cos(a) * 9.0f), cc + vec3(std::sin(a) * 1.5f, 8.0f, std::cos(a) * 1.5f), 0.18f, i % 2 ? DC_VIOLET : DC_FLESH, 5, i % 2 == 0); }
    g.lamp(cc + vec3(0, 14.0f, 0), 40.0f, {1.0f, 0.2f, 0.3f}, 1.2f);
    g.lamp(cc + vec3(0, 3.0f, 0), 20.0f, {0.8f, 0.3f, 1.0f}, 1.0f);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 36.6f, zD + 26.0f)) * glm::scale(glm::mat4(1.0f), vec3(30.0f, 10.0f, 30.0f)), DC_CONCRETE, false, 6, 20);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 52.0f, zB - 10.0f)) * glm::scale(glm::mat4(1.0f), vec3(26.0f, 3.2f, 26.0f)), DC_METAL, false, 6, 18);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 55.0f, zB - 10.0f)) * glm::scale(glm::mat4(1.0f), vec3(10.0f, 5.0f, 10.0f)), DC_GLASS_TEAL, true, 6, 14);
    g.lamp({0, 42.0f, zB - 10.0f}, 60.0f, {0.4f, 1.0f, 0.6f}, 1.2f);
    // searchlight towers and signage on the front face
    g.sign({0, 11.0f, zA + 0.8f}, {0, 0, 1}, "SECURITY CHECKPOINT", 0.06f, DC_BLACK, DC_YELLOW);
    info.obstacles.push_back({0, zD + 26.0f, 9.0f});
}

void buildArea51(Geo& g, RoadInfo& info) {
    const float z = info.areaZ;
    // the fence across the road with a gate in the middle
    g.wall({-80.0f, 0, z}, {-7.0f, 0, z}, 4.0f, 0.5f, DC_CONCRETE, {}, DC_HAZARD);
    g.wall({7.0f, 0, z}, {80.0f, 0, z}, 4.0f, 0.5f, DC_CONCRETE, {}, DC_HAZARD);
    for (int sd = -1; sd <= 1; sd += 2) {
        g.solid({sd * 8.0f, 4.0f, z}, {1.4f, 4.0f, 1.4f}, DC_METAL_DK);
        g.deco({sd * 8.0f, 8.3f, z}, {1.8f, 0.3f, 1.8f}, DC_METAL);
        g.lamp({sd * 8.0f, 7.5f, z + 3.0f}, 22.0f, {0.6f, 1.0f, 0.7f}, 1.0f);
    }
    g.deco({0, 8.4f, z}, {8.0f, 0.5f, 0.5f}, DC_METAL_DK);
    sign(g, {0, 12.0f, z + 0.4f}, {0, 0, 1}, "AREA 51", 0.5f, DC_BLACK, DC_SLIME);
    sign(g, {0, 8.4f, z + 0.6f}, {0, 0, 1}, "AUTHORISED PERSONNEL ONLY", 0.05f, DC_BLACK, DC_YELLOW);
    buildComplex(g, info);
    // landing strip lights beyond the gate
    for (float t = 6.0f; t < 90.0f; t += 6.0f) for (int sd = -1; sd <= 1; sd += 2) g.deco({sd * 7.0f, 0.1f, z + t}, {0.12f, 0.1f, 0.12f}, DC_SLIME, 0, true);
    for (float x = -80.0f; x <= 80.0f; x += 3.0f) if (std::fabs(x) > 6.0f && std::fabs(std::fabs(x) - 14.0f) > 2.4f) info.obstacles.push_back({x, z, 2.4f});   // the fence stops the truck (people use the turnstiles at x = +-14)
}
}  // namespace

float roadCenterX(float z) {
    const float s = -z - 100.0f;
    if (s <= 0) return 0.0f;
    const float ramp = std::min(1.0f, s / 150.0f), end = std::clamp((2300.0f - s) / 250.0f, 0.0f, 1.0f);
    return 26.0f * std::sin(s / 140.0f) * ramp * end;
}

bool inTown(const RoadInfo& r, float x, float z) { return x > r.townMinX && x < r.townMaxX && z > r.townMinZ && z < r.townMaxZ; }

void buildRoadMap(MapData& out, RoadInfo& info) {
    out = MapData();
    info = RoadInfo();
    const vec3 O = zoneOrigin(Z_ROAD);
    Geo g(&out.mesh);
    const glm::mat4 base = glm::translate(glm::mat4(1.0f), O);
    g.b.setTransform(base);
    Rng rng(5151);
    // the ground: one big drawn slab, collided in tiles along the road
    g.deco({0, -0.2f, -1240.0f}, {300.0f, 0.2f, 1400.0f}, DC_SAND);
    for (float z = 40.0f; z > -2592.0f; z -= 16.0f)
        for (float x = -96.0f; x < 96.0f; x += 16.0f) g.b.colliderBox({x + 8.0f, -0.2f, z - 8.0f}, {8.004f, 0.2f, 8.004f}, 0);
    for (int sd = -1; sd <= 1; sd += 2)   // the edges of the world
        for (float z = 40.0f; z > -2592.0f; z -= 24.0f) g.b.colliderBox({sd * 98.0f, 8.0f, z - 12.0f}, {1.0f, 8.0f, 12.004f}, 0);
    for (float x = -96.0f; x < 96.0f; x += 24.0f) { g.b.colliderBox({x + 12.0f, 8.0f, 42.0f}, {12.004f, 8.0f, 1.0f}, 0); g.b.colliderBox({x + 12.0f, 8.0f, -2594.0f}, {12.004f, 8.0f, 1.0f}, 0); }
    // the road: asphalt segments following the bends, with a broken yellow line and white edges
    for (float z = 36.0f; z > -2400.0f; z -= 6.0f) {
        const float xa = roadCenterX(z), xb = roadCenterX(z - 6.0f);
        const float yaw = std::atan2(xb - xa, -6.0f) + kPi;
        const vec3 mid((xa + xb) * 0.5f, 0.016f, z - 3.0f);
        g.deco(mid, {info.roadHalf, 0.012f, 3.1f}, DC_ASH, yaw);
        for (int sd = -1; sd <= 1; sd += 2) g.deco(mid + vec3(sd * (info.roadHalf - 0.35f), 0.014f, 0), {0.1f, 0.004f, 3.05f}, DC_WHITE, yaw);
        if (std::fmod(std::fabs(z), 12.0f) < 6.0f) g.deco(mid + vec3(0, 0.014f, 0), {0.1f, 0.004f, 2.0f}, DC_YELLOW, yaw);
    }
    buildTown(g, info, O, rng);
    // places along the way
    for (int k = 0; k < 16; ++k) {
        RoadPoi p;
        const float z = -190.0f - 140.0f * k;
        const float side = (k % 2) ? 1.0f : -1.0f;
        p.kind = (k == 4 || k == 9 || k == 13) ? POI_GAS : (k == 2 || k == 6 || k == 11 || k == 14) ? POI_FACILITY : (k % 5 == 1) ? POI_FARM : (k % 5 == 3) ? POI_DINER : POI_HOUSE;
        const float off = (p.kind == POI_FACILITY ? 24.0f : p.kind == POI_FARM ? 26.0f : 18.0f) + rng.range(0, 3.0f);
        p.pos = {roadCenterX(z) + side * off, 0, z};
        p.yaw = std::atan2(-side, 0.0f);   // the front faces the road
        p.guards = 3 + k / 3 + (p.kind == POI_FACILITY ? 2 : 0);
        p.aliens = p.kind == POI_FACILITY || k >= 10;
        info.pois.push_back(p);
        Site s{g, info, O, p.pos, p.yaw, (int)info.pois.size() - 1};
        switch (p.kind) {
        case POI_HOUSE: buildHouse(s, rng); break;
        case POI_GAS: buildGas(s, rng); break;
        case POI_FACILITY: buildFacility(s, rng); break;
        case POI_FARM: buildFarm(s, rng); break;
        default: buildDiner(s, rng); break;
        }
        g.b.setTransform(base);
    }
    // dressing inside the walls and along the verge
    for (int i = 0; i < 40; ++i) {
        const vec3 p(rng.range(info.townMinX + 3.0f, info.townMaxX - 3.0f), 0, rng.range(info.townMinZ + 4.0f, info.townMaxZ - 4.0f));
        if (std::fabs(p.x) < 8.0f) continue;             // the road
        bool clash = false;
        for (const RoadDisc& d : info.obstacles) if (std::hypot(d.x - p.x, d.z - p.z) < d.r + 3.0f) clash = true;
        if (clash || std::fabs(std::fabs(p.x) - 16.8f) < 6.5f) continue;
        const float r = dressing(g, p, rng, false);
        (void)r;
    }
    // wrecks on the road to weave around
    for (float z = -120.0f; z > -2340.0f; z -= 95.0f + rng.range(0, 40.0f)) {
        const float x = roadCenterX(z) + (rng.chance(0.5f) ? 1 : -1) * rng.range(2.5f, 4.0f);
        wreck(g, info, {x, 0, z}, rng.range(0, 3.0f), rng);
    }
    // roadside scenery
    auto nearPoi = [&](float x, float z) { for (const RoadPoi& p : info.pois) if (std::hypot(p.pos.x - x, p.pos.z - z) < 24.0f) return true; return false; };
    for (float z = -96.0f; z > -2400.0f; z -= rng.range(12.0f, 22.0f)) {
        const float side = rng.chance(0.5f) ? 1.0f : -1.0f;
        const float x = roadCenterX(z) + side * rng.range(9.0f, 60.0f);
        if (nearPoi(x, z) || std::fabs(x) > 90.0f) continue;
        const int kind = rng.i(10);
        if (kind < 3) rock(g, info, {x, 0, z}, rng.range(0.7f, 2.6f), rng.chance(0.5f) ? DC_TAN : (rng.chance(0.5f) ? DC_BROWN : DC_RUST), rng, true);
        else if (kind < 6) { cactus(g, {x, 0, z}, rng); g.collider({x, 1.5f, z}, {0.3f, 1.5f, 0.3f}); info.obstacles.push_back({x, z, 0.5f}); }
        else if (kind < 8) {   // telephone pole
            g.solid({x, 4.0f, z}, {0.12f, 4.0f, 0.12f}, DC_WOOD_DARK);
            g.deco({x, 7.4f, z}, {1.1f, 0.08f, 0.08f}, DC_WOOD_DARK);
            info.obstacles.push_back({x, z, 0.4f});
        } else {   // barrels
            for (int i = 0; i < 3; ++i) g.barrel({x + i * 0.7f, 0, z + rng.range(-0.3f, 0.3f)}, 0.33f, 0.9f, rng.chance(0.5f) ? DC_RUST : DC_YELLOW);
            info.obstacles.push_back({x + 0.7f, z, 1.2f});
        }
    }
    // dressing: tumbleweeds, tyres, hay, scarecrows, skulls, oil, bushes, billboards, fences along the verge
    for (float z = -60.0f; z > -2380.0f; z -= rng.range(5.0f, 9.0f)) {
        const float side = rng.chance(0.5f) ? 1.0f : -1.0f;
        const float x = roadCenterX(z) + side * rng.range(7.5f, 30.0f);
        if (nearPoi(x, z) || std::fabs(x) > 90.0f || (z > -90.0f && std::fabs(x) < 45.0f)) continue;
        const float r = dressing(g, {x, 0, z}, rng, true);
        if (r > 0) info.obstacles.push_back({x + 0.3f, z, r});
    }
    // alien terrain grows thicker toward Area 51: coloured ground stains first, then flora, spires and ribs
    for (float z = -300.0f; z > -2380.0f; z -= 7.0f) {
        const float pr = -z / 2400.0f, strange = std::clamp((pr - 0.18f) / 0.35f, 0.0f, 1.0f);
        if (strange <= 0.0f) continue;
        if (rng.chance(0.55f * strange)) {   // stains of purple and green moss on the sand
            const float x = roadCenterX(z) + (rng.chance(0.5f) ? 1 : -1) * rng.range(8.0f, 70.0f);
            for (int i = 0; i < 3; ++i) g.deco({x + rng.range(-4.0f, 4.0f), 0.013f + 0.001f * i, z + rng.range(-3.0f, 3.0f)}, {rng.range(2.0f, 8.0f), 0.002f, rng.range(2.0f, 6.0f)}, rng.chance(0.5f) ? DC_DEEP_PURPLE : DC_MOSS, rng.range(0, 3.14f));
        }
        for (int t = 0; t < 2; ++t) {
            if (!rng.chance(0.7f * strange)) continue;
            const float x = roadCenterX(z) + (rng.chance(0.5f) ? 1 : -1) * rng.range(8.5f, 55.0f);
            if (nearPoi(x, z) || std::fabs(x) > 90.0f) continue;
            alienFlora(g, info, {x, 0, z}, rng);
        }
    }
    // billboards with a joke or two
    static const char* boards[][2] = {{"BUY MORE JERKY", "DUSTY GAP GENERAL STORE"}, {"THEY ARE REAL", "TRUST NO ONE IN A SILVER SUIT"}, {"NEXT GAS 2 KM", "OR WALK"},
                                      {"DINER AHEAD", "BEST PIE BEFORE AREA 51"}, {"KEEP DRIVING", "THE DEAD DO NOT TIP"}, {"UFO CROSSING", "SLOW DOWN"}, {"BIG BOB'S TIRES", "WE HAVE LOTS NOW"}};
    int bi = 0;
    for (float z = -250.0f; z > -2300.0f; z -= 230.0f + rng.range(0, 60.0f)) {
        const float side = (bi % 2) ? 1.0f : -1.0f;
        const float x = roadCenterX(z) + side * 11.0f;
        if (nearPoi(x, z)) { continue; }
        billboard(g, {x, 0, z}, side > 0 ? -1.2f : 1.2f + 3.14f, boards[bi % 7][0], boards[bi % 7][1], bi % 3 == 0 ? DC_NAVY : (bi % 3 == 1 ? DC_BRICK : DC_MOSS), DC_CREAM);
        info.obstacles.push_back({x + 2.2f, z, 0.6f});
        info.obstacles.push_back({x - 2.2f, z, 0.6f});
        ++bi;
    }
    // a wooden fence line along some stretches of the verge
    for (float z = -150.0f; z > -2300.0f; z -= 310.0f) {
        const float len = rng.range(30.0f, 80.0f);
        for (float zz = z; zz > z - len; zz -= 10.0f) {
            const float x0 = roadCenterX(zz) + 8.2f, x1 = roadCenterX(zz - 10.0f) + 8.2f;
            if (nearPoi(x0, zz)) continue;
            fence(g, {x0, 0, zz}, {x1, 0, zz - 10.0f});
        }
    }
    // distance signs every 400 m
    for (float z = -400.0f; z > -2400.0f; z += -400.0f) {
        const float x = roadCenterX(z) + 9.5f;
        g.solid({x, 1.6f, z}, {0.08f, 1.6f, 0.08f}, DC_METAL);
        char buf[32];
        std::snprintf(buf, sizeof buf, "AREA 51  %.1f KM", (z - info.areaZ) / -1000.0f * -1.0f);
        sign(g, {x, 3.4f, z + 0.1f}, {0, 0, 1}, buf, 0.05f, DC_GREEN, DC_WHITE, false);
    }
    buildArea51(g, info);
    for (MapLight& l : g.lights) l.pos += O;
    g.b.setTransform(glm::mat4(1.0f));
    out.take(g);
}
