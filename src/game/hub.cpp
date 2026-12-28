// The H.O.B.S. room: where the player arrives. An inventor's penthouse workshop, high over a city at night: dark gloss,
// gold and blue light, suits on show, a bench with a robot arm. What moves in it is drawn by Game::hubPicture.
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0);

void hub::build(Map& m) {
    m.name = "H.O.B.S. room";
    m.lightFile = "hub.olv";
    m.rng = Rng(909);
    m.fog = {0.006f, 0.009f, 0.018f, 0.006f};
    m.exposure = 1.1f;
    constexpr float W = hub::kSize, H = hub::kHeight, C = W / 2, in = kWall + 0.02f;
    const vec3 blue(0.25f, 0.75f, 1.0f), gold(1.0f, 0.68f, 0.22f), white(0.9f, 0.96f, 1.0f);
    Style s = safeStyle();
    s.floor = Mat(M_PANEL, vec3(0.055f, 0.065f, 0.09f), 0.85f, 2.2f);
    s.wallUp = Mat(M_PANEL, vec3(0.11f, 0.12f, 0.15f), 0.65f, 2.4f);
    s.wallLow = Mat(M_METAL, vec3(0.07f, 0.075f, 0.09f), 0.85f, 2);
    s.trim = Mat(M_METAL, vec3(0.30f, 0.31f, 0.36f), 0.95f, 1);
    s.ceil = Mat(M_PANEL, vec3(0.06f, 0.07f, 0.10f), 0.6f, 2);
    s.lowH = 0.6f;
    s.stripe = gold;
    s.lamp = LAMP_NONE;
    s.ribs = 0;
    s.dirt = 0;
    m.room("H.O.B.S. ROOM", 0, 0, W, W, H, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    const Mat steel = s.trim, black(M_PLAIN, vec3(0.012f, 0.014f, 0.02f), 0.6f);

    // ---- light lines in the floor and round the ceiling
    for (const float y : {0.05f, H - 0.07f}) {
        const vec3 col = y > 1 ? blue : gold;
        b.box({C, y, in}, {C - in, 0.014f, 0.014f}, Glow(col, 3.0f), 0);
        b.box({C, y, W - in}, {C - in, 0.014f, 0.014f}, Glow(col, 3.0f), 0);
        b.box({in, y, C}, {0.014f, 0.014f, C - in}, Glow(col, 3.0f), 0);
        b.box({W - in, y, C}, {0.014f, 0.014f, C - in}, Glow(col, 3.0f), 0);
    }
    for (int i = 0; i < 8; ++i) {   // eight inlaid lines that run in to the platform
        const float a = i * 0.7854f + 0.3927f, len = i % 2 ? 2.6f : 2.2f;
        auto q = b.at({C, 0.004f, C}, a);
        b.box({0, 0, 1.75f + len / 2}, {0.011f, 0.002f, len / 2}, Glow(i % 2 ? blue : gold, 1.5f), 0);
        b.box({0, 0, 1.75f + len}, {0.05f, 0.003f, 0.05f}, Glow(i % 2 ? blue : gold, 2.2f), 0);
    }
    // ---- the platform you arrive on
    b.lathe({C, 0, C}, {{1.72f, 0}, {1.68f, 0.012f}, {1.35f, 0.018f}, {0, 0.018f}}, 64, Mat(M_METAL, vec3(0.10f, 0.11f, 0.14f), 0.95f, 1));
    b.torus({C, 0.016f, C}, Y, 1.70f, 0.012f, 72, 5, Glow(blue, 2.8f));
    b.torus({C, 0.022f, C}, Y, 0.42f, 0.010f, 40, 5, Glow(white, 2.2f));

    // ---- front (-z): the window over the city
    {
        auto q = b.at({C, 0, in}, 0);
        const float hw = C - 0.55f, top = H - 0.45f, bot = 0.62f;
        b.box({0, (top + bot) / 2, 0.004f}, {hw, (top - bot) / 2, 0.004f}, Mat(M_PLAIN, vec3(0.004f, 0.008f, 0.026f), 0, 1, 0.5f), 0);
        for (int i = 0; i < 6; ++i) b.box({0, bot + 0.10f + i * 0.085f, 0.009f + i * 0.0002f}, {hw, 0.045f, 0.001f}, Glow(glm::mix(vec3(0.55f, 0.22f, 0.45f), vec3(0.04f, 0.08f, 0.22f), i / 5.0f), 0.9f - i * 0.1f), 0);   // the last of the dusk
        for (int i = 0; i < 140; ++i) { const float x = g.range(-hw, hw), y = g.range(1.9f, top - 0.05f), r = g.range(0.003f, 0.009f), k = g.range(1.0f, 3.5f); b.box({x, y, 0.012f}, {r, r, 0.001f}, Glow(white, k), 0); }
        b.sphere({hw * 0.62f, top - 0.55f, 0.0f}, {0.24f, 0.24f, 0.035f}, Glow({0.85f, 0.9f, 1.0f}, 1.6f), 12, 24);
        for (int layer = 0; layer < 3; ++layer) {   // three rows of towers, the near ones tallest and darkest
            const float z = 0.016f + layer * 0.022f;
            for (float x = -hw; x < hw - 0.2f;) {
                const float w = std::min(g.range(0.22f, 0.55f), hw - x), h = g.range(0.35f, 0.9f) + layer * 0.14f + (g.chance(0.12f) ? 0.55f : 0.0f), k = 0.030f - layer * 0.009f;
                b.box({x + w / 2, bot + h / 2, z}, {w / 2 - 0.008f, h / 2, 0.008f}, Mat(M_PLAIN, vec3(k, k * 1.3f, k * 2.6f), 0, 1, 0.35f), 0);
                for (float wy = bot + 0.07f; wy < bot + h - 0.05f; wy += 0.075f)
                    for (float wx = x + 0.045f; wx < x + w - 0.035f; wx += 0.06f) {
                        if (!g.chance(0.22f)) continue;
                        const vec3 col = g.chance(0.7f) ? gold : blue;
                        b.box({wx, wy, z + 0.009f}, {0.011f, 0.016f, 0.001f}, Glow(col, 1.2f + layer * 0.5f), 0);
                    }
                if (h > 1.2f) b.box({x + w / 2, bot + h + 0.04f, z}, {0.008f, 0.04f, 0.004f}, Glow({1.0f, 0.15f, 0.1f}, 3), 0);
                x += w + g.range(0.0f, 0.05f);
            }
        }
        for (int i = 0; i <= 4; ++i) b.box({-hw + i * hw / 2, (top + bot) / 2, 0.10f}, {0.035f, (top - bot) / 2, 0.04f}, steel, 0.012f);
        for (const float y : {bot, top}) b.box({0, y, 0.11f}, {hw + 0.05f, 0.05f, 0.06f}, steel, 0.015f);
        b.box({0, bot - 0.06f, 0.16f}, {hw, 0.012f, 0.012f}, Glow(blue, 3), 0);
        b.cbox({0, 0.35f, 0.08f}, {hw, 0.35f, 0.1f});
    }
    // ---- back (+z): the name, between two racks of blinking machines
    {
        auto q = b.at({C, 0, W - in}, 3.14159f);
        b.box({0, 2.55f, 0.02f}, {2.3f, 0.75f, 0.02f}, black, 0.03f);
        for (int i = -1; i <= 1; i += 2) { b.box({0, 2.55f + i * 0.76f, 0.04f}, {2.3f, 0.012f, 0.012f}, Glow(gold, 3), 0); b.box({i * 2.31f, 2.55f, 0.04f}, {0.012f, 0.76f, 0.012f}, Glow(gold, 3), 0); }
        b.text("H.O.B.S.", {0, 2.78f, 0.05f}, X, Y, 0.56f, blue, 2.2f);
        b.text("HELPFUL OODIE BOODIE SERVICES", {0, 2.20f, 0.05f}, X, Y, 0.15f, white, 1.1f);
        b.text("TAP YOUR WATCH", {0, 1.35f, 0.02f}, X, Y, 0.15f, gold, 1.6f);
        for (const float x : {-4.0f, -3.25f, 3.25f, 4.0f}) {
            b.solid({x, 1.2f, 0.25f}, {0.33f, 1.2f, 0.25f}, black, 0.03f);
            for (int r = 0; r < 14; ++r) {
                b.box({x, 0.25f + r * 0.15f, 0.505f}, {0.27f, 0.05f, 0.004f}, Mat(M_METAL, vec3(0.12f, 0.13f, 0.16f), 0.8f), 0.003f);
                for (int i = 0; i < 4; ++i) if (g.chance(0.6f)) { const vec3 col = g.chance(0.75f) ? blue : gold; b.box({x - 0.2f + i * 0.06f, 0.25f + r * 0.15f, 0.512f}, {0.012f, 0.012f, 0.002f}, Glow(col, 3), 0); }
            }
        }
    }
    // ---- left (-x): three display bays; the apes in them are drawn live
    for (int i = 0; i < 3; ++i) {
        const float z = C - 2.6f + i * 2.6f;
        auto q = b.at({in, 0, z}, 1.5707963f);
        b.box({0, 1.45f, 0.02f}, {0.88f, 1.45f, 0.02f}, black, 0.02f);
        b.box({0, 1.45f, 0.045f}, {0.62f, 1.3f, 0.004f}, Mat(M_PLAIN, vec3(0.03f, 0.09f, 0.14f), 0, 1, 0.5f), 0);
        for (int k = -1; k <= 1; k += 2) { b.box({k * 0.9f, 1.45f, 0.3f}, {0.05f, 1.45f, 0.3f}, steel, 0.02f); b.box({k * 0.843f, 1.45f, 0.55f}, {0.006f, 1.35f, 0.02f}, Glow(blue, 3.5f), 0); }
        b.box({0, 2.95f, 0.3f}, {0.95f, 0.07f, 0.3f}, steel, 0.02f);
        b.box({0, 2.875f, 0.35f}, {0.7f, 0.006f, 0.16f}, Glow(white, 3.0f), 0);
        b.lathe({0, 0, 0.45f}, {{0.62f, 0}, {0.60f, 0.16f}, {0.52f, 0.2f}, {0, 0.2f}}, 32, steel);
        b.torus({0, 0.19f, 0.45f}, Y, 0.54f, 0.012f, 36, 5, Glow(gold, 3));
        b.cbox({0, 1.45f, 0.3f}, {0.95f, 1.45f, 0.35f});
        static const char* names[3] = {"MK I", "MK II", "MK III"};
        b.text(names[i], {0, 2.62f, 0.06f}, X, Y, 0.11f, gold, 1.6f);
    }
    // ---- right (+x): the workbench, with tools on the wall over it
    {
        auto q = b.at({W - in, 0, C}, -1.5707963f);
        b.solid({0, 0.62f, 0.5f}, {2.2f, 0.05f, 0.45f}, Mat(M_METAL, vec3(0.16f, 0.17f, 0.2f), 0.95f), 0.02f);
        b.box({0, 0.58f, 0.952f}, {2.2f, 0.008f, 0.004f}, Glow(blue, 3), 0);
        for (const float x : {-2.0f, -0.7f, 0.7f, 2.0f}) b.solid({x, 0.29f, 0.5f}, {0.05f, 0.29f, 0.4f}, black, 0.012f);
        b.box({0, 1.75f, 0.02f}, {2.3f, 0.75f, 0.02f}, black, 0.02f);
        for (int i = 0; i < 16; ++i) {   // tools, outlined in light
            const float x = -2.0f + (i % 8) * 0.57f, y = 1.45f + (i / 8) * 0.55f, l = g.range(0.12f, 0.2f);
            b.cyl({x, y - l, 0.07f}, {x, y + l * 0.5f, 0.07f}, 0.018f, 0.018f, 8, steel);
            if (i % 3 == 0) b.box({x, y + l * 0.6f, 0.07f}, {0.07f, 0.035f, 0.025f}, steel, 0.008f);
            else if (i % 3 == 1) b.torus({x, y + l * 0.65f, 0.07f}, {0, 0, 1}, 0.045f, 0.012f, 18, 5, steel, 5.0f);
            else b.cyl({x, y + l * 0.5f, 0.07f}, {x, y + l * 0.85f, 0.07f}, 0.008f, 0.002f, 6, steel);
            b.box({x, y - l - 0.05f, 0.045f}, {0.09f, 0.004f, 0.002f}, Glow(blue, 2), 0);
        }
        // odds and ends of something being built
        for (int i = 0; i < 9; ++i) {
            const float x = -1.9f + i * 0.34f + g.range(-0.06f, 0.06f), z = g.range(0.25f, 0.7f);
            if (x > 0.5f && x < 1.3f) continue;   // the arm stands here
            if (i % 3 == 0) b.torus({x, 0.69f, z}, Y, 0.09f, 0.022f, 24, 6, Mat(M_GOLD, vec3(0.9f), 0.9f, 0.6f));
            else if (i % 3 == 1) { b.box({x, 0.71f, z}, {0.09f, 0.04f, 0.07f}, steel, 0.015f); b.box({x, 0.753f, z}, {0.05f, 0.003f, 0.03f}, Glow(blue, 2.5f), 0); }
            else b.cyl({x - 0.1f, 0.695f, z}, {x + 0.1f, 0.695f, z + 0.03f}, 0.025f, 0.018f, 10, Mat(M_GOLD, vec3(0.7f, 0.2f, 0.15f), 0.9f, 0.6f));
        }
        b.lathe({0.9f, 0.67f, 0.42f}, {{0.16f, 0}, {0.14f, 0.07f}, {0.07f, 0.1f}, {0, 0.1f}}, 24, black);
    }
    // ---- corners: pillars, and in front two holo-projectors
    for (const float x : {in + 0.2f, W - in - 0.2f})
        for (const float z : {in + 0.2f, W - in - 0.2f}) {
            b.solid({x, H / 2, z}, {0.2f, H / 2, 0.2f}, steel, 0.07f);
            b.box({x + (x < C ? 0.205f : -0.205f), H / 2, z}, {0.008f, H / 2 - 0.25f, 0.03f}, Glow(blue, 4), 0);
            b.box({x, H / 2, z + (z < C ? 0.205f : -0.205f)}, {0.03f, H / 2 - 0.25f, 0.008f}, Glow(blue, 4), 0);
        }
    for (const float x : {1.6f, W - 1.6f}) {
        b.lathe({x, 0, 1.6f}, {{0.55f, 0}, {0.45f, 0.12f}, {0.30f, 0.18f}, {0.34f, 0.3f}, {0, 0.3f}}, 32, steel);
        b.torus({x, 0.31f, 1.6f}, Y, 0.28f, 0.018f, 32, 5, Glow(blue, 4));
        b.cbox({x, 0.2f, 1.6f}, {0.42f, 0.2f, 0.42f});
    }
    // ---- the ceiling: a dish of light over the platform
    b.lathe({C, H - 0.16f, C}, {{0, 0}, {2.3f, 0}, {2.45f, 0.14f}}, 48, black);
    b.torus({C, H - 0.17f, C}, Y, 0.45f, 0.035f, 40, 6, Glow(white, 3.5f));

    m.mark("spawn", {C, 0, C}, 0);
    for (const float x : {C - 2.8f, C + 2.8f}) for (const float z : {C - 2.8f, C + 2.8f}) m.lampAt({x, H - 0.4f, z}, white, 0.85f, 9);
    m.lampAt({C, H - 0.45f, C}, {0.6f, 0.8f, 1.0f}, 1.3f, 8);
    m.lampAt({C, 1.4f, 0.9f}, {0.5f, 0.55f, 1.0f}, 0.9f, 6);   // the city coming in
    for (int i = 0; i < 3; ++i) m.spotAt({1.1f, 2.7f, C - 2.6f + i * 2.6f}, glm::normalize(vec3(-0.5f, -1, 0)), 0.55f, {0.75f, 0.9f, 1.0f}, 3.2f, 5);
    m.spotAt({W - 1.4f, 2.6f, C}, glm::normalize(vec3(0.3f, -1, 0)), 0.4f, {1.0f, 0.8f, 0.55f}, 3.0f, 5);
    m.finish();
}
