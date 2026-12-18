#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "enemies.h"

// The monsters, built out of palette-coloured boxes (and a few pyramids and gems) so they match the rest of the world's blocky,
// storybook look. Each one has an idle animation, a wind-up pose when it attacks, and reacts to being hurt, spared or defeated.
namespace {
struct Rig {
    DecorBuilder& b;
    glm::mat4 M;
    const CreatureState& st;
    float flash;  // 0/1: the body flashes white when hurt
    int tint(int c) const { return flash > 0.5f ? (int)DC_WHITE : c; }
    void box(glm::vec3 c, glm::vec3 h, int col, bool glow = false, float rotZ = 0, float rotX = 0, float rotY = 0) {
        glm::mat4 m = M * glm::translate(glm::mat4(1.0f), c);
        if (rotY != 0) m = m * glm::rotate(glm::mat4(1.0f), rotY, glm::vec3(0, 1, 0));
        if (rotX != 0) m = m * glm::rotate(glm::mat4(1.0f), rotX, glm::vec3(1, 0, 0));
        if (rotZ != 0) m = m * glm::rotate(glm::mat4(1.0f), rotZ, glm::vec3(0, 0, 1));
        b.boxM(m, h, glow ? col : tint(col), glow);
    }
    void pyr(glm::vec3 c, glm::vec2 hb, float h, int col, bool glow = false, float rotZ = 0, float rotX = 0) {
        glm::mat4 m = M * glm::translate(glm::mat4(1.0f), c);
        if (rotX != 0) m = m * glm::rotate(glm::mat4(1.0f), rotX, glm::vec3(1, 0, 0));
        if (rotZ != 0) m = m * glm::rotate(glm::mat4(1.0f), rotZ, glm::vec3(0, 0, 1));
        b.pyramid(m, hb, h, glow ? col : tint(col), glow);
    }
    void gem(glm::vec3 c, glm::vec3 scale, int col, bool glow = false) {
        glm::mat4 m = M * glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), scale);
        b.gem(m, 1.0f, glow ? col : tint(col), glow);
    }
    void cyl(glm::vec3 c, float r, float hh, int col, int segs = 10, bool glow = false) {
        glm::mat4 m = M * glm::translate(glm::mat4(1.0f), c);
        b.cylinder(m, r, hh, segs, glow ? col : tint(col), glow);
    }
    // two eyes on the front (+z) of a body: white with a pupil that follows `look`
    void eyes(glm::vec3 c, float sep, float size, float look, bool angry, bool happy) {
        for (int s = -1; s <= 1; s += 2) {
            box(c + glm::vec3(s * sep, 0, 0), {size, size * 1.15f, 0.02f}, DC_WHITE, true);
            box(c + glm::vec3(s * sep + look * size * 0.5f, -size * 0.1f, 0.025f), {size * 0.5f, size * 0.62f, 0.015f}, DC_BLACK);
            if (angry) box(c + glm::vec3(s * sep, size * 1.5f, 0.03f), {size * 1.3f, size * 0.22f, 0.015f}, DC_BLACK, false, -s * 0.5f);
            if (happy) box(c + glm::vec3(s * sep, size * 1.35f, 0.03f), {size * 1.2f, size * 0.18f, 0.015f}, DC_BLACK, false, s * 0.25f);
        }
    }
};

float wave(float t, float f, float ph = 0) { return std::sin(t * f + ph); }
}  // namespace

void buildCreature(DecorBuilder& b, int look, const glm::vec3& pos, float yaw, const CreatureState& st) {
    const float vanish = std::max(st.spared, st.defeated);
    const float sc = std::max(0.02f, 1.0f - (st.defeated * 0.85f + st.spared * 0.5f));
    float lift = st.spared * 0.9f;
    glm::mat4 M = glm::translate(glm::mat4(1.0f), pos + glm::vec3(0, lift, 0)) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0)) *
                  glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, sc, 1.0f) * glm::vec3(1.0f));
    const float hurtWobble = st.hurt * 0.3f * std::sin(st.time * 40.0f);
    M = M * glm::rotate(glm::mat4(1.0f), hurtWobble, glm::vec3(0, 0, 1));
    Rig r{b, M, st, (st.hurt > 0.2f && std::fmod(st.time * 18.0f, 2.0f) < 1.0f) ? 1.0f : 0.0f};
    const float t = st.time;
    const bool angry = st.mood < -0.3f, happy = st.mood > 0.3f;
    const float windup = st.attack;

    switch (look) {
    case LOOK_MOSSLING: {
        const float bob = 0.04f * wave(t, 2.6f), squash = 1.0f - 0.08f * windup;
        r.box({-0.2f, 0.05f, 0.05f}, {0.1f, 0.05f, 0.14f}, DC_BROWN);
        r.box({0.2f, 0.05f, 0.05f}, {0.1f, 0.05f, 0.14f}, DC_BROWN);
        r.box({0, 0.34f + bob, 0}, {0.38f, 0.3f * squash, 0.34f}, DC_MOSS);
        r.box({0, 0.64f + bob, 0}, {0.3f, 0.1f, 0.28f}, DC_GREEN);
        r.box({-0.2f, 0.22f + bob, 0.02f}, {0.2f, 0.14f, 0.36f}, DC_MOSS);                 // fuzzy patches
        r.box({0.22f, 0.5f + bob, -0.02f}, {0.17f, 0.12f, 0.35f}, DC_MINT);
        r.eyes({0, 0.4f + bob, 0.35f}, 0.14f, 0.07f, 0.4f * wave(t, 0.7f), angry, happy);
        r.box({0, 0.26f + bob, 0.355f}, {happy ? 0.09f : 0.05f, 0.015f, 0.01f}, DC_BLACK);
        for (int i = 0; i < 3; ++i) r.pyr({(i - 1) * 0.14f, 0.72f + bob, 0}, {0.05f, 0.05f}, 0.22f + 0.05f * i, DC_MOSS, false, 0.15f * (i - 1) + 0.1f * wave(t, 2.0f, i));
        if (happy) {                                                                         // the tuft blooms
            for (int i = 0; i < 5; ++i) {
                const float a = 6.2831853f * i / 5.0f;
                r.box({0.3f * std::cos(a) * 0.4f, 1.0f + bob + 0.09f * std::sin(a), 0.1f * std::sin(a)}, {0.05f, 0.05f, 0.02f}, DC_PINK, true);
            }
            r.box({0, 1.0f + bob, 0}, {0.035f, 0.035f, 0.035f}, DC_YELLOW, true);
        } else {
            r.gem({0, 0.98f + bob, 0}, {0.07f, 0.1f, 0.07f}, DC_PINK);
        }
        break;
    }
    case LOOK_WICKLING: {
        const float bob = 0.05f * std::fabs(wave(t, 3.1f)), flick = 1.0f + 0.2f * wave(t, 17.0f) + 0.15f * windup;
        r.cyl({0, 0.06f, 0}, 0.3f, 0.06f, DC_BROWN, 12);
        r.cyl({0, 0.45f + bob, 0}, 0.22f, 0.36f, DC_CREAM, 12);
        for (int i = 0; i < 3; ++i) r.box({0.2f * std::cos(i * 2.1f + 0.5f), 0.7f + bob - 0.1f * i, 0.2f * std::sin(i * 2.1f + 0.5f)}, {0.04f, 0.1f + 0.03f * i, 0.04f}, DC_CREAM);
        r.eyes({0, 0.5f + bob, 0.225f}, 0.09f, 0.045f, 0.3f * wave(t, 0.9f), angry, happy);
        r.box({0, 0.38f + bob, 0.225f}, {happy ? 0.06f : 0.035f, 0.012f, 0.01f}, DC_BLACK);
        r.box({-0.28f, 0.45f + bob, 0.02f}, {0.05f, 0.03f, 0.03f}, DC_CREAM, false, 0, 0, 0);
        r.box({0.28f, 0.45f + bob, 0.02f}, {0.05f, 0.03f, 0.03f}, DC_CREAM, false, 0, 0, 0);
        r.box({0, 0.84f + bob, 0}, {0.012f, 0.05f, 0.012f}, DC_BLACK);                        // the wick
        r.pyr({0, 0.86f + bob, 0}, {0.13f * flick, 0.13f * flick}, 0.42f * flick * (angry ? 1.25f : 1.0f), angry ? DC_RED : DC_EMBER, true, 0.12f * wave(t, 9.0f));
        r.pyr({0, 0.87f + bob, 0}, {0.07f * flick, 0.07f * flick}, 0.26f * flick, DC_YELLOW, true);
        break;
    }
    case LOOK_MORTAR: {
        const float breath = 0.025f * wave(t, 1.3f), arm = -0.15f - 1.1f * windup + 0.06f * wave(t, 1.3f);
        const float cracks = 1.0f - st.hpFrac;
        for (int s = -1; s <= 1; s += 2) {
            r.box({s * 0.42f, 0.55f, 0}, {0.28f, 0.55f, 0.3f}, DC_BRICK);
            r.box({s * 0.42f, 0.04f, 0.08f}, {0.34f, 0.04f, 0.4f}, DC_STONE);
        }
        r.box({0, 1.5f + breath, 0}, {0.82f, 0.55f, 0.46f}, DC_BRICK);
        for (int row = 0; row < 4; ++row) r.box({0, 1.1f + row * 0.28f + breath, 0.465f}, {0.82f, 0.014f, 0.01f}, DC_DEEP_PURPLE);   // brick lines
        for (int col = -2; col <= 2; ++col) r.box({col * 0.33f + ((col & 1) ? 0.0f : 0.16f), 1.5f + breath, 0.465f}, {0.012f, 0.55f, 0.01f}, DC_DEEP_PURPLE);
        r.box({0, 1.55f + breath, 0.47f}, {0.22f, 0.22f, 0.01f}, DC_CYAN, true);                // a glowing chest stone
        r.box({0, 1.55f + breath, 0.475f}, {0.12f, 0.12f, 0.01f}, DC_WHITE, true);
        r.box({-1.0f, 2.0f + breath, 0}, {0.3f, 0.2f, 0.34f}, DC_STONE);                       // shoulders
        r.box({1.0f, 2.0f + breath, 0}, {0.3f, 0.2f, 0.34f}, DC_STONE);
        for (int s = -1; s <= 1; s += 2) {
            glm::mat4 save = r.M;
            r.M = r.M * glm::translate(glm::mat4(1.0f), {s * 1.0f, 1.9f + breath, 0.0f}) * glm::rotate(glm::mat4(1.0f), arm * (s < 0 ? 1.0f : 1.0f), glm::vec3(1, 0, 0));
            r.box({0, -0.55f, 0}, {0.2f, 0.55f, 0.22f}, DC_BRICK);
            r.box({0, -1.18f, 0.02f}, {0.3f, 0.26f, 0.3f}, DC_STONE);
            r.M = save;
        }
        r.box({0, 2.35f + breath, 0.0f}, {0.36f, 0.34f, 0.36f}, DC_STONE);                      // head
        r.box({0, 2.72f + breath, 0.0f}, {0.4f, 0.06f, 0.4f}, DC_BRICK);                        // helmet rim
        r.pyr({0, 2.78f + breath, 0}, {0.3f, 0.3f}, 0.28f, DC_BRICK);
        const int eyeCol = angry ? DC_RED : happy ? DC_MINT : DC_CYAN;
        r.box({-0.16f, 2.4f + breath, 0.365f}, {0.1f, angry ? 0.04f : 0.07f, 0.012f}, eyeCol, true, angry ? 0.3f : 0.0f);
        r.box({0.16f, 2.4f + breath, 0.365f}, {0.1f, angry ? 0.04f : 0.07f, 0.012f}, eyeCol, true, angry ? -0.3f : 0.0f);
        for (int i = -2; i <= 2; ++i) r.box({i * 0.1f, 2.2f + breath, 0.365f}, {0.025f, 0.05f, 0.01f}, DC_GOLD, true);  // mouth grille
        for (int i = 0; i < 6; ++i) {                                                           // cracks and loose bricks as it gets hurt
            if (cracks * 6.0f < i + 0.5f) break;
            r.box({-0.7f + i * 0.28f, 1.3f + 0.2f * std::sin(i * 2.0f) + breath, 0.47f}, {0.02f, 0.22f, 0.01f}, DC_BLACK, false, 0.4f * std::sin(i * 3.0f));
        }
        for (int i = 0; i < (int)(cracks * 6.0f); ++i) {
            const float a = t * 1.1f + i * 1.7f;
            r.box({1.5f * std::cos(a), 1.8f + 0.5f * std::sin(a * 1.3f + i), 0.9f * std::sin(a)}, {0.11f, 0.07f, 0.07f}, DC_BRICK, false, a);
        }
        break;
    }
    case LOOK_DRIP: {
        const float sq = 0.12f * wave(t, 4.0f) + 0.1f * windup;
        const float jump = 0.12f * std::fabs(wave(t, 2.0f));
        r.gem({0, 0.5f + jump, 0}, {0.36f - sq * 0.5f, 0.58f + sq, 0.34f - sq * 0.5f}, DC_SKY);
        r.gem({0, 0.5f + jump, 0}, {0.26f - sq * 0.5f, 0.45f + sq, 0.24f - sq * 0.5f}, DC_CYAN, true);
        r.pyr({0, 1.0f + jump + sq * 0.6f, 0}, {0.1f, 0.1f}, 0.28f, DC_SKY);
        r.eyes({0, 0.5f + jump, 0.26f}, 0.12f, 0.06f, 0.4f * wave(t, 0.8f), angry, happy);
        r.box({0, 0.36f + jump, 0.29f}, {happy ? 0.08f : 0.04f, 0.012f, 0.01f}, DC_NAVY);
        for (int i = 0; i < 3; ++i) r.gem({0.5f * std::cos(t * 1.4f + i * 2.1f), 0.1f, 0.5f * std::sin(t * 1.4f + i * 2.1f)}, {0.045f, 0.065f, 0.045f}, DC_SKY, true);
        break;
    }
    case LOOK_LUMOTH: {
        const float hover = 1.0f + 0.12f * wave(t, 2.0f), flap = 0.8f * wave(t, 11.0f + 8.0f * windup);
        r.cyl({0, hover + 0.1f, 0}, 0.16f, 0.3f, DC_CREAM, 8);
        r.cyl({0, hover + 0.5f, 0.05f}, 0.14f, 0.14f, DC_CREAM, 8);
        r.eyes({0, hover + 0.55f, 0.18f}, 0.075f, 0.055f, 0.3f * wave(t, 1.1f), angry, happy);
        for (int s = -1; s <= 1; s += 2) {
            r.box({s * 0.1f, hover + 0.78f, 0.05f}, {0.012f, 0.16f, 0.012f}, DC_BROWN, false, s * -0.35f);   // antennae
            r.gem({s * 0.2f, hover + 0.96f, 0.05f}, {0.03f, 0.03f, 0.03f}, DC_YELLOW, true);
            for (int w = 0; w < 2; ++w) {                                                                     // two wing pairs
                glm::mat4 save = r.M;
                r.M = r.M * glm::translate(glm::mat4(1.0f), {s * 0.14f, hover + 0.28f + w * 0.12f, -0.02f}) * glm::rotate(glm::mat4(1.0f), s * (0.35f + flap) * (w ? 0.8f : 1.0f), glm::vec3(0, 0, 1));
                const float len = w ? 0.42f : 0.58f;
                r.box({s * len, w ? -0.2f : 0.1f, 0}, {len, w ? 0.22f : 0.3f, 0.012f}, w ? DC_LAVENDER : DC_PINK, true);
                r.box({s * len * 1.1f, w ? -0.2f : 0.12f, 0.02f}, {len * 0.4f, 0.1f, 0.008f}, DC_GOLD, true);
                for (int d = 0; d < 3; ++d) r.gem({s * (len * (0.5f + d * 0.4f)), (w ? -0.2f : 0.1f) + 0.08f * (d - 1), 0.03f}, {0.03f, 0.03f, 0.03f}, DC_WHITE, true);
                r.M = save;
            }
        }
        break;
    }
    case LOOK_LANTERNMOTHER: {
        const float sway = 0.12f * wave(t, 0.8f), breath = 0.04f * wave(t, 1.1f);
        const int body = DC_NAVY, rim = DC_DEEP_PURPLE;
        r.cyl({0, 0.35f + breath, 0}, 1.55f, 0.35f, rim, 14);
        r.cyl({0, 0.95f + breath, 0}, 1.4f, 0.3f, body, 14);
        r.cyl({0, 1.55f + breath, 0}, 1.1f, 0.3f, body, 14);
        r.cyl({0, 2.1f + breath, 0}, 0.75f, 0.25f, rim, 12);
        for (int i = 0; i < 9; ++i) {                                                                       // dorsal spikes
            const float a = -1.4f + i * 0.35f;
            r.pyr({1.2f * std::sin(a) * 0.9f, 2.3f + breath - 0.25f * std::fabs(a), -0.5f}, {0.11f, 0.11f}, 0.5f + 0.1f * (i % 3), DC_TEAL, false, -a * 0.35f);
        }
        const float tl = windup;
        r.box({0, 1.1f + breath, 1.35f}, {0.95f, 0.38f, 0.18f}, DC_BLACK);                                  // the big grin
        for (int i = -4; i <= 4; ++i) {
            r.pyr({i * 0.2f, 1.32f + breath, 1.46f}, {0.05f, 0.04f}, -0.16f - 0.04f * tl, DC_BONE, false, 0, 3.14159f);
            r.pyr({i * 0.2f, 0.9f + breath, 1.46f}, {0.05f, 0.04f}, 0.15f, DC_BONE);
        }
        for (int row = 0; row < 2; ++row)                                                                   // dozens of small eyes
            for (int i = -4; i <= 4; ++i)
                r.box({i * 0.27f, 1.75f + row * 0.3f + breath, 1.0f - 0.07f * i * i * 0.1f}, {0.05f, 0.05f, 0.02f}, (i + row + (int)(t * 1.5f)) % 5 == 0 ? DC_WHITE : DC_TEAL, true);
        r.eyes({0, 1.55f + breath, 1.12f}, 0.38f, 0.14f, 0.3f * wave(t, 0.6f), angry, happy);
        // the lure: a stalk curving over her head, ending in a big warm lantern
        const int lamp = angry ? DC_RED : happy ? DC_PINK : DC_GOLD;
        glm::vec3 p(0, 2.2f + breath, 0.2f);
        for (int i = 0; i < 6; ++i) {
            const float u = i / 5.0f;
            glm::vec3 q(0.35f * sway * u, 2.2f + breath + 0.9f * std::sin(u * 1.5f) , 0.2f + 1.5f * u);
            r.box((p + q) * 0.5f, {0.04f, 0.04f, glm::length(q - p) * 0.55f}, DC_RUBY, false, 0, std::atan2(q.y - p.y, q.z - p.z) * -1.0f);
            p = q;
        }
        r.gem(p + glm::vec3(0, -0.1f, 0), {0.3f + 0.04f * wave(t, 6.0f), 0.38f, 0.3f + 0.04f * wave(t, 6.0f)}, lamp, true);
        r.gem(p + glm::vec3(0, -0.1f, 0), {0.5f, 0.6f, 0.5f}, lamp, true);
        r.gem(p + glm::vec3(0, -0.1f, 0), {0.18f, 0.22f, 0.18f}, DC_WHITE, true);
        for (int s = -1; s <= 1; s += 2) {                                                                  // side fins
            r.box({s * 1.75f, 0.9f + breath, 0.2f}, {0.35f, 0.07f, 0.55f}, DC_TEAL, false, s * (0.3f + 0.15f * wave(t, 2.0f)));
            r.box({s * 2.15f, 0.85f + breath, 0.3f}, {0.25f, 0.05f, 0.4f}, DC_DEEP_PURPLE, false, s * (0.5f + 0.15f * wave(t, 2.0f)));
        }
        break;
    }
    case LOOK_HUSHLING: {
        const float bob = 0.07f * wave(t, 1.6f), sway = 0.05f * wave(t, 1.1f);
        for (int i = 0; i < 5; ++i) r.box({sway * i * 0.3f, 0.55f + 0.22f * i + bob, 0}, {0.3f - 0.02f * i, 0.13f, 0.26f - 0.015f * i}, i < 2 ? DC_CREAM : DC_WHITE);   // the sheet
        for (int i = -2; i <= 2; ++i) r.box({i * 0.14f, 0.28f + bob + 0.05f * wave(t, 2.5f, i), 0}, {0.07f, 0.16f, 0.24f}, DC_WHITE);                                   // wavy hem
        r.box({-0.36f, 0.85f + bob, 0.06f}, {0.07f, 0.12f, 0.07f}, DC_WHITE, false, 0.4f + 0.2f * windup);
        r.box({0.36f, 0.85f + bob, 0.06f}, {0.07f, 0.12f, 0.07f}, DC_WHITE, false, -0.4f - 0.2f * windup);
        for (int s = -1; s <= 1; s += 2) r.box({s * 0.12f, 1.28f + bob, 0.24f}, {0.045f, angry ? 0.04f : 0.07f, 0.02f}, DC_BLACK);
        r.box({0, 1.1f + bob, 0.245f}, {happy ? 0.07f : 0.03f, 0.02f, 0.01f}, DC_BLACK);
        if (happy) for (int s = -1; s <= 1; s += 2) r.box({s * 0.2f, 1.18f + bob, 0.245f}, {0.05f, 0.03f, 0.01f}, DC_PINK, true);
        r.box({0.0f, 1.62f + bob, 0}, {0.03f + 0.02f * windup, 0.025f, 0.03f}, DC_LAVENDER, true);   // a little shh-spark
        break;
    }
    case LOOK_THISTLE: {
        const float bob = 0.03f * std::fabs(wave(t, 3.0f)), spike = 1.0f + 0.5f * windup;
        r.cyl({0, 0.22f, 0}, 0.3f, 0.22f, DC_BROWN, 10);
        r.cyl({0, 0.46f, 0}, 0.34f, 0.04f, DC_WOOD, 10);
        r.box({0, 0.7f + bob, 0}, {0.04f, 0.25f, 0.04f}, DC_MOSS);
        r.box({-0.18f, 0.6f + bob, 0}, {0.16f, 0.03f, 0.03f}, DC_GREEN, false, 0.5f);
        r.box({0.18f, 0.68f + bob, 0}, {0.16f, 0.03f, 0.03f}, DC_GREEN, false, -0.5f);
        r.gem({0, 1.15f + bob, 0}, {0.42f, 0.4f, 0.42f}, happy ? DC_PINK : DC_LAVENDER);
        for (int i = 0; i < 12; ++i) {
            const float a = i * 0.5236f;
            r.pyr({0.4f * spike * std::cos(a) * 0.9f, 1.15f + bob + 0.3f * std::sin(a * 2.0f) * 0.3f, 0.4f * spike * std::sin(a) * 0.9f}, {0.05f, 0.05f}, 0.22f * spike, DC_PINK, false, -std::cos(a) * 1.4f, std::sin(a) * 1.4f);
        }
        r.eyes({0, 1.2f + bob, 0.4f}, 0.12f, 0.06f, 0.3f * wave(t, 0.8f), angry, happy);
        r.box({0, 0.38f, 0.31f}, {happy ? 0.08f : 0.05f, 0.015f, 0.01f}, DC_BLACK);
        break;
    }
    case LOOK_ECHOKING: {
        const float bob = 0.1f * wave(t, 1.0f), breath = 0.03f * wave(t, 1.7f);
        r.cyl({0, 0.9f + bob, 0}, 0.95f, 0.9f, DC_NAVY, 14);                                  // the cloak
        r.cyl({0, 1.9f + bob + breath, 0}, 0.7f, 0.2f, DC_DEEP_PURPLE, 14);
        r.cyl({0, 0.25f + bob, 0}, 1.1f, 0.12f, DC_DEEP_PURPLE, 14);
        r.box({0, 2.35f + bob, 0.05f}, {0.42f, 0.42f, 0.38f}, DC_BLACK);                      // hollow face
        r.eyes({0, 2.4f + bob, 0.43f}, 0.17f, 0.09f, 0.3f * wave(t, 0.6f), angry, happy);
        for (int s = -1; s <= 1; s += 2) {                                                     // hands that drift and echo
            const float h = 1.5f + bob + 0.15f * wave(t, 1.3f, s) + 0.4f * windup;
            r.box({s * 1.15f, h, 0.45f}, {0.14f, 0.14f, 0.14f}, DC_BONE);
            r.box({s * 1.15f, h, 0.45f}, {0.2f, 0.2f, 0.2f}, DC_SKY, true, 0, 0, t);
        }
        for (int i = 0; i < 5; ++i) {                                                          // a crown of orbiting shards, each with an echo
            const float a = t * 0.9f + i * 1.2566f;
            for (int k = 0; k < 2; ++k) {
                const float aa = a - 0.35f * k;
                r.pyr({0.6f * std::cos(aa), 3.0f + bob + 0.06f * wave(t, 2.0f, i), 0.6f * std::sin(aa)}, {0.07f, 0.07f}, 0.38f - 0.1f * k, k ? DC_SKY : DC_GOLD, true);
            }
        }
        for (int i = 1; i <= 3; ++i) r.box({0, 2.35f + bob, 0.05f - 0.0f}, {0.42f + 0.18f * i + 0.1f * windup, 0.42f + 0.18f * i, 0.005f}, DC_SKY, true, 0, 0, 0);   // echo rings
        break;
    }
    }
    // ---------- details shared by every monster: a shadow, idle particles, the glow of a wind-up ----------
    {
        const bool bossLook = look == LOOK_MORTAR || look == LOOK_LANTERNMOTHER || look == LOOK_ECHOKING;
        const float sr = bossLook ? 1.25f : 0.5f;
        const float fade = std::max(0.0f, 1.0f - st.defeated);
        b.cylinder(glm::translate(glm::mat4(1.0f), pos + glm::vec3(0, 0.004f, 0)), sr * fade, 0.002f, 16, DC_BLACK);
        b.cylinder(glm::translate(glm::mat4(1.0f), pos + glm::vec3(0, 0.006f, 0)), sr * 0.62f * fade, 0.002f, 16, DC_BLACK);
        static const int idleColor[] = {DC_MINT, DC_ORANGE, DC_RUBY, DC_SKY, DC_YELLOW, DC_AMBER, DC_LAVENDER, DC_PINK, DC_SKY};
        const int pc = idleColor[look % 9];
        const int n = bossLook ? 14 : 7;
        for (int i = 0; i < n; ++i) {   // slow motes that drift up around the body and fade at the top
            const float u = std::fmod(t * (0.12f + 0.02f * (i % 4)) + i * 0.137f, 1.0f);
            const float a = i * 2.399f + t * 0.4f, rad = sr * (0.5f + 0.5f * std::fmod(i * 0.37f, 1.0f));
            const float hgt = (bossLook ? 3.2f : 1.5f) * u;
            const float k = 0.016f * (1.0f - u) + 0.004f;
            b.box(pos + glm::vec3(std::cos(a) * rad, 0.1f + hgt, std::sin(a) * rad), glm::vec3(k), a, pc, true);
        }
        if (windup > 0.25f) {            // a starburst of light flares from the body as it winds up an attack
            const int rays = bossLook ? 12 : 8;
            for (int i = 0; i < rays; ++i) {
                const float a = i * 6.2831853f / rays + t * 1.5f, r0 = (bossLook ? 0.9f : 0.45f) * (0.6f + windup);
                const float hy = (bossLook ? 1.6f : 0.7f);
                b.box(pos + glm::vec3(std::cos(a) * r0, hy + 0.1f * std::sin(a * 3.0f), std::sin(a) * r0), {0.012f, 0.012f, (bossLook ? 0.22f : 0.12f) * windup}, -a + 1.5708f, pc, true);
            }
        }
    }
    // ---------- the three bosses get an aura that grows with each phase ----------
    if (look == LOOK_MORTAR || look == LOOK_LANTERNMOTHER || look == LOOK_ECHOKING) {
        const int phase = st.hpFrac <= 0.25f ? 3 : st.hpFrac <= 0.5f ? 2 : 1;
        const int col = look == LOOK_MORTAR ? DC_ORANGE : look == LOOK_LANTERNMOTHER ? DC_AMBER : DC_SKY;
        const int col2 = look == LOOK_MORTAR ? DC_RUBY : look == LOOK_LANTERNMOTHER ? DC_YELLOW : DC_LAVENDER;
        const float spin = t * (0.5f + 0.35f * phase);
        // a rotating rune circle on the floor
        for (int ring = 0; ring < 2; ++ring) {
            const int cnt = 10 + 4 * ring, rad = 0;
            (void)rad;
            const float R = 1.5f + 0.7f * ring;
            for (int i = 0; i < cnt; ++i) {
                const float a = i * 6.2831853f / cnt + (ring ? -spin : spin);
                b.box(pos + glm::vec3(std::cos(a) * R, 0.012f, std::sin(a) * R), {0.07f, 0.008f, 0.025f}, -a, i % 2 ? col : col2, true);
            }
        }
        // pillars of light that rise at the edge of the aura from phase two
        if (phase >= 2)
            for (int i = 0; i < 4 * (phase - 1); ++i) {
                const float a = i * 6.2831853f / (4 * (phase - 1)) - spin * 0.6f, R = 2.2f;
                const float hh = 1.1f + 0.4f * std::sin(t * 2.0f + i);
                b.box(pos + glm::vec3(std::cos(a) * R, hh, std::sin(a) * R), {0.018f, hh, 0.018f}, a, i % 2 ? col : col2, true);
            }
        // phase three: the whole creature crackles and sheds sparks
        if (phase == 3)
            for (int i = 0; i < 16; ++i) {
                const float u = std::fmod(t * 0.9f + i * 0.0625f, 1.0f), a = i * 2.1f;
                b.box(pos + glm::vec3(std::cos(a) * (0.5f + u), 0.4f + 3.0f * u, std::sin(a) * (0.5f + u)), glm::vec3(0.02f * (1 - u) + 0.005f), a, DC_WHITE, true);
            }
        // a halo: the boss's heartbeat
        const float beat = 0.5f + 0.5f * std::sin(t * (2.5f + phase));
        for (int i = 0; i < 18; ++i) {
            const float a = i * 0.349f + spin * 0.3f;
            b.box(pos + glm::vec3(std::cos(a) * (1.0f + 0.1f * beat), 0.05f, std::sin(a) * (1.0f + 0.1f * beat)), {0.02f, 0.012f + 0.01f * beat, 0.02f}, a, col, true);
        }
    }
    if (st.spared > 0.01f) {                                                                              // mercy: a rising sparkle of tiny stars
        for (int i = 0; i < 10; ++i) {
            const float a = i * 2.4f + t * 2.0f;
            b.box(pos + glm::vec3(0.5f * std::cos(a), 0.3f + 1.6f * st.spared * (0.4f + 0.06f * i), 0.5f * std::sin(a)), glm::vec3(0.035f), a, i % 2 ? DC_YELLOW : DC_WHITE, true);
        }
    }
    (void)vanish;
}
