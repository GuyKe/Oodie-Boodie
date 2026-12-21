#include "ape/truck.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

namespace {
constexpr float kPi = 3.14159265f;
vec3 rightOf(const vec3& n) { return glm::normalize(glm::cross(vec3(0, 1, 0), n)); }
}  // namespace

// ----------------------------------------------------------------------------------------------------------------------------
// One train truck: a steam locomotive up front, a coupled open wagon behind (wood floor, railings, a roof on posts) and a short stair.
// The train stands on its rails along z; the engine points at -z, the wagon's open end faces the spawn.
// ----------------------------------------------------------------------------------------------------------------------------
void buildTrain(Geo& g, float tx, int body, int accent, const char* number, bool staticWheel) {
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
    // the driver's console just behind the engine: a column with gauges and, in the lobby, a fixed wheel (the game draws its own turning one)
    g.solid({tx, 1.6f, -22.7f}, {0.55f, 0.55f, 0.2f}, DC_METAL_DK);
    g.deco({tx, 2.2f, -22.72f}, {0.5f, 0.12f, 0.12f}, DC_BLACK);
    g.deco({tx - 0.25f, 2.22f, -22.585f}, {0.14f, 0.07f, 0.005f}, DC_AMBER, 0, true);
    g.deco({tx + 0.25f, 2.22f, -22.585f}, {0.14f, 0.07f, 0.005f}, DC_GREEN, 0, true);
    if (staticWheel) drawWheel(g.b, {tx, 2.15f, -22.25f}, 0.0f, true);
}

// A steering wheel facing +z (toward the driver) at `c`, turned by `angle` radians: a rim of short bars, spokes and a hub.
void drawWheel(DecorBuilder& b, const vec3& c, float angle, bool lit) {
    const int n = 16;
    for (int i = 0; i < n; ++i) {
        const float a0 = angle + i * 2 * kPi / n, a1 = angle + (i + 1) * 2 * kPi / n, r = 0.3f;
        b.capsule(c + vec3(std::cos(a0) * r, std::sin(a0) * r, 0), c + vec3(std::cos(a1) * r, std::sin(a1) * r, 0), 0.022f, DC_BLACK, 5);
    }
    for (int k = 0; k < 3; ++k) {
        const float a = angle + k * 2 * kPi / 3 + 0.5f;
        b.capsule(c, c + vec3(std::cos(a) * 0.3f, std::sin(a) * 0.3f, 0), 0.014f, DC_IRON, 4);
    }
    b.capsule(c + vec3(0, 0, -0.04f), c + vec3(0, 0, 0.02f), 0.05f, lit ? DC_AMBER : DC_GOLD, 8);
    b.capsule(c + vec3(std::cos(angle + 1.57f) * 0.3f, std::sin(angle + 1.57f) * 0.3f, 0), c + vec3(std::cos(angle + 1.57f) * 0.3f, std::sin(angle + 1.57f) * 0.3f, 0.03f), 0.03f, DC_RED, 6);   // the top marker
    b.capsule(c + vec3(0, 0, -0.05f), c + vec3(0, -0.28f, -0.22f), 0.04f, DC_METAL_DK, 6);   // the column
}
