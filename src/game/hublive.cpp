// Everything that moves in the H.O.B.S. room: the turning rings, the holograms, the arm at the bench, the apes on show.
#include <cmath>
#include <cstdio>

#include "game/game.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const vec3 blue(0.25f, 0.75f, 1.0f), gold(1.0f, 0.68f, 0.22f), white(0.9f, 0.96f, 1.0f);

// an ape standing on a spot, upright
static CharDraw shown(const vec3& at, float yaw, float S, int skin, float t, RigPose& p) {
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), l(std::cos(yaw), 0, -std::sin(yaw));
    const Rig& rig = Rig::get(MODEL_PLAYER);
    RigInput r;
    r.scale = S;
    r.yaw = yaw;
    r.lean = 0.08f;
    r.eye = at + f * (0.2f * S) + Y * (rig.eyeHeight() * S + 0.008f * std::sin(t * 1.5f));
    r.headRot = lookRot(f + l * (0.15f * std::sin(t * 0.4f)));
    for (int h = 0; h < 2; ++h) { r.hand[h] = at + l * ((h ? -0.34f : 0.34f) * S) + f * (0.25f * S) + Y * (0.11f * S); r.handBasis[h] = basisFT(f, l * (h ? 1.0f : -1.0f), h); }
    rig.pose(r, p);
    CharDraw c;
    rig.skin(p, c, PART_ALL);
    c.skin = skin;
    c.glow = 1;
    c.room = -1;
    c.inMirror = false;
    return c;
}

void Game::hubPicture(SceneFrame& s, Builder& b) {
    if (zone_ != Z_HUB) return;
    constexpr float W = hub::kSize, H = hub::kHeight, C = W / 2;
    const float t = time_;
    const vec3 mid(C, 0, C);

    // ---- broken rings turning under your feet and over your head
    auto arcs = [&](float y, float R, float r, int n, float share, float speed, const vec3& col, float glow) {
        for (int i = 0; i < n; ++i) {
            auto q = b.at(mid + Y * y, t * speed + i * 6.2831853f / n);
            b.torus({0, 0, 0}, Y, R, r, 14, 4, Glow(col, glow), 6.2831853f * share / n);
        }
    };
    arcs(0.024f, 1.52f, 0.012f, 3, 0.7f, 0.35f, blue, 2.4f);
    arcs(0.024f, 1.20f, 0.006f, 8, 0.5f, -0.5f, gold, 2.0f);
    arcs(0.026f, 0.80f, 0.016f, 10, 0.55f, 0.2f, blue, 1.6f + 0.8f * std::sin(t * 2));
    arcs(H - 0.24f, 2.05f, 0.035f, 4, 0.75f, 0.14f, blue, 3.0f);
    arcs(H - 0.34f, 1.55f, 0.018f, 6, 0.55f, -0.24f, gold, 2.6f);
    arcs(H - 0.44f, 1.05f, 0.030f, 3, 0.6f, 0.4f, white, 2.4f);
    for (int i = 0; i < 26; ++i) {   // motes rising from the platform's edge
        const float k = std::fmod(t * 0.09f + i * 0.618f, 1.0f), a = i * 2.39996f + t * 0.05f;
        b.decal(mid + vec3(std::sin(a) * 1.68f, 0.05f + k * 1.3f, std::cos(a) * 1.68f), flatDir(mid + vec3(std::sin(a), 0, std::cos(a)), in_.head), Y, 0.03f, 0.03f, D_SOFT, blue, (1 - k) * 0.9f, 3, 1.5f);
    }
    // ---- a globe of light, front right
    {
        const vec3 c(W - 1.6f, 1.05f, 1.6f);
        const float R = 0.46f, turn = t * 0.3f;
        for (int i = 0; i < 5; ++i) { const float a = turn + i * 0.6283f; b.torus(c, {std::cos(a), 0, std::sin(a)}, R, 0.0028f, 36, 3, Glow(blue, 1.6f)); }
        for (int i = -2; i <= 2; ++i) b.torus(c + Y * (R * std::sin(i * 0.5f)), Y, R * std::cos(i * 0.5f), 0.0028f, 36, 3, Glow(blue, 1.6f));
        for (int i = 0; i < 3; ++i) {
            const glm::vec3 axis = glm::normalize(vec3(std::sin(i * 2.1f) * 0.6f, 1, std::cos(i * 2.1f) * 0.6f));
            b.torus(c, axis, R * (1.25f + i * 0.14f), 0.0022f, 40, 3, Glow(gold, 1.4f));
            const vec3 u = glm::normalize(glm::cross(axis, X)), v = glm::cross(axis, u);
            const float a = t * (0.9f - i * 0.2f) + i * 2;
            b.sphere(c + (u * std::cos(a) + v * std::sin(a)) * (R * (1.25f + i * 0.14f)), vec3(0.022f), Glow(white, 3), 4, 6);
        }
        b.decal(vec3(c.x, 0.65f, c.z), flatDir(c, in_.head), Y, 0.55f, 0.75f, D_CONE, blue, 0.10f, 3);
    }
    // ---- a hologram of yourself, front left
    {
        RigPose p;
        CharDraw c = shown({1.6f, 0.62f + 0.03f * std::sin(t * 1.3f), 1.6f}, t * 0.7f, 0.55f, save_.fur, t, p);
        c.tint = vec3(0.25f, 0.8f, 1.6f);
        c.glow = 2.2f;
        c.fuzz = 1.0f;
        s.chars.push_back(c);
        if (save_.hat) { auto q = b.with(Rig::get(MODEL_PLAYER).hatFrame(p)); drawHat(b, save_.hat, t); }
        for (int i = 0; i < 3; ++i) { const float k = std::fmod(t * 0.35f + i / 3.0f, 1.0f); b.torus({1.6f, 0.45f + k * 1.0f, 1.6f}, Y, 0.40f, 0.0025f, 36, 3, Glow(blue, 2.0f * (1 - k))); }
        b.decal(vec3(1.6f, 0.65f, 1.6f), flatDir(vec3(1.6f, 0, 1.6f), in_.head), Y, 0.6f, 0.75f, D_CONE, blue, 0.10f, 3);
    }
    // ---- the suits in their bays
    for (int i = 0; i < 3; ++i) {
        const float z = C - 2.6f + i * 2.6f;
        static const int hats[3] = {1, 7, 9};
        RigPose p;
        CharDraw c = shown({kWall + 0.47f, 0.2f, z}, 1.5707963f, 1.05f, i, t + i * 1.9f, p);
        s.chars.push_back(c);
        { auto q = b.with(Rig::get(MODEL_PLAYER).hatFrame(p)); drawHat(b, hats[i], t); }
        const float scan = 0.35f + 1.9f * (0.5f + 0.5f * std::sin(t * 0.8f + i * 2.1f));
        b.box({kWall + 0.74f, scan, z}, {0.003f, 0.004f, 0.62f}, Glow(blue, 2.5f), 0);
    }
    // ---- the arm at the bench, busy with something
    {
        const vec3 base(W - kWall - 0.44f, 0.77f, C + 0.9f);
        const float swing = std::sin(t * 0.55f), reach = std::sin(t * 0.9f + 1);
        const vec3 shoulder = base + Y * 0.1f, elbow = shoulder + vec3(-0.10f + 0.08f * reach, 0.48f, 0.20f * swing), wrist = elbow + vec3(-0.30f - 0.06f * reach, -0.08f + 0.07f * reach, -0.34f + 0.12f * swing), tip = wrist + vec3(-0.02f, -0.14f, 0);
        const Mat red(M_METAL, vec3(0.55f, 0.07f, 0.05f), 0.95f, 1), joint(M_GOLD, vec3(0.95f), 0.9f, 0.6f);
        b.cyl(base, shoulder, 0.07f, 0.055f, 16, red);
        b.cyl(shoulder, elbow, 0.045f, 0.035f, 14, red);
        b.cyl(elbow, wrist, 0.035f, 0.025f, 14, red);
        b.cyl(wrist, tip, 0.022f, 0.008f, 12, joint);
        for (const vec3& j : {shoulder, elbow, wrist}) b.sphere(j, vec3(0.055f), joint, 8, 12);
        const float spark = std::sin(t * 23) * std::sin(t * 3.7f);
        if (spark > 0.45f) for (int i = 0; i < 9; ++i) { const float a = i * 2.4f + t * 31, k = std::fmod(t * 4 + i * 0.37f, 1.0f); b.sphere(tip + vec3(std::cos(a) * 0.12f * k, 0.02f - 0.1f * k * k, std::sin(a) * 0.12f * k), vec3(0.005f), Glow({1.0f, 0.75f, 0.3f}, 6), 3, 4); }
        b.decal(tip, flatDir(tip, in_.head), Y, 0.16f, 0.16f, D_SOFT, {1.0f, 0.7f, 0.3f}, spark > 0.45f ? 0.9f : 0.15f, 3);
    }
    // ---- panes of figures hanging in the air
    auto pane = [&](const vec3& c, float yaw, const char* title, int kind) {
        const vec3 n(std::sin(yaw), 0, std::cos(yaw)), r(std::cos(yaw), 0, -std::sin(yaw));
        const vec3 o = c + Y * (0.02f * std::sin(t * 0.9f + c.x));
        b.decal(o, n, Y, 1.05f, 0.66f, D_PANE, vec3(0.05f, 0.22f, 0.36f), 0.55f, 2);
        for (int e = -1; e <= 1; e += 2) b.box(o + Y * (e * 0.33f), {std::fabs(r.x) * 0.525f + 0.004f, 0.003f, std::fabs(r.z) * 0.525f + 0.004f}, Glow(blue, 2), 0);
        b.text(title, o + n * 0.01f - r * 0.47f + Y * 0.25f, r, Y, 0.045f, white, 1.2f, 1);
        if (kind == 0) for (int i = 0; i < 12; ++i) {
            const float h = 0.05f + 0.30f * (0.5f + 0.5f * std::sin(t * 1.7f + i * 0.9f) * std::cos(t * 0.6f + i));
            b.decal(o + n * 0.012f + r * (-0.43f + i * 0.078f) + Y * (-0.27f + h / 2), n, Y, 0.045f, h, D_PANE, i % 4 == 3 ? gold : blue, 0.95f, 2, 0.8f);
        } else {
            static const char* lines[4] = {"WATCH LINK ............ OK", "APE VITALS ........ STRONG", "SECTOR 9 POWER ... OFFLINE", "SOMETHING IS IN THERE"};
            for (int i = 0; i < 4; ++i) b.text(lines[i], o + n * 0.01f - r * 0.47f + Y * (0.11f - i * 0.11f), r, Y, 0.036f, i < 2 ? blue : i == 2 ? gold : vec3(1.0f, 0.3f, 0.25f), i == 3 && std::sin(t * 4) < 0 ? 0.3f : 1.4f, 1);
        }
    };
    if (!hobs_.open) {   // lettering is drawn over whatever came before it, so it steps aside for the screen
        pane({2.9f, 1.95f, 0.75f}, 0.35f, "SYSTEMS", 1);
        pane({W - 2.9f, 1.95f, 0.75f}, -0.35f, "POWER DRAW", 0);
        // ---- the greeting, across the window
        b.text("WELCOME BACK, " + save_.name, {C, 2.72f + 0.02f * std::sin(t), 0.55f}, X, Y, 0.19f, white, 1.5f);
        char clock[32];
        std::snprintf(clock, sizeof clock, "H.O.B.S. ONLINE  %02d:%02d", (int)(t / 60) % 100, (int)t % 60);
        b.text(clock, {C, 2.46f, 0.55f}, X, Y, 0.075f, gold, 1.5f);
    }
    // a light that breathes with the platform
    DynLight& l = s.lights[1];
    l.pos = mid + Y * 0.12f + vec3(0, 0, -1.3f);
    l.dir = -Y;
    l.cosHalf = -1;
    l.radius = 4.5f;
    l.color = blue;
    l.intensity = 0.35f + 0.15f * std::sin(t * 2);
}
