#include "ruins.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr float kTouch = 0.28f;          // how close a hand has to get to press something
constexpr int kSwitchColors[3] = {DC_CYAN, DC_GREEN, DC_RED};   // left: sky, middle: grass, right: fire
constexpr int kGemColors[4] = {DC_RED, DC_YELLOW, DC_GREEN, DC_CYAN};
constexpr float kGemPitch[4] = {0.8f, 1.0f, 1.25f, 1.5f};
constexpr float kWallHeight = 0.55f;     // switches and gems sit this far above the floor: within reach when crawling
constexpr float kGateSeconds = 1.6f;

glm::vec3 flat(glm::vec3 v) {
    v.y = 0;
    return glm::length(v) > 1e-4f ? glm::normalize(v) : glm::vec3(0, 0, 1);
}
glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
// A framed board with lines of text, standing on a wall: faces along `normal` (into the room).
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
}  // namespace

constexpr int Ruins::kSwitchSolution[3];

void Ruins::init(const MapLayout& layout) {
    L_ = layout;
    pressed_.clear();
    seq_.clear();
    mode_ = IDLE;
    switchesSolved_ = gemsSolved_ = saved_ = false;
    gate_[0] = gate_[1] = 0;
    gateOpening_[0] = gateOpening_[1] = false;
    collisionDirty_ = true;
    for (auto& r : near_)
        for (bool& n : r) n = false;
    for (int i = 0; i < 3; ++i) switchLit_[i] = false;
}

// A point in room `room` by offset from its west-south... corner: x along the room, z from the north wall (min z)
glm::vec3 Ruins::pos(int room, float x, float y, float z) const { return {L_.ruinMin[room].x + x, L_.ruinMin[room].y + y, L_.ruinMin[room].z + z}; }

glm::vec3 Ruins::switchPos(int i) const { return pos(0, 2.25f * (i + 1), kWallHeight, 0.05f); }
glm::vec3 Ruins::gemPos(int i) const { return pos(1, 1.2f + 2.2f * i, kWallHeight, 0.05f); }
glm::vec3 Ruins::startPos() const { return glm::vec3(L_.ruinMin[1].x + 4.5f, L_.ruinMin[1].y + kWallHeight, L_.ruinMax[1].z - 0.05f); }
glm::vec3 Ruins::starPos() const { return 0.5f * (L_.ruinMin[2] + L_.ruinMax[2]) * glm::vec3(1, 0, 1) + glm::vec3(0, L_.ruinMin[2].y + 0.75f, 0); }

void Ruins::restore(bool switches, bool gems) {
    switchesSolved_ = switches;
    gemsSolved_ = gems;
    if (switches) for (int i = 0; i < 3; ++i) switchLit_[i] = true;
    if (gems) mode_ = DONE;
    gateOpening_[0] = switches;
    gateOpening_[1] = gems;
    gate_[0] = switches ? 1.0f : 0.0f;
    gate_[1] = gems ? 1.0f : 0.0f;
    collisionDirty_ = true;
}

void Ruins::emit(StoryEvent::Type t, int id, float amount) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.amount = amount;
    events_.push_back(e);
}

void Ruins::failSound() {
    emit(StoryEvent::Thump);
    emit(StoryEvent::Haptic, -1, 0.7f);
}

void Ruins::newSequence() {
    seq_.clear();
    for (int i = 0; i < 3; ++i) {
        rng_ = rng_ * 1664525u + 1013904223u;
        seq_.push_back((int)((rng_ >> 16) & 3));
    }
    shownSteps_ = inputSteps_ = 0;
    showClock_ = 0.8f;
    lit_ = -1;
}

void Ruins::touchSwitch(int i, int hand) {
    if (switchesSolved_ || switchLit_[i]) return;
    emit(StoryEvent::Haptic, hand, 0.5f);
    pressed_.push_back(i);
    const size_t k = pressed_.size() - 1;
    if (pressed_[k] != kSwitchSolution[k]) {  // wrong one: everything resets
        failSound();
        for (int j = 0; j < 3; ++j) {
            switchLit_[j] = false;
            switchFlash_[j] = j == i ? 1.0f : 0.0f;
        }
        pressed_.clear();
        return;
    }
    switchLit_[i] = true;
    emit(StoryEvent::Blip, 4, 0.9f + 0.2f * (float)k);
    if (pressed_.size() == 3) {
        switchesSolved_ = true;
        gateOpening_[0] = true;
        collisionDirty_ = true;
        emit(StoryEvent::Blip, 4, 1.6f);
        emit(StoryEvent::Haptic, -1, 0.8f);
    }
}

void Ruins::touchGem(int i, int hand) {
    if (mode_ != INPUT) return;
    emit(StoryEvent::Haptic, hand, 0.5f);
    gemFlash_[i] = 1.0f;
    if (seq_[inputSteps_] != i) {
        failSound();
        mode_ = IDLE;
        return;
    }
    emit(StoryEvent::Blip, 4, kGemPitch[i]);
    if (++inputSteps_ == (int)seq_.size()) {
        mode_ = DONE;
        gemsSolved_ = true;
        gateOpening_[1] = true;
        collisionDirty_ = true;
        emit(StoryEvent::Blip, 4, 1.6f);
        emit(StoryEvent::Haptic, -1, 0.8f);
    }
}

void Ruins::update(float dt, const HandIn hands[2]) {
    clock_ += dt;
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    for (int i = 0; i < 3; ++i) switchFlash_[i] = std::max(0.0f, switchFlash_[i] - dt * 2.0f);
    for (int i = 0; i < 4; ++i) gemFlash_[i] = std::max(0.0f, gemFlash_[i] - dt * 2.5f);
    messageClock_ = std::max(0.0f, messageClock_ - dt);

    // the gem pattern plays itself
    if (mode_ == SHOW) {
        showClock_ -= dt;
        if (lit_ >= 0) {
            litClock_ -= dt;
            if (litClock_ <= 0) {
                lit_ = -1;
                showClock_ = 0.25f;
                if (shownSteps_ == (int)seq_.size()) mode_ = INPUT;
            }
        } else if (showClock_ <= 0 && shownSteps_ < (int)seq_.size()) {
            lit_ = seq_[shownSteps_++];
            litClock_ = 0.6f;
            gemFlash_[lit_] = 1.0f;
            emit(StoryEvent::Blip, 4, kGemPitch[lit_]);
        }
    }

    // touching: a target counts when a hand comes within reach (once, until it leaves)
    struct Target {
        int slot;
        glm::vec3 p;
        float r;
    };
    std::vector<Target> targets;
    for (int i = 0; i < 3; ++i) targets.push_back({i, switchPos(i), kTouch});
    for (int i = 0; i < 4; ++i) targets.push_back({3 + i, gemPos(i), kTouch});
    targets.push_back({7, startPos(), kTouch});
    targets.push_back({8, starPos(), 0.4f});
    for (int h = 0; h < 2; ++h) {
        for (const Target& t : targets) {
            const bool in = hands[h].active && glm::distance(hands[h].pos, t.p) < t.r;
            const bool fresh = in && !near_[h][t.slot];
            near_[h][t.slot] = in;
            if (!fresh || cooldown_ > 0) continue;
            if (t.slot < 3) {
                touchSwitch(t.slot, h);
            } else if (t.slot < 7) {
                touchGem(t.slot - 3, h);
            } else if (t.slot == 7) {
                if (mode_ == IDLE) {  // the violet crystal starts the pattern
                    newSequence();
                    mode_ = SHOW;
                    emit(StoryEvent::Haptic, h, 0.5f);
                }
            } else if (t.slot == 8) {
                saved_ = true;
                saveTouched_ = true;
                emit(StoryEvent::Blip, 4, 1.3f);
                emit(StoryEvent::Haptic, -1, 0.6f);
            }
            cooldown_ = 0.15f;
        }
    }

    for (int g = 0; g < 2; ++g)
        if (gateOpening_[g] && gate_[g] < 1.0f) gate_[g] = std::min(1.0f, gate_[g] + dt / kGateSeconds);
}

bool Ruins::takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx) {
    if (!collisionDirty_) return false;
    collisionDirty_ = false;
    pos = pillarPos_;
    idx = pillarIdx_;
    DecorMesh scratch;
    DecorBuilder b(&scratch);
    for (int g = 0; g < 2; ++g) {
        if (gateOpening_[g]) continue;  // collision goes the moment it starts to open
        const int room = g;
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        b.box({hi.x - 0.125f, lo.y + L_.doorH * 0.5f, 0.5f * (lo.z + hi.z)}, {0.125f, L_.doorH * 0.5f, L_.doorHalfW}, 0.0f, DC_STONE, false, true);
    }
    const uint32_t base = (uint32_t)pos.size();
    pos.insert(pos.end(), b.collisionPositions().begin(), b.collisionPositions().end());
    for (uint32_t i : b.collisionIndices()) idx.push_back(base + i);
    return true;
}

void Ruins::buildStatic(DecorMesh& out) {
    DecorBuilder b(&out);
    const float zc = L_.tunnel3End.z;
    // pillars in the first two rooms (with collision), torches on the walls
    DecorMesh colScratch;
    DecorBuilder cb(&colScratch);
    for (int room = 0; room < 2; ++room) {
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        const float h = hi.y - lo.y;
        for (float fx : {3.0f, 6.0f})
            for (float dz : {-2.0f, 2.0f}) {
                const glm::vec3 c(lo.x + fx, lo.y + h * 0.5f, zc + dz);
                b.box(c, {0.28f, h * 0.5f, 0.28f}, 0.0f, DC_STONE);
                cb.box(c, {0.28f, h * 0.5f, 0.28f}, 0.0f, DC_STONE, false, true);
                b.box(c + glm::vec3(0, -h * 0.5f + 0.1f, 0), {0.36f, 0.1f, 0.36f}, 0.0f, DC_STONE);
                b.box(c + glm::vec3(0, h * 0.5f - 0.1f, 0), {0.36f, 0.1f, 0.36f}, 0.0f, DC_STONE);
            }
    }
    pillarPos_ = cb.collisionPositions();
    pillarIdx_ = cb.collisionIndices();
    collisionDirty_ = true;
    for (int room = 0; room < 3; ++room) {
        const glm::vec3 lo = L_.ruinMin[room], hi = L_.ruinMax[room];
        for (float t : {0.25f, 0.75f})
            for (int side = 0; side < 2; ++side) {
                const float z = side == 0 ? lo.z + 0.1f : hi.z - 0.1f;
                const glm::vec3 c(lo.x + (hi.x - lo.x) * t, lo.y + 1.5f, z);
                b.box(c, {0.07f, 0.18f, 0.05f}, 0.0f, DC_WOOD_DARK);
                b.box(c + glm::vec3(0, 0.26f, 0), {0.05f, 0.08f, 0.04f}, 0.0f, DC_AMBER, true);
            }
    }
    // room 1: sockets for the switches and the riddle on the far wall
    {
        const glm::vec3 lo = L_.ruinMin[0], hi = L_.ruinMax[0];
        for (int i = 0; i < 3; ++i) b.box(switchPos(i) - glm::vec3(0, 0, 0.02f), {0.3f, 0.3f, 0.03f}, 0.0f, DC_WOOD_DARK);
        sign(b, {lo.x + 4.5f, lo.y + 1.5f, hi.z - 0.04f}, {0, 0, -1}, {"FIRST THE FIRE.", "THEN THE SKY.", "LAST THE GRASS."}, 0.02f, DC_AMBER);
        sign(b, {lo.x + 0.04f, lo.y + 1.7f, zc - 3.2f}, {1, 0, 0}, {"WELCOME TO", "THE RUINS."}, 0.018f, DC_WHITE);
    }
    // room 2: sockets, the start crystal, instructions
    {
        const glm::vec3 lo = L_.ruinMin[1], hi = L_.ruinMax[1];
        for (int i = 0; i < 4; ++i) b.box(gemPos(i) - glm::vec3(0, 0, 0.02f), {0.3f, 0.3f, 0.03f}, 0.0f, DC_WOOD_DARK);
        b.box(startPos() + glm::vec3(0, 0, 0.0f), {0.26f, 0.26f, 0.05f}, 0.0f, DC_VIOLET, true);
        sign(b, {lo.x + 4.5f, lo.y + 1.7f, hi.z - 0.04f}, {0, 0, -1}, {"TOUCH THE PURPLE", "CRYSTAL. WATCH THE GEMS.", "THEN REPEAT THEM."}, 0.017f, DC_VIOLET);
        (void)hi;
    }
    // room 3: the save point's pedestal and a farewell
    {
        const glm::vec3 lo = L_.ruinMin[2], hi = L_.ruinMax[2];
        const glm::vec3 c = starPos();
        b.box({c.x, lo.y + 0.15f, c.z}, {0.3f, 0.15f, 0.3f}, 0.0f, DC_STONE);
        sign(b, {lo.x + 0.04f, lo.y + 1.7f, zc}, {1, 0, 0}, {"REST HERE. THE STAR", "WILL REMEMBER YOU.", "THE WARDEN WAITS", "BEYOND THE DOOR."}, 0.018f, DC_YELLOW);
        (void)hi;
    }
}

void Ruins::buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const {
    DecorBuilder b(&out);
    // switches: dark until pressed, glowing once pressed; a failed press flashes
    for (int i = 0; i < 3; ++i) {
        const bool on = switchLit_[i] || switchesSolved_;
        const float flash = switchFlash_[i];
        const int col = flash > 0.5f ? DC_WHITE : on ? kSwitchColors[i] : DC_IRON;
        b.box(switchPos(i) + glm::vec3(0, 0, 0.03f - (on ? 0.03f : 0.0f)), {0.2f, 0.2f, 0.05f}, 0.0f, col, on || flash > 0.5f);
    }
    // gems
    for (int i = 0; i < 4; ++i) {
        const bool lit = lit_ == i || gemFlash_[i] > 0.4f;
        const float spin = time * 1.5f + (float)i;
        b.box(gemPos(i) + glm::vec3(0, 0, 0.08f), {0.17f, 0.17f, 0.12f}, spin, lit ? DC_WHITE : kGemColors[i], lit || gemsSolved_);
        b.box(gemPos(i) + glm::vec3(0, 0, 0.08f), {0.12f, 0.12f, 0.16f}, spin + 0.78f, kGemColors[i], true);
    }
    // gates: sink into the floor when opened
    for (int g = 0; g < 2; ++g) {
        if (gate_[g] >= 1.0f) continue;
        const glm::vec3 lo = L_.ruinMin[g], hi = L_.ruinMax[g];
        const float dh = L_.doorH, sink = gate_[g] * (dh + 0.1f);
        const glm::vec3 c(hi.x - 0.125f, lo.y + dh * 0.5f - sink, 0.5f * (lo.z + hi.z));
        b.box(c, {0.125f, dh * 0.5f, L_.doorHalfW}, 0.0f, DC_STONE);
        b.box(c + glm::vec3(-0.13f, -0.3f, 0), {0.02f, 0.3f, 0.3f}, 0.0f, g == 0 ? DC_RED : DC_VIOLET, true);  // a seal on the inside face
        {
            static const char* const hints[2][2] = {{"SOLVE THE RIDDLE", "TO OPEN"}, {"REPEAT THE", "GEMS' PATTERN"}};
            for (int k = 0; k < 2; ++k)
                b.textCentered(hints[g][k], c + glm::vec3(-0.27f, 0.55f - 0.16f * k, 0), glm::vec3(0, 0, 1), glm::vec3(0, 1, 0), 0.0105f, DC_WHITE, true);
        }
    }
    // the save point: a spinning star
    {
        const glm::vec3 c = starPos() + glm::vec3(0, 0.08f * std::sin(time * 2.0f), 0);
        const glm::mat4 base = glm::translate(glm::mat4(1.0f), c) * glm::rotate(glm::mat4(1.0f), time * 1.2f, glm::vec3(0, 1, 0));
        for (int k = 0; k < 4; ++k)  // four bars through the centre make an eight-pointed star
            b.boxM(base * glm::rotate(glm::mat4(1.0f), k * 0.7853982f, glm::vec3(0, 0, 1)), {0.3f, 0.045f, 0.045f}, k % 2 ? DC_WHITE : DC_YELLOW, true);
    }
    // "* THE SHIMMERING LIGHT FILLS YOU WITH DETERMINATION."
    if (messageClock_ > 0.0f) {
        const std::vector<std::string> lines = {"* THE SHIMMERING LIGHT", "FILLS YOU WITH", "DETERMINATION.", "", "FILE SAVED."};
        const float px = 0.016f;
        const glm::vec3 anchor = starPos() + glm::vec3(0, 0.55f, 0);
        const float w = 22 * 6 * px + 0.16f, h = lines.size() * 10.0f * px + 0.2f;
        const glm::vec3 c = anchor + glm::vec3(0, h * 0.5f, 0);
        const glm::vec3 nrm = flat(eye - c);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        b.boxM(basis(c, right, up), {w * 0.5f + 0.03f, h * 0.5f + 0.03f, 0.012f}, DC_WHITE, true);
        b.boxM(basis(c + nrm * 0.01f, right, up), {w * 0.5f, h * 0.5f, 0.012f}, DC_BLACK, false);
        for (size_t i = 0; i < lines.size(); ++i)
            b.text(lines[i], c + nrm * 0.026f - right * (w * 0.5f - 0.08f) + up * (h * 0.5f - 0.1f - 7.0f * px - (float)i * 10.0f * px), right, up, px, i == 4 ? DC_YELLOW : DC_WHITE, true);
    }
}
