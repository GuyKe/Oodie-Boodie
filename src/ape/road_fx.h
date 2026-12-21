#pragma once
// Drawing for the big and strange things on the Road to Area 51: heavy weapon mounts, alien hounds, the road bosses and the final boss.
// Everything is built from boxes, ellipsoids and capsules into the dynamic decor mesh each frame.
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "decor/decor.h"

namespace roadfx {
using glm::vec3;
using glm::mat4;

inline mat4 frame(const vec3& pos, float yaw, float scale = 1.0f) {
    return glm::translate(mat4(1.0f), pos) * glm::rotate(mat4(1.0f), yaw, vec3(0, 1, 0)) * glm::scale(mat4(1.0f), vec3(scale));
}
// a box hanging from a pivot that swings about local x
inline void limb(DecorBuilder& b, const mat4& root, const vec3& pivot, const vec3& centreFromPivot, const vec3& half, float swing, int color, bool glow = false) {
    const mat4 M = root * glm::translate(mat4(1.0f), pivot) * glm::rotate(mat4(1.0f), swing, vec3(1, 0, 0)) * glm::translate(mat4(1.0f), centreFromPivot);
    b.boxM(M, half, color, glow);
}

// ---- heavy weapon mounts: a pedestal, a swivel, a barrel along `aim`, a handle behind the swivel ----
enum MountKind { M_RAIL, M_FLAK, M_ROCKET, M_ARC };
inline const char* mountName(int k) { static const char* n[] = {"RAILGUN", "FLAK CANNON", "ROCKET LAUNCHER", "ARC RIFLE"}; return n[k]; }

inline void drawMount(DecorBuilder& b, int kind, const vec3& pivot, const vec3& aim, const vec3& baseFloor, bool grabbed, float charge, float time) {
    // pedestal
    b.box((baseFloor + pivot) * 0.5f - vec3(0, 0.15f, 0), {0.1f, (pivot.y - baseFloor.y) * 0.5f - 0.15f, 0.1f}, 0, DC_METAL_DK);
    b.box(baseFloor + vec3(0, 0.04f, 0), {0.3f, 0.04f, 0.3f}, 0, DC_METAL);
    b.ellipsoid(pivot, vec3(0.17f), DC_METAL_DK, 0, false, 5, 8);
    const vec3 d = glm::normalize(aim);
    const vec3 side = glm::normalize(glm::cross(d, vec3(0, 1, 0)) + vec3(0.0001f, 0, 0));
    const vec3 up = glm::cross(side, d);
    // the handle: a bar behind the swivel that the player pulls around
    const vec3 handle = pivot - d * 0.55f;
    b.capsule(pivot, handle, 0.022f, DC_METAL, 5, false);
    b.capsule(handle - side * 0.09f, handle + side * 0.09f, 0.025f, grabbed ? DC_YELLOW : DC_ORANGE, 5, !grabbed);
    switch (kind) {
    case M_RAIL: {
        b.capsule(pivot, pivot + d * 1.5f, 0.07f, DC_METAL_DK, 7, false);
        b.capsule(pivot + side * 0.1f + d * 0.2f, pivot + side * 0.1f + d * 1.45f, 0.03f, DC_NEON_BLUE, 5, true);
        b.capsule(pivot - side * 0.1f + d * 0.2f, pivot - side * 0.1f + d * 1.45f, 0.03f, DC_NEON_BLUE, 5, true);
        b.ellipsoid(pivot + d * 1.5f, vec3(0.085f), DC_CYAN, 0, true, 4, 6);
        b.box(pivot + up * 0.14f + d * 0.1f, {0.07f, 0.07f, 0.16f}, 0, DC_METAL);
        const float k = std::min(1.0f, charge);
        b.box(pivot + up * 0.22f + d * 0.1f, {0.05f * k + 0.005f, 0.015f, 0.05f}, 0, k >= 1.0f ? DC_GREEN : DC_AMBER, true);
        break;
    }
    case M_FLAK: {
        for (int i = -1; i <= 1; i += 2) b.capsule(pivot + side * 0.07f * (float)i, pivot + side * 0.07f * (float)i + d * 1.05f, 0.06f, DC_METAL_DK, 7, false);
        b.capsule(pivot + side * 0.07f + d * 1.0f, pivot + side * 0.07f + d * 1.12f, 0.075f, DC_RUST, 7, false);
        b.capsule(pivot - side * 0.07f + d * 1.0f, pivot - side * 0.07f + d * 1.12f, 0.075f, DC_RUST, 7, false);
        b.box(pivot + up * 0.18f, {0.14f, 0.1f, 0.16f}, 0, DC_HAZARD);
        b.box(pivot - side * 0.24f + d * 0.05f, {0.08f, 0.1f, 0.12f}, 0, DC_METAL);   // ammo drum
        break;
    }
    case M_ROCKET: {
        for (int i = 0; i < 4; ++i) {
            const vec3 o = side * (i % 2 ? 0.09f : -0.09f) + up * (i / 2 ? 0.09f : -0.04f);
            b.capsule(pivot + o, pivot + o + d * 1.0f, 0.065f, DC_METAL_DK, 7, false);
            b.ellipsoid(pivot + o + d * 1.02f, vec3(0.06f), DC_NEON_RED, 0, true, 3, 6);
        }
        b.box(pivot + up * 0.2f + d * 0.3f, {0.2f, 0.03f, 0.3f}, 0, DC_HAZARD);
        break;
    }
    case M_ARC: {
        b.capsule(pivot, pivot + d * 0.9f, 0.055f, DC_METAL, 7, false);
        for (int i = 0; i < 4; ++i) b.ellipsoid(pivot + d * (0.35f + 0.17f * i), vec3(0.09f - 0.01f * i), DC_VIOLET, 0, true, 3, 6);
        const float f = 0.6f + 0.4f * std::sin(time * 14.0f);
        b.ellipsoid(pivot + d * 0.98f, vec3(0.06f * f + 0.03f), DC_MINT, 0, true, 3, 6);
        b.box(pivot + up * 0.12f, {0.07f, 0.07f, 0.12f}, 0, DC_METAL_DK);
        break;
    }
    }
}

// ---- the alien hound: low, long, ribbed, with glowing spines. phase = gait; leap > 0 while in the air ----
inline void drawHound(DecorBuilder& b, const vec3& pos, float yaw, float phase, float pulse, bool flash, float lie) {
    const mat4 R = frame(pos, yaw) * glm::rotate(mat4(1.0f), lie, vec3(1, 0, 0));
    const int skin = flash ? DC_WHITE : DC_DEEP_PURPLE;
    const float sw = std::sin(phase) * 0.8f;
    // body
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.62f, 0)), {0.26f, 0.22f, 0.62f}, skin, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.58f, 0.15f)), {0.28f, 0.16f, 0.4f}, DC_NAVY, false);
    // head with a jaw full of glow
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.78f, 0.78f)), {0.2f, 0.17f, 0.25f}, skin, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.6f, 0.82f)), {0.16f, 0.05f, 0.22f}, DC_FLESH, false);
    for (int s = -1; s <= 1; s += 2) {
        b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 0.1f, 0.85f, 0.95f)), {0.04f, 0.035f, 0.02f}, DC_NEON_BLUE, true);
        b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 0.06f, 0.62f, 1.03f)), {0.012f, 0.05f, 0.012f}, DC_BONE, false);
    }
    // legs
    const vec3 hips[4] = {{-0.2f, 0.5f, 0.45f}, {0.2f, 0.5f, 0.45f}, {-0.2f, 0.5f, -0.45f}, {0.2f, 0.5f, -0.45f}};
    for (int i = 0; i < 4; ++i) limb(b, R, hips[i], {0, -0.25f, 0}, {0.07f, 0.26f, 0.07f}, ((i == 0 || i == 3) ? sw : -sw), skin);
    // tail and glowing spine
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.66f, -0.9f)) * glm::rotate(mat4(1.0f), 0.4f, vec3(1, 0, 0)), {0.06f, 0.06f, 0.4f}, skin, false);
    for (int i = 0; i < 5; ++i) b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 0.88f + 0.02f * (i % 2), 0.45f - 0.28f * i)), {0.035f, 0.06f + 0.015f * pulse, 0.05f}, i % 2 ? DC_SLIME : DC_NEON_BLUE, true);
}

// ---- IRON WALKER: a two-legged armoured gun platform, ~15 m tall. coreOpen 0..1 opens the chest hatch around the reactor ----
inline void drawWalker(DecorBuilder& b, const vec3& pos, float yaw, float stride, float coreOpen, bool flash, float time, float scale = 1.0f) {
    const mat4 R = frame(pos, yaw, scale);
    const int armour = flash ? DC_WHITE : DC_METAL, dark = DC_METAL_DK, trim = DC_HAZARD;
    const float sw = std::sin(stride) * 0.35f;
    // legs: thigh, knee, shin, a big foot
    for (int s = -1; s <= 1; s += 2) {
        const float a = s * sw;
        limb(b, R, {s * 2.0f, 8.2f, 0}, {0, -2.0f, 0}, {0.9f, 2.1f, 1.0f}, a, armour);
        const mat4 K = R * glm::translate(mat4(1.0f), vec3(s * 2.0f, 8.2f, 0)) * glm::rotate(mat4(1.0f), a, vec3(1, 0, 0)) * glm::translate(mat4(1.0f), vec3(0, -4.0f, 0));
        b.ellipsoid(vec3(K * glm::vec4(0, 0, 0, 1)), vec3(0.85f), dark, 0, false, 4, 8);
        b.boxM(K * glm::rotate(mat4(1.0f), -a * 1.6f, vec3(1, 0, 0)) * glm::translate(mat4(1.0f), vec3(0, -2.0f, 0)), {0.75f, 2.0f, 0.85f}, dark, false);
        b.boxM(K * glm::rotate(mat4(1.0f), -a * 1.6f, vec3(1, 0, 0)) * glm::translate(mat4(1.0f), vec3(0, -4.0f, 0.6f)), {1.0f, 0.45f, 1.6f}, armour, false);
    }
    // pelvis and torso
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 8.6f, 0)), {3.0f, 0.8f, 1.6f}, dark, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 11.2f, 0)), {3.0f, 2.2f, 2.2f}, armour, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 12.9f, 0.1f)), {3.3f, 0.5f, 2.4f}, trim, false);
    // chest hatch and the reactor core
    const float open = coreOpen;
    b.boxM(R * glm::translate(mat4(1.0f), vec3(-1.0f - 1.1f * open, 10.9f, 2.25f)), {0.95f, 1.2f, 0.12f}, dark, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(1.0f + 1.1f * open, 10.9f, 2.25f)), {0.95f, 1.2f, 0.12f}, dark, false);
    const float pulse = 0.75f + 0.25f * std::sin(time * 5.0f);
    b.ellipsoid(vec3(R * glm::vec4(0, 10.9f, 1.9f, 1)), vec3(1.0f * scale * (0.7f + 0.3f * open) * pulse), DC_ORANGE, 0, true, 5, 8);
    b.ellipsoid(vec3(R * glm::vec4(0, 10.9f, 1.95f, 1)), vec3(0.55f * scale), DC_YELLOW, 0, true, 4, 6);
    // shoulders with rocket pods, arms with cannons
    for (int s = -1; s <= 1; s += 2) {
        b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 4.2f, 12.2f, 0)), {1.2f, 1.1f, 1.5f}, armour, false);
        for (int i = 0; i < 6; ++i) b.boxM(R * glm::translate(mat4(1.0f), vec3(s * (3.7f + 0.45f * (i % 3)), 13.6f + 0.5f * (i / 3), 0.6f)), {0.2f, 0.2f, 0.7f}, i % 2 ? DC_RED : dark, false);
        limb(b, R, {s * 4.4f, 11.4f, 0}, {0, -1.6f, 0.9f}, {0.55f, 1.6f, 0.55f}, -0.9f + 0.2f * std::sin(stride * 0.5f + s), dark);
        b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 4.4f, 10.2f, 2.6f)), {0.4f, 0.4f, 1.6f}, DC_METAL_DK, false);
        b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 4.4f, 10.2f, 4.3f)), {0.28f, 0.28f, 0.1f}, DC_NEON_RED, true);
    }
    // head: a visor with one red eye
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 14.1f, 0.7f)), {1.3f, 0.8f, 1.2f}, flash ? DC_WHITE : armour, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 14.2f, 1.93f)), {1.1f, 0.22f, 0.05f}, DC_BLACK, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0.3f * std::sin(time * 1.3f), 14.2f, 1.97f)), {0.28f, 0.14f, 0.04f}, DC_NEON_RED, true);
    // antenna and smoke stacks
    b.boxM(R * glm::translate(mat4(1.0f), vec3(-2.0f, 14.2f, -1.4f)), {0.25f, 1.4f, 0.25f}, dark, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(2.0f, 14.0f, -1.4f)), {0.25f, 1.2f, 0.25f}, dark, false);
}

// ---- SAND LEVIATHAN: a segmented worm rising out of the dunes; `rise` 0..1; the head is at the returned position ----
inline vec3 leviathanHead(const vec3& pos, float yaw, float t, float rise) {
    return pos + vec3(std::sin(yaw), 0, std::cos(yaw)) * (2.5f * std::sin(t * 0.8f)) + vec3(0, 3.0f + 8.5f * rise + 1.2f * std::sin(t * 1.6f), 0);
}
inline void drawLeviathan(DecorBuilder& b, const vec3& pos, float yaw, float t, float rise, float mouth, bool flash, float time) {
    const vec3 head = leviathanHead(pos, yaw, t, rise);
    const vec3 fwd(std::sin(yaw), 0, std::cos(yaw));
    const vec3 back = -fwd;
    const int skin = flash ? DC_WHITE : DC_TAN, plate = flash ? DC_WHITE : DC_BROWN;
    // the body: an arc from the burrow (behind and below) up to the head
    const int segs = 14;
    for (int i = 0; i < segs; ++i) {
        const float u = (float)i / (float)segs;             // 0 head .. 1 burrow
        const vec3 base = pos + back * (u * 18.0f);
        const float h = head.y * (1.0f - u * u) + std::sin(u * 3.14f) * 3.5f * rise;
        const vec3 p = vec3(base.x, std::max(0.2f, h), base.z) + vec3(std::sin(t * 1.1f + u * 5.0f), 0, std::cos(t * 0.9f + u * 4.0f)) * 0.5f * u;
        const float r = 2.6f - 1.0f * u;
        b.ellipsoid(p, vec3(r, r * 0.9f, r), i % 2 ? skin : plate, yaw, false, 5, 9);
        b.box(p + vec3(0, r * 0.85f, 0), {r * 0.8f, 0.25f, r * 0.45f}, yaw, DC_RUST);
    }
    // the head and a ring-toothed maw
    b.ellipsoid(head, vec3(3.0f, 2.8f, 3.4f), skin, yaw, false, 6, 10);
    const vec3 side = glm::normalize(glm::cross(vec3(0, 1, 0), fwd));
    const vec3 maw = head + fwd * 2.4f;
    b.ellipsoid(maw, vec3(1.5f + 0.9f * mouth, 1.5f + 0.9f * mouth, 0.7f), DC_BLOOD, yaw, false, 5, 8);
    b.ellipsoid(maw + fwd * 0.2f, vec3(1.1f * (0.6f + mouth), 1.1f * (0.6f + mouth), 0.5f), DC_NEON_RED, yaw, true, 4, 8);   // the weak point: a glowing throat
    for (int i = 0; i < 10; ++i) {
        const float a = i * 0.628f;
        const vec3 tp = maw + side * std::cos(a) * (1.7f + 0.8f * mouth) + vec3(0, std::sin(a) * (1.7f + 0.8f * mouth), 0);
        b.capsule(tp, tp + fwd * 0.9f - vec3(0, std::sin(a) * 0.3f, 0), 0.12f, DC_BONE, 4, false);
    }
    for (int s = -1; s <= 1; s += 2) {
        b.ellipsoid(head + side * (2.2f * s) + vec3(0, 1.2f, 1.2f) * 1.0f + fwd * 0.5f, vec3(0.45f), DC_NEON_BLUE, 0, true, 3, 6);
    }
    (void)time;
}

// ---- SIEGE BEAST: a mutated quadruped the size of a house, plated, with two glowing sacs on its back and a cannon grown into its shoulder ----
inline void drawBeast(DecorBuilder& b, const vec3& pos, float yaw, float stride, float charge, bool flash, float time) {
    const mat4 R = frame(pos, yaw);
    const int hide = flash ? DC_WHITE : DC_ASH, plate = flash ? DC_WHITE : DC_METAL_DK, glow = DC_SLIME;
    const float sw = std::sin(stride) * 0.55f * (0.6f + charge);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 5.2f, 0)), {2.6f, 2.0f, 5.0f}, hide, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 7.3f, 0.4f)), {2.4f, 0.4f, 4.2f}, plate, false);
    for (int i = 0; i < 6; ++i) b.boxM(R * glm::translate(mat4(1.0f), vec3((i % 2 ? 1.0f : -1.0f) * 1.2f, 7.9f, 3.0f - 1.15f * i)) * glm::rotate(mat4(1.0f), (i % 2 ? 0.3f : -0.3f), vec3(0, 0, 1)), {0.15f, 0.6f, 0.3f}, DC_BONE, false);
    // legs
    const vec3 hips[4] = {{-2.1f, 4.0f, 3.6f}, {2.1f, 4.0f, 3.6f}, {-2.1f, 4.0f, -3.6f}, {2.1f, 4.0f, -3.6f}};
    for (int i = 0; i < 4; ++i) {
        const float a = ((i == 0 || i == 3) ? sw : -sw);
        limb(b, R, hips[i], {0, -2.0f, 0}, {0.8f, 2.1f, 0.85f}, a, hide);
        const mat4 K = R * glm::translate(mat4(1.0f), hips[i]) * glm::rotate(mat4(1.0f), a, vec3(1, 0, 0)) * glm::translate(mat4(1.0f), vec3(0, -4.0f, 0));
        b.boxM(K * glm::translate(mat4(1.0f), vec3(0, -0.1f, 0.3f)), {1.0f, 0.3f, 1.2f}, plate, false);
    }
    // head: a ram of bone and a glowing mouth
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 5.5f, 6.0f)), {1.7f, 1.5f, 1.8f}, hide, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 6.6f, 7.0f)), {1.5f, 0.7f, 1.6f}, plate, false);
    b.capsule(vec3(R * glm::vec4(-1.2f, 6.2f, 7.6f, 1)), vec3(R * glm::vec4(-2.4f, 7.8f, 10.0f, 1)), 0.35f, DC_BONE, 5, false);
    b.capsule(vec3(R * glm::vec4(1.2f, 6.2f, 7.6f, 1)), vec3(R * glm::vec4(2.4f, 7.8f, 10.0f, 1)), 0.35f, DC_BONE, 5, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 4.8f, 7.6f)), {1.0f, 0.4f, 0.2f}, DC_NEON_RED, true);
    for (int s = -1; s <= 1; s += 2) b.boxM(R * glm::translate(mat4(1.0f), vec3(s * 0.9f, 6.2f, 7.82f)), {0.25f, 0.18f, 0.05f}, DC_NEON_RED, true);
    // the back cannon
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 8.4f, -1.5f)), {0.9f, 0.7f, 1.2f}, plate, false);
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 8.6f, 0.9f)), {0.35f, 0.35f, 2.2f}, DC_METAL, false);
    // the two sacs: the weak points. They swell and pulse.
    const float p = 0.85f + 0.15f * std::sin(time * 4.0f);
    for (int s = -1; s <= 1; s += 2) {
        b.ellipsoid(vec3(R * glm::vec4(s * 1.5f, 7.6f, -2.6f, 1)), vec3(1.15f * p), glow, 0, true, 5, 8);
        b.ellipsoid(vec3(R * glm::vec4(s * 1.5f, 7.6f, -2.6f, 1)), vec3(0.6f * p), DC_MINT, 0, true, 4, 6);
    }
    // tail
    b.boxM(R * glm::translate(mat4(1.0f), vec3(0, 5.0f, -6.5f)) * glm::rotate(mat4(1.0f), -0.3f, vec3(1, 0, 0)), {0.6f, 0.6f, 2.2f}, hide, false);
}


// ---- THE OVERMIND: a floating brain the size of a bus with one huge eye, hanging from cables, ringed by orbs. shield 0..1 draws a barrier ----
inline void drawOvermind(DecorBuilder& b, const vec3& pos, float t, float shield, bool flash, float enrage) {
    const int flesh = flash ? DC_WHITE : DC_FLESH, lobe = flash ? DC_WHITE : DC_VIOLET;
    const float br = 1.0f + 0.04f * std::sin(t * 2.2f);
    // the brain: lobes
    b.ellipsoid(pos, vec3(4.6f, 3.9f, 4.6f) * br, flesh, 0, false, 7, 12);
    for (int i = 0; i < 9; ++i) {
        const float a = i * 0.698f + t * 0.05f, h = (i % 3) * 1.1f - 0.8f;
        b.ellipsoid(pos + vec3(std::sin(a) * 3.2f, 1.4f + h, std::cos(a) * 3.2f), vec3(1.6f, 1.3f, 1.6f) * br, i % 2 ? lobe : flesh, a, false, 5, 8);
    }
    for (int i = 0; i < 6; ++i) b.ellipsoid(pos + vec3(std::sin(i * 1.1f) * 2.0f, 3.6f, std::cos(i * 1.1f) * 2.0f), vec3(0.8f), DC_MINT, 0, true, 3, 6);   // glowing synapses
    // the eye on the front (+z)
    const vec3 eye = pos + vec3(0, 0.3f, 3.9f);
    b.ellipsoid(eye, vec3(1.9f, 1.9f, 1.0f), DC_WHITE, 0, false, 6, 10);
    const float look = 0.25f * std::sin(t * 0.9f);
    b.ellipsoid(eye + vec3(look, 0, 0.75f), vec3(1.0f + 0.3f * enrage, 1.0f + 0.3f * enrage, 0.5f), DC_NEON_RED, 0, true, 5, 8);
    b.ellipsoid(eye + vec3(look, 0, 1.15f), vec3(0.45f, 0.75f, 0.2f), DC_BLACK, 0, false, 4, 8);
    for (int i = 0; i < 8; ++i) {   // veins across the eyeball
        const float a = i * 0.785f;
        b.capsule(eye + vec3(std::sin(a) * 1.8f, std::cos(a) * 1.8f, 0.45f), eye + vec3(std::sin(a) * 1.0f, std::cos(a) * 1.0f, 0.95f), 0.04f, DC_BLOOD_BRIGHT, 3, false);
    }
    // tendrils hanging to the floor and cables up to the ceiling
    for (int i = 0; i < 8; ++i) {
        const float a = i * 0.785f + 0.3f;
        vec3 prev = pos + vec3(std::sin(a) * 2.5f, -3.2f, std::cos(a) * 2.5f);
        for (int k = 1; k <= 5; ++k) {
            const float u = k / 5.0f;
            const vec3 q = vec3(pos.x + std::sin(a) * (2.5f + 3.5f * u) + std::sin(t * 1.3f + i + u * 4.0f) * 0.7f * u, glm::mix(pos.y - 3.2f, 0.3f, u), pos.z + std::cos(a) * (2.5f + 3.5f * u) + std::cos(t * 1.1f + i * 2 + u * 3.0f) * 0.7f * u);
            b.capsule(prev, q, 0.32f - 0.04f * k, i % 2 ? DC_FLESH : DC_VIOLET, 5, false);
            prev = q;
        }
    }
    for (int i = 0; i < 4; ++i) b.capsule(pos + vec3(std::sin(i * 1.57f) * 1.5f, 3.7f, std::cos(i * 1.57f) * 1.5f), vec3(pos.x + std::sin(i * 1.57f) * 6.0f, 25.0f, pos.z + std::cos(i * 1.57f) * 6.0f), 0.3f, DC_METAL_DK, 5, false);
    // orbiting orbs
    for (int i = 0; i < 6; ++i) {
        const float a = t * (0.9f + 0.4f * enrage) + i * 1.047f;
        b.ellipsoid(pos + vec3(std::sin(a) * 7.0f, 0.5f + std::sin(a * 2.0f) * 1.2f, std::cos(a) * 7.0f), vec3(0.45f), DC_NEON_BLUE, 0, true, 4, 6);
    }
    if (shield > 0.01f) {   // a barrier of hexagonal-ish plates while its minions live
        for (int i = 0; i < 14; ++i) {
            const float a = i * 0.449f + t * 0.3f;
            for (int k = -1; k <= 1; ++k) b.box(pos + vec3(std::sin(a) * 6.0f * std::cos(k * 0.5f), k * 3.0f, std::cos(a) * 6.0f * std::cos(k * 0.5f)), {0.9f, 0.9f, 0.04f}, a + 3.14159f, DC_NEON_BLUE, true);
        }
    }
}

// a floating health bar for a boss, facing the viewer
inline void drawBar(DecorBuilder& b, const vec3& at, const vec3& eye, float frac, const char* name, int color) {
    vec3 f = eye - at; f.y = 0;
    f = glm::length(f) > 0.01f ? glm::normalize(f) : vec3(0, 0, 1);
    const vec3 right = glm::normalize(glm::cross(vec3(0, 1, 0), f));
    const float yaw = std::atan2(f.x, f.z);
    const float w = std::max(3.0f, glm::length(eye - at) * 0.12f);
    b.box(at, {w * 0.5f + 0.06f, 0.16f, 0.05f}, yaw, DC_BLACK);
    b.box(at - right * (w * 0.5f) * (1.0f - frac) + f * 0.04f, {w * 0.5f * frac, 0.11f, 0.03f}, yaw, color, true);
    b.textCentered(name, at + vec3(0, 0.55f * (w / 3.0f), 0), right, vec3(0, 1, 0), 0.035f * (w / 3.0f), DC_WHITE, true);
}
}  // namespace roadfx
