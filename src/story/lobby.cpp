#include "lobby.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "story/horror.h"
#include "story/horror_internal.h"
#include "world/hub.h"
#include "world/profile.h"

namespace {
using glm::vec3;
constexpr float kPi = 3.14159265f;
constexpr float X0 = 282.0f, X1 = 318.0f, Z0 = -14.0f, Z1 = 14.0f, H = 6.0f;
// what a hurried developer would paint each door
const int kDoorColors[Lobby::D_COUNT] = {DC_YELLOW, DC_MOSS, DC_NAVY, DC_BROWN, DC_RED, DC_VIOLET};
const float kPlinthZ[COS_COUNT] = {-7.4f, -5.0f, -2.7f, 2.7f, 5.0f};
const char* const kNpcLines[] = {"HI. I AM AN NPC.", "THE DOORS ARE THE GAMES.", "DONT FALL IN THE HOLE.", "PLS REPORT BUGS.", "THERE ARE NO BUGS.", "DONT PRESS THE BUTTON.", "I CANT MOVE MY ARMS."};
constexpr int kNpcLineCount = sizeof(kNpcLines) / sizeof(kNpcLines[0]);

glm::mat4 at(vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
void wtext(DecorBuilder& b, const std::string& s, vec3 c, vec3 normal, float px, int color) {
    b.textCentered(s, c, glm::cross(vec3(0, 1, 0), normal), vec3(0, 1, 0), px, color, true);
}
void slab(DecorBuilder& b, vec3 lo, vec3 hi, int color, bool collide = true, bool glow = false) { b.box(0.5f * (lo + hi), 0.5f * (hi - lo), 0.0f, color, glow, collide); }
float hash(int n) { uint32_t x = (uint32_t)n * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float)(x & 0xffff) / 65535.0f; }
}  // namespace

const char* Lobby::doorLabel(int d) {
    static const char* n[D_COUNT] = {"THE BAKCROOMS", "THE WOODS", "NIGHT SHIFT", "THE BASMENT", "DONT LOOK BAK", "OLD GAME (BROKEN)"};
    return n[std::clamp(d, 0, (int)D_COUNT - 1)];
}

void Lobby::init() {
    events_.clear();
    clock_ = lock_ = bannerClock_ = glitch_ = buttonCool_ = 0;
    for (float& c : charge_) c = 0;
    door_ = cosmeticPicked_ = -1;
    for (auto& r : near_) for (bool& n : r) n = false;
    nearButton_[0] = nearButton_[1] = false;
    banner_.clear();
    collisionDirty_ = true;
}

void Lobby::emit(StoryEvent::Type t, int id, float amount, float gain) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.amount = amount;
    if (t == StoryEvent::Sfx && gain > 0) e.pos.x = gain;
    events_.push_back(e);
}

vec3 Lobby::doorPos(int d) const { return d == D_OLD ? vec3(X1 - 1.0f, 0, 0) : vec3(288.0f + 6.0f * d, 0, Z0 + 1.0f); }
vec3 Lobby::returnPoint(int d) const { return d == D_OLD ? vec3(X1 - 3.5f, 0, 0) : vec3(288.0f + 6.0f * d, 0, Z0 + 3.2f); }
vec3 Lobby::pedestalPos(int c) const { return {X0 + 3.4f, 1.3f, kPlinthZ[std::clamp(c, 0, (int)COS_COUNT - 1)]}; }

MirrorSetup Lobby::mirror() const {
    MirrorSetup m;
    m.enabled = true;
    m.center = {X0 + 0.03f, 1.9f, 0.0f};
    m.right = {0, 0, 1};
    m.up = {0, 1, 0};
    m.normal = {1, 0, 0};
    m.halfW = 2.3f;
    m.halfH = 1.5f;
    return m;
}

void Lobby::update(float dt, const HandIn hands[2], const vec3& head) {
    clock_ += dt;
    lock_ = std::max(0.0f, lock_ - dt);
    bannerClock_ = std::max(0.0f, bannerClock_ - dt);
    glitch_ = std::max(0.0f, glitch_ - dt);
    buttonCool_ = std::max(0.0f, buttonCool_ - dt);
    // the doors: walk up to one and it opens after a moment
    for (int d = 0; d < D_COUNT; ++d) {
        const vec3 p = doorPos(d);
        const bool zone = d == D_OLD ? (std::fabs(head.z - p.z) < 0.9f && head.x > X1 - 1.15f && head.x < X1 + 0.5f)
                                     : (std::fabs(head.x - p.x) < 0.9f && head.z < Z0 + 1.15f && head.z > Z0 - 0.5f);
        const bool on = lock_ <= 0 && zone && head.y < 2.8f && head.y > -0.5f;
        const float before = charge_[d];
        charge_[d] = on ? std::min(1.0f, charge_[d] + dt / 0.7f) : std::max(0.0f, charge_[d] - dt * 2.0f);
        if (on && before <= 0.0f && charge_[d] > 0.0f) emit(StoryEvent::Sfx, SND_STONE, 0.6f, 0.7f);
        if (charge_[d] >= 1.0f) {
            door_ = d;
            charge_[d] = 0;
            emit(StoryEvent::Sfx, SND_OPEN, 0.8f, 1.0f);
        }
    }
    // things you touch: the hats, and the button
    for (int h = 0; h < 2; ++h) {
        if (!hands[h].active) { nearButton_[h] = false; continue; }
        for (int slot = 0; slot < COS_COUNT; ++slot) {
            const bool in = glm::distance(hands[h].pos, pedestalPos(slot)) < 0.38f;
            const bool fresh = in && !near_[h][slot];
            near_[h][slot] = in;
            if (!fresh) continue;
            cosmeticPicked_ = slot;
            cosmetic_ = slot;
            emit(StoryEvent::Sfx, slot == 0 ? SND_BACK : SND_CONFIRM, 1.0f);
            emit(StoryEvent::Haptic, h, 0.5f);
        }
        const bool inB = glm::distance(hands[h].pos, buttonPos()) < 0.24f;
        if (inB && !nearButton_[h] && buttonCool_ <= 0) {
            buttonCool_ = 4.0f;
            glitch_ = 3.5f;
            banner_ = {"ERROR 0X000000", "FEATURE NOT IMPLEMENTED"};
            bannerClock_ = 6.0f;
            emit(StoryEvent::Sfx, SND_BUZZ, 0.5f, 1.0f);
            emit(StoryEvent::Sfx, SND_EVIL2, 0.8f, 0.6f);
            emit(StoryEvent::Haptic, h, 1.0f);
        }
        nearButton_[h] = inB;
    }
}

bool Lobby::takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& idx) {
    if (!collisionDirty_ || solidPos_.empty()) return false;
    collisionDirty_ = false;
    p = solidPos_;
    idx = solidIdx_;
    return true;
}

void Lobby::buildStatic(DecorMesh& out) {
    DecorBuilder b(&out);
    const float t = 0.3f;
    // ---- the room: one grey box, a floor with a hole in it, a low ceiling with a few panels ----
    const vec3 zero(0.0f);
    hz::longSlab(b, zero, {X0 - t, -0.4f, Z0 - t}, {309.0f, 0, Z1 + t}, DC_STONE, 2, 9.0f);
    hz::longSlab(b, zero, {312.0f, -0.4f, Z0 - t}, {X1 + t, 0, Z1 + t}, DC_STONE, 2, 9.0f);
    slab(b, {309.0f, -0.4f, Z0 - t}, {312.0f, 0, 8.0f}, DC_STONE);
    slab(b, {309.0f, -0.4f, 11.0f}, {312.0f, 0, Z1 + t}, DC_STONE);
    hz::longSlab(b, zero, {X0 - t, H, Z0 - t}, {X1 + t, H + 0.3f, Z1 + t}, DC_STONE, 0, 9.0f);
    hz::longSlab(b, zero, {X0 - t, 0, Z0 - t}, {X1 + t, H, Z0}, DC_CREAM, 0, 9.0f);   // north (the doors)
    hz::longSlab(b, zero, {X0 - t, 0, Z1}, {X1 + t, H, Z1 + t}, DC_CREAM, 0, 9.0f);   // south
    hz::longSlab(b, zero, {X0 - t, 0, Z0}, {X0, H, Z1}, DC_CREAM, 2, 9.0f);           // west (the mirror)
    hz::longSlab(b, zero, {X1, 0, Z0}, {X1 + t, H, Z1}, DC_CREAM, 2, 9.0f);           // east (the old game)
    for (int i = 0; i < 6; ++i) {
        const float x = 288.0f + 6.0f * i - 3.0f;
        for (int k = 0; k < 2; ++k)
            if (!(i == 2 && k == 1)) b.box({x, H - 0.03f, -6.0f + 12.0f * k}, {1.2f, 0.03f, 0.35f}, 0, DC_WHITE, true);   // (one panel is dead: see the dynamic part)
    }
    // the floor is a plain grid of darker tiles, and some of them are the wrong colour
    for (int i = 0; i < 18; ++i)
        for (int j = 0; j < 14; ++j) {
            if ((i + j) % 2) continue;
            const float x = X0 + 2.0f * i, z = Z0 + 2.0f * j;
            if (x + 2.0f > 309.0f && x < 312.0f && z + 2.0f > 8.0f && z < 11.0f) continue;   // the hole
            const int c = hash(i * 31 + j) > 0.93f ? DC_TEAL : DC_IRON;
            b.quad({x, 0.003f, z}, {x, 0.003f, z + 2.0f}, {x + 2.0f, 0.003f, z + 2.0f}, {x + 2.0f, 0.003f, z}, c);
        }

    // ---- the doors ----
    for (int d = 0; d < Lobby::D_COUNT; ++d) {
        const bool old = d == Lobby::D_OLD;
        const vec3 n = old ? vec3(-1, 0, 0) : vec3(0, 0, 1);           // faces into the room
        const vec3 right = glm::cross(vec3(0, 1, 0), n);
        const vec3 c = old ? vec3(X1 - 0.02f, 0, 0) : vec3(288.0f + 6.0f * d, 0, Z0 + 0.02f);
        const glm::mat4 m = glm::mat4(glm::vec4(right, 0), glm::vec4(0, 1, 0, 0), glm::vec4(n, 0), glm::vec4(c, 1));
        b.boxM(m * at({0, 3.1f, 0.03f}), {2.9f, 0.4f, 0.02f}, DC_BLACK);                     // the board behind the sign
        b.boxM(m * at({0, 1.3f, 0.05f}), {1.05f, 1.3f, 0.06f}, DC_WOOD_DARK);               // frame
        b.boxM(m * at({0, 1.25f, 0.12f}), {0.9f, 1.25f, 0.04f}, kDoorColors[d]);            // the door
        b.boxM(m * at({0.65f, 1.2f, 0.17f}), {0.05f, 0.05f, 0.04f}, DC_GOLD);               // the handle (does nothing)
        // door sign. The third one was pasted in upside down.
        const vec3 sc = c + vec3(0, 3.1f, 0) + n * 0.07f;
        const std::string label = Lobby::doorLabel(d);
        if (d == Lobby::D_NIGHT) b.textCentered(label, sc, -right, vec3(0, -1, 0), 0.06f, DC_WHITE, true);
        else wtext(b, label, sc, n, old ? 0.045f : 0.06f, DC_WHITE);
        wtext(b, old ? "PRIMAL SOUL" : Horror::tagline(d), c + vec3(0, 2.62f, 0) + n * 0.07f, n, 0.03f, DC_AMBER);
    }
    wtext(b, "HORRER GAMES", {300.0f, 5.5f, Z0 + 0.05f}, {0, 0, 1}, 0.12f, DC_RUBY);
    wtext(b, "(5 GAMES) (MORE SOON)", {300.0f, 4.95f, Z0 + 0.05f}, {0, 0, 1}, 0.045f, DC_WHITE);
    wtext(b, "WELCOM TO THE GAME", {300.0f, 3.6f, Z1 - 0.05f}, {0, 0, -1}, 0.09f, DC_AMBER);
    wtext(b, "VERSION 0.0.3", {300.0f, 2.8f, Z1 - 0.05f}, {0, 0, -1}, 0.05f, DC_WHITE);
    wtext(b, "EXIT", {290.0f, 3.2f, Z1 - 0.05f}, {0, 0, -1}, 0.1f, DC_GREEN);   // there is no exit

    // ---- patch notes, on the east wall ----
    b.box({X1 - 0.05f, 2.2f, 7.5f}, {0.04f, 1.2f, 2.2f}, 0, DC_BOARD);
    const char* const notes[] = {"PATCH NOTES V0.0.3", "- ADDED 5 GAMES", "- FIXED THE BUG (NOT REALLY)", "- REMOVED THE OTHER STUFF", "- MADE THE NPC TALK", "TODO: SOUND, TEXTURES,", "      FRIENDS"};
    for (int i = 0; i < 7; ++i) wtext(b, notes[i], {X1 - 0.1f, 3.1f - 0.34f * i, 7.5f}, {-1, 0, 0}, i == 0 ? 0.045f : 0.028f, i == 0 ? DC_YELLOW : DC_WHITE);

    // ---- the mirror and the free hats on the west wall ----
    const float mz = 2.3f, my = 1.9f, mh = 1.5f;
    b.box({X0 + 0.05f, my + mh + 0.1f, 0}, {0.05f, 0.1f, mz + 0.2f}, 0, DC_GOLD);
    b.box({X0 + 0.05f, my - mh - 0.1f, 0}, {0.05f, 0.1f, mz + 0.2f}, 0, DC_GOLD);
    b.box({X0 + 0.05f, my, -mz - 0.1f}, {0.05f, mh, 0.1f}, 0, DC_GOLD);
    b.box({X0 + 0.05f, my, mz + 0.1f}, {0.05f, mh, 0.1f}, 0, DC_GOLD);
    wtext(b, "MIRROR", {X0 + 0.07f, 4.1f, 0}, {1, 0, 0}, 0.07f, DC_YELLOW);
    wtext(b, "FREE HATS", {X0 + 0.07f, 3.65f, -5.0f}, {1, 0, 0}, 0.05f, DC_PINK);
    wtext(b, "(NOT A SHOP)", {X0 + 0.07f, 3.3f, -5.0f}, {1, 0, 0}, 0.03f, DC_WHITE);
    static const char* const hatNames[COS_COUNT] = {"NONE", "HELMET", "TOP HAT", "CROWN", "EARS"};
    for (int i = 0; i < COS_COUNT; ++i) {
        const vec3 p = pedestalPos(i);
        slab(b, {p.x - 0.3f, 0, p.z - 0.3f}, {p.x + 0.3f, 1.0f, p.z + 0.3f}, DC_WOOD);
        wtext(b, hatNames[i], {p.x + 0.31f, 0.7f, p.z}, {1, 0, 0}, 0.02f, DC_WHITE);
    }
    // the missing texture: a pink-and-black checker where somebody forgot to link the file
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 4; ++j)
            b.quad({X0 + 0.02f, 0.5f + 0.5f * j, 9.0f + 0.5f * i}, {X0 + 0.02f, 1.0f + 0.5f * j, 9.0f + 0.5f * i}, {X0 + 0.02f, 1.0f + 0.5f * j, 9.5f + 0.5f * i}, {X0 + 0.02f, 0.5f + 0.5f * j, 9.5f + 0.5f * i}, (i + j) % 2 ? DC_BLACK : DC_MAGENTA);
    wtext(b, "TEXTURE NOT FOUND", {X0 + 0.04f, 2.8f, 10.5f}, {1, 0, 0}, 0.03f, DC_WHITE);

    // ---- the centre: a welcome mat made of two decals on the same plane (they fight), the DO NOT PRESS button ----
    b.quad({298.5f, 0.004f, 11.0f}, {298.5f, 0.004f, 12.6f}, {301.5f, 0.004f, 12.6f}, {301.5f, 0.004f, 11.0f}, DC_RED);
    b.quad({298.9f, 0.004f, 11.2f}, {298.9f, 0.004f, 12.8f}, {302.0f, 0.004f, 12.8f}, {302.0f, 0.004f, 11.2f}, DC_ORANGE);
    b.textCentered("WELCOME", {300.2f, 0.004f, 11.9f}, {1, 0, 0}, {0, 0, -1}, 0.07f, DC_YELLOW, true);
    slab(b, {292.0f, 0, 4.0f}, {293.0f, 0.9f, 5.0f}, DC_IRON);
    b.cylinder(at({292.5f, 0.96f, 4.5f}), 0.2f, 0.06f, 12, DC_RED, true);
    b.box({292.5f, 1.45f, 3.5f}, {0.5f, 0.2f, 0.01f}, 0, DC_BLACK);
    wtext(b, "DO NOT PRESS", {292.5f, 1.45f, 3.49f}, {0, 0, -1}, 0.03f, DC_RED);
    // the hole, with a cone and an apologetic sign
    for (int k = 0; k < 4; ++k) {
        const float cx = k % 2 ? 311.6f : 308.4f, cz = k < 2 ? 8.4f : 10.6f;
        b.pyramid(at({cx, 0, cz}), {0.18f, 0.18f}, 0.55f, DC_ORANGE);
    }
    b.textCentered("PLS DONT", {310.5f, 0.004f, 6.9f}, {1, 0, 0}, {0, 0, -1}, 0.07f, DC_RED, true);
    // a table with nothing on it
    slab(b, {304.0f, 0.7f, -1.0f}, {306.0f, 0.78f, 1.0f}, DC_WOOD);
    for (int i = 0; i < 4; ++i) slab(b, {304.05f + 1.85f * (i % 2), 0, -0.95f + 1.85f * (i / 2)}, {304.15f + 1.85f * (i % 2), 0.7f, -0.85f + 1.85f * (i / 2)}, DC_WOOD_DARK);
    // the NPC (static parts): a blocky body with its arms stuck straight out
    {
        const vec3 p(295.0f, 0, 1.5f);
        b.box(p + vec3(-0.12f, 0.45f, 0), {0.09f, 0.45f, 0.09f}, 0, DC_NAVY);
        b.box(p + vec3(0.12f, 0.45f, 0), {0.09f, 0.45f, 0.09f}, 0, DC_NAVY);
        b.box(p + vec3(0, 1.2f, 0), {0.22f, 0.35f, 0.12f}, 0, DC_ORANGE);
        b.box(p + vec3(-0.65f, 1.45f, 0), {0.45f, 0.06f, 0.06f}, 0, DC_BONE);   // T-pose
        b.box(p + vec3(0.65f, 1.45f, 0), {0.45f, 0.06f, 0.06f}, 0, DC_BONE);
    }
    solidPos_ = b.collisionPositions();
    solidIdx_ = b.collisionIndices();
    collisionDirty_ = true;
}

void Lobby::buildDynamic(DecorMesh& out, const vec3& eye, float time) const {
    DecorBuilder b(&out);
    // the doors glow while you stand in them, a star over those you have beaten
    for (int d = 0; d < D_COUNT; ++d) {
        const bool old = d == D_OLD;
        const vec3 p = doorPos(d);
        if (charge_[d] > 0) {
            const float h = 2.4f * charge_[d];
            if (old) b.box({X1 - 0.5f, h * 0.5f, p.z}, {0.02f, h * 0.5f, 0.9f}, 0, DC_WHITE, true);
            else b.box({p.x, h * 0.5f, Z0 + 0.55f}, {0.9f, h * 0.5f, 0.02f}, 0, DC_WHITE, true);
        }
        if (beaten_ & (1u << d)) {
            const vec3 s = old ? vec3(X1 - 0.3f, 2.9f, p.z + 1.0f) : vec3(p.x + 1.2f, 2.9f, Z0 + 0.3f);
            b.gem(at(s) * glm::rotate(glm::mat4(1.0f), time * 2.0f, vec3(0, 1, 0)), 0.14f, DC_GOLD, true);
        }
    }
    // the banner above the doors
    if (bannerClock_ > 0 && !banner_.empty()) {
        for (size_t i = 0; i < banner_.size(); ++i) wtext(b, banner_[i], {300.0f, 4.35f - 0.5f * (float)i, Z0 + 0.1f}, {0, 0, 1}, 0.06f, i == 0 ? DC_YELLOW : DC_WHITE);
    }
    // the hats spin on their plinths; a red X for the bare head
    for (int i = 0; i < COS_COUNT; ++i) {
        const vec3 p = pedestalPos(i);
        const bool worn = cosmetic_ == i;
        for (int k = 0; k < 8; ++k) {
            const float a = k * kPi * 0.25f + time * (worn ? 2.0f : 0.0f);
            b.box({p.x + std::cos(a) * 0.36f, 1.01f, p.z + std::sin(a) * 0.36f}, {0.03f, 0.012f, 0.03f}, a, worn ? DC_YELLOW : DC_STONE, worn);
        }
        if (i > 0) {
            const glm::mat4 f = at({p.x, 1.2f + 0.05f * std::sin(time * 2.0f + i), p.z}) * glm::rotate(glm::mat4(1.0f), time * 1.1f + i, vec3(0, 1, 0));
            Hub::addCosmetic(b, i, f, 1.5f);
        } else {
            for (int s : {-1, 1}) b.boxM(at({p.x, 1.2f, p.z}) * glm::rotate(glm::mat4(1.0f), s * 0.785f, vec3(0, 0, 1)), {0.2f, 0.025f, 0.025f}, DC_RED, true);
        }
    }
    // the NPC's head follows you, and it says its lines (one at a time, over and over)
    {
        const vec3 p(295.0f, 0, 1.5f);
        const vec3 to = eye - p;
        const float yaw = std::atan2(to.x, to.z);
        const glm::mat4 m = at(p + vec3(0, 1.85f, 0)) * glm::rotate(glm::mat4(1.0f), yaw, vec3(0, 1, 0));
        b.boxM(m, {0.17f, 0.17f, 0.17f}, DC_BONE);
        b.boxM(m * at({-0.07f, 0.03f, 0.175f}), {0.03f, 0.03f, 0.01f}, DC_BLACK);
        b.boxM(m * at({0.07f, 0.03f, 0.175f}), {0.03f, 0.03f, 0.01f}, DC_BLACK);
        b.boxM(m * at({0, -0.07f, 0.175f}), {0.06f, 0.012f, 0.01f}, DC_BLACK);
        const vec3 n = glm::normalize(vec3(to.x, 0, to.z) + vec3(1e-4f, 0, 0));
        wtext(b, "NPC", p + vec3(0, 2.25f, 0), n, 0.03f, DC_GREEN);
        wtext(b, kNpcLines[((int)(time / 4.0f)) % kNpcLineCount], p + vec3(0, 2.6f, 0) + n * 0.1f, n, 0.028f, DC_WHITE);
    }
    // the crate that sinks through the floor and pops back up
    {
        const float k = std::fmod(time, 7.0f) / 7.0f;
        const float y = 1.6f - 2.2f * k;
        b.box({305.0f, y, 5.0f}, {0.4f, 0.4f, 0.4f}, time * 0.2f, DC_WOOD, false);
        b.box({305.0f, y, 5.0f}, {0.42f, 0.04f, 0.42f}, time * 0.2f, DC_WOOD_DARK, false);
    }
    // the dead panel flickers
    if (hash((int)(time * 9.0f)) > 0.45f) b.box({297.0f, H - 0.03f, 6.0f}, {1.2f, 0.03f, 0.35f}, 0, DC_WHITE, true);
    // pressing the button: garbage everywhere
    if (glitch_ > 0) {
        const int frame = (int)(time * 14.0f);
        for (int i = 0; i < 26; ++i) {
            const int s = frame * 53 + i * 17;
            const vec3 p(X0 + 1.0f + hash(s) * 34.0f, 0.2f + hash(s + 1) * 4.5f, Z0 + 1.0f + hash(s + 2) * 26.0f);
            b.box(p, vec3(0.1f + hash(s + 3) * 0.7f, 0.1f + hash(s + 4) * 0.5f, 0.1f + hash(s + 5) * 0.7f), hash(s + 6) * 3.0f, (int)(hash(s + 7) * (DC_COUNT - 1)), hash(s + 8) > 0.5f);
        }
    }
}
