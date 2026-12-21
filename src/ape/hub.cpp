#include "ape/hub.h"

#include <cmath>
#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/body.h"
#include "ape/monsters.h"

using glm::vec3;

namespace {
constexpr float kPi = 3.14159265f;
constexpr float kBarrierH = 26.0f;
constexpr float kDoorW = 3.6f, kAlcove = 3.4f, kGateBlock = 12.0f, kGateH = 6.0f;
constexpr float kGateStep = 0.43f;     // radians between neighbouring gates

vec3 dirOf(int door) { const float a = (door - 3) * kGateStep; return {std::sin(a), 0, -std::cos(a)}; }   // outward, from the middle to a gate
vec3 rightOf(const vec3& n) { return glm::normalize(glm::cross(vec3(0, 1, 0), n)); }
vec3 gatePos(int door) { return dirOf(door) * HubMap::kGateRadius; }

// A station: a spot on the ground, the direction its front faces and "t" running along it to the right.
struct Fr {
    vec3 o, n;
    vec3 r() const { return rightOf(n); }
    float yaw() const { const vec3 d = r(); return std::atan2(-d.z, d.x); }   // a box yaw whose local x runs along r()
};
const Fr kBoard{{0, 0, 7.5f}, {0, 0, -1}};      // behind the spawn: update log and quests
const Fr kWork{{-15.0f, 0, 0}, {1, 0, 0}};      // to the left: research, loadout, wardrobe
const Fr kShop{{15.0f, 0, 0}, {-1, 0, 0}};      // to the right: class shop and settings
vec3 at(const Fr& f, float t, float h, float forward = 0.5f) { return f.o + f.r() * t + vec3(0, h, 0) + f.n * forward; }

// A box placed in a station's own axes: t along the front, h up, f out from the wall. Half sizes in the same order.
void fbox(Geo& g, const Fr& f, float t, float y, float fw, vec3 half, int color, bool collide = true, bool glow = false) {
    const vec3 c = f.o + f.r() * t + vec3(0, y, 0) + f.n * fw;
    if (collide) g.solid(c, half, color, f.yaw(), glow);
    else g.deco(c, half, color, f.yaw(), glow);
}

void signAt(Geo& g, const vec3& c, const vec3& facing, const std::string& text, float px, int bg, int fg, bool glow = true) {
    g.sign(c, rightOf(facing), text, px, bg, fg, glow);
}

// ----------------------------------------------------------------------------------------------------------------------------
// One train truck: a steam locomotive up front, a coupled open wagon behind (wood floor, railings, a roof on posts) and a short stair.
// The train stands on its rails along z; the engine points at -z, the wagon's open end faces the spawn.
// ----------------------------------------------------------------------------------------------------------------------------
void buildTrain(Geo& g, float tx, int body, int accent, const char* number) {
    auto M = [&](const vec3& p) { return glm::translate(glm::mat4(1.0f), p); };
    auto wheel = [&](const vec3& c, float r, int col) {
        const glm::mat4 W = M(c) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1));
        g.b.cylinder(W, r, 0.07f, 16, DC_IRON);
        g.b.cylinder(M(c + vec3(c.x > tx ? 0.07f : -0.07f, 0, 0)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1)), r * 0.38f, 0.04f, 10, col);
    };
    // ---- the locomotive ----
    const float zf = -32.0f;
    g.collider({tx, 0.6f, -28.2f}, {1.4f, 0.6f, 3.9f});
    g.deco({tx, 0.62f, -28.2f}, {1.35f, 0.25f, 3.85f}, DC_METAL_DK);
    g.deco({tx, 0.9f, -28.2f}, {1.45f, 0.07f, 3.95f}, DC_BLACK);
    // boiler
    g.b.taper({tx, 2.0f, zf + 0.4f}, {tx, 2.0f, -26.0f}, 1.05f, 1.05f, 16, body, false, true);
    g.b.taper({tx, 2.0f, zf + 0.15f}, {tx, 2.0f, zf + 0.4f}, 1.1f, 1.1f, 16, DC_BLACK, false, true);
    for (float z : {-30.6f, -28.8f, -27.0f}) g.b.taper({tx, 2.0f, z - 0.07f}, {tx, 2.0f, z + 0.07f}, 1.1f, 1.1f, 16, DC_IRON, false, true);
    g.collider({tx, 2.0f, -28.9f}, {1.0f, 1.0f, 2.9f});
    // stack, dome, whistle
    g.b.taper({tx, 2.9f, -30.7f}, {tx, 4.3f, -30.7f}, 0.3f, 0.5f, 12, DC_BLACK, false, true);
    g.b.taper({tx, 4.25f, -30.7f}, {tx, 4.4f, -30.7f}, 0.58f, 0.58f, 12, DC_IRON, false, true);
    g.b.ellipsoid({tx, 3.05f, -28.3f}, {0.5f, 0.45f, 0.5f}, DC_GOLD, 0, false, 5, 10);
    g.b.taper({tx, 3.4f, -27.4f}, {tx, 3.85f, -27.4f}, 0.06f, 0.06f, 6, DC_GOLD, false, true);
    // cab
    g.solid({tx, 2.35f, -25.2f}, {1.3f, 1.2f, 1.05f}, body, 0);
    g.deco({tx, 3.65f, -25.2f}, {1.55f, 0.08f, 1.3f}, accent, 0);
    for (int sd = -1; sd <= 1; sd += 2) {
        g.deco({tx + sd * 1.31f, 2.65f, -25.2f}, {0.02f, 0.32f, 0.5f}, DC_GLASS_TEAL, 0, true);
        g.deco({tx + sd * 1.32f, 2.65f, -25.2f}, {0.015f, 0.38f, 0.56f}, DC_BLACK, 0);
        const vec3 out(sd, 0, 0);
        g.sign({tx + sd * 1.33f, 1.75f, -25.2f}, rightOf(out), number, 0.03f, DC_BLACK, DC_GOLD, false);
    }
    // cowcatcher, headlamp, buffer beam
    g.collider({tx, 0.55f, zf - 0.75f}, {1.2f, 0.5f, 0.7f});
    for (int i = -4; i <= 4; ++i) {
        const glm::mat4 B = M({tx + i * 0.27f, 0.5f, zf - 0.7f}) * glm::rotate(glm::mat4(1.0f), 0.62f, vec3(1, 0, 0));
        g.b.boxM(B, {0.035f, 0.05f, 0.85f}, DC_IRON);
    }
    g.deco({tx, 1.0f, zf - 0.05f}, {1.4f, 0.14f, 0.1f}, DC_RUST);
    g.deco({tx, 2.1f, zf - 0.28f}, {0.34f, 0.34f, 0.12f}, DC_BLACK);
    g.deco({tx, 2.1f, zf - 0.4f}, {0.26f, 0.26f, 0.03f}, DC_YELLOW, 0, true);
    g.lamp({tx, 2.1f, zf - 1.5f}, 10.0f, {1.0f, 0.88f, 0.55f}, 0.8f);
    // drivers and rods
    for (int sd = -1; sd <= 1; sd += 2) {
        for (float z : {-30.4f, -28.6f, -26.8f}) wheel({tx + sd * 1.42f, 0.72f, z}, 0.72f, DC_RUST);
        g.deco({tx + sd * 1.52f, 0.78f, -28.6f}, {0.035f, 0.07f, 1.95f}, DC_METAL);
    }
    // ---- the coupling ----
    g.deco({tx, 0.85f, -24.15f}, {0.18f, 0.07f, 0.4f}, DC_IRON);
    // ---- the wagon ----
    const float zc = -18.85f;        // wagon centre
    const float zb = -23.7f, ze = -14.0f;
    g.collider({tx, 0.45f, zc}, {1.45f, 0.45f, 4.95f});                                   // nothing walks under the deck
    g.deco({tx, 0.6f, zc}, {1.2f, 0.18f, 4.8f}, DC_METAL_DK);
    g.solid({tx, 0.95f, zc}, {1.5f, 0.1f, 5.0f}, DC_WOOD);                                // the wood floor, top at 1.05
    for (int i = -6; i <= 6; ++i) g.deco({tx + i * 0.23f, 1.055f, zc}, {0.006f, 0.002f, 4.98f}, DC_WOOD_DARK);   // plank seams
    for (float z = zb + 0.6f; z < ze; z += 1.9f) g.deco({tx, 1.058f, z}, {1.48f, 0.002f, 0.012f}, DC_WOOD_DARK);
    g.deco({tx, 0.85f, zc}, {1.53f, 0.06f, 5.03f}, DC_IRON);
    for (int sd = -1; sd <= 1; sd += 2) {
        for (float z : {-22.0f, -20.5f, -17.2f, -15.7f}) wheel({tx + sd * 1.25f, 0.5f, z}, 0.5f, DC_RUST);
        // railings along both sides: posts, top and middle rails, a kick board
        for (float z = zb; z <= ze + 0.01f; z += 1.9f) g.solid({tx + sd * 1.4f, 1.55f, z}, {0.05f, 0.5f, 0.05f}, accent);
        g.solid({tx + sd * 1.4f, 2.02f, zc}, {0.035f, 0.035f, 4.9f}, DC_IRON);
        g.solid({tx + sd * 1.4f, 1.55f, zc}, {0.03f, 0.03f, 4.9f}, DC_IRON);
        g.deco({tx + sd * 1.4f, 1.17f, zc}, {0.02f, 0.1f, 4.9f}, DC_WOOD_DARK);
    }
    g.solid({tx, 2.02f, zb}, {1.4f, 0.035f, 0.035f}, DC_IRON);                            // front end: closed
    g.solid({tx, 1.55f, zb}, {1.4f, 0.03f, 0.03f}, DC_IRON);
    for (int sd = -1; sd <= 1; sd += 2) {                                                  // rear end: a gap in the middle to climb in
        g.solid({tx + sd * 1.1f, 2.02f, ze}, {0.3f, 0.035f, 0.035f}, DC_IRON);
        g.solid({tx + sd * 1.1f, 1.55f, ze}, {0.3f, 0.03f, 0.03f}, DC_IRON);
        g.solid({tx + sd * 0.8f, 1.55f, ze}, {0.05f, 0.5f, 0.05f}, accent);
    }
    // the roof on four tall posts
    for (int sd = -1; sd <= 1; sd += 2)
        for (float z : {zb + 0.2f, ze - 0.2f}) g.solid({tx + sd * 1.4f, 2.5f, z}, {0.07f, 1.45f, 0.07f}, DC_WOOD_DARK);
    g.deco({tx, 3.98f, zc}, {1.75f, 0.05f, 5.1f}, accent);
    g.deco({tx - 1.0f, 4.04f, zc}, {0.72f, 0.03f, 5.15f}, DC_METAL, 0.0f);
    g.deco({tx + 1.0f, 4.04f, zc}, {0.72f, 0.03f, 5.15f}, DC_METAL, 0.0f);
    // cargo and seats
    g.crate({tx - 0.85f, 1.05f, -22.6f}, 0.8f, 0.2f, DC_WOOD);
    g.crate({tx - 0.7f, 1.05f, -21.6f}, 0.6f, -0.3f, DC_WOOD);
    g.crate({tx - 0.85f, 1.85f, -22.55f}, 0.55f, 0.5f, DC_WOOD);
    g.barrel({tx + 0.9f, 1.05f, -22.7f}, 0.32f, 0.9f, DC_RUST);
    g.barrel({tx + 0.55f, 1.05f, -22.9f}, 0.3f, 0.8f, DC_METAL_DK);
    g.solid({tx + 0.95f, 1.52f, -17.0f}, {0.28f, 0.05f, 1.6f}, DC_WOOD_DARK);             // a bench
    g.deco({tx + 0.95f, 1.28f, -15.6f}, {0.2f, 0.22f, 0.05f}, DC_IRON);
    g.deco({tx + 0.95f, 1.28f, -18.4f}, {0.2f, 0.22f, 0.05f}, DC_IRON);
    g.deco({tx - 0.2f, 1.12f, -15.5f}, {0.5f, 0.06f, 0.3f}, DC_CREAM);                     // sandbags by the door
    g.deco({tx - 0.15f, 1.2f, -15.55f}, {0.4f, 0.05f, 0.25f}, DC_TAN);
    g.lamp({tx, 3.5f, zc}, 9.0f, {1.0f, 0.82f, 0.5f}, 0.7f);
    g.deco({tx, 3.55f, zc}, {0.08f, 0.1f, 0.08f}, DC_AMBER, 0, true);
    // steps at the rear
    g.solid({tx, 0.2f, -13.3f}, {0.8f, 0.2f, 0.4f}, DC_WOOD);
    g.solid({tx, 0.6f, -13.8f}, {0.8f, 0.4f, 0.25f}, DC_WOOD);
    // the sign on the wagon's front board
    g.sign({tx, 2.8f, zb + 0.12f}, vec3(-1, 0, 0), "DUSTLINE", 0.03f, DC_BLACK, DC_AMBER, false);
}

// Rails and sleepers under all three trains, running out toward the gates, ending in a buffer stop.
void buildTracks(Geo& g, float tx) {
    for (float z = -11.0f; z > -56.0f; z -= 1.15f) g.deco({tx, 0.04f, z}, {1.3f, 0.04f, 0.12f}, DC_WOOD_DARK);
    for (int sd = -1; sd <= 1; sd += 2) g.deco({tx + sd * 0.75f, 0.11f, -33.5f}, {0.04f, 0.045f, 22.5f}, DC_IRON);
    g.solid({tx, 0.55f, -56.5f}, {1.2f, 0.55f, 0.3f}, DC_RUST);
    g.deco({tx, 1.0f, -56.2f}, {1.25f, 0.06f, 0.1f}, DC_RED);
}

// The green zone: a cage of glowing posts and beams around the trains. Walk-through; something will happen here later.
void buildGreenBox(Geo& g) {
    const float x0 = -17.0f, x1 = 17.0f, z0 = -38.0f, z1 = -10.0f, H = 6.5f;
    g.deco({0, 0.012f, (z0 + z1) * 0.5f}, {(x1 - x0) * 0.5f - 0.2f, 0.004f, (z1 - z0) * 0.5f - 0.2f}, DC_MOSS);
    for (float x : {x0, x1}) {
        g.deco({x, 0.04f, (z0 + z1) * 0.5f}, {0.14f, 0.04f, (z1 - z0) * 0.5f}, DC_GREEN, 0, true);
        g.deco({x, H, (z0 + z1) * 0.5f}, {0.07f, 0.07f, (z1 - z0) * 0.5f}, DC_GREEN, 0, true);
        g.deco({x, H * 0.5f, (z0 + z1) * 0.5f}, {0.035f, 0.035f, (z1 - z0) * 0.5f}, DC_GREEN, 0, true);
    }
    for (float z : {z0, z1}) {
        g.deco({0, 0.04f, z}, {(x1 - x0) * 0.5f, 0.04f, 0.14f}, DC_GREEN, 0, true);
        g.deco({0, H, z}, {(x1 - x0) * 0.5f, 0.07f, 0.07f}, DC_GREEN, 0, true);
        g.deco({0, H * 0.5f, z}, {(x1 - x0) * 0.5f, 0.035f, 0.035f}, DC_GREEN, 0, true);
    }
    for (float x = x0 + 2.0f; x < x1 - 0.5f; x += 2.0f)
        for (float z : {z0, z1}) g.deco({x, H * 0.5f, z}, {0.04f, H * 0.5f, 0.04f}, DC_GREEN, 0, true);
    for (float z = z0 + 2.0f; z < z1 - 0.5f; z += 2.0f)
        for (float x : {x0, x1}) g.deco({x, H * 0.5f, z}, {0.04f, H * 0.5f, 0.04f}, DC_GREEN, 0, true);
    for (float x : {x0, x1})
        for (float z : {z0, z1}) {
            g.solid({x, 0.7f, z}, {0.45f, 0.7f, 0.45f}, DC_METAL_DK);
            g.solid({x, H * 0.5f + 0.7f, z}, {0.2f, H * 0.5f - 0.1f, 0.2f}, DC_METAL);
            g.deco({x, H + 0.3f, z}, {0.34f, 0.3f, 0.34f}, DC_GREEN, 0, true);
            g.lamp({x, 3.0f, z}, 14.0f, {0.3f, 1.0f, 0.4f}, 0.8f);
        }
    // the placeholder sign on the near beam, read from the spawn (looking toward -z)
    g.sign({0, H - 0.1f, z1 + 0.1f}, {1, 0, 0}, "GREEN ZONE", 0.07f, DC_BLACK, DC_GREEN);
    g.b.textCentered("RESTRICTED - OPENING SOON", {0, H - 0.9f, z1 + 0.1f}, {1, 0, 0}, {0, 1, 0}, 0.022f, DC_GREEN, true);
}

// A tall wall all the way round: concrete with rust bands, buttresses, watch towers and a lip at the top so that nobody climbs out.
void buildBarrier(Geo& g) {
    const int N = 60;
    const float R = HubMap::kBarrierRadius, step = 2 * kPi / N;
    Rng rng(77);
    for (int i = 0; i < N; ++i) {
        const float a0 = i * step, a1 = (i + 1) * step, am = (a0 + a1) * 0.5f;
        const vec3 p0(std::sin(a0) * R, 0, std::cos(a0) * R), p1(std::sin(a1) * R, 0, std::cos(a1) * R);
        g.wall(p0, p1, kBarrierH, 3.0f, (i & 1) ? DC_CONCRETE : DC_CONCRETE_DK);
        const vec3 radial(std::sin(am), 0, std::cos(am)), tang(std::cos(am), 0, -std::sin(am));
        const float len = glm::length(p1 - p0) * 0.5f + 0.15f;
        // inward lip on top, and rust bands on the face
        g.solid(radial * (R - 3.2f) + vec3(0, kBarrierH + 0.4f, 0), {len, 0.5f, 3.0f}, DC_METAL_DK, am);
        // invisible: the lip carries on up to a lid over the whole place, so nobody can scale the wall and leave
        g.collider(radial * (R - 1.6f) + vec3(0, 63.0f, 0), {len, 37.0f, 4.6f}, am);
        for (float y : {3.0f, 9.0f, 15.0f}) g.deco(radial * (R - 1.53f) + vec3(0, y, 0), {len, 0.35f, 0.04f}, DC_RUST, am);
        g.deco(radial * (R - 1.53f) + vec3(0, 0.4f, 0), {len, 0.4f, 0.05f}, DC_HAZARD, am);
        if (i % 3 == 0) g.solid(radial * (R - 1.9f) + vec3(0, kBarrierH * 0.5f, 0) - tang * len, {0.5f, kBarrierH * 0.5f, 0.5f}, DC_CONCRETE, am);   // buttress
        if (i % 6 == 0) {   // watch tower on the lip
            const vec3 c = radial * (R - 4.2f);
            g.solid(c + vec3(0, kBarrierH + 3.0f, 0), {2.4f, 2.0f, 2.4f}, DC_METAL_DK, am);
            g.deco(c + vec3(0, kBarrierH + 5.3f, 0), {3.0f, 0.3f, 3.0f}, DC_RUST, am);
            g.deco(c + vec3(0, kBarrierH + 3.4f, 0) - radial * 2.45f, {1.4f, 0.5f, 0.03f}, DC_AMBER, am, true);
        }
        if (i % 6 == 3) {   // big warnings
            const vec3 n = -radial;
            g.sign(radial * (R - 1.6f) + vec3(0, 12.0f, 0), rightOf(n), (i / 6) % 2 ? "NO ENTRY BEYOND THIS POINT" : "THE DUSTLINE", 0.16f, DC_BLACK, (i / 6) % 2 ? DC_RED : DC_AMBER, true);
        }
    }
    // the sand under and beyond it: the walkable floor is collided in pieces
    for (float x = -112.0f; x < 112.0f; x += 8.0f)
        for (float z = -112.0f; z < 112.0f; z += 8.0f)
            if (std::hypot(x + 4.0f, z + 4.0f) < 118.0f) {
                g.b.colliderBox({x + 4.0f, -0.2f, z + 4.0f}, {4.003f, 0.2f, 4.003f}, 0);
                g.b.colliderBox({x + 4.0f, 100.0f, z + 4.0f}, {4.003f, 1.0f, 4.003f}, 0);   // the lid
            }
    (void)rng;
}

// ripples in the sand, rocks, cacti, wrecks and far mesas
void buildScenery(Geo& g) {
    Rng rng(4242);
    for (int i = 0; i < 360; ++i) {
        const float a = rng.range(0, 2 * kPi), r = std::sqrt(rng.f()) * 104.0f;
        g.deco({std::sin(a) * r, 0.009f, std::cos(a) * r}, {rng.range(1.5f, 5.0f), 0.004f, rng.range(0.15f, 0.5f)}, rng.chance(0.5f) ? DC_TAN : DC_DIRT, rng.range(0, 3.14f));
    }
    // dirt tracks from the spawn to the trains and on to every gate
    auto road = [&](vec3 a, vec3 b, float w) {
        const vec3 d = b - a;
        g.deco((a + b) * 0.5f + vec3(0, 0.006f, 0), {w, 0.003f, glm::length(d) * 0.5f}, DC_BROWN, std::atan2(d.x, d.z));
    };
    road({0, 0, 0}, {0, 0, -44}, 2.2f);
    for (int d = 0; d < D_COUNT; ++d) road({0, 0, -44}, gatePos(d) - dirOf(d) * 1.0f, 1.5f);
    // keep clear of: the spawn corridor, the three stations, the green zone and the gate arc
    auto freeSpot = [&](const vec3& p) {
        if (std::fabs(p.x) < 21.0f && p.z > -44.0f && p.z < 14.0f) return false;
        for (int d = 0; d < D_COUNT; ++d) if (glm::length(vec3(p.x, 0, p.z) - gatePos(d)) < 14.0f) return false;
        return true;
    };
    int placed = 0;
    for (int tries = 0; tries < 2000 && placed < 70; ++tries) {
        const float a = rng.range(0, 2 * kPi), r = rng.range(18.0f, 102.0f);
        const vec3 p(std::sin(a) * r, 0, std::cos(a) * r);
        if (!freeSpot(p)) continue;
        ++placed;
        const int kind = rng.i(10);
        if (kind < 4) {   // a rock pile
            const float s = rng.range(0.7f, 2.4f);
            const int c = rng.chance(0.5f) ? DC_TAN : (rng.chance(0.5f) ? DC_BROWN : DC_RUST);
            g.solid(p + vec3(0, s * 0.5f, 0), {s, s * 0.5f, s * 0.8f}, c, rng.range(0, 3.0f));
            g.solid(p + vec3(s * 0.5f, s * 0.3f, s * 0.9f), {s * 0.5f, s * 0.3f, s * 0.5f}, DC_BROWN, rng.range(0, 3.0f));
            if (s > 1.6f) g.solid(p + vec3(-s * 0.2f, s * 1.2f, 0), {s * 0.55f, s * 0.35f, s * 0.5f}, c, rng.range(0, 3.0f));
        } else if (kind < 7) {   // a cactus
            const float h = rng.range(2.0f, 4.2f);
            g.b.taper(p, p + vec3(0, h, 0), 0.26f, 0.2f, 8, DC_MOSS, false, true);
            g.b.sphereM(glm::translate(glm::mat4(1.0f), p + vec3(0, h, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.2f)), DC_MOSS, false, 4, 8);
            for (int arm = 0; arm < 2; ++arm) {
                const float s = arm ? 1.0f : -1.0f, y = h * rng.range(0.4f, 0.65f);
                g.b.taper(p + vec3(0, y, 0), p + vec3(s * 0.7f, y, 0), 0.13f, 0.12f, 6, DC_MOSS, false, true);
                g.b.taper(p + vec3(s * 0.7f, y, 0), p + vec3(s * 0.7f, y + h * 0.35f, 0), 0.12f, 0.1f, 6, DC_MOSS, false, true);
            }
            g.collider(p + vec3(0, h * 0.5f, 0), {0.3f, h * 0.5f, 0.3f});
        } else if (kind < 8) {   // a dead tree
            const float h = rng.range(2.5f, 4.0f);
            g.b.taper(p, p + vec3(0.2f, h, 0), 0.22f, 0.1f, 6, DC_WOOD_DARK, false, true);
            for (int k = 0; k < 4; ++k) {
                const float y = h * (0.5f + 0.12f * k), s = k % 2 ? 1.0f : -1.0f;
                g.b.taper(p + vec3(0.1f, y, 0), p + vec3(0.1f + s * 1.1f, y + 0.8f, rng.range(-0.6f, 0.6f)), 0.07f, 0.03f, 5, DC_WOOD_DARK, false, true);
            }
            g.collider(p + vec3(0.1f, h * 0.5f, 0), {0.25f, h * 0.5f, 0.25f});
        } else if (kind < 9) {   // bones
            const vec3 b = p + vec3(0, 0.12f, 0);
            for (int k = 0; k < 7; ++k) g.b.box(b + vec3(rng.range(-0.8f, 0.8f), 0, rng.range(-0.8f, 0.8f)), {0.4f, 0.04f, 0.04f}, rng.range(0, 3.0f), DC_BONE);
            g.b.ellipsoid(b + vec3(0.9f, 0.08f, 0.2f), {0.3f, 0.2f, 0.25f}, DC_BONE, 0.4f, false, 4, 8);
        } else {   // a rusted wreck
            const float yaw = rng.range(0, 3.0f);
            g.solid(p + vec3(0, 0.7f, 0), {1.0f, 0.45f, 2.1f}, DC_RUST, yaw);
            g.solid(p + vec3(0, 1.4f, -0.9f), {0.9f, 0.4f, 0.8f}, DC_BROWN, yaw);
            g.deco(p + vec3(0, 1.45f, -1.72f), {0.7f, 0.2f, 0.01f}, DC_GLASS_TEAL, yaw);
            for (int k = 0; k < 4; ++k) {
                const glm::mat4 W = glm::translate(glm::mat4(1.0f), p + vec3(k % 2 ? 1.0f : -1.0f, 0.35f, k < 2 ? 1.3f : -1.3f)) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1));
                g.b.cylinder(W, 0.35f, 0.12f, 10, DC_BLACK);
            }
        }
    }
    // far mesas: stepped silhouettes above the barrier
    for (int i = 0; i < 14; ++i) {
        const float a = i * 2 * kPi / 14 + rng.range(-0.15f, 0.15f), r = rng.range(150.0f, 175.0f);
        const vec3 c(std::sin(a) * r, 0, std::cos(a) * r);
        const float w = rng.range(14.0f, 26.0f), h = rng.range(34.0f, 62.0f);
        const int col = i % 3 == 0 ? DC_BRICK : (i % 3 == 1 ? DC_RUST : DC_BROWN);
        g.deco(c + vec3(0, h * 0.35f, 0), {w, h * 0.35f, w * 0.8f}, col, a);
        g.deco(c + vec3(0, h * 0.75f, 0), {w * 0.7f, h * 0.25f, w * 0.56f}, DC_TAN, a);
        g.deco(c + vec3(0, h * 1.02f, 0), {w * 0.74f, 0.7f, w * 0.6f}, DC_SAND, a);
    }
    // the sky: a hazy sun and flat clouds
    g.b.sphereM(glm::translate(glm::mat4(1.0f), vec3(-75.0f, 95.0f, -128.0f)) * glm::scale(glm::mat4(1.0f), vec3(11.0f)), DC_YELLOW, true, 8, 14);
    for (int i = 0; i < 14; ++i) {
        const float a = rng.range(0, 2 * kPi), r = rng.range(60.0f, 160.0f);
        g.b.ellipsoid({std::sin(a) * r, rng.range(85.0f, 115.0f), std::cos(a) * r}, {rng.range(10.0f, 22.0f), rng.range(1.5f, 2.5f), rng.range(4.0f, 8.0f)}, DC_WHITE, rng.range(0, 3.0f), false, 4, 10);
    }
}

// Where you start: a plank platform, lanterns, a gantry with the name over the track, and signposts.
void buildSpawn(Geo& g) {
    for (int i = -4; i <= 4; ++i) g.deco({i * 0.8f, 0.016f, 0}, {0.38f, 0.006f, 3.2f}, (i & 1) ? DC_WOOD : DC_WOOD_DARK);
    for (float z : {-3.2f, 3.2f}) g.deco({0, 0.022f, z}, {3.6f, 0.01f, 0.1f}, DC_IRON);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            const vec3 p(sx * 3.6f, 0, sz * 3.3f);
            g.solid(p + vec3(0, 1.1f, 0), {0.08f, 1.1f, 0.08f}, DC_WOOD_DARK);
            g.deco(p + vec3(0, 2.3f, 0), {0.14f, 0.16f, 0.14f}, DC_AMBER, 0, true);
            g.lamp(p + vec3(0, 2.0f, 0), 8.0f, {1.0f, 0.75f, 0.45f}, 0.7f);
        }
    // the gantry over the road
    for (int sx = -1; sx <= 1; sx += 2) g.solid({sx * 5.5f, 3.2f, -6.0f}, {0.2f, 3.2f, 0.2f}, DC_WOOD_DARK);
    g.solid({0, 6.5f, -6.0f}, {5.9f, 0.25f, 0.25f}, DC_WOOD_DARK);
    g.sign({0, 5.5f, -5.85f}, {1, 0, 0}, "THE DUSTLINE OUTPOST", 0.06f, DC_WOOD_DARK, DC_AMBER, true);
    g.b.textCentered("TRAINS AHEAD    GATES BEYOND", {0, 4.85f, -5.85f}, {1, 0, 0}, {0, 1, 0}, 0.02f, DC_CREAM, true);
    // signposts
    auto post = [&](const vec3& p, const vec3& facing, const std::string& a, const std::string& b) {
        g.solid(p + vec3(0, 1.3f, 0), {0.07f, 1.3f, 0.07f}, DC_WOOD_DARK);
        g.sign(p + facing * 0.09f + vec3(0, 2.4f, 0), rightOf(facing), a, 0.03f, DC_WOOD, DC_CREAM, false);
        g.sign(p + facing * 0.09f + vec3(0, 2.0f, 0), rightOf(facing), b, 0.03f, DC_WOOD, DC_CREAM, false);
    };
    post({-5.5f, 0, 2.5f}, {0.6f, 0, 0.8f}, "<- WORKSHOP", "   RESEARCH  WARDROBE");
    post({5.5f, 0, 2.5f}, {-0.6f, 0, 0.8f}, "CLASS SHOP ->", "SETTINGS");
    // a campfire and logs
    const vec3 cf(7.5f, 0, 6.0f);
    for (int k = 0; k < 6; ++k) { const float a = k * kPi / 3; g.b.taper(cf + vec3(std::cos(a) * 0.5f, 0.12f, std::sin(a) * 0.5f), cf + vec3(std::cos(a) * 0.1f, 0.3f, std::sin(a) * 0.1f), 0.07f, 0.06f, 6, DC_WOOD_DARK, false, true); }
    for (int k = 0; k < 8; ++k) { const float a = k * kPi / 4; g.deco(cf + vec3(std::cos(a) * 1.0f, 0.1f, std::sin(a) * 1.0f), {0.14f, 0.1f, 0.12f}, DC_STONE, a); }
    g.lamp(cf + vec3(0, 0.8f, 0), 9.0f, {1.0f, 0.55f, 0.25f}, 1.0f, 0, 0.25f);
    for (int k = 0; k < 3; ++k) g.solid(cf + vec3(std::cos(k * 2.1f) * 2.2f, 0.22f, std::sin(k * 2.1f) * 2.2f), {0.6f, 0.2f, 0.18f}, DC_WOOD, k * 2.1f + 1.57f);
}

// Update log and quests: a plank board under a tin roof.
void buildBoard(Geo& g) {
    const Fr& f = kBoard;
    fbox(g, f, 0, 2.4f, -0.15f, {6.4f, 2.4f, 0.15f}, DC_WOOD_DARK);
    for (float t = -6.0f; t <= 6.0f; t += 0.5f) fbox(g, f, t, 2.4f, 0.0f, {0.01f, 2.35f, 0.02f}, DC_BLACK, false);
    for (int sd = -1; sd <= 1; sd += 2) {
        fbox(g, f, sd * 6.4f, 2.8f, 2.4f, {0.14f, 2.8f, 0.14f}, DC_WOOD);
        fbox(g, f, sd * 3.2f, 2.8f, 2.4f, {0.14f, 2.8f, 0.14f}, DC_WOOD, true);
    }
    fbox(g, f, 0, 5.7f, 1.1f, {6.8f, 0.08f, 1.9f}, DC_RUST, false);
    fbox(g, f, 0, 5.78f, 1.1f, {6.8f, 0.03f, 1.9f}, DC_METAL_DK, false);
    for (float t = -6.5f; t <= 6.5f; t += 0.8f) fbox(g, f, t, 5.86f, 1.1f, {0.02f, 0.02f, 1.92f}, DC_IRON, false);
    g.sign(at(f, 0, 4.9f, 0.05f), f.r(), "NOTICE BOARD", 0.06f, DC_BLACK, DC_AMBER, true);
    g.sign(at(f, -3.2f, 3.35f, 0.05f), f.r(), "UPDATE LOG", 0.03f, DC_BLACK, DC_YELLOW, true);
    g.sign(at(f, 3.2f, 3.35f, 0.05f), f.r(), "QUESTS", 0.03f, DC_BLACK, DC_ORANGE, true);
    g.lamp(at(f, 0, 4.6f, 1.3f), 11.0f, {1.0f, 0.9f, 0.7f}, 0.9f);
    g.lamp(at(f, -3.4f, 4.4f, 1.4f), 9.0f, {1.0f, 0.85f, 0.55f}, 0.7f);
    g.lamp(at(f, 3.4f, 4.4f, 1.4f), 9.0f, {1.0f, 0.85f, 0.55f}, 0.7f);
    // pinned papers, crates and a bench
    Rng rng(9);
    for (int i = 0; i < 12; ++i) fbox(g, f, rng.range(-5.8f, 5.8f), rng.range(0.9f, 1.3f), 0.05f, {0.18f, 0.24f, 0.01f}, rng.chance(0.5f) ? DC_CREAM : DC_BONE, false);
    g.crate(at(f, -5.4f, 0, 1.2f), 0.9f, 0.3f, DC_WOOD);
    g.crate(at(f, -5.3f, 0.9f, 1.15f), 0.6f, 0.9f, DC_WOOD);
    g.barrel(at(f, 5.5f, 0, 1.2f), 0.35f, 0.9f, DC_RUST);
    g.barrel(at(f, 5.0f, 0, 1.5f), 0.32f, 0.85f, DC_METAL_DK);
}

// The workshop: a long tin shack open to the front. Research terminal, loadout rack, the wardrobe and its mirror.
void buildWorkshop(Geo& g) {
    const Fr& f = kWork;
    fbox(g, f, 0, 2.6f, -0.2f, {6.6f, 2.6f, 0.2f}, DC_METAL_DK);
    for (float t = -6.4f; t <= 6.4f; t += 0.8f) fbox(g, f, t, 2.6f, 0.0f, {0.03f, 2.55f, 0.02f}, DC_METAL, false);
    for (int sd = -1; sd <= 1; sd += 2) { fbox(g, f, sd * 6.7f, 2.8f, 1.6f, {0.15f, 2.8f, 1.8f}, DC_WOOD_DARK); }
    fbox(g, f, 0, 5.7f, 1.5f, {7.0f, 0.08f, 2.1f}, DC_RUST, false);
    fbox(g, f, 0, 5.78f, 1.5f, {7.0f, 0.03f, 2.1f}, DC_METAL_DK, false);
    for (float t = -6.8f; t <= 6.8f; t += 0.8f) fbox(g, f, t, 5.86f, 1.5f, {0.02f, 0.02f, 2.12f}, DC_IRON, false);
    for (float t : {-4.6f, -2.1f, 0.1f}) { fbox(g, f, t, 2.2f, 0.12f, {1.25f, 1.05f, 0.04f}, DC_BLACK, false); }
    g.sign(at(f, -4.6f, 3.65f, 0.1f), f.r(), "RESEARCH", 0.035f, DC_BLACK, DC_CYAN, true);
    g.sign(at(f, -2.1f, 3.65f, 0.1f), f.r(), "LOADOUT", 0.035f, DC_BLACK, DC_YELLOW, true);
    g.sign(at(f, 0.1f, 3.65f, 0.1f), f.r(), "WARDROBE", 0.035f, DC_BLACK, DC_PINK, true);
    g.sign(at(f, 0, 5.1f, 0.05f), f.r(), "THE WORKSHOP", 0.06f, DC_BLACK, DC_CYAN, true);
    // work tables under the terminals
    for (float t : {-4.6f, -2.1f}) {
        fbox(g, f, t, 0.5f, 0.55f, {0.9f, 0.5f, 0.3f}, DC_WOOD_DARK);
        fbox(g, f, t, 1.02f, 0.55f, {1.0f, 0.03f, 0.35f}, DC_WOOD, false);
    }
    // the mirror
    const float mt = 3.6f;
    fbox(g, f, mt, 2.0f, 0.04f, {1.9f, 1.7f, 0.04f}, DC_METAL, false);
    fbox(g, f, mt, 2.0f, 0.1f, {1.65f, 1.45f, 0.02f}, DC_GLASS_TEAL, false);
    g.sign(at(f, mt, 4.0f, 0.1f), f.r(), "MIRROR", 0.03f, DC_BLACK, DC_PINK, true);
    g.lamp(at(f, -3.4f, 4.5f, 1.5f), 11.0f, {0.75f, 0.95f, 1.0f}, 0.9f);
    g.lamp(at(f, 1.6f, 4.5f, 1.5f), 11.0f, {1.0f, 0.9f, 0.8f}, 0.9f);
    // clutter: scrap, a welding torch, barrels, a stack of tyres
    g.barrel(at(f, -6.0f, 0, 1.2f), 0.35f, 0.95f, DC_RUST);
    g.barrel(at(f, -5.4f, 0, 1.4f), 0.33f, 0.9f, DC_METAL_DK);
    g.crate(at(f, 6.0f, 0, 1.0f), 0.8f, 0.4f, DC_WOOD);
    for (int k = 0; k < 3; ++k) g.b.taper(at(f, 5.2f, 0.12f + k * 0.26f, 1.9f), at(f, 5.2f, 0.26f + k * 0.26f, 1.9f), 0.42f, 0.42f, 12, DC_BLACK, false, true);
    g.collider(at(f, 5.2f, 0.4f, 1.9f), {0.42f, 0.4f, 0.42f});
    g.rubble(at(f, -1.0f, 0, 2.6f), 1.0f, 6, 11, DC_TAN);
}

// The class shop: a market stall with a striped awning, a mannequin in the Survivor kit and a counter.
void buildShop(Geo& g) {
    const Fr& f = kShop;
    fbox(g, f, -0.5f, 2.4f, -0.2f, {5.6f, 2.4f, 0.2f}, DC_WOOD_DARK);
    for (float t = -5.8f; t <= 4.8f; t += 0.6f) fbox(g, f, t, 2.4f, 0.0f, {0.012f, 2.35f, 0.02f}, DC_BLACK, false);
    for (int sd = -1; sd <= 1; sd += 2) fbox(g, f, -0.5f + sd * 5.8f, 2.6f, 2.8f, {0.12f, 2.6f, 0.12f}, DC_WOOD);
    // striped awning
    for (int i = 0; i < 14; ++i) g.b.box(at(f, -6.1f + i * 0.84f + 0.42f, 5.15f, 1.45f), {0.42f, 0.04f, 1.55f}, f.yaw(), i & 1 ? DC_CREAM : DC_RED);
    g.sign(at(f, -0.5f, 4.5f, 0.1f), f.r(), "CLASS SHOP", 0.07f, DC_BLACK, DC_ORANGE, true);
    g.sign(at(f, -2.8f, 3.55f, 0.1f), f.r(), "CHOOSE YOUR ROLE", 0.022f, DC_BLACK, DC_CREAM, false);
    g.sign(at(f, 0.9f, 3.55f, 0.1f), f.r(), "SETTINGS", 0.03f, DC_BLACK, DC_STONE, true);
    // counter
    fbox(g, f, -2.8f, 0.5f, 1.4f, {1.5f, 0.5f, 0.35f}, DC_WOOD);
    fbox(g, f, -2.8f, 1.02f, 1.4f, {1.6f, 0.03f, 0.42f}, DC_WOOD_DARK, false);
    // the Survivor mannequin: hat, scarf, backpack
    const vec3 m = at(f, 3.0f, 0, 1.0f);
    g.solid(m + vec3(0, 0.5f, 0), {0.1f, 0.5f, 0.1f}, DC_WOOD_DARK);
    g.b.capsule(m + vec3(0, 1.0f, 0), m + vec3(0, 1.55f, 0), 0.2f, DC_TAN, 8);
    g.b.sphereM(glm::translate(glm::mat4(1.0f), m + vec3(0, 1.88f, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.17f)), DC_FLESH, false, 5, 8);
    g.b.taper(m + vec3(0, 2.0f, 0), m + vec3(0, 2.0f, 0.0f) + vec3(0, 0.02f, 0), 0.34f, 0.34f, 12, DC_BROWN, false, true);
    g.b.taper(m + vec3(0, 2.0f, 0), m + vec3(0, 2.18f, 0), 0.2f, 0.18f, 12, DC_BROWN, false, true);
    g.b.taper(m + vec3(0, 1.62f, 0), m + vec3(0, 1.68f, 0), 0.24f, 0.24f, 10, DC_RED, false, true);
    g.b.box(m + f.n * -0.28f + vec3(0, 1.3f, 0), {0.2f, 0.3f, 0.12f}, f.yaw(), DC_MOSS);
    g.b.box(m + f.n * -0.4f + vec3(0, 1.2f, 0), {0.14f, 0.12f, 0.06f}, f.yaw(), DC_BROWN);
    g.lamp(m + vec3(0, 3.0f, 0.6f) , 8.0f, {1.0f, 0.9f, 0.7f}, 1.0f);
    g.lamp(at(f, -2.8f, 4.4f, 1.6f), 11.0f, {1.0f, 0.8f, 0.5f}, 0.9f);
    // stock: crates, a water barrel, rolled mats, a hanging lantern
    g.crate(at(f, -5.5f, 0, 1.3f), 0.9f, 0.1f, DC_WOOD);
    g.crate(at(f, -5.2f, 0.9f, 1.2f), 0.55f, 0.5f, DC_WOOD);
    g.barrel(at(f, 4.6f, 0, 1.4f), 0.4f, 1.0f, DC_METAL_DK);
    for (int k = 0; k < 3; ++k) g.b.taper(at(f, -5.9f, 0.18f + k * 0.0f, 2.2f + k * 0.4f) + vec3(0, 0, 0), at(f, -5.9f + 0.0f, 0.18f, 2.2f + k * 0.4f) + f.r() * 0.9f, 0.14f, 0.14f, 8, k == 1 ? DC_RED : DC_TAN, false, true);
}

int gateColor(int door) {
    static const int c[D_COUNT] = {DC_ORANGE, DC_NEON_RED, DC_RED, DC_CYAN, DC_YELLOW, DC_GREEN, DC_WALL_YEL};
    return c[std::clamp(door, 0, (int)D_COUNT - 1)];
}

// A mode gate: a sandstone block with the doorway cut into it and a short deep alcove behind (the glowing portal is drawn live).
void buildGate(Geo& g, int s) {
    const vec3 d = dirOf(s), r = rightOf(d), mid = gatePos(s);
    const int col = gateColor(s);
    const float yaw = yawOf(d);
    const float half = kGateBlock * 0.5f;
    std::vector<Geo::Gap> gaps;
    gaps.push_back({0.5f - kDoorW * 0.5f / kGateBlock, 0.5f + kDoorW * 0.5f / kGateBlock, 3.4f});
    g.wall(mid - r * half, mid + r * half, kGateH, 0.8f, DC_TAN, gaps, DC_WOOD_DARK);
    g.deco(mid + vec3(0, kGateH + 0.15f, 0), {half + 0.3f, 0.15f, 0.55f}, DC_BROWN, yaw);
    for (int sd = -1; sd <= 1; sd += 2) {
        g.pillar(mid + r * (sd * (half + 0.2f)), kGateH + 0.8f, 0.45f, DC_TAN, DC_WOOD_DARK);
        g.deco(mid - d * 0.45f + r * (sd * (half - 1.4f)) + vec3(0, 3.0f, 0), {0.05f, 0.5f, 0.05f}, DC_IRON, yaw);        // banner poles
        g.deco(mid - d * 0.5f + r * (sd * (half - 1.4f)) + vec3(0, 3.35f, 0), {0.5f, 0.7f, 0.01f}, col, yaw);
    }
    for (int sd = -1; sd <= 1; sd += 2) g.solid(mid + d * (kAlcove * 0.5f) + r * (sd * (kDoorW * 0.5f + 0.2f)), {0.2f, 1.9f, kAlcove * 0.5f + 0.2f}, DC_CONCRETE_DK, yaw);
    g.solid(mid + d * (kAlcove + 0.2f) + vec3(0, 1.9f, 0), {kDoorW * 0.5f + 0.4f, 1.9f, 0.2f}, DC_CONCRETE_DK, yaw);
    g.solid(mid + d * (kAlcove * 0.5f) + vec3(0, 3.55f, 0), {kDoorW * 0.5f + 0.4f, 0.2f, kAlcove * 0.5f + 0.2f}, DC_METAL_DK, yaw);
    g.deco(mid + vec3(0, 3.5f, 0) - d * 0.35f, {kDoorW * 0.5f + 0.15f, 0.12f, 0.1f}, col, yaw, true);
    for (int sd = -1; sd <= 1; sd += 2) g.deco(mid - d * 0.35f + r * (sd * (kDoorW * 0.5f + 0.05f)) + vec3(0, 1.75f, 0), {0.1f, 1.75f, 0.1f}, col, yaw, true);
    g.hazardStripe(mid - d * 1.2f - r * (kDoorW * 0.5f), mid - d * 1.2f + r * (kDoorW * 0.5f), 0.3f);
    const vec3 n = -d, rr = rightOf(n);
    g.sign(mid + n * 0.6f + vec3(0, 4.9f, 0), rr, doorName(s), 0.09f, DC_BLACK, col, true);
    g.b.textCentered(doorTagline(s), mid + n * 0.6f + vec3(0, 4.2f, 0), rr, vec3(0, 1, 0), 0.026f, DC_WHITE, true);
    g.lamp(mid + d * 1.6f + vec3(0, 2.8f, 0), 9.0f, vec3(0.5f) + 0.5f * vec3(col == DC_RED, col == DC_GREEN || col == DC_CYAN, col == DC_CYAN), 1.9f);
    g.deco(mid + d * (kAlcove * 0.55f) + vec3(0, 0.012f, 0), {1.0f, 0.006f, 1.0f}, col, yaw, true);
    // sandbags and crates by the gate
    g.crate(mid + n * 1.4f + r * (half - 2.0f), 0.8f, 0.3f * s, DC_WOOD);
    g.barrel(mid + n * 1.6f - r * (half - 2.2f), 0.35f, 0.9f, s & 1 ? DC_RUST : DC_METAL_DK);
}
}  // namespace

vec3 HubMap::segmentCenter(int door, float inward) { const int d = std::clamp(door, 0, (int)D_COUNT - 1); return gatePos(d) - dirOf(d) * inward; }
float HubMap::segmentYaw(int door) { return yawOf(-dirOf(std::clamp(door, 0, (int)D_COUNT - 1))); }
vec3 HubMap::portalSpot(int door) { return segmentCenter(door, -kAlcove * 0.55f); }
vec3 HubMap::returnPoint(int door) { return segmentCenter(door, 2.6f); }

int HubMap::doorColor(int door) const { return gateColor(door); }

int HubMap::techPages() { return ((int)unlockTable().size() + kTechPerPage - 1) / kTechPerPage; }

void HubMap::build(MapData& out) {
    out = MapData();
    Geo g(&out.mesh);
    // the sand: one big drawn slab (the walkable part is collided in pieces by buildBarrier)
    g.deco({0, -0.2f, 0}, {200.0f, 0.2f, 200.0f}, DC_SAND);
    buildScenery(g);
    buildBarrier(g);
    buildSpawn(g);
    for (int i = 0; i < 3; ++i) {
        static const int body[3] = {DC_RUST, DC_TEAL, DC_GOLD}, accent[3] = {DC_WOOD_DARK, DC_CREAM, DC_BROWN};
        static const char* num[3] = {"No.1", "No.2", "No.3"};
        const float tx = (i - 1) * 9.0f;
        buildTrain(g, tx, body[i], accent[i], num[i]);
        buildTracks(g, tx);
    }
    buildGreenBox(g);
    buildBoard(g);
    buildWorkshop(g);
    buildShop(g);
    for (int d = 0; d < D_COUNT; ++d) buildGate(g, d);
    out.lights = g.lights;
    out.take(g);
}

void HubMap::refreshPanels(Ui& ui, const Progress& p, int techPage) const {
    // --- research terminal (segment 8, left) ---
    {
        UiPanel& t = ui.panel(P_TECH);
        t.center = at(kWork, -4.6f, 1.75f);
        t.right = kWork.r(); t.up = vec3(0, 1, 0);
        t.hw = 1.15f; t.hh = 0.78f;
        t.title = "TECH TREE";
        t.accent = DC_CYAN;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "RESEARCH %d   SCRAPS %d   LEVEL %d", p.research, p.scraps, p.level);
        t.text(buf, 0, 0.55f, 0.011f, DC_CYAN);
        const auto& tab = unlockTable();
        for (int k = 0; k < kTechPerPage; ++k) {
            const int i = techPage * kTechPerPage + k;
            if (i >= (int)tab.size()) break;
            const Unlock& u = tab[i];
            const float y = 0.34f - k * 0.17f;
            char lab[96];
            if (p.owns(i)) std::snprintf(lab, sizeof lab, "%s  - OWNED", u.name);
            else std::snprintf(lab, sizeof lab, "%s  %d %s  LV%d", u.name, u.cost, u.research ? "RP" : "SC", u.level);
            t.add(B_BUY0 + i, lab, 0, y, 1.05f, 0.07f, p.owns(i) ? DC_GREEN : (p.canBuy(i) ? DC_WHITE : DC_STONE), !p.owns(i) && p.canBuy(i));
        }
        t.add(B_TECH_PREV, "<", -0.9f, -0.7f, 0.18f, 0.07f, DC_WHITE, techPage > 0);
        t.add(B_TECH_NEXT, ">", 0.9f, -0.7f, 0.18f, 0.07f, DC_WHITE, techPage + 1 < techPages());
        std::snprintf(buf, sizeof buf, "PAGE %d/%d", techPage + 1, techPages());
        t.text(buf, 0, -0.7f, 0.009f, DC_STONE);
    }
    // --- daily quests (segment 8, right) ---
    {
        UiPanel& t = ui.panel(P_QUESTS);
        t.center = at(kBoard, 3.2f, 1.75f);
        t.right = kBoard.r(); t.up = vec3(0, 1, 0);
        t.hw = 1.15f; t.hh = 0.78f;
        t.title = "DAILY QUESTS";
        t.accent = DC_YELLOW;
        t.clearContent();
        for (int k = 0; k < 3; ++k) {
            const Quest& q = p.quests[k];
            char buf[128];
            std::snprintf(buf, sizeof buf, "%s", questTitle(q.type));
            t.text(buf, -1.05f, 0.45f - k * 0.34f, 0.010f, q.done() ? DC_GREEN : DC_WHITE, false);
            std::snprintf(buf, sizeof buf, "%d/%d   +%d SCRAPS  +%d XP%s", std::min(q.progress, q.target), q.target, q.rewardScraps, q.rewardXp, q.claimed ? "  CLAIMED" : "");
            t.text(buf, -1.05f, 0.34f - k * 0.34f, 0.008f, q.claimed ? DC_STONE : DC_YELLOW, false);
        }
        bool any = false;
        for (const Quest& q : p.quests) any |= q.done() && !q.claimed;
        t.add(B_CLAIM, any ? "CLAIM REWARDS" : "NOTHING TO CLAIM", 0, -0.62f, 0.7f, 0.08f, any ? DC_GREEN : DC_STONE, any);
    }
    // --- wardrobe (segment 7) ---
    {
        UiPanel& t = ui.panel(P_WARDROBE);
        t.center = at(kWork, 0.1f, 1.7f);
        t.right = kWork.r(); t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.85f;
        t.title = "APE STYLE";
        t.accent = DC_PINK;
        t.clearContent();
        t.text("FUR", 0, 0.58f, 0.010f, DC_PINK);
        for (int i = 0; i < kFurCount; ++i) {
            const bool own = p.furOwned(i);
            t.add(B_FUR0 + i, own ? furName(i) : "LOCKED", -0.66f + (i % 4) * 0.44f, 0.42f - (i / 4) * 0.17f, 0.2f, 0.07f, own ? furColor(i) : DC_STONE, own);
            if (UiButton* b = t.button(B_FUR0 + i)) b->selected = p.fur == i;
        }
        t.text("WRAP", 0, 0.05f, 0.010f, DC_PINK);
        for (int i = 0; i < kWrapCount; ++i) {
            const bool own = p.wrapOwned(i);
            t.add(B_WRAP0 + i, own ? wrapName(i) : "LOCKED", -0.68f + (i % 3) * 0.68f, -0.1f - (i / 3) * 0.17f, 0.3f, 0.07f, own ? (wrapColor(i) < 0 ? DC_WHITE : wrapColor(i)) : DC_STONE, own);
            if (UiButton* b = t.button(B_WRAP0 + i)) b->selected = p.wrap == i;
        }
    }
    // --- loadout (segment 9, left) ---
    {
        UiPanel& t = ui.panel(P_LOADOUT);
        t.center = at(kWork, -2.1f, 1.75f);
        t.right = kWork.r(); t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.7f;
        t.title = "LOADOUT";
        t.accent = DC_YELLOW;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "BACKPACK SLOTS %d", p.packSlots());
        t.text(buf, 0, 0.45f, 0.010f, DC_WHITE);
        t.text("GADGET IN YOUR LEFT HAND", 0, 0.30f, 0.008f, DC_STONE);
        for (int g = 0; g < GD_COUNT; ++g) {
            const bool has = p.hasGadget(g);
            t.add(B_GADGET0 + g, g == GD_NONE ? "NONE" : (has ? gadgetName(g) : "LOCKED"), 0, 0.14f - g * 0.17f, 0.6f, 0.07f, has ? DC_WHITE : DC_STONE, has);
            if (UiButton* b = t.button(B_GADGET0 + g)) b->selected = p.gadget == g;
        }
    }
    // --- settings + stats (segment 9, right) ---
    {
        UiPanel& t = ui.panel(P_SETTINGS);
        t.center = at(kShop, 0.9f, 1.75f);
        t.right = kShop.r(); t.up = vec3(0, 1, 0);
        t.hw = 0.95f; t.hh = 0.7f;
        t.title = "SETTINGS";
        t.accent = DC_STONE;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "MUSIC %d%%", (int)std::lround(p.settings.music * 100));
        t.text(buf, 0, 0.45f, 0.010f);
        t.add(B_MUSIC_DN, "-", -0.5f, 0.28f, 0.2f, 0.07f); t.add(B_MUSIC_UP, "+", 0.5f, 0.28f, 0.2f, 0.07f);
        std::snprintf(buf, sizeof buf, "EFFECTS %d%%", (int)std::lround(p.settings.sfx * 100));
        t.text(buf, 0, 0.06f, 0.010f);
        t.add(B_SFX_DN, "-", -0.5f, -0.11f, 0.2f, 0.07f); t.add(B_SFX_UP, "+", 0.5f, -0.11f, 0.2f, 0.07f);
        t.add(B_COMFORT, p.settings.comfort ? "COMFORT: ON" : "COMFORT: OFF", 0, -0.35f, 0.6f, 0.07f, p.settings.comfort ? DC_GREEN : DC_RED);
        std::snprintf(buf, sizeof buf, "RUNS %d  KILLS %d  DEATHS %d", p.stats[Progress::S_RUNS], p.stats[Progress::S_KILLS], p.stats[Progress::S_DEATHS]);
        t.text(buf, 0, -0.55f, 0.007f, DC_STONE);
    }
    // --- level readout above the centre ---
    {
        UiPanel& t = ui.panel(P_STATS);
        t.center = vec3(0, 3.1f, -3.0f);
        t.right = vec3(1, 0, 0); t.up = vec3(0, 1, 0);
        t.hw = 1.0f; t.hh = 0.35f;
        t.title = "";
        t.accent = DC_ORANGE;
        t.clearContent();
        char buf[96];
        std::snprintf(buf, sizeof buf, "LEVEL %d", p.level);
        t.text(buf, 0, 0.12f, 0.02f, DC_ORANGE);
        std::snprintf(buf, sizeof buf, "XP %d / %d    SCRAPS %d    RESEARCH %d", p.xp, Progress::xpForLevel(p.level), p.scraps, p.research);
        t.text(buf, 0, -0.14f, 0.008f, DC_WHITE);
        t.maxDistance = 9.0f;
    }
    // --- class shop (right of the spawn) ---
    {
        UiPanel& t = ui.panel(P_CLASSES);
        t.center = at(kShop, -2.8f, 1.85f);
        t.right = kShop.r(); t.up = vec3(0, 1, 0);
        t.hw = 1.5f; t.hh = 1.1f;
        t.title = "CLASS SHOP";
        t.accent = DC_ORANGE;
        t.clearContent();
        char buf[128];
        std::snprintf(buf, sizeof buf, "SCRAPS %d   LEVEL %d   ONE CLASS AT A TIME", p.scraps, p.level);
        t.text(buf, 0, 0.8f, 0.0085f, DC_STONE);
        float y = 0.52f;
        for (int c = 1; c < CL_COUNT; ++c) {
            const ClassDef& def = classDef(c);
            t.text(def.name, -1.4f, y, 0.022f, p.cls == c ? DC_GREEN : DC_ORANGE, false);
            t.text(def.tagline, -1.4f, y - 0.17f, 0.0078f, DC_STONE, false);
            for (int k = 0; k < 3; ++k) t.text(std::string("+ ") + def.perks[k], -1.4f, y - 0.36f - k * 0.16f, 0.011f, DC_WHITE, false);
            const bool own = p.ownsClass(c), eq = p.cls == c;
            if (own) std::snprintf(buf, sizeof buf, "%s", eq ? "EQUIPPED - CLICK TO REMOVE" : "EQUIP");
            else if (def.cost == 0) std::snprintf(buf, sizeof buf, "TAKE IT - FREE");
            else std::snprintf(buf, sizeof buf, "BUY  %d SCRAPS  LV%d", def.cost, def.level);
            t.add(B_CLASS0 + c, buf, 0, y - 0.98f, 1.1f, 0.09f, eq ? DC_GREEN : DC_WHITE, own || p.canBuyClass(c));
            if (UiButton* b = t.button(B_CLASS0 + c)) b->selected = eq;
            y -= 1.0f;
        }
        t.text("MORE CLASSES ARE COMING", 0, -1.02f, 0.0085f, DC_STONE);
    }
    // --- the update log (behind the spawn) ---
    {
        UiPanel& t = ui.panel(P_INFO);
        t.center = at(kBoard, -3.2f, 1.9f);
        t.right = kBoard.r(); t.up = vec3(0, 1, 0);
        t.hw = 1.55f; t.hh = 1.05f;
        t.title = "UPDATE LOG";
        t.accent = DC_YELLOW;
        t.clearContent();
        static const struct { const char* s; int c; } lines[] = {
            {"V0.4  THE DUSTLINE", DC_YELLOW},
            {"- NEW DESERT OUTPOST WITH A WALL AROUND IT", DC_WHITE},
            {"- THREE TRAIN TRUCKS ON TRACKS, WOOD FLATBEDS", DC_WHITE},
            {"- THE GREEN ZONE (NOTHING IN IT YET)", DC_GREEN},
            {"- CLASS SHOP WITH THE SURVIVOR CLASS", DC_WHITE},
            {"- UPDATE LOG AND QUEST BOARD", DC_WHITE},
            {"", DC_WHITE},
            {"V0.3  HOLLOW APE", DC_YELLOW},
            {"- SEVEN GATES: MONSTER, HUNT, BASE, SPLASH,", DC_STONE},
            {"  APE GAMES, RIVALRY AND THE BACKROOMS", DC_STONE},
            {"- RESEARCH TREE, DAILY QUESTS, GADGETS", DC_STONE},
        };
        float y = 0.72f;
        for (const auto& l : lines) { if (l.s[0]) t.text(l.s, -1.45f, y, 0.0085f, l.c, false); y -= 0.145f; }
    }
}

float HubMap::R_PANEL() { return kGateRadius; }

void HubMap::draw(DecorBuilder& b, const vec3& eye, float time, uint32_t beaten, int dwellDoor, float dwell) const {
    // the portals
    for (int s = 0; s < D_COUNT; ++s) {
        const vec3 d = dirOf(s), r = rightOf(d), mid = gatePos(s) + d * 0.05f;
        if (glm::length(flat(eye) - flat(mid)) > 70.0f) continue;
        const int col = doorColor(s);
        const float gl = 0.7f + 0.3f * std::sin(time * 2.0f + s);
        const vec3 bk = gatePos(s) + d * kAlcove;
        for (int k = 0; k < 9; ++k) {
            const float y = 0.2f + std::fmod(time * 0.5f + k * 0.37f, 3.2f);
            const float w = (kDoorW * 0.5f) * (0.55f + 0.45f * std::sin(y * 3 + time));
            b.box(bk + vec3(0, y, 0), {w, 0.025f * gl, 0.02f}, yawOf(d), col, true);
        }
        b.box(bk + vec3(0, 1.75f, 0), {kDoorW * 0.45f, 1.7f, 0.01f}, yawOf(d), col, true);
        if (beaten & (1u << s)) b.textCentered("CLEARED", mid + vec3(0, 5.5f, 0) + (-d) * 0.62f, -r, vec3(0, 1, 0), 0.02f, DC_GREEN, true);
        if (s == dwellDoor && dwell > 0) b.box(bk + vec3(0, 0.05f, 0) - d * 1.8f, {0.8f * dwell, 0.02f, 0.05f}, yawOf(d), DC_WHITE, true);
    }
    // smoke from the three stacks
    for (int i = 0; i < 3; ++i) {
        const float tx = (i - 1) * 9.0f;
        for (int k = 0; k < 6; ++k) {
            const float t = std::fmod(time * 0.18f + k / 6.0f + i * 0.31f, 1.0f);
            b.ellipsoid({tx + t * 4.0f + std::sin(time + k) * 0.2f, 4.7f + t * 8.0f, -30.7f + t * 0.5f}, vec3(0.45f + t * 1.4f), t < 0.5f ? DC_STONE : DC_ASH, 0, false, 4, 7);
        }
    }
    // campfire
    for (int k = 0; k < 4; ++k) {
        const float f = 0.5f + 0.5f * std::sin(time * (7.0f + k * 2.3f) + k);
        b.ellipsoid(vec3(7.5f + std::cos(k * 1.6f) * 0.18f, 0.35f + 0.18f * f + k * 0.03f, 6.0f + std::sin(k * 1.6f) * 0.18f), {0.14f, 0.26f + 0.18f * f, 0.14f}, k < 2 ? DC_ORANGE : DC_YELLOW, 0, true, 4, 6);
    }
    // the windmill by the workshop
    {
        const vec3 hub(-36.0f, 11.0f, 15.0f);
        for (int k = 0; k < 4; ++k) {
            const float a = time * 0.7f + k * kPi * 0.5f;
            const glm::mat4 B = glm::translate(glm::mat4(1.0f), hub) * glm::rotate(glm::mat4(1.0f), a, vec3(0, 0, 1)) * glm::translate(glm::mat4(1.0f), vec3(0, 2.6f, 0));
            b.boxM(B, {0.35f, 2.6f, 0.04f}, DC_CREAM);
            b.boxM(B * glm::translate(glm::mat4(1.0f), vec3(0, 0, 0.04f)), {0.06f, 2.6f, 0.04f}, DC_IRON);
        }
        b.ellipsoid(hub, {0.4f, 0.4f, 0.4f}, DC_IRON, 0, false, 5, 8);
    }
    // vultures circling high up
    for (int k = 0; k < 4; ++k) {
        const float a = time * 0.12f + k * 1.7f, r = 38.0f + k * 9.0f, flap = std::sin(time * 3.0f + k) * 0.35f;
        const vec3 p(std::sin(a) * r + 20.0f * (k - 1.5f), 44.0f + k * 4.0f, std::cos(a) * r - 20.0f);
        const float yaw = a + kPi * 0.5f;
        for (int sd = -1; sd <= 1; sd += 2) {
            const glm::mat4 W = glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), sd * (0.25f + flap), vec3(0, 0, 1)) * glm::translate(glm::mat4(1.0f), vec3(sd * 1.0f, 0, 0));
            b.boxM(W, {1.0f, 0.04f, 0.35f}, DC_BLACK);
        }
        b.ellipsoid(p, {0.2f, 0.15f, 0.5f}, DC_BLACK, yaw, false, 3, 6);
    }
}

MirrorSetup HubMap::mirror(const vec3& eye) const {
    MirrorSetup m;
    const Fr& f = kWork;
    m.center = at(f, 3.6f, 2.0f, 0.12f);
    m.normal = f.n;
    m.right = f.r();
    m.up = vec3(0, 1, 0);
    m.halfW = 1.65f;
    m.halfH = 1.45f;
    m.enabled = glm::length(flat(eye) - flat(m.center)) < 14.0f;
    return m;
}
