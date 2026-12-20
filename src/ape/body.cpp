#include "ape/body.h"

#include <glm/gtc/matrix_transform.hpp>

namespace {
using glm::vec3;
const int kFur[kFurCount] = {DC_FUR_BROWN, DC_FUR_GREY, DC_FUR_BLACK, DC_FUR_WHITE, DC_FUR_GOLD, DC_FUR_RED, DC_FUR_BLUE, DC_FUR_GREEN};
const char* const kFurNames[kFurCount] = {"BROWN", "GREY", "BLACK", "WHITE", "GOLD", "RED", "BLUE", "GREEN"};
const int kWrap[kWrapCount] = {-1, DC_RED, DC_CYAN, DC_YELLOW, DC_MAGENTA, DC_WHITE};
const char* const kWrapNames[kWrapCount] = {"NONE", "RED", "CYAN", "YELLOW", "PINK", "WHITE"};

constexpr float kUpper = 0.34f, kLower = 0.36f;

glm::mat4 figureMatrix(const ApeFigure& f) {
    return glm::translate(glm::mat4(1.0f), f.pos) * glm::rotate(glm::mat4(1.0f), f.yaw, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), f.pitch, vec3(1, 0, 0)) *
           glm::scale(glm::mat4(1.0f), vec3(f.scale));
}

void drawHead(DecorBuilder& b, const ApeLook& L, float mouth, const vec3& lookDir, float flash) {
    const int fur = flash > 0.5f ? DC_WHITE : L.fur;
    b.ellipsoid({0, 0, 0}, {0.155f, 0.15f, 0.155f}, fur, 0, false, 6, 12);                      // skull
    b.ellipsoid({0, 0.065f, 0.02f}, {0.16f, 0.1f, 0.15f}, fur, 0, false, 4, 10);                // crown of fur
    b.ellipsoid({0, -0.015f, 0.105f}, {0.105f, 0.095f, 0.065f}, L.face, 0, false, 5, 10);       // face plate
    b.box({0, 0.042f, 0.125f}, {0.115f, 0.022f, 0.045f}, 0, fur == DC_FUR_BLACK ? DC_FUR_GREY : DC_FUR_BLACK);   // heavy brow
    for (int s = -1; s <= 1; s += 2) {
        const vec3 ec(0.05f * s, 0.012f, 0.163f);
        const vec3 look = glm::normalize(lookDir) * 0.012f;
        b.ellipsoid(ec, {0.026f, 0.026f, 0.02f}, L.eye, 0, L.glowEyes, 3, 8);
        if (!L.glowEyes) b.ellipsoid(ec + vec3(look.x, look.y, 0.014f), {0.013f, 0.013f, 0.01f}, DC_BLACK, 0, false, 3, 6);
        b.ellipsoid({0.158f * s, -0.005f, 0.0f}, {0.03f, 0.045f, 0.02f}, L.face, 0, false, 3, 6);   // ears
    }
    b.ellipsoid({0, -0.06f, 0.15f}, {0.06f, 0.04f, 0.04f}, L.face, 0, false, 4, 8);            // muzzle
    b.box({-0.012f, -0.04f, 0.188f}, {0.006f, 0.009f, 0.004f}, 0, DC_BLACK);                   // nostrils
    b.box({0.012f, -0.04f, 0.188f}, {0.006f, 0.009f, 0.004f}, 0, DC_BLACK);
    // the mouth: a dark gap that opens, with a jaw and teeth
    const float open = std::clamp(mouth, 0.0f, 1.0f);
    b.box({0, -0.088f - open * 0.025f, 0.162f}, {0.052f, 0.006f + open * 0.032f, 0.016f}, 0, DC_BLACK);
    if (open > 0.15f) {
        for (int s = -2; s <= 2; ++s) {
            b.pyramid(glm::translate(glm::mat4(1.0f), vec3(0.02f * s, -0.07f, 0.176f)) * glm::rotate(glm::mat4(1.0f), 3.14159f, vec3(1, 0, 0)), {0.006f, 0.005f}, 0.016f, DC_BONE);
            b.pyramid(glm::translate(glm::mat4(1.0f), vec3(0.02f * s, -0.105f - open * 0.05f, 0.176f)), {0.006f, 0.005f}, 0.016f, DC_BONE);
        }
        b.ellipsoid({0, -0.115f - open * 0.05f, 0.14f}, {0.055f, 0.022f, 0.045f}, L.face, 0, false, 3, 8);   // jaw
    }
    if (L.wrap >= 0) b.taper({0, 0.058f, 0}, {0, 0.098f, 0}, 0.163f, 0.15f, 12, L.wrap, false, false);
    if (L.helmet) {
        b.ellipsoid({0, 0.045f, 0}, {0.175f, 0.13f, 0.175f}, L.helmetColor, 0, false, 5, 12);
        b.box({0, 0.0f, 0.172f}, {0.12f, 0.018f, 0.012f}, 0, DC_NEON_RED, true);   // a glowing visor slit
    }
}

void drawArm(DecorBuilder& b, const ApeLook& L, const vec3& shoulder, const vec3& hand, const vec3& pole, bool present, float flash) {
    const int fur = flash > 0.5f ? DC_WHITE : L.fur;
    if (!present) {   // a torn-off shoulder: raw flesh and a bone
        b.ellipsoid(shoulder, {0.075f, 0.075f, 0.075f}, DC_BLOOD, 0, false, 4, 8);
        b.sphereM(glm::translate(glm::mat4(1.0f), shoulder + vec3(shoulder.x > 0 ? 0.03f : -0.03f, 0, 0)) * glm::scale(glm::mat4(1.0f), vec3(0.05f)), DC_FLESH, false, 3, 6);
        b.capsule(shoulder, shoulder + vec3(shoulder.x > 0 ? 0.09f : -0.09f, -0.03f, 0.02f), 0.012f, DC_BONE, 5);
        return;
    }
    const vec3 elbow = armElbow(shoulder, hand, kUpper, kLower, pole);
    b.sphereM(glm::translate(glm::mat4(1.0f), shoulder) * glm::scale(glm::mat4(1.0f), vec3(0.095f)), fur, false, 4, 8);
    b.taper(shoulder, elbow, 0.082f, 0.066f, 8, fur, false, false);
    b.taper(elbow, hand, 0.066f, 0.054f, 8, fur, false, false);
    b.sphereM(glm::translate(glm::mat4(1.0f), elbow) * glm::scale(glm::mat4(1.0f), vec3(0.068f)), fur, false, 4, 8);
    b.sphereM(glm::translate(glm::mat4(1.0f), hand) * glm::scale(glm::mat4(1.0f), vec3(0.082f, 0.075f, 0.085f)), L.face, false, 4, 8);   // fist
    for (int k = -1; k <= 1; ++k) b.sphereM(glm::translate(glm::mat4(1.0f), hand + vec3(0.026f * k, 0.0f, 0.058f)) * glm::scale(glm::mat4(1.0f), vec3(0.026f)), L.face, false, 3, 6);   // knuckles
}
}  // namespace

int furColor(int i) { return kFur[((i % kFurCount) + kFurCount) % kFurCount]; }
const char* furName(int i) { return kFurNames[((i % kFurCount) + kFurCount) % kFurCount]; }
int wrapColor(int i) { return kWrap[((i % kWrapCount) + kWrapCount) % kWrapCount]; }
const char* wrapName(int i) { return kWrapNames[((i % kWrapCount) + kWrapCount) % kWrapCount]; }
ApeLook playerLook(int fur, int wrap) {
    ApeLook l;
    l.fur = furColor(fur);
    l.wrap = wrapColor(wrap);
    return l;
}

glm::vec3 armElbow(const vec3& S, const vec3& H, float a, float bl, const vec3& pole) {
    vec3 d = H - S;
    float L = glm::length(d);
    if (L < 1e-5f) return S + vec3(0, -a, 0);
    d /= L;
    L = std::clamp(L, std::fabs(a - bl) + 1e-3f, a + bl - 1e-3f);
    const float x = (L * L + a * a - bl * bl) / (2.0f * L), h = std::sqrt(std::max(a * a - x * x, 0.0f));
    vec3 p = pole - d * glm::dot(pole, d);
    const float pl = glm::length(p);
    p = pl > 1e-5f ? p / pl : vec3(0, -1, 0);
    return S + d * x + p * h;
}

vec3 apeHeadPos(const ApeFigure& f) { return vec3(figureMatrix(f) * glm::vec4(0, 0.38f, 0.04f, 1)); }
vec3 apeShoulder(const ApeFigure& f, int side) { return vec3(figureMatrix(f) * glm::vec4(side == 0 ? 0.3f : -0.3f, 0.16f, 0, 1)); }
vec3 apeWaist(const ApeFigure& f) { return vec3(figureMatrix(f) * glm::vec4(0, -0.2f, 0, 1)); }

void drawApe(DecorBuilder& b, const ApeFigure& f, const vec3& eye) {
    (void)eye;
    const glm::mat4 M = figureMatrix(f), inv = glm::inverse(M);
    b.setTransform(M);
    const ApeLook& L = f.look;
    const int fur = f.flash > 0.5f ? DC_WHITE : L.fur;
    // chest and belly, ending in a rounded stump (no legs)
    b.ellipsoid({0, 0, 0}, {0.265f, 0.285f, 0.195f}, fur, 0, false, 6, 12);
    b.ellipsoid({0, 0.025f, 0.115f}, {0.175f, 0.185f, 0.1f}, L.face == DC_FLESH ? DC_FUR_BLACK : L.face, 0, false, 5, 10);   // the bare chest
    if (f.hasLower) {
        b.ellipsoid({0, -0.27f, 0.005f}, {0.205f, 0.23f, 0.165f}, fur, 0, false, 5, 12);
        b.ellipsoid({0, -0.4f, 0.01f}, {0.14f, 0.12f, 0.12f}, fur, 0, false, 4, 10);
    } else {          // torn in half: a ragged wound with guts hanging out
        b.ellipsoid({0, -0.255f, 0.0f}, {0.2f, 0.07f, 0.16f}, DC_BLOOD, 0, false, 4, 10);
        for (int i = 0; i < 6; ++i) {
            const float a = i * 1.05f;
            b.capsule({0.07f * std::cos(a), -0.27f, 0.06f * std::sin(a)}, {0.1f * std::cos(a * 1.7f), -0.55f - 0.04f * i, 0.09f * std::sin(a * 1.3f)}, 0.028f, i % 2 ? DC_GUTS : DC_FLESH, 6);
        }
        b.capsule({0, -0.26f, 0}, {0.03f, -0.37f, 0.0f}, 0.012f, DC_BONE, 5);   // spine
    }
    // head
    if (f.hasHead) {
        vec3 lookDir(0, 0, 1);
        if (f.hasLook) lookDir = glm::vec3(inv * glm::vec4(f.lookAt, 1.0f)) - vec3(0, 0.38f, 0.04f);
        if (glm::length(lookDir) < 1e-4f) lookDir = vec3(0, 0, 1);
        lookDir = glm::normalize(lookDir);
        b.setTransform(M * glm::translate(glm::mat4(1.0f), vec3(0, 0.38f, 0.04f)) * glm::rotate(glm::mat4(1.0f), std::clamp(std::atan2(lookDir.x, lookDir.z), -0.9f, 0.9f), vec3(0, 1, 0)) *
                        glm::rotate(glm::mat4(1.0f), -std::clamp(std::asin(std::clamp(lookDir.y, -1.0f, 1.0f)), -0.6f, 0.6f), vec3(1, 0, 0)));
        drawHead(b, L, f.mouth, vec3(0, 0, 1), f.flash);
        b.setTransform(M);
    } else {          // a neck stump
        b.ellipsoid({0, 0.285f, 0.02f}, {0.085f, 0.05f, 0.085f}, DC_BLOOD_BRIGHT, 0, false, 4, 8);
        b.capsule({0.0f, 0.27f, 0.02f}, {0.01f, 0.35f, 0.02f}, 0.016f, DC_BONE, 5);
        b.capsule({0.03f, 0.28f, 0.0f}, {0.05f, 0.33f, 0.04f}, 0.01f, DC_GUTS, 4);
    }
    // arms
    for (int h = 0; h < 2; ++h) {
        const float side = h == 0 ? 1.0f : -1.0f;
        const vec3 S(0.3f * side, 0.16f, 0.0f);
        vec3 H = f.useHands ? vec3(inv * glm::vec4(f.hand[h], 1.0f)) : vec3(0.36f * side, -0.5f, 0.1f);
        drawArm(b, L, S, H, vec3(0.5f * side, -0.6f, -0.7f), f.hasArm[h], f.flash);
    }
    b.setTransform(glm::mat4(1.0f));
}

void apeGait(ApeFigure& f, float groundY, float speed, float& phase, float dt) {
    phase += speed * dt * 0.9f;
    const vec3 fwd(std::sin(f.yaw), 0, std::cos(f.yaw)), left(std::cos(f.yaw), 0, -std::sin(f.yaw));   // left = +X when facing +Z
    const float move = std::clamp(speed / 0.6f, 0.0f, 1.0f);
    for (int h = 0; h < 2; ++h) {
        const float ph = phase + h * 0.5f;
        const float s = ph - std::floor(ph);
        const float reach = 0.42f * f.scale;
        float fwdOff, lift;
        if (s < 0.55f) { fwdOff = reach * (1.0f - s / 0.55f * 2.0f); lift = 0; }                      // planted, sliding back
        else { const float u = (s - 0.55f) / 0.45f; fwdOff = reach * (-1.0f + 2.0f * u); lift = std::sin(u * 3.14159f) * 0.24f * f.scale; }   // swinging forward
        fwdOff = glm::mix(0.14f * f.scale, fwdOff, move);
        lift *= move;
        const float side = h == 0 ? 1.0f : -1.0f;
        f.hand[h] = vec3(f.pos.x, groundY + 0.085f * f.scale + lift, f.pos.z) + fwd * (fwdOff + 0.1f * f.scale) + left * (0.36f * f.scale * side);
    }
    f.useHands = true;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// gibs
// ---------------------------------------------------------------------------------------------------------------------------------
void drawGib(DecorBuilder& b, int kind, const ApeLook& L, float size, float wet, int parts, const glm::mat4& place) {
    const glm::mat4 base = place * glm::scale(glm::mat4(1.0f), vec3(size));
    b.setTransform(base);
    const int fur = L.fur;
    auto bloodBlobs = [&](int n, float spread) {
        for (int i = 0; i < n; ++i) {
            const float a = i * 2.4f;
            b.sphereM(glm::translate(glm::mat4(1.0f), vec3(std::cos(a) * spread, std::sin(a * 1.3f) * spread * 0.8f, std::sin(a) * spread)) * glm::scale(glm::mat4(1.0f), vec3(0.04f + 0.012f * (i % 3))), i % 2 ? DC_BLOOD : DC_BLOOD_BRIGHT, false, 3, 6);
        }
    };
    switch (kind) {
    case G_HEAD:
        drawHead(b, L, 0.55f, vec3(0.2f, -0.1f, 1), 0);
        b.ellipsoid({0, -0.14f, -0.01f}, {0.08f, 0.04f, 0.08f}, DC_BLOOD_BRIGHT, 0, false, 4, 8);   // the neck
        b.capsule({0.0f, -0.15f, 0.0f}, {0.015f, -0.25f, 0.01f}, 0.014f, DC_BONE, 5);
        b.capsule({0.04f, -0.16f, 0.0f}, {0.08f, -0.3f, 0.03f}, 0.012f, DC_GUTS, 4);
        bloodBlobs((int)(2 + wet * 4), 0.15f);
        break;
    case G_ARM: {   // lies along +Z: shoulder at the origin
        const vec3 S(0, 0, 0), E(0.04f, -0.02f, 0.34f), H(-0.02f, 0.0f, 0.68f);
        b.taper(S, E, 0.08f, 0.066f, 8, fur, false, false);
        b.taper(E, H, 0.066f, 0.054f, 8, fur, false, false);
        b.sphereM(glm::translate(glm::mat4(1.0f), E) * glm::scale(glm::mat4(1.0f), vec3(0.068f)), fur, false, 4, 8);
        b.sphereM(glm::translate(glm::mat4(1.0f), H) * glm::scale(glm::mat4(1.0f), vec3(0.082f, 0.075f, 0.085f)), L.face, false, 4, 8);
        b.ellipsoid(S + vec3(0, 0, -0.01f), {0.085f, 0.085f, 0.05f}, DC_BLOOD, 0, false, 4, 8);
        b.capsule(S, S + vec3(0, 0, -0.14f), 0.013f, DC_BONE, 5);
        b.capsule(S + vec3(0.03f, 0, 0), S + vec3(0.06f, 0.02f, -0.1f), 0.01f, DC_GUTS, 4);
        bloodBlobs((int)(1 + wet * 3), 0.07f);
        break;
    }
    case G_TORSO_TOP: {
        b.ellipsoid({0, 0, 0}, {0.265f, 0.285f, 0.195f}, fur, 0, false, 6, 12);
        b.ellipsoid({0, 0.025f, 0.115f}, {0.175f, 0.185f, 0.1f}, L.face == DC_FLESH ? DC_FUR_BLACK : L.face, 0, false, 5, 10);
        b.ellipsoid({0, -0.255f, 0.0f}, {0.2f, 0.07f, 0.16f}, DC_BLOOD, 0, false, 4, 10);
        for (int i = 0; i < 6; ++i) {
            const float a = i * 1.05f;
            b.capsule({0.07f * std::cos(a), -0.27f, 0.06f * std::sin(a)}, {0.1f * std::cos(a * 1.7f), -0.52f - 0.04f * i, 0.09f * std::sin(a * 1.3f)}, 0.028f, i % 2 ? DC_GUTS : DC_FLESH, 6);
        }
        b.capsule({0, -0.26f, 0}, {0.03f, -0.4f, 0.0f}, 0.012f, DC_BONE, 5);
        if (parts & PART_HEAD) { b.setTransform(base * glm::translate(glm::mat4(1.0f), vec3(0, 0.38f, 0.04f))); drawHead(b, L, 0.8f, vec3(0, 0, 1), 0); b.setTransform(base); }
        for (int h = 0; h < 2; ++h) {
            const float side = h == 0 ? 1.0f : -1.0f;
            const vec3 S(0.3f * side, 0.16f, 0.0f);
            drawArm(b, L, S, vec3(0.3f * side, -0.45f, 0.2f), vec3(0.5f * side, -0.6f, -0.7f), (parts & (h == 0 ? PART_ARM_L : PART_ARM_R)) != 0, 0);
        }
        bloodBlobs((int)(3 + wet * 5), 0.25f);
        break;
    }
    case G_TORSO_LOW:
        b.ellipsoid({0, 0, 0}, {0.205f, 0.23f, 0.165f}, fur, 0, false, 5, 12);
        b.ellipsoid({0, -0.13f, 0.01f}, {0.14f, 0.12f, 0.12f}, fur, 0, false, 4, 10);
        b.ellipsoid({0, 0.2f, 0.0f}, {0.185f, 0.06f, 0.15f}, DC_BLOOD, 0, false, 4, 10);
        for (int i = 0; i < 7; ++i) {
            const float a = i * 0.9f;
            b.capsule({0.06f * std::cos(a), 0.22f, 0.05f * std::sin(a)}, {0.16f * std::cos(a * 1.3f), 0.3f + 0.05f * (i % 3), 0.15f * std::sin(a * 1.9f)}, 0.03f, i % 2 ? DC_GUTS : DC_FLESH, 6);
        }
        bloodBlobs((int)(2 + wet * 4), 0.2f);
        break;
    case G_BONE:
        b.capsule({0, 0, -0.12f}, {0, 0, 0.12f}, 0.012f, DC_BONE, 5);
        b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 0, 0.13f)) * glm::scale(glm::mat4(1.0f), vec3(0.022f)), DC_BONE, false, 3, 6);
        b.sphereM(glm::translate(glm::mat4(1.0f), vec3(0, 0, -0.13f)) * glm::scale(glm::mat4(1.0f), vec3(0.022f)), DC_BLOOD, false, 3, 6);
        break;
    default:   // a chunk of meat
        b.ellipsoid({0, 0, 0}, {0.07f, 0.055f, 0.06f}, DC_FLESH, 0, false, 4, 8);
        b.ellipsoid({0.03f, 0.01f, 0.02f}, {0.05f, 0.045f, 0.05f}, DC_BLOOD_BRIGHT, 0, false, 3, 7);
        b.ellipsoid({-0.03f, -0.01f, -0.025f}, {0.04f, 0.035f, 0.04f}, fur, 0, false, 3, 6);
        break;
    }
    b.setTransform(glm::mat4(1.0f));
}
