#include "lobby.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/enemies.h"
#include "world/hub.h"
#include "world/profile.h"

namespace {
constexpr float kPadR = 0.95f;
constexpr float kPi = 3.14159265f;
const char* const kTrackNames[Lobby::kTracks] = {"OPENING", "FRIENDLY", "MENU", "RUINS", "BATTLE", "BOSS", "GLOWMERE", "FINALE"};
const char* const kCosLabels[COS_COUNT] = {"NOTHING", "HELMET", "TOP HAT", "CROWN", "EARS"};
const int kPadColors[Lobby::PAD_COUNT] = {DC_GOLD, DC_GREEN, DC_RED, DC_VIOLET};
const char* const kPadNames[Lobby::PAD_COUNT] = {"PRIMAL SOUL", "SNAPPY'S CLASS", "BOSS RUSH", "REMATCH HALL"};

glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
// text on a wall: `normal` points toward the reader
void wtext(DecorBuilder& b, const std::string& s, glm::vec3 c, glm::vec3 normal, float px, int color) {
    b.textCentered(s, c, glm::cross(glm::vec3(0, 1, 0), normal), glm::vec3(0, 1, 0), px, color, true);
}
// a black screen with a glowing border on a wall
void screen(DecorBuilder& b, glm::vec3 c, glm::vec3 normal, float w, float h, int border) {
    const glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), normal), up(0, 1, 0);
    b.boxM(basis(c, right, up), {w * 0.5f + 0.06f, h * 0.5f + 0.06f, 0.012f}, border, true);
    b.boxM(basis(c + normal * 0.013f, right, up), {w * 0.5f, h * 0.5f, 0.012f}, DC_BLACK, false);
}
glm::mat4 at(glm::vec3 p) { return glm::translate(glm::mat4(1.0f), p); }
// a pipe along x or z
void pipe(DecorBuilder& b, glm::vec3 c, float halfLen, bool alongX, float r, int color) {
    const glm::mat4 m = at(c) * (alongX ? glm::rotate(glm::mat4(1.0f), kPi * 0.5f, glm::vec3(0, 0, 1)) : glm::rotate(glm::mat4(1.0f), kPi * 0.5f, glm::vec3(1, 0, 0)));
    b.cylinder(m, r, halfLen, 8, color);
}
struct Rng {
    uint32_t s;
    float next() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * next(); }
};
}  // namespace

const char* Lobby::trackName(int i) { return kTrackNames[std::clamp(i, 0, kTracks - 1)]; }

void Lobby::init(const LobbyLayout& layout) {
    L_ = layout;
    events_.clear();
    clock_ = cooldown_ = bannerClock_ = 0;
    lock_ = 0;
    for (float& c : charge_) c = 0;
    pad_ = cosmeticPicked_ = -1;
    track_ = -1;
    for (auto& r : near_)
        for (bool& n : r) n = false;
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

int Lobby::roomOf(const glm::vec3& p) const {
    for (int i = 0; i < LobbyLayout::kRooms; ++i)
        if (p.x > L_.min[i].x && p.x < L_.max[i].x && p.z > L_.min[i].z && p.z < L_.max[i].z) return i;
    if (p.x > 255.0f) return 0;
    return -1;
}

glm::vec3 Lobby::padPos(int pad) const { return {L_.max[2].x - 5.0f, 0.0f, -6.3f + 4.2f * pad}; }
glm::vec3 Lobby::pedestalPos(int c) const { return {L_.min[1].x + 3.0f + 2.3f * c, 1.3f, L_.min[1].z + 1.1f}; }
glm::vec3 Lobby::discPos(int t) const { return {L_.min[3].x + 2.5f + 1.9f * t, 2.2f, L_.min[3].z + 0.95f}; }

MirrorSetup Lobby::mirror() const {
    MirrorSetup m;
    m.enabled = true;
    m.center = {L_.min[1].x + 0.03f, 1.9f, 0.0f};
    m.right = {0, 0, 1};
    m.up = {0, 1, 0};
    m.normal = {1, 0, 0};
    m.halfW = 2.3f;
    m.halfH = 1.5f;
    return m;
}

void Lobby::update(float dt, const HandIn hands[2], const glm::vec3& head) {
    clock_ += dt;
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    lock_ = std::max(0.0f, lock_ - dt);
    bannerClock_ = std::max(0.0f, bannerClock_ - dt);
    // the pads: stand on one and it charges
    for (int p = 0; p < PAD_COUNT; ++p) {
        const glm::vec3 c = padPos(p);
        const bool on = lock_ <= 0 && cooldown_ <= 0 && glm::length(glm::vec2(head.x - c.x, head.z - c.z)) < kPadR && head.y < 2.6f && head.y > -0.5f;
        const float before = charge_[p];
        charge_[p] = on ? std::min(1.0f, charge_[p] + dt / 1.1f) : std::max(0.0f, charge_[p] - dt * 1.5f);
        if (on && before <= 0.0f && charge_[p] > 0.0f) emit(StoryEvent::Sfx, SND_SELECT, 1.2f, 0.6f);
        if (on && before < 0.5f && charge_[p] >= 0.5f) emit(StoryEvent::Sfx, SND_SELECT, 1.6f, 0.6f);
        if (charge_[p] >= 1.0f) {
            pad_ = p;
            charge_[p] = 0;
            cooldown_ = 3.0f;
            emit(StoryEvent::Sfx, SND_CONFIRM, 1.0f);
            emit(StoryEvent::Haptic, -1, 0.6f);
        }
    }
    // things you touch with a hand: cosmetic pedestals (slots 0..4) and jukebox discs (slots 5..12)
    for (int h = 0; h < 2; ++h) {
        if (!hands[h].active) continue;
        for (int slot = 0; slot < COS_COUNT + kTracks; ++slot) {
            const glm::vec3 p = slot < COS_COUNT ? pedestalPos(slot) : discPos(slot - COS_COUNT);
            const bool in = glm::distance(hands[h].pos, p) < (slot < COS_COUNT ? 0.38f : 0.34f);
            const bool fresh = in && !near_[h][slot];
            near_[h][slot] = in;
            if (!fresh) continue;
            if (slot < COS_COUNT) {
                cosmeticPicked_ = slot;
                cosmetic_ = slot;
                emit(StoryEvent::Sfx, slot == 0 ? SND_BACK : SND_CONFIRM, 1.0f);
            } else {
                track_ = slot - COS_COUNT;
                emit(StoryEvent::Music, track_);
                emit(StoryEvent::Sfx, SND_SELECT, 1.3f);
            }
            emit(StoryEvent::Haptic, h, 0.5f);
        }
    }
}

bool Lobby::takeCollision(std::vector<glm::vec3>& p, std::vector<uint32_t>& idx) {
    if (!collisionDirty_) return false;
    collisionDirty_ = false;
    p = solidPos_;
    idx = solidIdx_;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Static scenery
// ---------------------------------------------------------------------------------------------------------------------
void Lobby::buildStatic(DecorMesh& out) {
    DecorBuilder b(&out);
    DecorMesh colScratch;
    DecorBuilder cb(&colScratch);
    Rng rng{777u};
    const glm::vec3 C = L_.spawn;
    const float dw = L_.doorHalfW, dh = L_.doorH;

    // ============================ THE CORE (hub) ============================
    {
        const glm::vec3 lo = L_.min[0], hi = L_.max[0];
        const float H = hi.y - lo.y;
        // floor: concentric plates with glowing seams, like the inside of a machine
        const float radii[7] = {9.1f, 8.8f, 6.5f, 6.25f, 3.5f, 3.25f, 1.7f};
        const int cols[7] = {DC_CYAN, DC_IRON, DC_CYAN, DC_NAVY, DC_ORANGE, DC_IRON, DC_CYAN};
        for (int i = 0; i < 7; ++i) {
            const float top = 0.02f + 0.004f * i;
            b.cylinder(at({C.x, top - 0.01f, C.z}), radii[i], 0.01f, 48, cols[i], cols[i] == DC_CYAN || cols[i] == DC_ORANGE);
        }
        for (int i = 0; i < 24; ++i) {   // tick marks between the rings
            const float a = i * kPi * 2.0f / 24.0f;
            b.box({C.x + std::cos(a) * 4.9f, 0.04f, C.z + std::sin(a) * 4.9f}, {0.35f, 0.008f, 0.04f}, -a, i % 2 ? DC_CYAN : DC_SKY, true);
        }
        for (int i = 0; i < 8; ++i) {    // the core eye: an eight-pointed star in the middle
            const float a = i * kPi / 4.0f;
            b.box({C.x + std::cos(a) * 0.9f, 0.045f, C.z + std::sin(a) * 0.9f}, {0.8f, 0.008f, 0.07f}, -a, i % 2 ? DC_WHITE : DC_CYAN, true);
        }
        // spokes of light toward the three doors
        for (int s : {-1, 1}) b.box({C.x + s * 6.6f, 0.03f, C.z}, {3.2f, 0.008f, 0.14f}, 0.0f, s < 0 ? DC_PINK : DC_ORANGE, true);
        b.box({C.x, 0.03f, C.z - 6.6f}, {0.14f, 0.008f, 3.2f}, 0.0f, DC_VIOLET, true);
        // hazard-striped threshold in front of each door
        for (int i = 0; i < 6; ++i) {
            const int col = i % 2 ? DC_YELLOW : DC_BLACK;
            for (int s : {-1, 1}) b.box({C.x + s * 9.35f, 0.03f, C.z - dw + 0.27f + i * 0.53f}, {0.3f, 0.008f, 0.26f}, 0.0f, col);
            b.box({C.x - dw + 0.27f + i * 0.53f, 0.03f, lo.z + 0.65f}, {0.26f, 0.008f, 0.3f}, 0.0f, col);
        }
        // wall panels: dark plates with glowing edges, and neon at the base
        for (int side = 0; side < 4; ++side) {
            const bool xWall = side < 2;
            for (int seg = 0; seg < 2; ++seg) {
                for (int i = 0; i < 3; ++i) {
                    const float along = (seg == 0 ? -1.0f : 1.0f) * (3.9f + 1.9f * i + 1.0f);
                    if (xWall) {
                        const float x = side == 0 ? lo.x + 0.03f : hi.x - 0.03f, n = side == 0 ? 1.0f : -1.0f;
                        if (std::fabs(along) < dw + 0.9f) continue;
                        screen(b, {x, 3.9f, C.z + along}, {n, 0, 0}, 1.5f, 3.4f, i % 2 ? DC_CYAN : DC_SKY);
                        b.box({x + n * 0.03f, 3.9f, C.z + along}, {0.01f, 0.03f, 0.5f}, 0.0f, DC_CYAN, true);
                    } else if (side == 3) {
                        screen(b, {C.x + along, 3.9f, hi.z - 0.03f}, {0, 0, -1}, 1.5f, 3.4f, i % 2 ? DC_CYAN : DC_SKY);
                    } else if (std::fabs(along) > dw + 0.9f) {
                        screen(b, {C.x + along, 3.9f, lo.z + 0.03f}, {0, 0, 1}, 1.5f, 3.4f, i % 2 ? DC_CYAN : DC_SKY);
                    }
                }
            }
        }
        for (int side = 0; side < 4; ++side) {   // neon strips along the base, broken by the doorways
            const bool xWall = side < 2;
            for (int seg = -1; seg <= 1; seg += 2) {
                const float from = dw + 0.2f, to = 9.8f;
                const float mid = seg * (from + to) * 0.5f, half = (to - from) * 0.5f;
                if (xWall) b.box({side == 0 ? lo.x + 0.04f : hi.x - 0.04f, 0.12f, C.z + mid}, {0.03f, 0.04f, half}, 0.0f, DC_CYAN, true);
                else if (side == 3 || true) b.box({C.x + mid, 0.12f, side == 2 ? lo.z + 0.04f : hi.z - 0.04f}, {half, 0.04f, 0.03f}, 0.0f, DC_CYAN, true);
            }
        }
        // ceiling: a great ring of light, two smaller ones, and radiating ribs
        b.cylinder(at({C.x, hi.y - 0.02f, C.z}), 7.2f, 0.02f, 48, DC_WHITE, true);
        b.cylinder(at({C.x, hi.y - 0.045f, C.z}), 6.9f, 0.02f, 48, DC_IRON);
        b.cylinder(at({C.x, hi.y - 0.07f, C.z}), 4.0f, 0.02f, 40, DC_ORANGE, true);
        b.cylinder(at({C.x, hi.y - 0.095f, C.z}), 3.7f, 0.02f, 40, DC_IRON);
        for (int i = 0; i < 12; ++i) {
            const float a = i * kPi / 6.0f;
            b.box({C.x + std::cos(a) * 5.4f, hi.y - 0.12f, C.z + std::sin(a) * 5.4f}, {3.4f, 0.04f, 0.07f}, -a, DC_IRON);
        }
        // pipes and cable runs along the walls, with glowing joints
        for (int row = 0; row < 3; ++row) {
            const float y = 7.1f + 0.55f * row;
            pipe(b, {C.x, y, lo.z + 0.18f}, 9.8f, true, 0.12f, row == 1 ? DC_STONE : DC_IRON);
            pipe(b, {C.x, y, hi.z - 0.18f}, 9.8f, true, 0.12f, row == 1 ? DC_STONE : DC_IRON);
            pipe(b, {lo.x + 0.18f, y, C.z}, 9.8f, false, 0.12f, row == 1 ? DC_STONE : DC_IRON);
            pipe(b, {hi.x - 0.18f, y, C.z}, 9.8f, false, 0.12f, row == 1 ? DC_STONE : DC_IRON);
            for (int j = 0; j < 7; ++j) {
                const float u = lo.x + 1.5f + j * 2.8f;
                b.box({u, y, lo.z + 0.18f}, {0.05f, 0.16f, 0.16f}, 0.0f, row == 1 ? DC_ORANGE : DC_CYAN, true);
                b.box({u, y, hi.z - 0.18f}, {0.05f, 0.16f, 0.16f}, 0.0f, row == 1 ? DC_ORANGE : DC_CYAN, true);
                const float w = lo.z + 1.5f + j * 2.8f;
                b.box({lo.x + 0.18f, y, w}, {0.16f, 0.16f, 0.05f}, 0.0f, row == 1 ? DC_ORANGE : DC_CYAN, true);
                b.box({hi.x - 0.18f, y, w}, {0.16f, 0.16f, 0.05f}, 0.0f, row == 1 ? DC_ORANGE : DC_CYAN, true);
            }
        }
        // corner pillars (solid) and a ring of slim light columns around the core
        for (int sx : {-1, 1})
            for (int sz : {-1, 1}) {
                const glm::vec3 p(C.x + sx * 9.0f, H * 0.5f, C.z + sz * 9.0f);
                b.box(p, {0.55f, H * 0.5f, 0.55f}, 0.0f, DC_IRON);
                cb.box(p, {0.55f, H * 0.5f, 0.55f}, 0.0f, DC_IRON, false, true);
                for (int k = 0; k < 4; ++k) b.box(p + glm::vec3(-sx * 0.56f, 0.0f, 0) * (k % 2 ? 0.0f : 1.0f) + glm::vec3(0, 0, -sz * 0.56f) * (k % 2 ? 1.0f : 0.0f) + glm::vec3(0, -H * 0.5f + 1.0f + 2.0f * k, 0), {0.06f, 0.18f, 0.06f}, 0.0f, k % 2 ? DC_ORANGE : DC_CYAN, true);
            }
        for (int i = 0; i < 8; ++i) {
            const float a = i * kPi / 4.0f + kPi / 8.0f;
            const glm::vec3 p(C.x + std::cos(a) * 3.0f, 0, C.z + std::sin(a) * 3.0f);
            b.box(p + glm::vec3(0, 4.3f, 0), {0.03f, 4.3f, 0.03f}, 0.0f, DC_CYAN, true);
            b.box(p + glm::vec3(0, 0.1f, 0), {0.14f, 0.1f, 0.14f}, 0.0f, DC_IRON);
            b.box(p + glm::vec3(0, 8.6f, 0), {0.14f, 0.1f, 0.14f}, 0.0f, DC_IRON);
        }
        // door frames and the signs above them
        struct DoorSign { glm::vec3 c, n; const char* text; int color; };
        const DoorSign signs[3] = {{{lo.x + 0.04f, dh + 0.55f, C.z}, {1, 0, 0}, "< WARDROBE", DC_PINK},
                                   {{hi.x - 0.04f, dh + 0.55f, C.z}, {-1, 0, 0}, "MODE HALL >", DC_ORANGE},
                                   {{C.x, dh + 0.55f, lo.z + 0.04f}, {0, 0, 1}, "^ GALLERY", DC_VIOLET}};
        for (const DoorSign& s : signs) {
            const glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), s.n), up(0, 1, 0);
            b.boxM(basis(s.c + s.n * 0.02f - right * (dw + 0.08f) + up * (-dh - 0.55f + dh * 0.5f), right, up), {0.08f, dh * 0.5f + 0.08f, 0.03f}, s.color, true);
            b.boxM(basis(s.c + s.n * 0.02f + right * (dw + 0.08f) + up * (-dh - 0.55f + dh * 0.5f), right, up), {0.08f, dh * 0.5f + 0.08f, 0.03f}, s.color, true);
            b.boxM(basis(s.c + s.n * 0.02f - up * 0.55f + up * 0.0f + up * (0.0f), right, up), {dw + 0.16f, 0.07f, 0.03f}, s.color, true);
            screen(b, s.c + s.n * 0.02f, s.n, 3.3f, 0.7f, s.color);
            wtext(b, s.text, s.c + s.n * 0.04f, s.n, 0.045f, s.color);
        }
        // the title on the south wall, and a how-to-play board either side
        screen(b, {C.x, 5.2f, hi.z - 0.04f}, {0, 0, -1}, 8.2f, 2.1f, DC_CYAN);
        wtext(b, "PRIMAL SOUL", {C.x, 5.55f, hi.z - 0.07f}, {0, 0, -1}, 0.115f, DC_WHITE);
        wtext(b, "THE CORE", {C.x, 4.65f, hi.z - 0.07f}, {0, 0, -1}, 0.05f, DC_SKY);
        wtext(b, "* STAY DETERMINED.", {C.x, 1.9f, hi.z - 0.07f}, {0, 0, -1}, 0.036f, DC_YELLOW);
        const std::vector<std::string> how = {"HOW TO PLAY", "", "HANDS PUSH OFF SURFACES", "THUMBSTICK: WALK IN FIGHTS", "TRIGGER: CLICK", "A: SKIP TEXT   Y: PAUSE"};
        for (int s : {-1, 1}) {
            const glm::vec3 c(C.x + s * 6.6f, 2.6f, hi.z - 0.05f);
            screen(b, c, {0, 0, -1}, 4.4f, 2.0f, DC_ORANGE);
            for (size_t i = 0; i < how.size(); ++i) wtext(b, how[i], c + glm::vec3(0, 0.8f - 0.3f * i, -0.03f), {0, 0, -1}, i == 0 ? 0.038f : 0.024f, i == 0 ? DC_ORANGE : DC_WHITE);
        }
        // hanging lamps
        for (int i = 0; i < 6; ++i) {
            const float a = i * kPi / 3.0f;
            const glm::vec3 p(C.x + std::cos(a) * 8.0f, hi.y - 1.6f, C.z + std::sin(a) * 8.0f);
            b.box(p + glm::vec3(0, 0.9f, 0), {0.012f, 0.9f, 0.012f}, 0.0f, DC_IRON);
            b.cylinder(at(p), 0.18f, 0.12f, 8, DC_AMBER, true);
        }
    }

    // ============================ THE WARDROBE ============================
    {
        const glm::vec3 lo = L_.min[1], hi = L_.max[1];
        const float zc = 0.5f * (lo.z + hi.z);
        // a rose carpet with gold edges
        b.box({0.5f * (lo.x + hi.x), 0.012f, zc}, {0.5f * (hi.x - lo.x) - 0.5f, 0.012f, 3.0f}, 0.0f, DC_RUBY);
        for (int s : {-1, 1}) b.box({0.5f * (lo.x + hi.x), 0.016f, zc + s * 3.0f}, {0.5f * (hi.x - lo.x) - 0.5f, 0.008f, 0.07f}, 0.0f, DC_GOLD, true);
        // the mirror's frame
        {
            const MirrorSetup m = mirror();
            const glm::vec3 c = m.center + glm::vec3(0.0f, 0, 0);
            b.box(c + glm::vec3(0.04f, m.halfH + 0.1f, 0), {0.05f, 0.1f, m.halfW + 0.2f}, 0.0f, DC_GOLD, true);
            b.box(c + glm::vec3(0.04f, -m.halfH - 0.1f, 0), {0.05f, 0.1f, m.halfW + 0.2f}, 0.0f, DC_GOLD, true);
            for (int s : {-1, 1}) b.box(c + glm::vec3(0.04f, 0, s * (m.halfW + 0.1f)), {0.05f, m.halfH + 0.2f, 0.1f}, 0.0f, DC_GOLD, true);
            wtext(b, "THE MIRROR", c + glm::vec3(0.07f, m.halfH + 0.55f, 0), {1, 0, 0}, 0.035f, DC_GOLD);
        }
        // pedestals along the north wall, each with its name
        for (int i = 0; i < COS_COUNT; ++i) {
            const glm::vec3 p = pedestalPos(i);
            const glm::vec3 base(p.x, 0, p.z);
            b.cylinder(at(base + glm::vec3(0, 0.45f, 0)), 0.34f, 0.45f, 12, DC_STONE);
            b.cylinder(at(base + glm::vec3(0, 0.92f, 0)), 0.4f, 0.03f, 12, DC_GOLD, true);
            cb.box(base + glm::vec3(0, 0.45f, 0), {0.34f, 0.45f, 0.34f}, 0.0f, DC_STONE, false, true);
            wtext(b, kCosLabels[i], base + glm::vec3(0, 0.45f, 0.36f), {0, 0, 1}, 0.011f, DC_WHITE);
            if (i == 0) {   // "nothing": a crossed-out stand
                b.box(base + glm::vec3(0, 1.25f, 0), {0.2f, 0.02f, 0.02f}, 0.0f, DC_RED, true, false);
            }
        }
        // tall wardrobes against the south wall
        for (int i = 0; i < 3; ++i) {
            const glm::vec3 c(lo.x + 3.0f + 3.2f * i, 1.3f, hi.z - 0.45f);
            b.box(c, {1.0f, 1.3f, 0.4f}, 0.0f, DC_WOOD);
            cb.box(c, {1.0f, 1.3f, 0.4f}, 0.0f, DC_WOOD, false, true);
            b.box(c + glm::vec3(0, 0, -0.41f), {0.02f, 1.2f, 0.01f}, 0.0f, DC_WOOD_DARK);
            for (int s : {-1, 1}) b.box(c + glm::vec3(s * 0.15f, 0, -0.42f), {0.03f, 0.1f, 0.02f}, 0.0f, DC_GOLD, true);
            b.box(c + glm::vec3(0, 1.4f, 0), {1.1f, 0.06f, 0.45f}, 0.0f, DC_WOOD_DARK);
        }
        // pendant lamps, stars on the ceiling
        for (int i = 0; i < 4; ++i) {
            const glm::vec3 p(lo.x + 2.5f + 2.8f * i, hi.y - 1.0f, zc);
            b.box(p + glm::vec3(0, 0.5f, 0), {0.01f, 0.5f, 0.01f}, 0.0f, DC_IRON);
            b.gem(at(p), 0.16f, DC_PINK, true);
        }
        for (int i = 0; i < 60; ++i) b.box({rng.range(lo.x + 0.4f, hi.x - 0.4f), hi.y - 0.015f, rng.range(lo.z + 0.4f, hi.z - 0.4f)}, {0.02f, 0.006f, 0.02f}, rng.range(0, 3), i % 3 ? DC_WHITE : DC_PINK, true);
        wtext(b, "THE WARDROBE", {hi.x - 0.04f, dh + 0.7f, zc}, {-1, 0, 0}, 0.04f, DC_PINK);
        wtext(b, "TOUCH A PEDESTAL TO WEAR IT.", {hi.x - 0.04f, dh + 0.25f, zc}, {-1, 0, 0}, 0.018f, DC_WHITE);
        wtext(b, "THE MIRROR SHOWS YOU.", {hi.x - 0.04f, dh - 0.05f, zc}, {-1, 0, 0}, 0.018f, DC_WHITE);
        b.box({lo.x + 3.0f + 4.6f, 0.012f, zc + 1.2f}, {0.7f, 0.012f, 0.7f}, 0.0f, DC_PINK, true);   // a spotlight circle in front of the mirror
        for (int i = 0; i < 12; ++i) {
            const float a = i * kPi / 6.0f;
            b.box({lo.x + 2.2f + std::cos(a) * 1.3f, 0.02f, zc + std::sin(a) * 1.3f}, {0.08f, 0.008f, 0.08f}, a, DC_GOLD, true);
        }
    }

    // ============================ THE MODE HALL ============================
    {
        const glm::vec3 lo = L_.min[2], hi = L_.max[2];
        const float zc = 0.5f * (lo.z + hi.z);
        // a long dark carpet with copper edges from the door to the pads
        b.box({0.5f * (lo.x + hi.x) - 2.0f, 0.012f, zc}, {0.5f * (hi.x - lo.x) - 3.0f, 0.012f, 1.0f}, 0.0f, DC_NAVY);
        for (int s : {-1, 1}) b.box({0.5f * (lo.x + hi.x) - 2.0f, 0.016f, zc + s * 1.0f}, {0.5f * (hi.x - lo.x) - 3.0f, 0.008f, 0.05f}, 0.0f, DC_ORANGE, true);
        for (int p = 0; p < PAD_COUNT; ++p) {
            const glm::vec3 c = padPos(p);
            const int col = kPadColors[p];
            b.cylinder(at({c.x, 0.07f, c.z}), 1.4f, 0.07f, 24, DC_IRON);
            b.cylinder(at({c.x, 0.145f, c.z}), 1.25f, 0.008f, 24, col, true);
            b.cylinder(at({c.x, 0.155f, c.z}), 1.1f, 0.008f, 24, DC_BLACK);
            b.cylinder(at({c.x, 0.165f, c.z}), 0.98f, 0.008f, 24, col, true);
            b.cylinder(at({c.x, 0.175f, c.z}), 0.9f, 0.008f, 24, DC_NAVY);
            // a lane of light from the centre line to the pad
            b.box({0.5f * (lo.x + c.x) - 1.0f, 0.02f, c.z}, {0.5f * (c.x - lo.x) - 2.4f, 0.006f, 0.04f}, 0.0f, col, true);
            for (int k = 0; k < 4; ++k) {   // four posts of light around each pad
                const float a = k * kPi * 0.5f + kPi * 0.25f;
                b.box({c.x + std::cos(a) * 1.45f, 2.0f, c.z + std::sin(a) * 1.45f}, {0.04f, 2.0f, 0.04f}, 0.0f, col, true);
                b.box({c.x + std::cos(a) * 1.45f, 0.1f, c.z + std::sin(a) * 1.45f}, {0.12f, 0.1f, 0.12f}, 0.0f, DC_IRON);
            }
            b.cylinder(at({c.x, hi.y - 0.04f, c.z}), 1.1f, 0.03f, 20, col, true);   // a spotlight above
            // the screen on the east wall
            const glm::vec3 sc(hi.x - 0.05f, 3.4f, c.z);
            screen(b, sc, {-1, 0, 0}, 3.5f, 2.8f, col);
            wtext(b, kPadNames[p], sc + glm::vec3(-0.04f, 0.95f, 0), {-1, 0, 0}, 0.034f, col);
            static const char* const desc[PAD_COUNT][3] = {{"THE MAIN ADVENTURE", "RUINS, CAVES, A THRONE.", ""},
                                                           {"SNAPPY TEACHES YOU TO", "DODGE, ACT AND SPARE.", "THE FIRST TUNNELS."},
                                                           {"THREE BOSSES. ONE LIFE BAR.", "A SHORT BREATH BETWEEN.", "NO SAVE STARS."},
                                                           {"FIGHT ANY MONSTER YOU", "HAVE MET. PRACTICE IN", "PEACE. NO CONSEQUENCES."}};
            for (int k = 0; k < 3; ++k) wtext(b, desc[p][k], sc + glm::vec3(-0.04f, 0.3f - 0.3f * k, 0), {-1, 0, 0}, 0.02f, DC_WHITE);
            wtext(b, "STAND ON THE PAD", sc + glm::vec3(-0.04f, -1.1f, 0), {-1, 0, 0}, 0.017f, DC_YELLOW);
        }
        // banners and braziers on the long walls
        for (int i = 0; i < 4; ++i) {
            const float x = lo.x + 3.0f + i * 4.6f;
            for (int side : {-1, 1}) {
                const float z = side < 0 ? lo.z + 0.04f : hi.z - 0.04f, n = side < 0 ? 1.0f : -1.0f;
                b.box({x, 4.6f, z}, {0.5f, 1.1f, 0.02f}, 0.0f, i % 2 ? DC_RUBY : DC_DEEP_PURPLE);
                b.box({x, 4.9f, z + n * 0.025f}, {0.2f, 0.2f, 0.01f}, 0.0f, DC_GOLD, true);
                b.pyramid(at({x, 3.5f, z}) * glm::rotate(glm::mat4(1.0f), kPi, glm::vec3(1, 0, 0)), {0.5f, 0.02f}, 0.3f, i % 2 ? DC_RUBY : DC_DEEP_PURPLE);
                const glm::vec3 br(x + 2.0f, 0, side < 0 ? lo.z + 0.5f : hi.z - 0.5f);
                b.box(br + glm::vec3(0, 0.4f, 0), {0.2f, 0.4f, 0.2f}, 0.0f, DC_IRON);
                b.pyramid(at(br + glm::vec3(0, 0.8f, 0)), {0.16f, 0.16f}, 0.45f, DC_ORANGE, true);
                b.pyramid(at(br + glm::vec3(0, 0.82f, 0)), {0.08f, 0.08f}, 0.5f, DC_YELLOW, true);
            }
        }
        wtext(b, "MODE HALL", {lo.x + 0.04f, dh + 0.6f, zc}, {1, 0, 0}, 0.04f, DC_ORANGE);
        wtext(b, "CHOOSE YOUR ROAD.", {lo.x + 0.04f, dh + 0.2f, zc}, {1, 0, 0}, 0.02f, DC_WHITE);
        for (int i = 0; i < 70; ++i) b.box({rng.range(lo.x + 0.4f, hi.x - 0.4f), hi.y - 0.015f, rng.range(lo.z + 0.4f, hi.z - 0.4f)}, {0.02f, 0.006f, 0.02f}, rng.range(0, 3), i % 3 ? DC_WHITE : DC_ORANGE, true);
    }

    // ============================ THE GALLERY ============================
    {
        const glm::vec3 lo = L_.min[3], hi = L_.max[3];
        const float xc = 0.5f * (lo.x + hi.x);
        // the jukebox on the north wall
        b.box({xc, 1.9f, lo.z + 0.35f}, {8.6f, 1.9f, 0.3f}, 0.0f, DC_NAVY);
        cb.box({xc, 0.6f, lo.z + 0.35f}, {8.6f, 0.6f, 0.3f}, 0.0f, DC_NAVY, false, true);
        b.box({xc, 3.9f, lo.z + 0.35f}, {8.7f, 0.08f, 0.35f}, 0.0f, DC_VIOLET, true);
        b.box({xc, 0.04f, lo.z + 0.35f}, {8.7f, 0.04f, 0.35f}, 0.0f, DC_VIOLET, true);
        wtext(b, "THE JUKEBOX", {xc, 4.5f, lo.z + 0.05f}, {0, 0, 1}, 0.06f, DC_VIOLET);
        wtext(b, "TOUCH A RECORD TO PLAY IT.", {xc, 4.1f, lo.z + 0.05f}, {0, 0, 1}, 0.02f, DC_WHITE);
        for (int i = 0; i < kTracks; ++i) {
            const glm::vec3 d = discPos(i);
            b.cylinder(at(d + glm::vec3(0, 0, -0.05f)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, glm::vec3(1, 0, 0)), 0.42f, 0.02f, 18, DC_BLACK);
            wtext(b, kTrackNames[i], d + glm::vec3(0, -0.62f, 0.12f), {0, 0, 1}, 0.0115f, DC_WHITE);
            wtext(b, std::to_string(i + 1), d + glm::vec3(0, 0.62f, 0.12f), {0, 0, 1}, 0.02f, DC_VIOLET);
        }
        // notes written on the ceiling: five staff lines and little notes
        for (int l = 0; l < 5; ++l) b.box({xc, hi.y - 0.02f, lo.z + 3.0f + l * 0.35f}, {8.5f, 0.008f, 0.015f}, 0.0f, DC_VIOLET, true);
        for (int i = 0; i < 16; ++i) b.box({xc - 8.0f + i * 1.0f, hi.y - 0.025f, lo.z + 3.0f + 0.35f * (int)(rng.next() * 5.0f)}, {0.07f, 0.01f, 0.05f}, 0.0f, DC_YELLOW, true);
        // a dark runner with glowing notes, statue pedestals along both walls
        b.box({xc, 0.012f, 0.5f * (lo.z + hi.z) + 2.0f}, {1.2f, 0.012f, 5.6f}, 0.0f, DC_DEEP_PURPLE);
        for (int s : {-1, 1}) b.box({xc + s * 1.2f, 0.016f, 0.5f * (lo.z + hi.z) + 2.0f}, {0.04f, 0.008f, 5.6f}, 0.0f, DC_VIOLET, true);
        for (int i = 0; i < EN_COUNT; ++i) {
            const bool left = i < 5;
            const float x = left ? lo.x + 1.9f : hi.x - 1.9f;
            const float z = lo.z + 3.3f + 2.2f * (left ? i : i - 5);
            b.box({x, 0.25f, z}, {0.55f, 0.25f, 0.55f}, 0.0f, DC_STONE);
            cb.box({x, 0.25f, z}, {0.55f, 0.25f, 0.55f}, 0.0f, DC_STONE, false, true);
            b.box({x, 0.52f, z}, {0.6f, 0.02f, 0.6f}, 0.0f, DC_VIOLET, true);
            wtext(b, std::to_string(i + 1), {x + (left ? 0.57f : -0.57f), 0.25f, z}, {left ? 1.0f : -1.0f, 0, 0}, 0.012f, DC_VIOLET);
        }
        wtext(b, "THE GALLERY", {xc, dh + 0.6f, hi.z - 0.04f}, {0, 0, -1}, 0.04f, DC_VIOLET);
        wtext(b, "MONSTERS YOU HAVE MET STAND HERE.", {xc, dh + 0.2f, hi.z - 0.04f}, {0, 0, -1}, 0.017f, DC_WHITE);
        for (int i = 0; i < 6; ++i) {
            const glm::vec3 p(lo.x + 3.0f + 2.5f * i, hi.y - 1.2f, 0.5f * (lo.z + hi.z) + 2.0f);
            b.box(p + glm::vec3(0, 0.6f, 0), {0.01f, 0.6f, 0.01f}, 0.0f, DC_IRON);
            b.gem(at(p), 0.14f, DC_VIOLET, true);
        }
    }

    solidPos_ = cb.collisionPositions();
    solidIdx_ = cb.collisionIndices();
    collisionDirty_ = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The parts that move
// ---------------------------------------------------------------------------------------------------------------------
void Lobby::buildDynamic(DecorMesh& out, const glm::vec3& eye, float time, uint32_t seenMask) const {
    DecorBuilder b(&out);
    const int room = roomOf(eye);
    const glm::vec3 C = L_.spawn;
    if (room == 0) {
        // three rings of light turning around the core, each with glowing nodes
        for (int r = 0; r < 3; ++r) {
            const float R = 2.2f + 1.1f * r, y = 1.6f + 2.6f * r;
            const float spin = time * (0.5f + 0.3f * r) * (r % 2 ? -1.0f : 1.0f);
            const int n = 14 + 4 * r;
            for (int i = 0; i < n; ++i) {
                const float a = spin + i * kPi * 2.0f / n;
                const bool node = i % 4 == 0;
                b.box({C.x + std::cos(a) * R, y, C.z + std::sin(a) * R}, node ? glm::vec3(0.1f, 0.1f, 0.1f) : glm::vec3(0.18f, 0.02f, 0.02f), -a + kPi * 0.5f, node ? (r == 1 ? DC_ORANGE : DC_WHITE) : DC_CYAN, true);
            }
        }
        // pulses of light running out along the spokes
        for (int i = 0; i < 3; ++i) {
            const float u = std::fmod(time * 0.5f + i * 0.33f, 1.0f);
            const float d = 3.6f + 5.5f * u;
            b.box({C.x - d, 0.05f, C.z}, {0.25f, 0.006f, 0.1f}, 0.0f, DC_WHITE, true);
            b.box({C.x + d, 0.05f, C.z}, {0.25f, 0.006f, 0.1f}, 0.0f, DC_WHITE, true);
            b.box({C.x, 0.05f, C.z - d}, {0.1f, 0.006f, 0.25f}, 0.0f, DC_WHITE, true);
        }
        // motes rising like sparks from a machine
        for (int i = 0; i < 30; ++i) {
            const float u = std::fmod(time * (0.06f + 0.015f * (i % 5)) + i * 0.0333f, 1.0f);
            const float a = i * 2.399f + time * 0.2f, rr = 1.0f + std::fmod(i * 0.37f, 1.0f) * 7.5f;
            b.box({C.x + std::cos(a) * rr, 0.2f + 8.2f * u, C.z + std::sin(a) * rr}, glm::vec3(0.015f * (1.0f - u) + 0.006f), time + i, i % 3 ? DC_CYAN : DC_ORANGE, true);
        }
    }
    if ((room == 0 || room == 2) && bannerClock_ > 0 && !banner_.empty()) {
            const glm::vec3 c = room == 0 ? glm::vec3(C.x, 5.2f, C.z) : glm::vec3(L_.min[2].x + 6.0f, 4.6f, 0.0f);
            glm::vec3 n = eye - c;
            n.y = 0;
            n = glm::length(n) > 1e-3f ? glm::normalize(n) : glm::vec3(0, 0, 1);
            const glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), n), up(0, 1, 0);
            float w = 0;
            for (const std::string& l : banner_) w = std::max(w, DecorBuilder::textWidth(l, 0.035f));
            const float h = banner_.size() * 0.4f + 0.3f;
            b.boxM(basis(c, right, up), {w * 0.5f + 0.25f, h * 0.5f + 0.06f, 0.012f}, DC_YELLOW, true);
            b.boxM(basis(c + n * 0.013f, right, up), {w * 0.5f + 0.2f, h * 0.5f, 0.012f}, DC_BLACK, false);
            for (size_t i = 0; i < banner_.size(); ++i) b.textCentered(banner_[i], c + n * 0.03f + up * (h * 0.5f - 0.35f - 0.4f * (float)i), right, up, 0.035f, i == 0 ? DC_YELLOW : DC_WHITE, true);
    }
    if (room == 1) {
        const glm::vec3 lo = L_.min[1];
        (void)lo;
        for (int i = 0; i < COS_COUNT; ++i) {
            const glm::vec3 p = pedestalPos(i);
            const bool worn = cosmetic_ == i;
            // a ring of light that is lit for the cosmetic you wear
            for (int k = 0; k < 10; ++k) {
                const float a = k * kPi * 0.2f + time * (worn ? 2.0f : 0.4f);
                b.box({p.x + std::cos(a) * 0.4f, 0.98f, p.z + std::sin(a) * 0.4f}, {0.03f, 0.012f, 0.03f}, a, worn ? DC_YELLOW : DC_STONE, worn);
            }
            if (i > 0) {   // the cosmetic itself, spinning and bobbing over its pedestal
                const glm::mat4 f = at({p.x, 1.1f + 0.06f * std::sin(time * 2.0f + i), p.z}) * glm::rotate(glm::mat4(1.0f), time * 1.1f + i, glm::vec3(0, 1, 0));
                Hub::addCosmetic(b, i, f, 1.5f);
            } else {
                for (int s : {-1, 1}) b.boxM(at({p.x, 1.28f, p.z}) * glm::rotate(glm::mat4(1.0f), s * 0.785f, glm::vec3(0, 0, 1)), {0.22f, 0.025f, 0.025f}, DC_RED, true);
            }
        }
        for (int i = 0; i < 18; ++i) {   // sparkles around the mirror
            const float u = std::fmod(time * 0.12f + i * 0.0556f, 1.0f);
            b.box({L_.min[1].x + 0.3f + 0.5f * std::sin(i * 3.0f), 0.3f + 3.0f * u, std::sin(i * 2.1f) * 2.4f}, glm::vec3(0.012f * (1.0f - u) + 0.005f), time, i % 2 ? DC_PINK : DC_GOLD, true);
        }
    }
    if (room == 2) {
        const glm::vec3 lo = L_.min[2], hi = L_.max[2];
        for (int p = 0; p < PAD_COUNT; ++p) {
            const glm::vec3 c = padPos(p);
            const int col = kPadColors[p];
            const float ch = charge_[p];
            // the charge fills a ring on the pad, and a column of light rises
            const int n = 28;
            for (int i = 0; i < n; ++i) {
                if ((float)i / n > ch) break;
                const float a = i * kPi * 2.0f / n;
                b.box({c.x + std::cos(a) * 1.05f, 0.2f, c.z + std::sin(a) * 1.05f}, {0.08f, 0.02f, 0.08f}, -a, DC_WHITE, true);
            }
            const float pulse = 0.5f + 0.5f * std::sin(time * 3.0f + p);
            b.box({c.x, 0.9f + 1.0f * (ch + 0.2f * pulse), c.z}, {0.05f + 0.25f * ch, 0.9f + 1.0f * (ch + 0.2f * pulse), 0.05f + 0.25f * ch}, 0.0f, col, true);
            for (int k = 0; k < 6; ++k) {   // sparks climbing off the pad
                const float u = std::fmod(time * 0.35f + k * 0.17f + p * 0.1f, 1.0f);
                const float a = k * 1.047f + time;
                b.box({c.x + std::cos(a) * 0.6f, 0.2f + 3.0f * u, c.z + std::sin(a) * 0.6f}, glm::vec3(0.02f * (1.0f - u) + 0.006f), a, col, true);
            }
        }
        // the story pad's line: whether you start anew or carry on
        {
            const glm::vec3 sc(hi.x - 0.07f, 3.4f, padPos(PAD_STORY).z);
            wtext(b, storyLabel_, sc + glm::vec3(0, -0.5f, 0), {-1, 0, 0}, 0.024f, DC_GOLD);
        }
        (void)lo;
    }
    if (room == 3) {
        const glm::vec3 lo = L_.min[3], hi = L_.max[3];
        const float xc = 0.5f * (lo.x + hi.x);
        for (int i = 0; i < kTracks; ++i) {   // the records: the one that plays glows, spins and throws notes
            const glm::vec3 d = discPos(i);
            const bool playing = track_ == i;
            const float spin = time * (playing ? 3.0f : 0.0f);
            const glm::mat4 m = at(d + glm::vec3(0, 0, 0.11f)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, glm::vec3(1, 0, 0)) * glm::rotate(glm::mat4(1.0f), spin, glm::vec3(0, 1, 0));
            b.cylinder(m, 0.4f, 0.012f, 18, playing ? DC_VIOLET : DC_IRON, playing);
            b.cylinder(m * at({0, 0.014f, 0}), 0.16f, 0.006f, 12, playing ? DC_YELLOW : DC_STONE, playing);
            for (int k = 0; k < 6; ++k) b.box(glm::vec3(m * glm::vec4(std::cos(k * 1.047f) * 0.3f, 0.016f, std::sin(k * 1.047f) * 0.3f, 1.0f)), {0.04f, 0.02f, 0.04f}, spin, DC_WHITE, playing);
            if (playing)
                for (int k = 0; k < 3; ++k) {
                    const float u = std::fmod(time * 0.5f + k * 0.33f, 1.0f);
                    b.box({d.x + 0.3f * std::sin(time * 2.0f + k * 2.0f), d.y + 0.5f + 2.0f * u, d.z + 0.3f + 0.3f * u}, {0.06f, 0.06f, 0.015f}, 0.0f, k % 2 ? DC_YELLOW : DC_SKY, true);
                }
        }
        // statues of the monsters you have met; the ones you have not are shadows with a question mark
        for (int i = 0; i < EN_COUNT; ++i) {
            const bool left = i < 5;
            const float x = left ? lo.x + 1.9f : hi.x - 1.9f;
            const float z = lo.z + 3.3f + 2.2f * (left ? i : i - 5);
            const glm::vec3 P(x, 0.54f, z);
            if ((seenMask >> i) & 1u) {
                const EnemyDef& def = enemyDef(i);
                CreatureState cs;
                cs.time = time + i * 1.7f;
                cs.mood = 0.6f;
                cs.hpFrac = 1.0f;
                const float sc = std::min(0.62f, 1.3f / std::max(0.8f, def.height * def.scale));
                b.setTransform(at(P) * glm::scale(glm::mat4(1.0f), glm::vec3(sc)) * at(-P));
                buildCreature(b, def.look, P, left ? kPi * 0.5f : -kPi * 0.5f, cs);
                b.setTransform(glm::mat4(1.0f));
                wtext(b, def.name, {x + (left ? 0.58f : -0.58f), 0.38f, z}, {left ? 1.0f : -1.0f, 0, 0}, 0.0085f, DC_WHITE);
            } else {
                b.box(P + glm::vec3(0, 0.6f, 0), {0.3f, 0.6f, 0.2f}, 0.0f, DC_BLACK);
                wtext(b, "?", P + glm::vec3(left ? 0.22f : -0.22f, 0.6f, 0), {left ? 1.0f : -1.0f, 0, 0}, 0.07f, DC_VIOLET);
                wtext(b, "???", {x + (left ? 0.58f : -0.58f), 0.38f, z}, {left ? 1.0f : -1.0f, 0, 0}, 0.0085f, DC_STONE);
            }
        }
        for (int i = 0; i < 12; ++i) {   // drifting notes
            const float u = std::fmod(time * 0.08f + i * 0.083f, 1.0f);
            b.box({xc - 7.0f + 14.0f * std::fmod(i * 0.618f, 1.0f), 0.5f + 5.5f * u, lo.z + 4.0f + 8.0f * std::fmod(i * 0.382f + 0.1f, 1.0f)}, {0.05f, 0.05f, 0.012f}, 0.0f, i % 2 ? DC_VIOLET : DC_SKY, true);
        }
    }
}
