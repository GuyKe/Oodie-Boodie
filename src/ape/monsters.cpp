#include "ape/monsters.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

namespace {
glm::mat4 place(const vec3& p, float yaw) { return glm::translate(glm::mat4(1.0f), p) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0)); }
glm::mat4 at(const vec3& p) { return glm::translate(glm::mat4(1.0f), p); }
glm::mat4 sc(const vec3& s) { return glm::scale(glm::mat4(1.0f), s); }
void teeth(DecorBuilder& b, const vec3& from, const vec3& to, int n, float size, int color, bool down, float depth) {
    for (int i = 0; i < n; ++i) {
        const vec3 p = glm::mix(from, to, (i + 0.5f) / n);
        b.pyramid(at(p) * glm::rotate(glm::mat4(1.0f), down ? 3.14159f : 0.0f, vec3(0, 0, 1)), {size * 0.4f, depth}, size, color);
    }
}
}  // namespace

const char* monsterName(int k) {
    static const char* const n[M_COUNT] = {"THE HOLLOW", "THE STILLBORN", "THE CRAWLER", "THE RIPPER", "THE MAKO", "THE WARDEN", "THE LINGERER", "THE DOLL"};
    return n[std::clamp(k, 0, (int)M_COUNT - 1)];
}
float monsterHeight(int k) {
    static const float h[M_COUNT] = {3.0f, 1.1f, 0.7f, 2.2f, 1.0f, 2.4f, 2.3f, 6.5f};
    return h[std::clamp(k, 0, (int)M_COUNT - 1)];
}

void drawMonster(DecorBuilder& b, int kind, const vec3& pos, float yaw, float t, float aux1, float aux2) {
    const glm::mat4 M = place(pos, yaw);
    b.setTransform(M);
    switch (kind) {
    case M_HOLLOW: {   // aux1: mouth, aux2: stride phase
        const float sway = std::sin(t * 2.0f) * 0.03f;
        const int skin = DC_CONCRETE;
        b.setTransform(M * glm::rotate(glm::mat4(1.0f), sway + aux1 * 0.15f, vec3(1, 0, 0)));
        b.taper({0, 1.15f, 0}, {0, 2.35f, 0.05f}, 0.2f, 0.27f, 10, skin);                           // torso
        b.ellipsoid({0, 2.35f, 0.04f}, {0.3f, 0.12f, 0.17f}, skin, 0, false, 4, 10);               // shoulders
        b.ellipsoid({0, 1.1f, 0}, {0.2f, 0.15f, 0.16f}, DC_CONCRETE_DK, 0, false, 4, 8);
        for (int i = 0; i < 6; ++i) b.box({0, 1.4f + i * 0.15f, 0.15f}, {0.16f, 0.006f, 0.02f}, 0, DC_ASH);   // ribs
        b.setTransform(M);
        for (int s = -1; s <= 1; s += 2) {   // legs, knees bent backwards
            const float ph = std::sin(aux2 * 6.28f + (s > 0 ? 0 : 3.14f)) * 0.25f;
            b.capsule({0.12f * s, 1.1f, 0}, {0.16f * s, 0.62f, -0.2f + ph * 0.3f}, 0.05f, skin, 6);
            b.capsule({0.16f * s, 0.62f, -0.2f + ph * 0.3f}, {0.14f * s, 0.04f, 0.1f + ph}, 0.04f, skin, 6);
            b.box({0.14f * s, 0.02f, 0.2f + ph}, {0.04f, 0.02f, 0.14f}, 0, DC_CONCRETE_DK);
        }
        for (int s = -1; s <= 1; s += 2) {   // arms that reach the floor
            const float sw = std::sin(t * 1.3f + s) * 0.05f;
            const vec3 sh(0.3f * s, 2.3f, 0.02f), el(0.46f * s, 1.25f, 0.12f), ha(0.4f * s + sw, 0.16f, 0.36f);
            b.capsule(sh, el, 0.05f, skin, 6);
            b.capsule(el, ha, 0.04f, skin, 6);
            for (int f = -1; f <= 1; ++f) b.capsule(ha, ha + vec3(0.06f * f, -0.12f, 0.28f), 0.012f, DC_CONCRETE_DK, 4);
        }
        b.setTransform(M * glm::rotate(glm::mat4(1.0f), sway * 2.0f + aux1 * 0.15f, vec3(1, 0, 0)));
        b.ellipsoid({0, 2.72f, 0.1f}, {0.17f, 0.3f, 0.19f}, skin, 0, false, 6, 10);                // the long head
        const float open = 0.02f + 0.13f * aux1;
        b.box({0, 2.68f, 0.285f}, {open, 0.24f, 0.012f}, 0, DC_BLACK);                           // a vertical mouth
        teeth(b, {-open, 2.88f, 0.29f}, {-open, 2.5f, 0.29f}, 9, 0.03f, DC_BONE, false, 0.012f);
        teeth(b, {open, 2.88f, 0.29f}, {open, 2.5f, 0.29f}, 9, 0.03f, DC_BONE, false, 0.012f);
        break;
    }
    case M_STILLBORN: {   // aux1: 0 hands over the face, 1 hands apart
        b.ellipsoid({0, 0.38f, 0}, {0.3f, 0.34f, 0.26f}, DC_CONCRETE, 0, false, 5, 10);
        b.ellipsoid({0, 0.85f, 0.06f}, {0.21f, 0.21f, 0.2f}, DC_CONCRETE, 0, false, 6, 10);
        for (int s = -1; s <= 1; s += 2) b.ellipsoid({0.28f * s, 0.15f, 0.12f}, {0.1f, 0.12f, 0.18f}, DC_CONCRETE, 0, false, 4, 8);   // knees
        const float o = smooth01(aux1);
        for (int s = -1; s <= 1; s += 2) {
            const vec3 hand = glm::mix(vec3(0.08f * s, 0.87f, 0.24f), vec3(0.34f * s, 0.62f, 0.14f), o);
            b.capsule({0.27f * s, 0.62f, 0.02f}, hand, 0.06f, DC_CONCRETE, 6);
            b.ellipsoid(hand, {0.075f, 0.09f, 0.04f}, DC_CONCRETE, 0, false, 4, 8);
        }
        if (o > 0.2f) {
            for (int s = -1; s <= 1; s += 2) {
                b.ellipsoid({0.075f * s, 0.9f, 0.235f}, {0.055f, 0.045f, 0.03f}, DC_BLACK, 0, false, 3, 8);
                b.ellipsoid({0.075f * s, 0.9f, 0.255f}, {0.018f, 0.018f, 0.01f}, DC_NEON_RED, 0, true, 3, 6);
            }
            b.box({0, 0.79f, 0.235f}, {0.08f * o, 0.035f * o, 0.012f}, 0, DC_BLACK);
            teeth(b, {-0.07f, 0.82f, 0.245f}, {0.07f, 0.82f, 0.245f}, 7, 0.025f * o, DC_BONE, true, 0.008f);
        }
        for (int i = 0; i < 5; ++i) b.box({-0.15f + i * 0.08f, 0.5f + 0.07f * (i % 2), 0.26f}, {0.006f, 0.1f, 0.004f}, 0.3f * i, DC_ASH);   // cracks
        break;
    }
    case M_CRAWLER: {   // aux1: leg phase, aux2: 1 = hanging from the ceiling (drawn upside down)
        if (aux2 > 0.5f) b.setTransform(M * at({0, 2.6f, 0}) * glm::rotate(glm::mat4(1.0f), 3.14159f, vec3(0, 0, 1)));
        b.ellipsoid({0, 0.4f, 0}, {0.26f, 0.19f, 0.4f}, DC_ASH, 0, false, 5, 10);
        b.ellipsoid({0, 0.5f, -0.1f}, {0.2f, 0.12f, 0.25f}, DC_SLIME, 0, false, 4, 8);
        for (int i = 0; i < 8; ++i) {
            const float side = i % 2 ? 1.0f : -1.0f, row = (i / 2) * 0.17f - 0.15f, ph = std::sin(aux1 * 6.28f + i * 1.3f) * 0.12f;
            const vec3 root(0.2f * side, 0.45f, row), knee(0.62f * side, 0.8f, row + ph), foot(0.85f * side, 0.0f, row + 0.2f + ph * 2.0f);
            b.capsule(root, knee, 0.025f, DC_ASH, 5);
            b.capsule(knee, foot, 0.018f, DC_ASH, 5);
        }
        b.ellipsoid({0, 0.42f, 0.42f}, {0.17f, 0.17f, 0.15f}, DC_WHITE, 0, false, 5, 10);          // a porcelain doll face
        for (int s = -1; s <= 1; s += 2) {
            b.ellipsoid({0.065f * s, 0.46f, 0.55f}, {0.04f, 0.045f, 0.015f}, DC_BLACK, 0, false, 3, 8);
            b.ellipsoid({0.065f * s, 0.46f, 0.565f}, {0.012f, 0.012f, 0.006f}, DC_WHITE, 0, true, 3, 6);
            b.ellipsoid({0.1f * s, 0.38f, 0.55f}, {0.04f, 0.025f, 0.01f}, DC_RED, 0, false, 3, 6);   // painted cheeks
        }
        b.box({0, 0.35f, 0.565f}, {0.07f, 0.008f, 0.004f}, 0, DC_RUBY);
        break;
    }
    case M_RIPPER: {   // aux1: jaw open, aux2: stride phase
        const float breathe = std::sin(t * 2.2f) * 0.02f;
        b.ellipsoid({0, 1.35f + breathe, 0}, {0.62f, 0.62f, 0.45f}, DC_FUR_BLACK, 0, false, 6, 12);
        b.ellipsoid({0, 1.7f, -0.1f}, {0.7f, 0.35f, 0.4f}, DC_FUR_BLACK, 0, false, 5, 12);          // the hump
        b.ellipsoid({0, 1.3f, 0.3f}, {0.4f, 0.4f, 0.2f}, DC_FLESH, 0, false, 5, 10);
        b.ellipsoid({0.1f, 1.3f, 0.43f}, {0.2f, 0.3f, 0.06f}, DC_BLOOD, 0, false, 4, 8);           // old blood
        for (int i = 0; i < 5; ++i) b.pyramid(at({-0.4f + 0.2f * i, 1.85f - 0.05f * std::abs(i - 2), -0.35f}) * glm::rotate(glm::mat4(1.0f), -0.5f, vec3(1, 0, 0)), {0.06f, 0.06f}, 0.35f, DC_BONE);
        for (int s = -1; s <= 1; s += 2) {   // stumpy legs
            const float ph = std::sin(aux2 * 6.28f + (s > 0 ? 0.0f : 3.14f)) * 0.2f;
            b.capsule({0.3f * s, 0.8f, 0}, {0.34f * s, 0.12f, 0.1f + ph}, 0.17f, DC_FUR_BLACK, 7);
            b.ellipsoid({0.34f * s, 0.06f, 0.2f + ph}, {0.16f, 0.07f, 0.24f}, DC_FUR_BLACK, 0, false, 3, 8);
        }
        for (int s = -1; s <= 1; s += 2) {   // arms knuckling the ground
            const float ph = std::sin(aux2 * 6.28f + (s > 0 ? 3.14f : 0.0f)) * 0.3f;
            const vec3 sh(0.7f * s, 1.55f, 0.0f), el(0.95f * s, 0.95f, 0.25f), ha(0.85f * s, 0.2f, 0.6f + ph);
            b.capsule(sh, el, 0.17f, DC_FUR_BLACK, 8);
            b.capsule(el, ha, 0.14f, DC_FUR_BLACK, 8);
            b.ellipsoid(ha, {0.16f, 0.12f, 0.2f}, DC_FUR_BLACK, 0, false, 4, 8);
            for (int f = -1; f <= 1; ++f) b.taper(ha + vec3(0.07f * f, -0.03f, 0.14f), ha + vec3(0.09f * f, -0.12f, 0.46f), 0.035f, 0.004f, 5, DC_BONE, false, false);
        }
        b.ellipsoid({0, 1.62f, 0.5f}, {0.27f, 0.23f, 0.3f}, DC_FUR_BLACK, 0, false, 6, 12);        // head
        b.ellipsoid({0, 1.6f, 0.66f}, {0.2f, 0.12f, 0.15f}, DC_FLESH, 0, false, 4, 8);
        for (int s = -1; s <= 1; s += 2) {
            b.ellipsoid({0.12f * s, 1.72f, 0.68f}, {0.045f, 0.04f, 0.03f}, DC_YELLOW, 0, true, 3, 8);
            b.ellipsoid({0.12f * s, 1.72f, 0.7f}, {0.012f, 0.03f, 0.01f}, DC_BLACK, 0, false, 3, 6);
        }
        const float jaw = 0.05f + 0.2f * aux1;
        b.ellipsoid({0, 1.5f - jaw, 0.6f}, {0.2f, 0.07f, 0.22f}, DC_FUR_BLACK, 0, false, 4, 8);   // lower jaw
        b.box({0, 1.52f - jaw * 0.5f, 0.74f}, {0.15f, jaw * 0.5f + 0.01f, 0.02f}, 0, DC_BLOOD);
        teeth(b, {-0.14f, 1.57f, 0.76f}, {0.14f, 1.57f, 0.76f}, 8, 0.07f, DC_BONE, true, 0.02f);
        teeth(b, {-0.14f, 1.53f - jaw, 0.74f}, {0.14f, 1.53f - jaw, 0.74f}, 8, 0.07f, DC_BONE, false, 0.02f);
        break;
    }
    case M_MAKO: {   // aux1: jaw, aux2: 0..1 how much of it is out of the water (draws below the surface otherwise)
        for (int i = 0; i < 6; ++i) {
            const float z = -0.3f - i * 0.45f, r = 0.28f - i * 0.03f, y = 0.1f + std::sin(t * 6.0f + i * 0.7f) * 0.05f;
            b.ellipsoid({std::sin(t * 6.0f - i * 0.8f) * 0.08f, y, z}, {r, r * 0.85f, 0.32f}, i % 2 ? DC_METAL_DK : DC_FUR_GREY, 0, false, 4, 9);
        }
        b.pyramid(at({0, 0.3f, -0.9f}) * glm::rotate(glm::mat4(1.0f), 0.3f, vec3(1, 0, 0)), {0.03f, 0.2f}, 0.6f, DC_METAL_DK);     // dorsal fin
        b.pyramid(at({0, 0.0f, -3.0f}) * glm::rotate(glm::mat4(1.0f), 1.5708f, vec3(1, 0, 0)), {0.03f, 0.3f}, 0.6f, DC_METAL_DK);   // tail
        b.ellipsoid({0, 0.12f, 0.15f}, {0.3f, 0.26f, 0.55f}, DC_FUR_GREY, 0, false, 5, 10);
        const float jaw = 0.04f + 0.3f * aux1;
        b.ellipsoid({0, 0.2f, 0.62f}, {0.22f, 0.1f, 0.3f}, DC_FUR_GREY, 0, false, 4, 8);
        b.ellipsoid({0, -0.05f - jaw, 0.55f}, {0.2f, 0.07f, 0.32f}, DC_FUR_GREY, 0, false, 4, 8);
        b.box({0, 0.1f - jaw * 0.5f, 0.8f}, {0.19f, jaw * 0.5f, 0.02f}, 0, DC_BLOOD);
        teeth(b, {-0.18f, 0.12f, 0.82f}, {0.18f, 0.12f, 0.82f}, 9, 0.06f, DC_BONE, true, 0.015f);
        teeth(b, {-0.18f, -0.04f - jaw, 0.8f}, {0.18f, -0.04f - jaw, 0.8f}, 9, 0.06f, DC_BONE, false, 0.015f);
        for (int s = -1; s <= 1; s += 2) b.ellipsoid({0.24f * s, 0.22f, 0.55f}, {0.035f, 0.035f, 0.03f}, DC_YELLOW, 0, true, 3, 6);
        (void)aux2;
        break;
    }
    case M_WARDEN: {   // aux1: head yaw
        for (int s = -1; s <= 1; s += 2) b.box({0.14f * s, 0.55f, 0}, {0.09f, 0.55f, 0.1f}, 0, DC_RUBY);
        b.box({0, 1.55f, 0}, {0.28f, 0.5f, 0.17f}, 0, DC_RUBY);
        b.box({0, 1.1f, 0}, {0.3f, 0.05f, 0.18f}, 0, DC_BLACK);
        for (int s = -1; s <= 1; s += 2) {
            b.capsule({0.34f * s, 1.95f, 0}, {0.42f * s, 1.3f, 0.1f}, 0.06f, DC_RUBY, 6);
            b.capsule({0.42f * s, 1.3f, 0.1f}, {0.4f * s, 0.9f, 0.3f}, 0.05f, DC_RUBY, 6);
            b.ellipsoid({0.4f * s, 0.87f, 0.32f}, {0.06f, 0.06f, 0.06f}, DC_BLACK, 0, false, 3, 6);
        }
        b.setTransform(M * at({0, 2.2f, 0}) * glm::rotate(glm::mat4(1.0f), aux1, vec3(0, 1, 0)));
        b.ellipsoid({0, 0, 0}, {0.2f, 0.24f, 0.2f}, DC_WHITE, 0, false, 5, 10);
        b.box({0, 0.0f, 0.19f}, {0.14f, 0.005f, 0.01f}, 0, DC_BLACK);
        b.gem(at({0, 0.03f, 0.2f}) * glm::scale(glm::mat4(1.0f), vec3(1, 1, 0.3f)), 0.06f, DC_CYAN, true);
        break;
    }
    case M_LINGERER: {   // aux1: grin width 0..1
        b.ellipsoid({0, 1.2f, 0}, {0.22f, 1.2f, 0.16f}, DC_BLACK, 0, false, 4, 8);
        const float w = 0.18f + 0.17f * aux1;
        for (int i = 0; i < 15; ++i) {
            const float u = (i / 14.0f - 0.5f) * 2.0f;
            b.box({u * w, 2.0f - 0.12f * (1 - u * u), 0.17f}, {0.011f, 0.03f, 0.008f}, 0, DC_WHITE, true);
            b.box({u * w, 1.93f - 0.16f * (1 - u * u), 0.17f}, {0.011f, 0.025f, 0.008f}, 0, DC_WHITE, true);
        }
        for (int s = -1; s <= 1; s += 2) b.ellipsoid({0.12f * s, 2.22f, 0.15f}, {0.032f, 0.05f, 0.015f}, DC_WHITE, 0, true, 3, 8);
        break;
    }
    case M_DOLL: {   // aux1: how far the head has turned to face you (0 = away, 1 = facing), aux2: eyes glow
        b.taper({0, 0.1f, 0}, {0, 3.6f, 0}, 1.55f, 0.45f, 16, DC_ORANGE, false, false);
        b.taper({0, 0.1f, 0}, {0, 0.5f, 0}, 1.6f, 1.6f, 16, DC_WHITE, false, true);
        for (int s = -1; s <= 1; s += 2) {
            b.capsule({0.55f * s, 3.5f, 0}, {0.75f * s, 2.6f, 0.2f}, 0.17f, DC_CREAM, 8);
            b.capsule({0.75f * s, 2.6f, 0.2f}, {0.7f * s, 1.9f, 0.6f}, 0.14f, DC_CREAM, 8);
        }
        b.setTransform(M * at({0, 4.4f, 0}) * glm::rotate(glm::mat4(1.0f), (1.0f - smooth01(aux1)) * 3.14159f, vec3(0, 1, 0)));
        b.ellipsoid({0, 0, 0}, {0.95f, 1.0f, 0.9f}, DC_CREAM, 0, false, 8, 14);
        b.ellipsoid({0, 0.18f, -0.1f}, {1.02f, 0.9f, 0.88f}, DC_BLACK, 0, false, 6, 12);           // hair
        for (int s = -1; s <= 1; s += 2) {
            b.capsule({0.85f * s, 0.3f, -0.1f}, {1.05f * s, -1.0f, 0.1f}, 0.17f, DC_BLACK, 6);   // braids
            b.ellipsoid({0.34f * s, 0.0f, 0.82f}, {0.2f, 0.24f, 0.07f}, DC_BLACK, 0, false, 4, 8);
            b.ellipsoid({0.34f * s, 0.0f, 0.88f}, {0.07f, 0.09f, 0.03f}, aux2 > 0.5f ? DC_NEON_RED : DC_WHITE, 0, true, 3, 6);
            b.ellipsoid({0.55f * s, -0.35f, 0.74f}, {0.2f, 0.12f, 0.05f}, DC_PINK, 0, false, 3, 6);
        }
        b.box({0, -0.5f, 0.86f}, {0.17f, 0.025f, 0.02f}, 0, DC_RUBY);
        b.pyramid(at({0, -0.18f, 0.88f}) * glm::rotate(glm::mat4(1.0f), 1.5708f, vec3(1, 0, 0)), {0.04f, 0.04f}, 0.1f, DC_PINK);
        break;
    }
    }
    b.setTransform(glm::mat4(1.0f));
}

void drawJumpscare(DecorBuilder& b, int kind, const vec3& eye, const vec3& fwd0, float t) {
    vec3 f = fwd0;
    f.y = 0;
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : vec3(0, 0, -1);
    const float h = monsterHeight(kind);
    const float headY = kind == M_RIPPER ? 1.62f : kind == M_HOLLOW ? 2.72f : kind == M_MAKO ? 0.15f : kind == M_CRAWLER ? 0.45f : kind == M_WARDEN ? 2.2f : kind == M_LINGERER ? 2.0f : kind == M_STILLBORN ? 0.85f : h * 0.7f;
    const vec3 shake(std::sin(t * 70.0f) * 0.02f, std::sin(t * 53.0f) * 0.02f, 0);
    const float yaw = yawOf(-f);
    const float dist = kind == M_DOLL ? 3.5f : 0.9f;
    const float scale = kind == M_DOLL ? 1.0f : 1.0f;
    (void)scale;
    const vec3 headTarget = eye + f * dist + shake;
    const vec3 pos = vec3(headTarget.x, headTarget.y - headY, headTarget.z) + f * (kind == M_RIPPER ? -0.5f : 0.0f) + vec3(0, kind == M_DOLL ? 0.0f : 0.0f, 0);
    drawMonster(b, kind, pos, yaw, t, 1.0f, 1.0f);
}

void drawClaw(DecorBuilder& b, const vec3& shoulder, const vec3& hand, const glm::quat& rot, float open, int skin) {
    const int fur = skin == 1 ? DC_BONE : skin == 2 ? DC_RUST : DC_FUR_BLACK, claw = skin == 1 ? DC_WHITE : DC_BONE;
    const bool glow = skin == 2;
    b.taper(shoulder, hand, 0.13f, 0.095f, 8, fur, false, false);
    b.ellipsoid(hand, {0.11f, 0.06f, 0.13f}, fur, 0, glow, 4, 8);
    const glm::mat4 R = glm::translate(glm::mat4(1.0f), hand) * glm::mat4_cast(rot);
    for (int f = 0; f < 4; ++f) {
        const float a = (f - 1.5f) * (0.18f + 0.22f * open);
        const vec3 base = vec3(R * glm::vec4(0.035f * (f - 1.5f) * 2.0f, 0, -0.1f, 1)), tip = vec3(R * glm::vec4(std::sin(a) * 0.22f + 0.035f * (f - 1.5f) * 2.0f, -0.05f - 0.12f * (1 - open), -0.36f, 1));
        b.taper(base, tip, 0.024f, 0.003f, 5, claw, false, false);
    }
    const vec3 thumb = vec3(R * glm::vec4(0.1f, 0, -0.02f, 1)), tt = vec3(R * glm::vec4(0.2f, -0.04f, -0.16f, 1));
    b.taper(thumb, tt, 0.024f, 0.003f, 5, claw, false, false);
}
