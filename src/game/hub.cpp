// The H.O.B.S. room: where the player arrives, before any game. Small, clean and from a later century.
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0);

void hub::build(Map& m) {
    m.name = "H.O.B.S. room";
    m.lightFile = "hub.olv";
    m.rng = Rng(909);
    m.fog = {0.006f, 0.010f, 0.018f, 0.008f};
    m.exposure = 1.0f;
    constexpr float W = hub::kSize, H = 3.6f;
    const vec3 cyan(0.25f, 0.85f, 1.0f), violet(0.6f, 0.4f, 1.0f), white(0.85f, 0.95f, 1.0f);
    Style s = safeStyle();
    s.floor = Mat(M_PANEL, vec3(0.11f, 0.13f, 0.19f), 0.5f, 1.5f);
    s.wallUp = Mat(M_PANEL, vec3(0.24f, 0.28f, 0.38f), 0.35f, 2);
    s.wallLow = Mat(M_METAL, vec3(0.16f, 0.18f, 0.24f), 0.7f, 2);
    s.trim = Mat(M_METAL, vec3(0.45f, 0.5f, 0.6f), 0.9f, 1);
    s.ceil = Mat(M_PANEL, vec3(0.18f, 0.2f, 0.27f), 0.4f, 2);
    s.lowH = 0.7f;
    s.stripe = cyan;
    s.lamp = LAMP_NONE;
    s.ribs = 0;
    s.dirt = 0;
    m.room("H.O.B.S. ROOM", 0, 0, W, W, H, s, true);
    m.shell();
    Builder& b = m.b;
    const float C = W / 2, in = kWall + 0.02f;
    // light strips round the floor and the ceiling, and up the corners
    for (const float y : {0.05f, 0.72f, H - 0.07f}) {
        const vec3 col = y > 1 ? violet : cyan;
        b.box({C, y, in}, {C - in, 0.012f, 0.012f}, Glow(col, 3.0f), 0);
        b.box({C, y, W - in}, {C - in, 0.012f, 0.012f}, Glow(col, 3.0f), 0);
        b.box({in, y, C}, {0.012f, 0.012f, C - in}, Glow(col, 3.0f), 0);
        b.box({W - in, y, C}, {0.012f, 0.012f, C - in}, Glow(col, 3.0f), 0);
    }
    for (const float x : {in + 0.14f, W - in - 0.14f})
        for (const float z : {in + 0.14f, W - in - 0.14f}) {
            b.solid({x, H / 2, z}, {0.14f, H / 2, 0.14f}, s.trim, 0.04f);
            b.box({x + (x < C ? 0.145f : -0.145f), H / 2, z}, {0.008f, H / 2 - 0.3f, 0.025f}, Glow(cyan, 4), 0);
            b.box({x, H / 2, z + (z < C ? 0.145f : -0.145f)}, {0.025f, H / 2 - 0.3f, 0.008f}, Glow(cyan, 4), 0);
        }
    // the ring overhead and its twin in the floor
    b.torus({C, H - 0.12f, C}, Y, 1.9f, 0.05f, 56, 8, Glow(white, 3.5f));
    b.torus({C, H - 0.10f, C}, Y, 2.3f, 0.015f, 56, 5, Glow(violet, 3.0f));
    b.torus({C, 0.006f, C}, Y, 1.5f, 0.014f, 56, 5, Glow(cyan, 2.4f));
    b.torus({C, 0.006f, C}, Y, 0.55f, 0.008f, 36, 4, Glow(cyan, 1.6f));
    for (int i = 0; i < 12; ++i) {
        const float a = i * 0.5236f;
        auto q = b.at({C + std::sin(a) * 2.05f, 0.005f, C + std::cos(a) * 2.05f}, a);
        b.box({0, 0, 0}, {0.035f, 0.004f, 0.22f}, Glow(i % 3 ? cyan : violet, 1.6f), 0);
    }
    // a window on each side: somewhere far above the world
    Rng& g = m.rng;
    for (int side = 0; side < 2; ++side) {
        auto q = b.at({side ? W - in : in, 1.75f, C}, side ? -1.5707963f : 1.5707963f);
        b.box({0, 0, 0.01f}, {2.2f, 0.85f, 0.01f}, Mat(M_PLAIN, vec3(0.008f, 0.012f, 0.035f)), 0.004f);
        for (int i = 0; i < 90; ++i) {
            const float x = g.range(-2.1f, 2.1f), y = g.range(-0.78f, 0.78f), r = g.range(0.004f, 0.012f);
            const vec3 col = g.chance(0.2f) ? violet : white;
            b.box({x, y, 0.024f}, {r, r, 0.002f}, Glow(col, g.range(1.5f, 4)), 0);
        }
        b.sphere({side ? -0.9f : 1.0f, side ? 0.2f : -0.15f, 0.0f}, {0.42f, 0.42f, 0.05f}, Mat(M_ROCK, side ? vec3(0.55f, 0.3f, 0.75f) : vec3(0.2f, 0.5f, 0.75f), 0, 0.6f, 0.35f), 12, 24);
        for (int i = -1; i <= 1; i += 2) { b.box({0, i * 0.89f, 0.06f}, {2.3f, 0.05f, 0.06f}, s.trim, 0.015f); b.box({i * 2.25f, 0, 0.06f}, {0.05f, 0.89f, 0.06f}, s.trim, 0.015f); }
        b.box({0, 0, 0.05f}, {0.025f, 0.86f, 0.03f}, s.trim, 0.008f);
    }
    // the name of the service, at both ends
    for (int end = 0; end < 2; ++end) {
        auto q = b.at({C, 0, end ? W - in : in}, end ? 3.14159f : 0.0f);
        b.box({0, 2.45f, 0.02f}, {2.0f, 0.55f, 0.02f}, Mat(M_PLAIN, vec3(0.015f, 0.025f, 0.05f), 0.4f), 0.02f);
        for (int i = -1; i <= 1; i += 2) b.box({0, 2.45f + i * 0.56f, 0.04f}, {2.0f, 0.012f, 0.012f}, Glow(cyan, 3), 0);
        b.text("H.O.B.S.", {0, 2.6f, 0.05f}, X, Y, 0.42f, cyan, 2.0f);
        b.text("HELPFUL OODIE BOODIE SERVICES", {0, 2.1f, 0.05f}, X, Y, 0.13f, white, 1.0f);
        b.text("TAP YOUR WATCH", {0, 1.35f, 0.01f}, X, Y, 0.16f, white, 1.4f);
    }
    // sleeping pods in the far corners, and two consoles
    for (const float x : {1.25f, W - 1.25f}) {
        const float z = 1.25f;
        b.cyl({x, 0, z}, {x, 0.14f, z}, 0.55f, 0.5f, 24, s.trim);
        b.cyl({x, 1.85f, z}, {x, 2.05f, z}, 0.5f, 0.55f, 24, s.trim);
        b.torus({x, 0.16f, z}, Y, 0.46f, 0.02f, 30, 5, Glow(cyan, 4));
        b.torus({x, 1.83f, z}, Y, 0.46f, 0.02f, 30, 5, Glow(cyan, 4));
        for (int i = 0; i < 6; ++i) { const float a = i * 1.0472f; b.cyl({x + std::sin(a) * 0.46f, 0.14f, z + std::cos(a) * 0.46f}, {x + std::sin(a) * 0.46f, 1.85f, z + std::cos(a) * 0.46f}, 0.018f, 0.018f, 6, s.trim, false); }
        b.cbox({x, 1.0f, z}, {0.5f, 1.0f, 0.5f});
        const float z2 = W - 1.0f;
        auto q = b.at({x, 0, z2}, x < C ? 2.4f : -2.4f);
        b.solid({0, 0.3f, 0}, {0.5f, 0.3f, 0.2f}, s.wallLow, 0.05f);
        { auto h = b.at({0, 0.63f, 0.04f}, 0, -0.5f); b.box({0, 0, 0}, {0.46f, 0.02f, 0.17f}, Mat(M_PLAIN, vec3(0.01f, 0.03f, 0.06f), 0.2f), 0.008f); for (int i = 0; i < 5; ++i) for (int k = 0; k < 2; ++k) b.box({-0.3f + i * 0.15f, 0.025f, -0.05f + k * 0.1f}, {0.045f, 0.004f, 0.025f}, Glow((i + k) % 3 ? cyan : violet, 2.0f), 0); }
    }
    m.mark("spawn", {C, 0, C}, 0);
    for (const float x : {C - 2.2f, C + 2.2f}) for (const float z : {C - 2.2f, C + 2.2f}) m.lampAt({x, H - 0.3f, z}, white, 1.1f, 8);
    m.lampAt({C, H - 0.35f, C}, {0.6f, 0.8f, 1.0f}, 0.9f, 7);
    m.lampAt({0.7f, 1.6f, C}, violet, 1.0f, 5);
    m.lampAt({W - 0.7f, 1.6f, C}, cyan, 1.0f, 5);
    m.finish();
}
