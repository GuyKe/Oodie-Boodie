#include "deep.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/enemies.h"

namespace {
constexpr float kTouch = 0.28f;
constexpr float kWallHeight = 0.55f;
constexpr float kGateSeconds = 1.8f;
constexpr int kGateRoom[Deep::kGates] = {3, 4, 5, 7};
constexpr int kCapColors[5] = {DC_MINT, DC_PINK, DC_LAVENDER, DC_ORANGE, DC_SKY};  // by position, left to right
const char* const kCapNames[5] = {"MOSS", "ROSE", "DUSK", "EMBER", "SKY"};

const Deep::Encounter kEnc[Deep::kEncounters] = {
    {EN_MOSSLING, 0, 5.0f}, {EN_WICKLING, 1, 5.0f}, {EN_MORTAR, 3, 7.0f}, {EN_DRIP, 4, 6.0f}, {EN_LUMOTH, 4, 16.0f}, {EN_LANTERNMOTHER, 5, 7.0f},
    {EN_HUSHLING, 7, 5.0f}, {EN_THISTLE, 7, 15.0f}, {EN_ECHOKING, 8, 7.0f},
};

struct Rng {
    uint32_t s;
    float next() {
        s = s * 1664525u + 1013904223u;
        return (float)(s >> 8) / 16777216.0f;
    }
    float range(float a, float b) { return a + (b - a) * next(); }
};
glm::vec3 flat(glm::vec3 v) {
    v.y = 0;
    return glm::length(v) > 1e-4f ? glm::normalize(v) : glm::vec3(0, 0, 1);
}
glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
void sign(DecorBuilder& b, glm::vec3 center, glm::vec3 normal, const std::vector<std::string>& lines, float px, int color) {
    const glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), normal), up(0, 1, 0);
    float w = 0;
    for (const std::string& l : lines) w = std::max(w, DecorBuilder::textWidth(l, px));
    const float lineH = 10.0f * px, h = lines.size() * lineH + 6.0f * px;
    w += 8.0f * px;
    b.boxM(basis(center, right, up), {w * 0.5f + 2.0f * px, h * 0.5f + 2.0f * px, 0.01f}, DC_WOOD, false);
    b.boxM(basis(center + normal * 0.012f, right, up), {w * 0.5f, h * 0.5f, 0.01f}, DC_BLACK, false);
    for (size_t i = 0; i < lines.size(); ++i)
        b.textCentered(lines[i], center + normal * 0.026f + up * (h * 0.5f - 3.0f * px - 4.0f * px - (float)i * lineH), right, up, px, color, true);
}
// A flower on a stem; petals are small glowing boxes.
void flower(DecorBuilder& b, glm::vec3 base, float h, int petal, int heart) {
    b.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, h * 0.5f, 0)), 0.012f, h * 0.5f, 5, DC_MOSS);
    const glm::vec3 top = base + glm::vec3(0, h, 0);
    for (int i = 0; i < 5; ++i) {
        const float a = i * 1.2566f;
        b.box(top + glm::vec3(std::cos(a), 0, std::sin(a)) * 0.045f, {0.035f, 0.012f, 0.035f}, a, petal, true);
    }
    b.box(top + glm::vec3(0, 0.012f, 0), {0.025f, 0.015f, 0.025f}, 0.0f, heart, true);
}
void mushroom(DecorBuilder& b, glm::vec3 base, float h, float r, int cap) {
    b.cylinder(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, h * 0.5f, 0)), r * 0.22f, h * 0.5f, 6, DC_CREAM);
    b.pyramid(glm::translate(glm::mat4(1.0f), base + glm::vec3(0, h, 0)), {r, r}, r * 0.6f, cap, true);
    b.box(base + glm::vec3(0, h - 0.005f, 0), {r, 0.012f, r}, 0.0f, cap, true);
}
// a hanging vine
void vine(DecorBuilder& b, glm::vec3 top, float len, Rng& rng) {
    float y = 0;
    glm::vec3 p = top;
    while (y < len) {
        const float seg = rng.range(0.12f, 0.25f);
        p.x += rng.range(-0.03f, 0.03f);
        b.box(p - glm::vec3(0, seg * 0.5f, 0), {0.018f, seg * 0.5f, 0.012f}, 0.0f, DC_MOSS);
        if (rng.next() < 0.3f) b.box(p - glm::vec3(0.03f, seg * 0.5f, 0), {0.045f, 0.02f, 0.03f}, 0.3f, DC_GREEN);
        p.y -= seg;
        y += seg;
    }
}
}  // namespace

constexpr int Deep::kCapSolution[5];

const Deep::Encounter& Deep::encounter(int i) { return kEnc[i]; }

void Deep::init(const MapLayout& layout) {
    L_ = layout;
    events_.clear();
    done_ = 0;
    chime_ = ending_ = false;
    for (float& g : gate_) g = 0;
    for (bool& g : gateOpening_) g = false;
    pressed_.clear();
    for (bool& c : capLit_) c = false;
    for (auto& r : near_)
        for (bool& n : r) n = false;
    starTouched_ = -1;
    collisionDirty_ = true;
    messageClock_ = endingClock_ = 0;
}

void Deep::restore(uint32_t mask, bool chime) {
    done_ = mask;
    chime_ = chime;
    pressed_.clear();
    for (int i = 0; i < 5; ++i) capLit_[i] = chime;
    refreshGates();
    for (int g = 0; g < kGates; ++g)
        if (gateOpening_[g]) gate_[g] = 1.0f;
        else gate_[g] = 0.0f;
    collisionDirty_ = true;
}

void Deep::refreshGates() {
    const bool open[kGates] = {isDone(2), chime_, isDone(5), isDone(6) && isDone(7)};
    for (int g = 0; g < kGates; ++g)
        if (open[g] && !gateOpening_[g]) {
            gateOpening_[g] = true;
            collisionDirty_ = true;
            emit(StoryEvent::Thump);
            emit(StoryEvent::Haptic, -1, 0.6f);
        }
}

glm::vec3 Deep::pos(int room, float x, float y, float z) const { return {L_.ruinMin[room].x + x, L_.ruinMin[room].y + y, L_.ruinMin[room].z + z}; }

glm::vec3 Deep::capPos(int i) const { return pos(4, 5.0f + 1.6f * i, kWallHeight, 0.05f); }

glm::vec3 Deep::starPos(int i) const {
    if (i == 0) return 0.5f * (L_.ruinMin[2] + L_.ruinMax[2]) * glm::vec3(1, 0, 1) + glm::vec3(0, L_.ruinMin[2].y + 0.75f, 0);
    if (i == 3) return glm::vec3(L_.ruinMax[8].x - 2.4f, L_.ruinMin[8].y + 0.75f, 0.5f * (L_.ruinMin[8].z + L_.ruinMax[8].z) + 2.4f);
    if (i == 1) return pos(4, 3.0f, 0.75f, 0.5f * (L_.ruinMax[4].z - L_.ruinMin[4].z) + 2.5f);
    return 0.5f * (L_.ruinMin[6] + L_.ruinMax[6]) * glm::vec3(1, 0, 1) + glm::vec3(0, L_.ruinMin[6].y + 0.75f, 0) + glm::vec3(2.0f, 0, 0);
}
glm::vec3 Deep::respawnPos(int i) const {
    glm::vec3 p = starPos(i);
    p.y = L_.ruinMin[2].y;
    p.x -= 1.4f;
    return p;
}

int Deep::roomOf(const glm::vec3& p) const {
    for (int i = 0; i < MapLayout::kRuinRooms; ++i)
        if (p.x > L_.ruinMin[i].x && p.x < L_.ruinMax[i].x && p.z > L_.ruinMin[i].z && p.z < L_.ruinMax[i].z) return i;
    return -1;
}

int Deep::pendingEncounter(const glm::vec3& head) const {
    const int room = roomOf(head);
    if (room < 0) return -1;
    for (int i = 0; i < kEncounters; ++i) {
        if (isDone(i) || kEnc[i].room != room) continue;
        if (head.x > L_.ruinMin[room].x + kEnc[i].fromX * 0.5f) {
            // earlier encounters in the same room come first
            bool earlier = false;
            for (int j = 0; j < i; ++j) earlier = earlier || (kEnc[j].room == room && !isDone(j));
            if (!earlier) return i;
        }
    }
    return -1;
}

void Deep::emit(StoryEvent::Type t, int id, float amount) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.amount = amount;
    events_.push_back(e);
}

void Deep::touchCap(int i, int hand) {
    if (chime_ || capLit_[i]) return;
    emit(StoryEvent::Haptic, hand, 0.5f);
    pressed_.push_back(i);
    const size_t k = pressed_.size() - 1;
    if (pressed_[k] != kCapSolution[k]) {
        emit(StoryEvent::Sfx, SND_BUZZ);
        emit(StoryEvent::Haptic, -1, 0.6f);
        for (bool& c : capLit_) c = false;
        for (float& f : capFlash_) f = 0;
        capFlash_[i] = 1.0f;
        pressed_.clear();
        return;
    }
    capLit_[i] = true;
    emit(StoryEvent::Sfx, SND_CHIME, 0.8f + 0.18f * (float)k);
    if (pressed_.size() == 5) {
        chime_ = true;
        refreshGates();
        emit(StoryEvent::Sfx, SND_CHIME, 1.8f);
        emit(StoryEvent::Haptic, -1, 0.8f);
    }
}

void Deep::update(float dt, const HandIn hands[2], const glm::vec3& head) {
    clock_ += dt;
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    messageClock_ = std::max(0.0f, messageClock_ - dt);
    for (float& f : capFlash_) f = std::max(0.0f, f - dt * 2.0f);
    if (ending_) endingClock_ += dt;
    struct Target {
        int slot;
        glm::vec3 p;
        float r;
    };
    std::vector<Target> targets;
    for (int i = 0; i < 5; ++i) targets.push_back({i, capPos(i), kTouch});
    targets.push_back({5, starPos(1), 0.4f});
    targets.push_back({6, starPos(2), 0.4f});
    targets.push_back({7, starPos(3), 0.4f});
    (void)head;
    for (int h = 0; h < 2; ++h)
        for (const Target& t : targets) {
            const bool in = hands[h].active && glm::distance(hands[h].pos, t.p) < t.r;
            const bool fresh = in && !near_[h][t.slot];
            near_[h][t.slot] = in;
            if (!fresh || cooldown_ > 0) continue;
            if (t.slot < 5) touchCap(t.slot, h);
            else {
                starTouched_ = t.slot - 4;
                if (t.slot == 7 && isDone(8)) ending_ = true;
                emit(StoryEvent::Haptic, -1, 0.6f);
            }
            cooldown_ = 0.15f;
        }
    for (int g = 0; g < kGates; ++g)
        if (gateOpening_[g] && gate_[g] < 1.0f) gate_[g] = std::min(1.0f, gate_[g] + dt / kGateSeconds);
}

bool Deep::takeCollision(std::vector<glm::vec3>& p, std::vector<uint32_t>& idx) {
    if (!collisionDirty_) return false;
    collisionDirty_ = false;
    p = solidPos_;
    idx = solidIdx_;
    DecorMesh scratch;
    DecorBuilder b(&scratch);
    for (int g = 0; g < kGates; ++g) {
        if (gateOpening_[g]) continue;
        const int room = kGateRoom[g];
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        b.box({hi.x - 0.125f, lo.y + L_.doorH * 0.5f, 0.5f * (lo.z + hi.z)}, {0.125f, L_.doorH * 0.5f, L_.doorHalfW}, 0.0f, DC_STONE, false, true);
    }
    const uint32_t base = (uint32_t)p.size();
    p.insert(p.end(), b.collisionPositions().begin(), b.collisionPositions().end());
    for (uint32_t i : b.collisionIndices()) idx.push_back(base + i);
    return true;
}

void Deep::buildStatic(DecorMesh& out) {
    DecorBuilder b(&out);
    DecorMesh colScratch;
    DecorBuilder cb(&colScratch);
    Rng rng{20240607u};
    const float zc = L_.tunnel3End.z;
    auto pillar = [&](glm::vec3 c, float h, float r, int col) {
        b.box(c, {r, h * 0.5f, r}, 0.0f, col);
        cb.box(c, {r, h * 0.5f, r}, 0.0f, col, false, true);
        b.box(c + glm::vec3(0, -h * 0.5f + 0.1f, 0), {r * 1.3f, 0.1f, r * 1.3f}, 0.0f, col);
        b.box(c + glm::vec3(0, h * 0.5f - 0.1f, 0), {r * 1.3f, 0.1f, r * 1.3f}, 0.0f, col);
    };
    auto torch = [&](glm::vec3 c, int flame) {
        b.box(c, {0.07f, 0.18f, 0.05f}, 0.0f, DC_WOOD_DARK);
        b.box(c + glm::vec3(0, 0.26f, 0), {0.05f, 0.08f, 0.04f}, 0.0f, flame, true);
        b.pyramid(glm::translate(glm::mat4(1.0f), c + glm::vec3(0, 0.32f, 0)), {0.04f, 0.035f}, 0.12f, DC_YELLOW, true);
    };

    // ---------- the first three rooms: a few touches of life so they are not bare boxes ----------
    for (int room = 0; room < 3; ++room) {
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        for (int i = 0; i < 9; ++i) vine(b, {rng.range(lo.x + 0.5f, hi.x - 0.5f), hi.y - 0.02f, rng.range(lo.z + 0.2f, lo.z + 1.0f)}, rng.range(0.5f, 1.7f), rng);
        for (int i = 0; i < 7; ++i) vine(b, {rng.range(lo.x + 0.5f, hi.x - 0.5f), hi.y - 0.02f, rng.range(hi.z - 1.0f, hi.z - 0.2f)}, rng.range(0.5f, 1.4f), rng);
        for (int i = 0; i < 26; ++i)  // fallen leaves
            b.box({rng.range(lo.x + 0.3f, hi.x - 0.3f), lo.y + 0.006f, rng.range(lo.z + 0.3f, hi.z - 0.3f)}, {0.06f, 0.004f, 0.045f}, rng.range(0, 6.28f), rng.next() < 0.5f ? DC_ORANGE : DC_GOLD);
        for (int i = 0; i < 5; ++i) flower(b, {rng.range(lo.x + 0.6f, hi.x - 0.6f), lo.y, rng.range(lo.z + 0.4f, lo.z + 1.4f)}, rng.range(0.14f, 0.25f), DC_GOLD, DC_ORANGE);
        // cracked bricks
        for (int i = 0; i < 6; ++i) b.box({rng.range(lo.x + 1, hi.x - 1), rng.range(lo.y + 0.5f, hi.y - 0.8f), hi.z - 0.015f}, {rng.range(0.1f, 0.3f), 0.012f, 0.01f}, 0.0f, DC_BLACK);
        // a rune frieze along the north wall
        for (int i = 0; i < 12; ++i) b.box({lo.x + 1.2f + i * ((hi.x - lo.x - 2.4f) / 11.0f), hi.y - 0.7f, lo.z + 0.02f}, {0.07f, 0.07f, 0.012f}, 0.0f, i % 3 == 0 ? DC_VIOLET : DC_DEEP_PURPLE, i % 3 == 0);
    }

    // ---------- room 3 (index 3): the Warden's Hall ----------
    {
        const glm::vec3 lo = L_.ruinMin[3], hi = L_.ruinMax[3];
        const float h = hi.y - lo.y;
        for (float fx : {3.0f, 5.5f, 8.0f})
            for (float dz : {-2.2f, 2.2f}) pillar({lo.x + fx, lo.y + h * 0.5f, zc + dz}, h, 0.26f, DC_BRICK);
        // red carpet down the middle with gold edging
        b.box({0.5f * (lo.x + hi.x), lo.y + 0.01f, zc}, {0.5f * (hi.x - lo.x) - 0.4f, 0.01f, 0.6f}, 0.0f, DC_RUBY);
        for (int s : {-1, 1}) b.box({0.5f * (lo.x + hi.x), lo.y + 0.012f, zc + s * 0.65f}, {0.5f * (hi.x - lo.x) - 0.4f, 0.01f, 0.04f}, 0.0f, DC_GOLD, true);
        // banners and torches on both long walls
        for (int i = 0; i < 4; ++i) {
            const float x = lo.x + 1.7f + i * 2.5f;
            for (int side = 0; side < 2; ++side) {
                const float z = side == 0 ? lo.z + 0.03f : hi.z - 0.03f;
                const float n = side == 0 ? 1.0f : -1.0f;
                b.box({x, lo.y + h * 0.58f, z}, {0.28f, 0.7f, 0.015f}, 0.0f, i % 2 ? DC_RUBY : DC_DEEP_PURPLE);
                b.box({x, lo.y + h * 0.58f, z + n * 0.012f}, {0.12f, 0.12f, 0.01f}, 0.0f, DC_GOLD, true);
                b.pyramid(glm::translate(glm::mat4(1.0f), {x, lo.y + h * 0.58f - 0.7f, z}) * glm::rotate(glm::mat4(1.0f), 3.14159f, glm::vec3(1, 0, 0)), {0.28f, 0.015f}, 0.2f, i % 2 ? DC_RUBY : DC_DEEP_PURPLE);
                torch({x + 1.2f, lo.y + 1.5f, side == 0 ? lo.z + 0.1f : hi.z - 0.1f}, DC_ORANGE);
            }
        }
        // suits of armour made of loose bricks
        for (float fx : {1.0f, 10.0f})
            for (int side = -1; side <= 1; side += 2) {
                const glm::vec3 c(lo.x + fx, lo.y, zc + side * 3.4f);
                b.box(c + glm::vec3(0, 0.5f, 0), {0.25f, 0.5f, 0.2f}, 0.0f, DC_BRICK);
                b.box(c + glm::vec3(0, 1.15f, 0), {0.18f, 0.18f, 0.18f}, 0.0f, DC_BRICK);
                b.box(c + glm::vec3(0.0f, 1.17f, -0.185f * side), {0.1f, 0.03f, 0.01f}, 0.0f, DC_EMBER, true);
                b.box(c + glm::vec3(0, 0.65f, 0.25f), {0.06f, 0.5f, 0.06f}, 0.0f, DC_STONE);
            }
        // the door's lintel carries the Warden's motto
        sign(b, {hi.x - 0.04f, lo.y + 3.1f, zc}, {-1, 0, 0}, {"NONE SHALL PASS", "UNTIL THE HALL IS KEPT."}, 0.016f, DC_GOLD);
        sign(b, {lo.x + 0.04f, lo.y + 1.9f, zc - 2.6f}, {1, 0, 0}, {"THE WARDEN'S HALL", "KEPT TIDY SINCE", "FOREVER."}, 0.018f, DC_BONE);
        for (int i = 0; i < 10; ++i) vine(b, {rng.range(lo.x + 0.5f, hi.x - 0.5f), hi.y - 0.02f, rng.range(lo.z + 0.2f, hi.z - 0.2f)}, rng.range(0.3f, 0.9f), rng);
        for (int i = 0; i < 40; ++i) b.box({rng.range(lo.x + 0.3f, hi.x - 0.3f), lo.y + 0.01f, rng.range(lo.z + 0.3f, hi.z - 0.3f)}, {0.07f, 0.01f, 0.05f}, rng.range(0, 6.28f), DC_BRICK);  // fallen bricks
    }

    // ---------- room 4: Glowmere ----------
    {
        const glm::vec3 lo = L_.ruinMin[4], hi = L_.ruinMax[4];
        const float h = hi.y - lo.y;
        // a still pool in the middle, glowing faintly, with stepping stones
        const glm::vec3 pc(0.5f * (lo.x + hi.x) + 1.0f, lo.y, zc + 1.2f);
        b.box(pc + glm::vec3(0, 0.012f, 0), {2.7f, 0.012f, 1.9f}, 0.0f, DC_NAVY);
        b.box(pc + glm::vec3(0, 0.02f, 0), {2.6f, 0.006f, 1.8f}, 0.0f, DC_TEAL);
        for (int i = 0; i < 18; ++i) {  // lily pads and ripples
            const float a = rng.range(0, 6.28f), r = rng.range(0.4f, 2.2f);
            b.box(pc + glm::vec3(std::cos(a) * r * 1.1f, 0.026f, std::sin(a) * r * 0.8f), {0.07f, 0.004f, 0.07f}, a, DC_MINT, true);
        }
        // glowing mushrooms everywhere
        const int caps[5] = {DC_MINT, DC_PINK, DC_LAVENDER, DC_ORANGE, DC_SKY};
        for (int i = 0; i < 70; ++i) {
            glm::vec3 p(rng.range(lo.x + 0.4f, hi.x - 0.4f), lo.y, rng.range(lo.z + 0.4f, hi.z - 0.4f));
            if (std::fabs(p.x - pc.x) < 3.0f && std::fabs(p.z - pc.z) < 2.2f) continue;
            if (p.z < lo.z + 1.0f && p.x > lo.x + 4.0f && p.x < lo.x + 12.5f) continue;  // keep the cap wall clear
            mushroom(b, p, rng.range(0.08f, 0.38f), rng.range(0.07f, 0.2f), caps[(int)(rng.next() * 5) % 5]);
        }
        // crystals growing out of the walls
        for (int i = 0; i < 30; ++i) {
            const bool north = rng.next() < 0.5f;
            const float x = rng.range(lo.x + 1, hi.x - 1), y = rng.range(lo.y + 0.4f, hi.y - 1.0f);
            const glm::vec3 c(x, y, north ? lo.z + 0.03f : hi.z - 0.03f);
            if (north && x > lo.x + 4.0f && x < lo.x + 12.5f && y < lo.y + 1.4f) continue;
            const glm::mat4 m = glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), rng.range(-0.5f, 0.5f), glm::vec3(0, 0, 1)) * glm::scale(glm::mat4(1.0f), glm::vec3(1, rng.range(1.5f, 3.0f), 1));
            b.gem(m, rng.range(0.07f, 0.16f), caps[(int)(rng.next() * 5) % 5], true);
        }
        // stalactites
        for (int i = 0; i < 28; ++i) {
            const glm::vec3 c(rng.range(lo.x + 0.5f, hi.x - 0.5f), hi.y, rng.range(lo.z + 0.5f, hi.z - 0.5f));
            b.pyramid(glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), 3.14159f, glm::vec3(1, 0, 0)), {rng.range(0.08f, 0.2f), rng.range(0.08f, 0.2f)}, rng.range(0.4f, 1.5f), DC_STONE);
        }
        // little glowing flies near the ceiling
        for (int i = 0; i < 36; ++i) b.box({rng.range(lo.x + 0.5f, hi.x - 0.5f), rng.range(lo.y + 1.6f, hi.y - 0.4f), rng.range(lo.z + 0.5f, hi.z - 0.5f)}, {0.012f, 0.012f, 0.012f}, 0.0f, DC_YELLOW, true);
        // the cap puzzle: sockets and a riddle
        for (int i = 0; i < 5; ++i) b.box(capPos(i) - glm::vec3(0, 0, 0.02f), {0.28f, 0.28f, 0.03f}, 0.0f, DC_WOOD_DARK);
        sign(b, {lo.x + 8.2f, lo.y + 1.7f, lo.z + 0.04f}, {0, 0, 1}, {"WAKE THE GLOW-CAPS", "ROSE. EMBER. MOSS.", "SKY. DUSK."}, 0.018f, DC_MINT);
        sign(b, {lo.x + 0.04f, lo.y + 1.9f, zc - 3.0f}, {1, 0, 0}, {"GLOWMERE", "THE WATER REMEMBERS", "EVERY STAR."}, 0.02f, DC_SKY);
        // the save star's bed of golden flowers
        const glm::vec3 sp = starPos(1);
        b.box({sp.x, lo.y + 0.15f, sp.z}, {0.3f, 0.15f, 0.3f}, 0.0f, DC_STONE);
        for (int i = 0; i < 16; ++i) {
            const float a = rng.range(0, 6.28f), r = rng.range(0.5f, 1.2f);
            flower(b, {sp.x + std::cos(a) * r, lo.y, sp.z + std::sin(a) * r}, rng.range(0.12f, 0.22f), DC_GOLD, DC_ORANGE);
        }
        (void)h;
    }

    // ---------- room 5: the Lanternmother's Lair ----------
    {
        const glm::vec3 lo = L_.ruinMin[5], hi = L_.ruinMax[5];
        const float h = hi.y - lo.y;
        // a ring of lanterns hanging from the ceiling, and strings of tiny lights
        for (int i = 0; i < 14; ++i) {
            const float a = i * 6.2832f / 14.0f;
            const glm::vec3 c(0.5f * (lo.x + hi.x) + std::cos(a) * 3.6f, hi.y - 1.2f - 0.3f * std::sin(i * 2.1f), zc + std::sin(a) * 2.6f);
            b.box(c + glm::vec3(0, 0.6f, 0), {0.008f, 0.6f, 0.008f}, 0.0f, DC_IRON);
            b.box(c, {0.1f, 0.14f, 0.1f}, 0.0f, DC_AMBER, true);
            b.box(c + glm::vec3(0, 0.16f, 0), {0.12f, 0.02f, 0.12f}, 0.0f, DC_IRON);
            b.box(c - glm::vec3(0, 0.16f, 0), {0.12f, 0.02f, 0.12f}, 0.0f, DC_IRON);
        }
        // eyes in the walls: thousands of tiny watching lights
        for (int i = 0; i < 90; ++i) {
            const int wall = (int)(rng.next() * 3.0f);
            glm::vec3 c;
            if (wall == 0) c = {rng.range(lo.x + 1, hi.x - 1), rng.range(lo.y + 0.8f, hi.y - 1), lo.z + 0.02f};
            else if (wall == 1) c = {rng.range(lo.x + 1, hi.x - 1), rng.range(lo.y + 0.8f, hi.y - 1), hi.z - 0.02f};
            else c = {hi.x - 0.02f, rng.range(lo.y + 0.8f, hi.y - 1), rng.range(lo.z + 1, hi.z - 1)};
            const float d = wall == 2 ? 0.0f : 1.0f;
            b.box(c, {0.025f * (1 - d) + 0.03f * d, 0.016f, 0.03f * (1 - d) + 0.025f * d}, 0.0f, DC_YELLOW, true);
            if (rng.next() < 0.5f) b.box(c + glm::vec3(wall == 2 ? 0 : 0.1f, 0, wall == 2 ? 0.1f : 0), {0.012f, 0.012f, 0.012f}, 0.0f, DC_YELLOW, true);
        }
        // a round rug of lantern-light and a low dais where she waits
        for (int r = 0; r < 4; ++r) b.cylinder(glm::translate(glm::mat4(1.0f), {0.5f * (lo.x + hi.x), lo.y + 0.006f + 0.003f * r, zc}), 3.7f - 0.8f * r, 0.003f, 24, r % 2 ? DC_AMBER : DC_DEEP_PURPLE, false);
        // stalagmites at the edges, dust-gold flowers by the door
        for (int i = 0; i < 16; ++i) {
            const glm::vec3 c(rng.range(lo.x + 0.8f, hi.x - 0.8f), lo.y, rng.range(lo.z + 0.4f, lo.z + 1.2f));
            b.pyramid(glm::translate(glm::mat4(1.0f), c), {rng.range(0.1f, 0.24f), rng.range(0.1f, 0.24f)}, rng.range(0.4f, 1.2f), DC_STONE);
            const glm::vec3 c2(rng.range(lo.x + 0.8f, hi.x - 0.8f), lo.y, rng.range(hi.z - 1.2f, hi.z - 0.4f));
            b.pyramid(glm::translate(glm::mat4(1.0f), c2), {rng.range(0.1f, 0.24f), rng.range(0.1f, 0.24f)}, rng.range(0.4f, 1.2f), DC_STONE);
        }
        for (int i = 0; i < 12; ++i) flower(b, {rng.range(lo.x + 0.6f, lo.x + 3.0f), lo.y, rng.range(lo.z + 1.5f, hi.z - 1.5f)}, rng.range(0.12f, 0.22f), DC_GOLD, DC_AMBER);
        sign(b, {lo.x + 0.04f, lo.y + 1.9f, zc - 2.8f}, {1, 0, 0}, {"SHE KEEPS EVERY", "LANTERN IN THE DEEP.", "SHE IS LONELY."}, 0.018f, DC_AMBER);
        sign(b, {hi.x - 0.04f, lo.y + 3.6f, zc}, {-1, 0, 0}, {"THE LAST DOOR", "OPENS FOR KINDNESS", "OR FOR STRENGTH."}, 0.016f, DC_GOLD);
        (void)h;
    }

    // ---------- room 6: the Overlook ----------
    {
        const glm::vec3 lo = L_.ruinMin[6], hi = L_.ruinMax[6];
        const float h = hi.y - lo.y;
        for (float fx : {2.0f, 4.0f, 6.0f})
            for (int s : {-1, 1}) pillar({lo.x + fx, lo.y + h * 0.5f, zc + s * 2.3f}, h, 0.18f, DC_CREAM);
        // the roof is a window to the night: stars
        for (int i = 0; i < 140; ++i) {
            const bool big = rng.next() < 0.12f;
            b.box({rng.range(lo.x + 0.3f, hi.x - 0.3f), hi.y - 0.015f, rng.range(lo.z + 0.3f, hi.z - 0.3f)}, {big ? 0.045f : 0.02f, 0.006f, big ? 0.045f : 0.02f}, rng.range(0, 3), rng.next() < 0.7f ? DC_WHITE : DC_YELLOW, true);
        }
        // a field of golden flowers
        for (int i = 0; i < 90; ++i) {
            const glm::vec3 p(rng.range(lo.x + 0.5f, hi.x - 0.5f), lo.y, rng.range(lo.z + 0.5f, hi.z - 0.5f));
            if (std::fabs(p.z - zc) < 0.8f) continue;
            flower(b, p, rng.range(0.1f, 0.26f), rng.next() < 0.7f ? DC_GOLD : DC_CREAM, DC_ORANGE);
        }
        const glm::vec3 sp = starPos(2);
        b.box({sp.x, lo.y + 0.15f, sp.z}, {0.3f, 0.15f, 0.3f}, 0.0f, DC_STONE);
        for (int i = 0; i < 7; ++i) torch({lo.x + 0.8f + i * 1.0f, lo.y + 1.5f, i % 2 ? lo.z + 0.1f : hi.z - 0.1f}, DC_SKY);
        sign(b, {lo.x + 0.04f, lo.y + 1.7f, zc + 1.6f}, {1, 0, 0}, {"THE OVERLOOK", "YOU CAME FAR,", "SMALL EMBER."}, 0.013f, DC_CREAM);
    }

    // ---------- room 7: the Whisper Garden ----------
    {
        const glm::vec3 lo = L_.ruinMin[7], hi = L_.ruinMax[7];
        const glm::vec3 mid(0.5f * (lo.x + hi.x), lo.y, zc);
        const int petals[4] = {DC_PINK, DC_LAVENDER, DC_CREAM, DC_SKY};
        // flower beds everywhere except the path down the middle
        for (int i = 0; i < 150; ++i) {
            const glm::vec3 p(rng.range(lo.x + 0.4f, hi.x - 0.4f), lo.y, rng.range(lo.z + 0.3f, hi.z - 0.3f));
            if (std::fabs(p.z - zc) < 0.9f) continue;
            if (std::fabs(p.x - mid.x) < 1.4f && std::fabs(p.z - zc) < 1.9f) continue;
            flower(b, p, rng.range(0.12f, 0.32f), petals[(int)(rng.next() * 4) % 4], i % 3 ? DC_YELLOW : DC_WHITE);
        }
        // a stepping-stone path
        for (int i = 0; i < 14; ++i) b.box({lo.x + 0.5f + i * ((hi.x - lo.x - 1.0f) / 13.0f), lo.y + 0.008f, zc + 0.08f * std::sin(i * 1.7f)}, {0.26f, 0.008f, 0.22f}, rng.range(0, 1), i % 2 ? DC_STONE : DC_CREAM);
        // a fountain of glowing petals in the middle
        b.cylinder(glm::translate(glm::mat4(1.0f), mid + glm::vec3(0, 0.1f, 0)), 1.0f, 0.1f, 20, DC_STONE);
        b.cylinder(glm::translate(glm::mat4(1.0f), mid + glm::vec3(0, 0.21f, 0)), 0.85f, 0.015f, 20, DC_TEAL, true);
        b.cylinder(glm::translate(glm::mat4(1.0f), mid + glm::vec3(0, 0.45f, 0)), 0.12f, 0.35f, 8, DC_STONE);
        b.cylinder(glm::translate(glm::mat4(1.0f), mid + glm::vec3(0, 0.82f, 0)), 0.38f, 0.03f, 12, DC_STONE);
        b.gem(glm::translate(glm::mat4(1.0f), mid + glm::vec3(0, 1.1f, 0)), 0.14f, DC_PINK, true);
        cb.box(mid + glm::vec3(0, 0.15f, 0), {0.8f, 0.15f, 0.8f}, 0.0f, DC_STONE, false, true);
        // hedges along both walls, with benches and lamps
        for (int side : {-1, 1}) {
            const float z = side < 0 ? lo.z + 0.35f : hi.z - 0.35f;
            for (int i = 0; i < 6; ++i) {
                const float x = lo.x + 1.2f + i * 2.0f;
                b.box({x, lo.y + 0.3f, z}, {0.85f, 0.3f, 0.25f}, 0.0f, i % 2 ? DC_MOSS : DC_GREEN);
                for (int k = 0; k < 4; ++k) b.box({x + rng.range(-0.7f, 0.7f), lo.y + 0.62f, z + rng.range(-0.15f, 0.15f)}, {0.04f, 0.03f, 0.04f}, 0.0f, petals[k], true);
            }
            b.box({mid.x - 2.6f, lo.y + 0.22f, z + side * -0.0f - side * 0.55f}, {0.5f, 0.04f, 0.18f}, 0.0f, DC_WOOD);
            b.box({mid.x - 2.9f, lo.y + 0.11f, z - side * 0.55f}, {0.04f, 0.11f, 0.16f}, 0.0f, DC_WOOD_DARK);
            b.box({mid.x - 2.3f, lo.y + 0.11f, z - side * 0.55f}, {0.04f, 0.11f, 0.16f}, 0.0f, DC_WOOD_DARK);
        }
        for (int i = 0; i < 5; ++i) torch({lo.x + 1.2f + i * 2.4f, lo.y + 1.2f, i % 2 ? lo.z + 0.1f : hi.z - 0.1f}, DC_PINK);
        // hanging blossoms from the ceiling
        for (int i = 0; i < 34; ++i) {
            const float x = rng.range(lo.x + 0.4f, hi.x - 0.4f), z = rng.range(lo.z + 0.4f, hi.z - 0.4f), len = rng.range(0.3f, 1.2f);
            b.box({x, hi.y - len * 0.5f, z}, {0.008f, len * 0.5f, 0.008f}, 0.0f, DC_MOSS);
            b.box({x, hi.y - len, z}, {0.05f, 0.04f, 0.05f}, rng.range(0, 3), petals[i % 4], true);
        }
        // little ear-shaped lanterns on the walls: the flowers are listening
        for (int i = 0; i < 8; ++i) b.gem(glm::translate(glm::mat4(1.0f), {lo.x + 1.5f + i * 1.5f, lo.y + 1.9f + 0.2f * std::sin(i * 2.0f), lo.z + 0.05f}), 0.09f, petals[i % 4], true);
        sign(b, {lo.x + 0.04f, lo.y + 1.5f, zc - 1.6f}, {1, 0, 0}, {"THE WHISPER GARDEN", "SHHH. THE FLOWERS", "ARE LISTENING."}, 0.013f, DC_PINK);
        sign(b, {hi.x - 0.04f, lo.y + 2.9f, zc}, {-1, 0, 0}, {"TWO GARDENERS", "KEEP THIS PLACE."}, 0.013f, DC_CREAM);
    }

    // ---------- room 8: the Throne of Echoes ----------
    {
        const glm::vec3 lo = L_.ruinMin[8], hi = L_.ruinMax[8];
        const float h = hi.y - lo.y;
        // two rows of tall pillars, each with a pale echo beside it
        for (int i = 0; i < 4; ++i)
            for (int s : {-1, 1}) {
                const float x = lo.x + 2.0f + i * 2.2f;
                pillar({x, lo.y + h * 0.5f, zc + s * 3.0f}, h, 0.24f, DC_STONE);
                b.box({x + 0.3f, lo.y + h * 0.5f, zc + s * 3.0f}, {0.03f, h * 0.5f, 0.2f}, 0.0f, DC_SKY, true);
            }
        // concentric rings of echo on the floor, centred on the throne
        const glm::vec3 tc(hi.x - 1.3f, lo.y, zc);
        for (int r = 0; r < 5; ++r) b.cylinder(glm::translate(glm::mat4(1.0f), tc + glm::vec3(0, 0.004f + 0.002f * r, 0)), 5.2f - 1.0f * r, 0.002f, 40, r % 2 ? DC_NAVY : DC_DEEP_PURPLE, false);
        for (int i = 0; i < 16; ++i) b.box({lo.x + 0.6f + i * ((hi.x - lo.x - 1.2f) / 15.0f), lo.y + 0.01f, zc}, {0.35f, 0.01f, 0.5f - 0.025f * i}, 0.0f, i % 2 ? DC_SKY : DC_NAVY, i % 4 == 0);   // the carpet narrows with distance
        // the throne
        b.box(tc + glm::vec3(0, 0.15f, 0), {0.8f, 0.15f, 1.2f}, 0.0f, DC_STONE);
        b.box(tc + glm::vec3(0.0f, 0.35f, 0), {0.6f, 0.05f, 0.9f}, 0.0f, DC_DEEP_PURPLE);
        b.box(tc + glm::vec3(0.4f, 1.1f, 0), {0.1f, 0.8f, 0.45f}, 0.0f, DC_NAVY);
        b.pyramid(glm::translate(glm::mat4(1.0f), tc + glm::vec3(0.4f, 1.9f, 0)), {0.1f, 0.45f}, 0.55f, DC_GOLD, true);
        for (int s : {-1, 1}) {
            b.box(tc + glm::vec3(0.05f, 0.65f, s * 0.5f), {0.15f, 0.12f, 0.06f}, 0.0f, DC_GOLD, true);
            b.box(tc + glm::vec3(0.4f, 1.5f, s * 0.5f), {0.1f, 0.5f, 0.06f}, 0.0f, DC_STONE);
        }
        cb.box(tc + glm::vec3(0, 0.3f, 0), {0.8f, 0.3f, 1.2f}, 0.0f, DC_STONE, false, true);
        // a hollow crown hung over the throne
        for (int i = 0; i < 6; ++i) {
            const float a = i * 1.0472f;
            b.pyramid(glm::translate(glm::mat4(1.0f), {hi.x - 1.7f + std::cos(a) * 0.3f, hi.y - 1.2f, zc + std::sin(a) * 0.3f}), {0.05f, 0.05f}, 0.3f, DC_GOLD, true);
        }
        b.box({hi.x - 1.7f, hi.y - 0.7f, zc}, {0.008f, 0.35f, 0.008f}, 0.0f, DC_IRON);
        // hanging crystals and drifting stars in the high ceiling
        for (int i = 0; i < 22; ++i) {
            const float x = rng.range(lo.x + 0.5f, hi.x - 0.5f), z = rng.range(lo.z + 0.5f, hi.z - 0.5f), len = rng.range(0.4f, 1.6f);
            b.pyramid(glm::translate(glm::mat4(1.0f), {x, hi.y, z}) * glm::rotate(glm::mat4(1.0f), 3.14159f, glm::vec3(1, 0, 0)), {0.07f, 0.07f}, len, i % 3 ? DC_SKY : DC_LAVENDER, true);
        }
        for (int i = 0; i < 90; ++i) b.box({rng.range(lo.x + 0.3f, hi.x - 0.3f), hi.y - 0.015f, rng.range(lo.z + 0.3f, hi.z - 0.3f)}, {0.02f, 0.006f, 0.02f}, rng.range(0, 3), rng.next() < 0.6f ? DC_WHITE : DC_SKY, true);
        for (int i = 0; i < 6; ++i) torch({lo.x + 1.0f + i * 1.8f, lo.y + 1.7f, i % 2 ? lo.z + 0.1f : hi.z - 0.1f}, DC_SKY);
        // the save star's cushion
        const glm::vec3 sp = starPos(3);
        b.box({sp.x, lo.y + 0.15f, sp.z}, {0.3f, 0.15f, 0.3f}, 0.0f, DC_STONE);
        for (int i = 0; i < 10; ++i) {
            const float a = rng.range(0, 6.28f), r = rng.range(0.5f, 1.0f);
            flower(b, {sp.x + std::cos(a) * r, lo.y, sp.z + std::sin(a) * r}, rng.range(0.1f, 0.2f), DC_SKY, DC_WHITE);
        }
        sign(b, {lo.x + 0.04f, lo.y + 1.9f, zc - 2.0f}, {1, 0, 0}, {"THE THRONE OF ECHOES", "SPEAK, AND HE WILL", "ANSWER. ALWAYS."}, 0.013f, DC_SKY);
    }

    // ---------- the stone arena, where every fight happens ----------
    for (int arena = 0; arena < 2; ++arena) {
        const glm::vec3 c = arena ? L_.bossCenter : L_.arenaCenter, h = arena ? L_.bossHalf : L_.arenaHalf;
        const float y = c.y;
        // a rune circle on the floor
        for (int r = 0; r < 3; ++r) b.cylinder(glm::translate(glm::mat4(1.0f), {c.x, y + 0.004f + 0.002f * r, c.z}), 3.2f - 0.55f * r, 0.002f, 40, r == 1 ? DC_LAVENDER : DC_DEEP_PURPLE, r == 1);
        for (int i = 0; i < 24; ++i) {
            const float a = i * 6.2831853f / 24.0f;
            b.box({c.x + std::cos(a) * 3.45f, y + 0.012f, c.z + std::sin(a) * 3.45f}, {0.07f, 0.01f, 0.07f}, a, i % 2 ? DC_GOLD : DC_VIOLET, true);
        }
        // a long carpet from where you appear to where the monster stands
        b.box({c.x, y + 0.006f, c.z}, {h.x - 0.8f, 0.004f, 0.55f}, 0.0f, DC_RUBY);
        for (int sgn : {-1, 1}) b.box({c.x, y + 0.008f, c.z + sgn * 0.6f}, {h.x - 0.8f, 0.004f, 0.03f}, 0.0f, DC_GOLD, true);
        // torches, banners and a rune frieze on the long walls; braziers in the corners
        for (int i = 0; i < 6; ++i) {
            const float x = c.x - h.x + 1.6f + i * ((2 * h.x - 3.2f) / 5.0f);
            for (int side : {-1, 1}) {
                const float z = c.z + side * (h.z - 0.08f);
                torch({x, y + 1.6f, z}, i % 2 ? DC_ORANGE : DC_EMBER);
                b.box({x + 0.9f, y + 2.3f, c.z + side * (h.z - 0.03f)}, {0.26f, 0.6f, 0.012f}, 0.0f, i % 2 ? DC_DEEP_PURPLE : DC_RUBY);
                b.box({x + 0.9f, y + 2.35f, c.z + side * (h.z - 0.045f)}, {0.1f, 0.1f, 0.008f}, 0.0f, DC_GOLD, true);
            }
        }
        for (int i = 0; i < 20; ++i) b.box({c.x - h.x + 1.0f + i * ((2 * h.x - 2.0f) / 19.0f), y + 3.4f, c.z - h.z + 0.02f}, {0.07f, 0.07f, 0.01f}, 0.0f, i % 3 == 0 ? DC_VIOLET : DC_DEEP_PURPLE, i % 3 == 0);
        for (int sx : {-1, 1})
            for (int sz : {-1, 1}) {
                const glm::vec3 p(c.x + sx * (h.x - 0.5f), y, c.z + sz * (h.z - 0.5f));
                b.box(p + glm::vec3(0, 0.25f, 0), {0.22f, 0.25f, 0.22f}, 0.0f, DC_STONE);
                b.pyramid(glm::translate(glm::mat4(1.0f), p + glm::vec3(0, 0.5f, 0)), {0.18f, 0.18f}, 0.35f, DC_ORANGE, true);
                b.pyramid(glm::translate(glm::mat4(1.0f), p + glm::vec3(0, 0.52f, 0)), {0.09f, 0.09f}, 0.4f, DC_YELLOW, true);
            }
        // golden flowers where the monster stands, and lanterns overhead
        for (int i = 0; i < 24; ++i) {
            const float a = rng.range(0, 6.28f), r = rng.range(0.7f, 1.8f);
            flower(b, {c.x + 4.3f + std::cos(a) * r * 0.8f, y, c.z + std::sin(a) * r}, rng.range(0.1f, 0.22f), DC_GOLD, DC_ORANGE);
        }
        for (int i = 0; i < 7; ++i) {
            const glm::vec3 lp(c.x - h.x + 2.0f + i * ((2 * h.x - 4.0f) / 6.0f), y + 2 * h.y - 0.9f, c.z + (i % 2 ? 1.5f : -1.5f));
            b.box(lp + glm::vec3(0, 0.45f, 0), {0.008f, 0.45f, 0.008f}, 0.0f, DC_IRON);
            b.box(lp, {0.1f, 0.13f, 0.1f}, 0.0f, DC_AMBER, true);
        }
        for (int i = 0; i < 18; ++i) vine(b, {rng.range(c.x - h.x + 0.5f, c.x + h.x - 0.5f), y + 2 * h.y - 0.02f, rng.range(c.z - h.z + 0.3f, c.z + h.z - 0.3f)}, rng.range(0.3f, 1.0f), rng);
    }

    solidPos_ = cb.collisionPositions();
    solidIdx_ = cb.collisionIndices();
    collisionDirty_ = true;
}

void Deep::buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const {
    DecorBuilder b(&out);
    const glm::vec3 lo4 = L_.ruinMin[4];
    (void)lo4;
    // glow-caps: dim until awakened
    for (int i = 0; i < 5; ++i) {
        const bool on = capLit_[i] || chime_;
        const bool flash = capFlash_[i] > 0.5f;
        const int col = flash ? DC_WHITE : on ? kCapColors[i] : DC_IRON;
        const float bob = on ? 0.03f * std::sin(time * 3.0f + i) : 0.0f;
        b.pyramid(glm::translate(glm::mat4(1.0f), capPos(i) + glm::vec3(0, -0.2f + bob, 0.1f)) * glm::scale(glm::mat4(1.0f), glm::vec3(1.6f)), {0.16f, 0.1f}, 0.28f, col, on || flash);
        b.box(capPos(i) + glm::vec3(0, -0.22f, 0.06f), {0.04f, 0.1f, 0.03f}, 0.0f, DC_CREAM);
        (void)kCapNames;
    }
    // gates
    const int doorColors[kGates] = {DC_RUBY, DC_SKY, DC_AMBER, DC_PINK};
    for (int g = 0; g < kGates; ++g) {
        if (gate_[g] >= 1.0f) continue;
        const int room = kGateRoom[g];
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        const float dh = L_.doorH, sink = gate_[g] * (dh + 0.1f);
        const glm::vec3 c(hi.x - 0.125f, lo.y + dh * 0.5f - sink, 0.5f * (lo.z + hi.z));
        b.box(c, {0.125f, dh * 0.5f, L_.doorHalfW}, 0.0f, DC_STONE);
        b.box(c + glm::vec3(-0.13f, -0.3f, 0), {0.02f, 0.3f, 0.3f}, 0.0f, doorColors[g], true);
        // what it takes to open it
        {
            static const char* const hints[kGates][2] = {{"MAKE PEACE WITH", "THE WARDEN"}, {"WAKE THE", "GLOW-CAPS"}, {"MERCY OR", "STRENGTH"}, {"HUSH THE TWO", "GARDENERS"}};
            for (int k = 0; k < 2; ++k)
                b.textCentered(hints[g][k], c + glm::vec3(-0.27f, 0.55f - 0.16f * k, 0), glm::vec3(0, 0, 1), glm::vec3(0, 1, 0), 0.0105f, DC_WHITE, true);
        }
        // a carved eye on the door that blinks
        b.box(c + glm::vec3(-0.13f, 0.9f, 0), {0.02f, 0.08f + 0.05f * std::sin(time * 2.0f + g), 0.3f}, 0.0f, doorColors[g], true);
    }
    // save stars: spinning, one per star room (the first star is drawn by the ruins)
    for (int s = 1; s < kStars; ++s) {
        const glm::vec3 c = starPos(s) + glm::vec3(0, 0.08f * std::sin(time * 2.0f + s), 0);
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), time * 1.2f, glm::vec3(0, 1, 0));
        for (int k = 0; k < 4; ++k) b.boxM(base * glm::rotate(glm::mat4(1.0f), k * 0.7853982f, glm::vec3(0, 0, 1)), {0.3f, 0.045f, 0.045f}, k % 2 ? DC_WHITE : DC_YELLOW, true);
    }
    // the pool shimmers
    {
        const glm::vec3 lo = L_.ruinMin[4], hi = L_.ruinMax[4];
        const glm::vec3 pc(0.5f * (lo.x + hi.x) + 1.0f, lo.y + 0.03f, L_.tunnel3End.z + 1.2f);
        for (int i = 0; i < 6; ++i) {
            const float ph = std::fmod(time * 0.35f + i * 0.17f, 1.0f);
            const float r = 0.2f + 1.5f * ph;
            b.box(pc + glm::vec3(std::cos(i * 2.2f) * 1.2f, 0, std::sin(i * 2.2f) * 0.8f), {r, 0.002f, r * 0.7f}, 0.0f, ph < 0.5f ? DC_SKY : DC_TEAL, true);
        }
    }
    // floating ember dust in the lair and the overlook
    for (int room : {5, 6, 4, 7, 8}) {
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        if (eye.x < lo.x - 3.0f || eye.x > hi.x + 3.0f) continue;
        for (int i = 0; i < 24; ++i) {
            const float u = std::fmod(time * (0.04f + 0.01f * (i % 5)) + i * 0.0417f, 1.0f);
            const glm::vec3 p(lo.x + 1.0f + (hi.x - lo.x - 2.0f) * std::fmod(i * 0.381966f + 0.1f * std::sin(time * 0.3f + i), 1.0f), lo.y + 0.3f + (hi.y - lo.y - 0.6f) * u,
                              lo.z + 1.0f + (hi.z - lo.z - 2.0f) * std::fmod(i * 0.618034f, 1.0f));
            b.box(p, {0.011f, 0.011f, 0.011f}, time, room == 6 ? DC_WHITE : room == 4 ? DC_MINT : room == 7 ? DC_PINK : room == 8 ? DC_SKY : DC_AMBER, true);
        }
    }
    // "FILE SAVED" message
    if (messageClock_ > 0.0f) {
        const std::vector<std::string> lines = {"* THE SHIMMERING LIGHT", "FILLS YOU WITH", "DETERMINATION.", "", "FILE SAVED."};
        const float px = 0.016f;
        const glm::vec3 anchor = starPos(messageStar_) + glm::vec3(0, 0.55f, 0);
        const float w = 22 * 6 * px + 0.16f, hh = lines.size() * 10.0f * px + 0.2f;
        const glm::vec3 c = anchor + glm::vec3(0, hh * 0.5f, 0);
        const glm::vec3 nrm = flat(eye - c);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        b.boxM(basis(c, right, up), {w * 0.5f + 0.03f, hh * 0.5f + 0.03f, 0.012f}, DC_WHITE, true);
        b.boxM(basis(c + nrm * 0.01f, right, up), {w * 0.5f, hh * 0.5f, 0.012f}, DC_BLACK, false);
        for (size_t i = 0; i < lines.size(); ++i)
            b.text(lines[i], c + nrm * 0.026f - right * (w * 0.5f - 0.08f) + up * (hh * 0.5f - 0.1f - 7.0f * px - (float)i * 10.0f * px), right, up, px, i == 4 ? DC_YELLOW : DC_WHITE, true);
    }
    // the ending
    if (ending_) {
        const glm::vec3 sp = starPos(3);
        const float k = std::min(1.0f, endingClock_ / 3.0f);
        const std::vector<std::string> lines = {"THE DEEP IS QUIET NOW.", "THE ECHOES REST.", "", "TO BE CONTINUED..."};
        const float px = 0.022f;
        const glm::vec3 c = sp + glm::vec3(0, 1.3f, 0);
        const glm::vec3 nrm = flat(eye - c);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        const float w = 24 * 6 * px, hh = lines.size() * 10.0f * px + 0.2f;
        b.boxM(basis(c, right, up), {w * 0.5f * k, hh * 0.5f, 0.012f}, DC_BLACK, false);
        if (k >= 1.0f)
            for (size_t i = 0; i < lines.size(); ++i) b.textCentered(lines[i], c + nrm * 0.02f + up * (hh * 0.5f - 0.1f - 7.0f * px - (float)i * 10.0f * px), right, up, px, i == 3 ? DC_YELLOW : DC_WHITE, true);
    }
}
