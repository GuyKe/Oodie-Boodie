#include "hub.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
const glm::vec3 kUp(0, 1, 0);
const char* kRows[4] = {"ZXCVBNM-<\n", "ASDFGHJKL", "QWERTYUIOP", "1234567890"};
const char* kCosLabels[COS_COUNT] = {"NONE", "HELMET", "TOP HAT", "CROWN", "EARS"};
const char* kModeLabels[MODE_COUNT] = {"FREE", "INFECT", "FREEZE", "HIDE"};
const char* kModeNames[MODE_COUNT] = {"FREE PLAY", "INFECTION", "FREEZE TAG", "HIDE AND SEEK"};
constexpr float kKeyPitch = 0.17f, kKeyHalf = 0.075f;
constexpr float kDeskTop = 0.67f;  // above the floor
constexpr float kPedX = 3.5f, kPedZ0 = 2.5f, kPedPitch = 0.85f;
constexpr float kPadX = 3.6f, kPadZ0 = 6.95f, kPadPitch = 0.85f;
constexpr float kScreenX = 3.9f;

glm::vec3 keyCenter(float y0, int row, int i, int n) {
    return {2.95f + kKeyPitch * row, y0 + kDeskTop + 0.3f + 0.025f * row, 0.1f + (i - (n - 1) * 0.5f) * kKeyPitch};
}

// Flat sign: a thin backing board in the wall plane facing +x (west wall) or -x (east wall), with text lines.
struct Panel {
    glm::vec3 center, normal, right;
    float halfW, halfH;
};
Panel makePanel(bool west, float y0, float z, float yCenter, float halfW, float halfH) {
    Panel p;
    p.normal = west ? glm::vec3(1, 0, 0) : glm::vec3(-1, 0, 0);
    p.right = glm::cross(kUp, p.normal);
    // Front face 0.07 in front of the wall surface seen at 2-4.4 m (west -2.37..-2.48, east 4.96..5.06).
    p.center = {west ? -2.36f : 4.9f, y0 + yCenter, z};
    p.halfW = halfW;
    p.halfH = halfH;
    return p;
}
void drawPanel(DecorBuilder& b, const Panel& p, int frameColor) {
    glm::vec3 half(0.06f, p.halfH, p.halfW);
    b.box(p.center, half, 0.0f, DC_BOARD);
    // frame strips
    float t = 0.05f;
    glm::vec3 n = p.normal * 0.02f;
    b.box(p.center + n + kUp * (p.halfH - t * 0.5f), {0.07f, t * 0.5f, p.halfW + t}, 0, frameColor);
    b.box(p.center + n - kUp * (p.halfH - t * 0.5f), {0.07f, t * 0.5f, p.halfW + t}, 0, frameColor);
    b.box(p.center + n + p.right * (p.halfW + t * 0.5f), {0.07f, p.halfH + t, t * 0.5f}, 0, frameColor);
    b.box(p.center + n - p.right * (p.halfW + t * 0.5f), {0.07f, p.halfH + t, t * 0.5f}, 0, frameColor);
}
void panelLine(DecorBuilder& b, const Panel& p, const std::string& s, float yFromTop, float pixel, int color, bool centered = false) {
    glm::vec3 front = p.center + p.normal * 0.075f;
    glm::vec3 base = front + kUp * (p.halfH - yFromTop) - p.right * (centered ? 0.0f : (p.halfW - 0.12f));
    if (centered) b.textCentered(s, base, p.right, kUp, pixel, color, true);
    else b.text(s, base - kUp * DecorBuilder::textHeight(pixel), p.right, kUp, pixel, color, true);
}
}  // namespace

void Hub::build(const CollisionWorld& /*world*/, const glm::vec3& spawnFloor, float yaw, DecorBuilder& b) {
    spawn_ = {1.5f, 0.0f, 0.0f};
    y0_ = 0.0f;
    const float y0 = y0_;
    {
        glm::mat4 R = glm::rotate(glm::mat4(1.0f), yaw, kUp);
        place_ = glm::translate(glm::mat4(1.0f), spawnFloor - glm::vec3(R * glm::vec4(spawn_, 1.0f))) * R;
        placeInv_ = glm::inverse(place_);
        b.setTransform(place_);
    }
    targets_.clear();
    keyDefs_.clear();

    // ---- spawn pad: a glowing square on the floor
    {
        glm::vec3 c(spawn_.x, y0 + 0.01f, spawn_.z);
        float h = 1.2f, t = 0.05f;
        b.box(c + glm::vec3(h, 0, 0), {t, 0.01f, h}, 0, DC_CYAN, true);
        b.box(c - glm::vec3(h, 0, 0), {t, 0.01f, h}, 0, DC_CYAN, true);
        b.box(c + glm::vec3(0, 0, h), {h, 0.01f, t}, 0, DC_CYAN, true);
        b.box(c - glm::vec3(0, 0, h), {h, 0.01f, t}, 0, DC_CYAN, true);
    }

    // ---- free-standing stone walls the boards hang on (the lobby), closed at the spawn end, standing on a deck
    {
        b.box({1.27f, -0.75f, 5.0f}, {4.3f, 0.75f, 7.8f}, 0, DC_TAN, false, true);
        b.box({-2.72f, 2.35f, 5.15f}, {0.3f, 2.35f, 7.35f}, 0, DC_STONE, false, true);
        b.box({5.26f, 2.35f, 5.15f}, {0.3f, 2.35f, 7.35f}, 0, DC_STONE, false, true);
        b.box({1.27f, 2.35f, -2.5f}, {4.3f, 2.35f, 0.3f}, 0, DC_STONE, false, true);
        b.box({-2.72f, 4.75f, 5.15f}, {0.38f, 0.07f, 7.43f}, 0, DC_WOOD_DARK);
        b.box({5.26f, 4.75f, 5.15f}, {0.38f, 0.07f, 7.43f}, 0, DC_WOOD_DARK);
    }

    // ---- west wall: update log + how to play
    {
        Panel p = makePanel(true, y0, zc_[0], 3.2f, 1.9f, 1.2f);
        drawPanel(b, p, DC_WOOD_DARK);
        panelLine(b, p, "UPDATE LOG", 0.1f, 0.036f, DC_AMBER);
        const char* lines[] = {"- NEW FLOWER CAVE MAP", "- NEW PLAYER MODEL", "- SUN SHAFT OVER THE FLOWERS", "- TUNNEL TO THE GRASS COURT",
                               "- MIRROR AND COSMETICS", "- NAME COMPUTER", "NEXT: ONLINE TAG"};
        float y = 0.5f;
        for (int i = 0; i < 7; i++, y += 0.23f) panelLine(b, p, lines[i], y, 0.02f, i == 6 ? DC_CYAN : DC_WHITE);

        Panel q = makePanel(true, y0, zc_[2], 3.2f, 1.9f, 1.2f);
        drawPanel(b, q, DC_WOOD_DARK);
        panelLine(b, q, "HOW TO PLAY", 0.1f, 0.036f, DC_AMBER);
        const char* how[] = {"MOVE WITH YOUR ARMS", "PUSH OFF WALLS AND FLOOR", "POKE BUTTONS WITH A HAND", "TRY THE MIRROR AND HATS",
                             "PICK A NAME AT THE COMPUTER", "ONLINE TAG IS COMING"};
        y = 0.5f;
        for (int i = 0; i < 6; i++, y += 0.25f) panelLine(b, q, how[i], y, 0.021f, i == 5 ? DC_CYAN : DC_WHITE);
    }

    // ---- mirror (west side, standing free at x = -1)
    {
        const float mx = -1.0f, cy = y0 + 1.4f, cz = zc_[1], hw = 1.6f, hh = 1.3f;
        mirror_.enabled = true;
        mirror_.center = {mx, cy, cz};
        mirror_.right = {0, 0, -1};
        mirror_.up = kUp;
        mirror_.normal = {1, 0, 0};
        mirror_.halfW = hw;
        mirror_.halfH = hh;
        glm::vec3 r = mirror_.right * hw, u = kUp * hh, c(mx, cy, cz);
        b.quad(c - r - u, c + r - u, c + r + u, c - r + u, DC_GLASS);  // normal = right x up = +x
        b.box({mx - 0.03f, cy, cz}, {0.02f, hh + 0.1f, hw + 0.1f}, 0, DC_GLASS, false, true);
        b.box({mx - 0.04f, cy, cz + hw + 0.06f}, {0.05f, hh + 0.15f, 0.06f}, 0, DC_WOOD, false, true);
        b.box({mx - 0.04f, cy, cz - hw - 0.06f}, {0.05f, hh + 0.15f, 0.06f}, 0, DC_WOOD, false, true);
        b.box({mx - 0.04f, cy + hh + 0.1f, cz}, {0.05f, 0.1f, hw + 0.12f}, 0, DC_WOOD, false, true);
        b.box({mx - 0.04f, cy - hh - 0.05f, cz}, {0.05f, 0.05f, hw + 0.12f}, 0, DC_WOOD, false, true);
        // feet
        b.box({mx - 0.2f, y0 + 0.04f, cz + hw}, {0.3f, 0.04f, 0.07f}, 0, DC_WOOD_DARK, false, true);
        b.box({mx - 0.2f, y0 + 0.04f, cz - hw}, {0.3f, 0.04f, 0.07f}, 0, DC_WOOD_DARK, false, true);
        // sign over the frame
        b.box({mx - 0.04f, y0 + 3.2f, cz}, {0.04f, 0.22f, 1.0f}, 0, DC_BOARD);
        b.textCentered("MIRROR", {mx + 0.01f, y0 + 3.2f, cz}, mirror_.right, kUp, 0.04f, DC_AMBER, true);
        mirrorPlate_ = {mx + 0.02f, cy + hh + 0.1f, cz};
    }

    // ---- computer desk (east side)
    {
        b.box({3.45f, y0 + 0.62f, 0.1f}, {0.6f, 0.05f, 1.5f}, 0, DC_WOOD, false, true);
        for (float dz : {-1.35f, 1.55f})
            for (float dx : {2.95f, 3.95f}) b.box({dx, y0 + 0.31f, dz}, {0.04f, 0.31f, 0.04f}, 0, DC_WOOD_DARK, false, true);
        // monitor on a stand
        b.box({kScreenX + 0.05f, y0 + 0.92f, 0.1f}, {0.05f, 0.27f, 0.12f}, 0, DC_IRON, false, true);
        b.box({kScreenX + 0.04f, y0 + 1.75f, 0.1f}, {0.04f, 0.58f, 1.3f}, 0, DC_IRON, false, true);
        screenCenter_ = {kScreenX - 0.005f, y0 + 1.75f, 0.1f};
        // power button base + label + header board
        b.box({3.0f, y0 + kDeskTop + 0.01f, 1.35f}, {0.14f, 0.01f, 0.14f}, 0, DC_IRON);
        b.textCentered("POWER", {3.32f, y0 + kDeskTop + 0.006f, 1.35f}, {0, 0, 1}, {1, 0, 0}, 0.012f, DC_WHITE, true);
        Panel h = makePanel(false, y0, 0.1f, 3.4f, 1.3f, 0.4f);
        drawPanel(b, h, DC_WOOD_DARK);
        panelLine(b, h, "NAME COMPUTER", 0.4f, 0.032f, DC_CYAN, true);
        targets_.push_back({kPower, {3.0f, y0 + kDeskTop + 0.1f, 1.35f}, {0.15f, 0.12f, 0.15f}});
        for (int r = 0; r < 4; r++) {
            int n = (int)std::strlen(kRows[r]);
            for (int i = 0; i < n; i++) {
                char ch = kRows[r][i];
                int id = kKeyBase + (int)keyDefs_.size();
                keyDefs_.push_back({ch, ch == '<' ? 1 : ch == '\n' ? 2 : 0});
                targets_.push_back({id, keyCenter(y0, r, i, n), {kKeyHalf, 0.1f, kKeyHalf}});
            }
        }
    }

    // ---- cosmetics (east side, z 2.5 .. 5.9)
    {
        Panel h = makePanel(false, y0, zc_[1] + 0.0f, 3.4f, 1.7f, 0.45f);
        drawPanel(b, h, DC_WOOD_DARK);
        panelLine(b, h, "COSMETICS", 0.45f, 0.05f, DC_MAGENTA, true);
        for (int i = 0; i < COS_COUNT; i++) {
            float z = kPedZ0 + kPedPitch * i;
            b.box({kPedX, y0 + 0.4f, z}, {0.28f, 0.4f, 0.28f}, 0, DC_STONE, false, true);
            b.textCentered(kCosLabels[i], {kPedX - 0.282f, y0 + 0.55f, z}, {0, 0, 1}, kUp, 0.012f, DC_WHITE, true);
            if (i == COS_NONE) {
                b.textCentered("X", {kPedX, y0 + 1.0f, z}, {0, 0, 1}, kUp, 0.05f, DC_RED, true);
            } else {
                glm::mat4 f = glm::translate(glm::mat4(1), glm::vec3(kPedX, y0 + 0.98f, z)) * glm::rotate(glm::mat4(1), -1.5708f, kUp);
                addCosmetic(b, i, f, 1.0f);
            }
            targets_.push_back({kPedBase + i, {kPedX, y0 + 0.95f, z}, {0.35f, 0.3f, 0.35f}});
        }
        pedestalBase_ = {kPedX, y0 + 0.8f, kPedZ0};
    }

    // ---- game modes (east side, z 6.95 .. 9.5)
    {
        Panel h = makePanel(false, y0, zc_[2], 3.4f, 1.7f, 0.45f);
        drawPanel(b, h, DC_WOOD_DARK);
        panelLine(b, h, "GAME MODES", 0.45f, 0.05f, DC_GREEN, true);
        Panel s = makePanel(false, y0, zc_[2], 2.6f, 1.7f, 0.3f);
        drawPanel(b, s, DC_WOOD_DARK);
        modeBoard_ = s.center;
        for (int i = 0; i < MODE_COUNT; i++) {
            float z = kPadZ0 + kPadPitch * i;
            b.textCentered(kModeLabels[i], {kPadX, y0 + 0.088f, z}, {0, 0, 1}, {1, 0, 0}, 0.014f, DC_WHITE, true);
            targets_.push_back({kModeBase + i, {kPadX, y0 + 0.3f, z}, {0.4f, 0.25f, 0.4f}});
        }
    }

    typed_ = profile_.name;
    typedInit_ = true;
    dirty_ = true;
    b.setTransform(glm::mat4(1.0f));
    // the mirror was described in the hub's frame; the renderer wants world space
    {
        glm::mat3 R(place_);
        mirror_.center = glm::vec3(place_ * glm::vec4(mirror_.center, 1.0f));
        mirror_.right = R * mirror_.right;
        mirror_.up = R * mirror_.up;
        mirror_.normal = R * mirror_.normal;
    }
}

bool Hub::inside(const Target& t, const glm::vec3& p) const {
    glm::vec3 d = glm::abs(p - t.center);
    return d.x <= t.half.x && d.y <= t.half.y && d.z <= t.half.z;
}

bool Hub::targetActive(const Target& t) const {
    if (t.id >= kKeyBase && t.id < kPedBase) return computerOn_;
    return true;
}

int Hub::pokeAt(const glm::vec3& pWorld) {
    const glm::vec3 p = glm::vec3(placeInv_ * glm::vec4(pWorld, 1.0f));
    for (const Target& t : targets_)
        if (targetActive(t) && inside(t, p)) return t.id;
    return -1;
}

int Hub::keyTarget(char c) const {
    for (size_t i = 0; i < keyDefs_.size(); i++)
        if (keyDefs_[i].ch == c) return kKeyBase + (int)i;
    return -1;
}
int Hub::pedestalTarget(int cosmetic) const { return kPedBase + cosmetic; }
int Hub::modeTarget(int mode) const { return kModeBase + mode; }
glm::vec3 Hub::targetCenter(int id) const {
    for (const Target& t : targets_)
        if (t.id == id) return glm::vec3(place_ * glm::vec4(t.center, 1.0f));
    return glm::vec3(0);
}

void Hub::press(int id) {
    pressedTarget_ = id;
    pressFlash_ = 0.2f;
    dirty_ = true;
    if (id == kPower) {
        computerOn_ = !computerOn_;
        if (computerOn_) typed_ = profile_.name;
    } else if (id >= kKeyBase && id < kPedBase) {
        if (!computerOn_) return;
        const KeyDef& k = keyDefs_[id - kKeyBase];
        if (k.special == 1) {
            if (!typed_.empty()) typed_.pop_back();
        } else if (k.special == 2) {
            std::string n = sanitizeName(typed_);
            if (n.empty()) n = "OODIE";
            profile_.name = n;
            typed_ = n;
            savedFlash_ = 1.6f;
            saveRequested_ = true;
        } else if (typed_.size() < kMaxNameLength) {
            typed_.push_back(k.ch);
        }
    } else if (id >= kPedBase && id < kModeBase) {
        profile_.cosmetic = id - kPedBase;
        saveRequested_ = true;
    } else if (id >= kModeBase) {
        viewMode_ = id - kModeBase;
        if (viewMode_ == MODE_FREEPLAY) {
            profile_.mode = MODE_FREEPLAY;
            saveRequested_ = true;
        }
    }
}

int Hub::update(float dt, const glm::vec3 hands[2], const bool active[2]) {
    int buzz = 0;
    caretClock_ += dt;
    bool caret = std::fmod(caretClock_, 1.0f) < 0.5f;
    if (computerOn_ && caret != caretOn_) dirty_ = true;
    caretOn_ = caret;
    if (savedFlash_ > 0) {
        savedFlash_ -= dt;
        if (savedFlash_ <= 0) dirty_ = true;
    }
    if (pressFlash_ > 0) {
        pressFlash_ -= dt;
        if (pressFlash_ <= 0) { pressedTarget_ = -1; dirty_ = true; }
    }
    for (int h = 0; h < 2; h++) {
        cooldown_[h] = std::max(0.0f, cooldown_[h] - dt);
        int id = active[h] ? pokeAt(hands[h]) : -1;
        if (id != current_[h]) {
            current_[h] = id;
            if (id >= 0 && cooldown_[h] <= 0) {
                press(id);
                cooldown_[h] = 0.25f;
                buzz |= 1 << h;
            }
        }
    }
    return buzz;
}

bool Hub::takeDynamicMesh(DecorMesh& out) {
    if (!dirty_) return false;
    dirty_ = false;
    rebuildDynamic();
    out = dyn_;
    return true;
}

void Hub::rebuildDynamic() {
    dyn_.clear();
    DecorBuilder b(&dyn_);
    b.setTransform(place_);
    const float y0 = y0_;
    const glm::vec3 east(0, 0, 1);

    // screen
    b.box({kScreenX - 0.0f, y0 + 1.75f, 0.1f}, {0.02f, 0.5f, 1.22f}, 0, DC_BLACK);
    glm::vec3 sc = screenCenter_;
    if (!computerOn_) {
        b.textCentered("PRESS THE POWER BUTTON", sc - kUp * 0.0f - glm::vec3(0.02f, 0, 0), east, kUp, 0.017f, DC_STONE, true);
    } else {
        glm::vec3 f = sc - glm::vec3(0.02f, 0, 0);
        b.textCentered("OODIE OS", f + kUp * 0.37f, east, kUp, 0.03f, DC_AMBER, true);
        b.textCentered("ENTER YOUR NAME", f + kUp * 0.12f, east, kUp, 0.024f, DC_CYAN, true);
        std::string shown = typed_;
        if (caretOn_ && shown.size() < kMaxNameLength) shown += "_";
        b.textCentered(shown, f - kUp * 0.1f, east, kUp, 0.032f, DC_WHITE, true);
        if (savedFlash_ > 0) b.textCentered("NAME SAVED!", f - kUp * 0.34f, east, kUp, 0.028f, DC_GREEN, true);
        else b.textCentered("OK SAVES YOUR NAME", f - kUp * 0.34f, east, kUp, 0.016f, DC_STONE, true);
    }

    // power button: red off, green on
    b.box({3.0f, y0 + kDeskTop + 0.06f, 1.35f}, {0.09f, 0.04f, 0.09f}, 0, computerOn_ ? DC_GREEN : DC_RED, true);

    // hologram keys
    for (size_t i = 0; i < keyDefs_.size(); i++) {
        int id = kKeyBase + (int)i;
        int row = 0, idx = (int)i;
        while (idx >= (int)std::strlen(kRows[row])) { idx -= (int)std::strlen(kRows[row]); row++; }
        glm::vec3 c = keyCenter(y0, row, idx, (int)std::strlen(kRows[row]));
        bool pressed = pressedTarget_ == id;
        int color = !computerOn_ ? DC_STONE : pressed ? DC_GREEN : DC_WOOD_DARK;
        b.box(c - kUp * (pressed ? 0.02f : 0.0f), {kKeyHalf, 0.012f, kKeyHalf}, 0, color, computerOn_ && pressed);
        if (!computerOn_) continue;
        const KeyDef& k = keyDefs_[i];
        std::string label = k.special == 1 ? "<" : k.special == 2 ? "OK" : std::string(1, k.ch);
        float px = k.special == 2 ? 0.011f : 0.016f;
        b.textCentered(label, c + kUp * (pressed ? -0.007f : 0.014f), east, {1, 0, 0}, px, k.special == 2 ? DC_GREEN : DC_CYAN, true);
    }

    // cosmetic pedestals: ring glows green on the equipped one
    for (int i = 0; i < COS_COUNT; i++) {
        float z = kPedZ0 + kPedPitch * i;
        bool on = profile_.cosmetic == i;
        b.box({kPedX, y0 + 0.805f, z}, {0.3f, 0.012f, 0.3f}, 0, on ? DC_GREEN : DC_STONE, on);
    }

    // game mode pads and the status board
    for (int i = 0; i < MODE_COUNT; i++) {
        float z = kPadZ0 + kPadPitch * i;
        bool sel = viewMode_ == i;
        int color = sel ? (i == MODE_FREEPLAY ? DC_GREEN : DC_AMBER) : DC_WOOD_DARK;
        b.box({kPadX, y0 + 0.04f, z}, {0.36f, 0.04f, 0.36f}, 0, color, sel);
    }
    {
        glm::vec3 base = modeBoard_ + glm::vec3(-0.075f, 0, 0);
        std::string line = std::string(kModeNames[viewMode_]);
        b.textCentered(line, base + kUp * 0.12f, east, kUp, 0.04f, viewMode_ == MODE_FREEPLAY ? DC_GREEN : DC_AMBER, true);
        b.textCentered(viewMode_ == MODE_FREEPLAY ? "ROAM THE CAVES" : "COMING SOON - NEEDS ONLINE PLAY", base - kUp * 0.1f, east, kUp, 0.018f, DC_WHITE, true);
    }

    // mirror name plate
    b.textCentered(profile_.name, mirrorPlate_, glm::vec3(0, 0, -1), kUp, 0.022f, DC_WHITE, true);
}

void Hub::addCosmetic(DecorBuilder& b, int cosmetic, const glm::mat4& f, float s) {
    auto bx = [&](glm::vec3 c, glm::vec3 h, int col, bool glow = false) {
        glm::mat4 m = f * glm::scale(glm::mat4(1), glm::vec3(s)) * glm::translate(glm::mat4(1), c);
        b.boxM(m, h * s, col, glow);
    };
    switch (cosmetic) {
    case COS_HELMET:
        bx({0, 0.04f, 0}, {0.15f, 0.04f, 0.15f}, DC_YELLOW);
        bx({0, 0.11f, 0}, {0.12f, 0.04f, 0.12f}, DC_YELLOW);
        bx({0, 0.04f, 0.19f}, {0.12f, 0.01f, 0.05f}, DC_YELLOW);
        bx({0, 0.13f, 0.14f}, {0.04f, 0.03f, 0.025f}, DC_AMBER, true);
        break;
    case COS_TOPHAT:
        bx({0, 0.01f, 0}, {0.2f, 0.01f, 0.2f}, DC_BLACK);
        bx({0, 0.14f, 0}, {0.12f, 0.13f, 0.12f}, DC_BLACK);
        bx({0, 0.05f, 0}, {0.125f, 0.025f, 0.125f}, DC_RED);
        break;
    case COS_CROWN:
        bx({0, 0.04f, 0}, {0.14f, 0.04f, 0.14f}, DC_YELLOW);
        for (float dx : {-0.115f, 0.115f})
            for (float dz : {-0.115f, 0.115f}) bx({dx, 0.12f, dz}, {0.025f, 0.05f, 0.025f}, DC_YELLOW);
        bx({0, 0.04f, 0.145f}, {0.03f, 0.03f, 0.01f}, DC_RED, true);
        break;
    case COS_EARS:
        bx({0, 0.02f, 0}, {0.13f, 0.02f, 0.13f}, DC_TAN);
        for (float dx : {-0.075f, 0.075f}) {
            bx({dx, 0.2f, 0}, {0.035f, 0.17f, 0.02f}, DC_TAN);
            bx({dx, 0.2f, 0.021f}, {0.02f, 0.13f, 0.005f}, DC_MAGENTA);
        }
        break;
    default: break;
    }
}

void Hub::buildHats(const glm::vec3& headTop, float yaw, DecorMesh& out) const {
    out.clear();
    if (profile_.cosmetic == COS_NONE) return;
    DecorBuilder b(&out);
    glm::mat4 f = glm::translate(glm::mat4(1), headTop) * glm::rotate(glm::mat4(1), yaw, kUp);
    addCosmetic(b, profile_.cosmetic, f, 1.0f);
}
