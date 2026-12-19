#include "menu.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "world/hub.h"
#include "world/profile.h"

namespace {
const char* const kFlavor[] = {
    "* THE CAVE HUMS A QUIET TUNE.", "* A GOLDEN PETAL DRIFTS BY.", "* THE AIR SMELLS OF DAMP STONE AND HOPE.", "* SOMEWHERE, A FLOWER IS WAITING FOR YOU.",
    "* YOUR EMBER GLOWS WARMLY.", "* IT'S A GOOD DAY TO BE DETERMINED.", "* MOSS GROWS ON EVERYTHING. EVEN THIS MENU.",
};
constexpr int kFlavorCount = 7;
const char* const kCosNames[COS_COUNT] = {"NONE", "HELMET", "TOP HAT", "CROWN", "EARS"};
const char* const kCredits[] = {"- PRIMAL SOUL -", "A VR ADVENTURE IN THE DEEP", "", "STORY, CODE, MUSIC AND ART", "MADE FROM SCRATCH", "", "TO EVERY MONSTER YOU SPARED:", "THANK YOU.", "", "TO EVERY ONE YOU DIDN'T:", "THE DEEP REMEMBERS.", "", "* YOUR SOUL IS STILL BRIGHT."};

glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
}  // namespace

void Menu::ev(int sound, float pitch, float gain) {
    StoryEvent e;
    e.type = StoryEvent::Sfx;
    e.id = sound;
    e.amount = pitch;
    e.pos = glm::vec3(gain, 0, 0);
    events_.push_back(e);
}

Menu::Screen Menu::backTarget() const {
    switch (screen_) {
    case SC_FILES: case SC_AVATAR: case SC_EXTRAS: return SC_TITLE;
    case SC_SETTINGS: return from_ == SC_PAUSE ? SC_PAUSE : SC_TITLE;
    case SC_BESTIARY: case SC_CREDITS: return SC_EXTRAS;
    case SC_CONFIRM_DELETE: return SC_FILES;
    default: return SC_NONE;
    }
}

void Menu::open(Screen s, const glm::vec3& head, const glm::vec3& fwd) {
    glm::vec3 f = fwd;
    f.y = 0;
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : glm::vec3(0, 0, -1);
    n_ = -f;
    r_ = glm::vec3(-n_.z, 0, n_.x);  // right-hand side as the player sees it
    r_ = glm::normalize(glm::cross(glm::vec3(0, 1, 0), n_));
    c_ = head + f * 1.9f + glm::vec3(0, -0.05f, 0);
    rng_ = rng_ * 1664525u + 1013904223u;
    flavor_ = (int)((rng_ >> 12) % kFlavorCount);
    from_ = SC_TITLE;
    go(s);
}

void Menu::recenter(const glm::vec3& head, const glm::vec3& fwd) {
    glm::vec3 f = fwd;
    f.y = 0;
    f = glm::length(f) > 1e-3f ? glm::normalize(f) : -n_;
    n_ = -f;
    r_ = glm::normalize(glm::cross(glm::vec3(0, 1, 0), n_));
    c_ = head + f * 1.9f + glm::vec3(0, -0.05f, 0);
}

void Menu::go(Screen s) {
    if (s == SC_SETTINGS) from_ = screen_ == SC_PAUSE ? SC_PAUSE : SC_TITLE;
    screen_ = s;
    bestSel_ = -1;
    layout();
}

glm::vec3 Menu::buttonWorld(int id) const {
    for (const Btn& b : btns_)
        if (b.id == id) return at(b.x, b.y, 0.02f);
    return c_;
}

void Menu::layout() {
    btns_.clear();
    auto add = [&](int id, const std::string& label, float x, float y, float hw, float hh, int color = DC_WHITE, bool enabled = true) { btns_.push_back({id, label, x, y, hw, hh, color, enabled, false}); };
    switch (screen_) {
    case SC_TITLE:
        add(PLAY, "PLAY", 0, 0.12f, 0.42f, 0.085f, DC_GOLD);
        add(AVATAR, "AVATAR", 0, -0.08f, 0.42f, 0.085f);
        add(SETTINGS, "SETTINGS", 0, -0.28f, 0.42f, 0.085f);
        add(EXTRAS, "EXTRAS", 0, -0.48f, 0.42f, 0.085f);
        break;
    case SC_FILES:
        for (int i = 0; i < kSaveSlots; ++i) {
            add(SLOT0 + i, "", -0.12f, 0.45f - 0.4f * i, 0.95f, 0.17f, save_ && save_->slots[i].used ? DC_GOLD : DC_WHITE);
            if (save_ && save_->slots[i].used) add(DEL0 + i, "DELETE", 1.12f, 0.45f - 0.4f * i, 0.17f, 0.07f, DC_RED);
        }
        add(BACK, "BACK", 0, -0.82f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_AVATAR: {
        const char* rows[3] = {"ABCDEFGHI", "JKLMNOPQR", "STUVWXYZ-"};
        for (int r = 0; r < 3; ++r)
            for (int i = 0; i < 9; ++i) add(KEY0 + rows[r][i], std::string(1, rows[r][i]), -0.92f + 0.23f * i, 0.42f - 0.2f * r, 0.095f, 0.085f, DC_WHITE);
        add(KEY_DEL, "DEL", 0.98f, -0.18f, 0.17f, 0.085f, DC_RED);
        for (int c = 0; c < COS_COUNT; ++c) add(COS0 + c, kCosNames[c], -0.85f + 0.42f * c, -0.5f, 0.19f, 0.07f, save_ && save_->settings.cosmetic == c ? DC_GOLD : DC_WHITE);
        add(BACK, "BACK", 0, -0.82f, 0.3f, 0.07f, DC_STONE);
        break;
    }
    case SC_SETTINGS:
        add(MUSIC_DN, "-", 0.0f, 0.5f, 0.09f, 0.08f); add(MUSIC_UP, "+", 1.0f, 0.5f, 0.09f, 0.08f);
        add(SFX_DN, "-", 0.0f, 0.28f, 0.09f, 0.08f); add(SFX_UP, "+", 1.0f, 0.28f, 0.09f, 0.08f);
        add(TEXT_DN, "-", 0.0f, 0.06f, 0.09f, 0.08f); add(TEXT_UP, "+", 1.0f, 0.06f, 0.09f, 0.08f);
        add(DIFF, save_ && save_->settings.gentle ? "GENTLE" : "NORMAL", 0.5f, -0.2f, 0.3f, 0.08f, DC_GOLD);
        add(BACK, "BACK", 0, -0.7f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_EXTRAS:
        add(EXTRA_BEST, "BESTIARY", 0, 0.2f, 0.42f, 0.085f);
        add(EXTRA_CREDITS, "CREDITS", 0, 0.0f, 0.42f, 0.085f);
        add(BACK, "BACK", 0, -0.45f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_BESTIARY:
        for (int i = 0; i < EN_COUNT; ++i) {
            const bool seen = save_ && ((save_->slots[save_->lastSlot].seen >> i) & 1u);
            add(BEST0 + i, seen ? enemyDef(i).name : "???", -0.65f, 0.62f - 0.15f * i, 0.5f, 0.075f, seen ? DC_WHITE : DC_STONE, seen);
        }
        add(BACK, "BACK", 0, -0.85f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_CREDITS:
        add(BACK, "BACK", 0, -0.85f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_PAUSE:
        add(RESUME, "RESUME", 0, 0.3f, 0.42f, 0.085f, DC_GOLD);
        add(PAUSE_SETTINGS, "SETTINGS", 0, 0.1f, 0.42f, 0.085f);
        if (lobbyButton_) add(PAUSE_LOBBY, "RETURN TO LOBBY", 0, -0.1f, 0.55f, 0.085f, DC_SKY);
        add(QUIT, "QUIT TO TITLE", 0, lobbyButton_ ? -0.3f : -0.1f, 0.5f, 0.085f, DC_RED);
        break;
    case SC_REMATCH:
        for (int i = 0; i < EN_COUNT; ++i) {
            const bool met = (seen_ >> i) & 1u;
            add(REM0 + i, met ? enemyDef(i).name : "???", i < 5 ? -0.62f : 0.62f, 0.55f - 0.25f * (i < 5 ? i : i - 5), 0.55f, 0.085f, met ? (enemyDef(i).boss ? DC_GOLD : DC_WHITE) : DC_STONE, met);
        }
        add(BACK, "BACK", 0, -0.82f, 0.3f, 0.07f, DC_STONE);
        break;
    case SC_CONFIRM_DELETE:
        add(YES, "YES, DELETE", -0.5f, -0.2f, 0.42f, 0.085f, DC_RED);
        add(NO, "NO", 0.5f, -0.2f, 0.3f, 0.085f, DC_WHITE);
        break;
    default: break;
    }
}

void Menu::activate(int id) {
    if (!isOpen() || !save_) return;
    auto clampStep = [](float& v, float d, float lo, float hi) { v = std::clamp(std::round((v + d) * 100.0f) / 100.0f, lo, hi); };
    if (id == BACK) {
        const Screen t = backTarget();
        if (t != SC_NONE) {
            ev(SND_BACK);
            go(t);
        } else if (screen_ == SC_REMATCH) {
            ev(SND_BACK);
            action_.type = Action::RESUME;
        }
        return;
    }
    ev(SND_CONFIRM);
    switch (screen_) {
    case SC_TITLE:
        if (id == PLAY) go(SC_FILES);
        else if (id == AVATAR) go(SC_AVATAR);
        else if (id == SETTINGS) go(SC_SETTINGS);
        else if (id == EXTRAS) go(SC_EXTRAS);
        break;
    case SC_FILES:
        if (id >= SLOT0 && id < SLOT0 + kSaveSlots) {
            save_->lastSlot = id - SLOT0;
            action_.type = Action::PLAY_SLOT;
            action_.slot = id - SLOT0;
        } else if (id >= DEL0 && id < DEL0 + kSaveSlots) {
            pendingDelete_ = id - DEL0;
            go(SC_CONFIRM_DELETE);
        }
        break;
    case SC_CONFIRM_DELETE:
        if (id == YES && pendingDelete_ >= 0) {
            save_->slots[pendingDelete_] = SaveSlot{};
            pendingDelete_ = -1;
            action_.type = Action::SAVE_CHANGED;
        }
        go(SC_FILES);
        break;
    case SC_AVATAR:
        if (id == KEY_DEL) {
            if (!save_->settings.name.empty()) save_->settings.name.pop_back();
            changed();
        } else if (id >= KEY0 && id < KEY0 + 128) {
            if (save_->settings.name.size() < kMaxNameLen) save_->settings.name.push_back((char)(id - KEY0));
            changed();
        } else if (id >= COS0 && id < COS0 + COS_COUNT) {
            save_->settings.cosmetic = id - COS0;
            changed();
            layout();
        }
        break;
    case SC_SETTINGS:
        if (id == MUSIC_DN) clampStep(save_->settings.music, -0.1f, 0, 1);
        else if (id == MUSIC_UP) clampStep(save_->settings.music, 0.1f, 0, 1);
        else if (id == SFX_DN) clampStep(save_->settings.sfx, -0.1f, 0, 1);
        else if (id == SFX_UP) clampStep(save_->settings.sfx, 0.1f, 0, 1);
        else if (id == TEXT_DN) clampStep(save_->settings.textSpeed, -0.25f, 0.5f, 2.0f);
        else if (id == TEXT_UP) clampStep(save_->settings.textSpeed, 0.25f, 0.5f, 2.0f);
        else if (id == DIFF) save_->settings.gentle = !save_->settings.gentle;
        changed();
        layout();
        break;
    case SC_EXTRAS:
        if (id == EXTRA_BEST) go(SC_BESTIARY);
        else if (id == EXTRA_CREDITS) go(SC_CREDITS);
        break;
    case SC_BESTIARY:
        if (id >= BEST0 && id < BEST0 + EN_COUNT) bestSel_ = id - BEST0;
        break;
    case SC_PAUSE:
        if (id == RESUME) action_.type = Action::RESUME;
        else if (id == PAUSE_SETTINGS) go(SC_SETTINGS);
        else if (id == QUIT) action_.type = Action::QUIT_TO_TITLE;
        else if (id == PAUSE_LOBBY) action_.type = Action::TO_LOBBY;
        break;
    case SC_REMATCH:
        if (id >= REM0 && id < REM0 + EN_COUNT && ((seen_ >> (id - REM0)) & 1u)) {
            action_.type = Action::REMATCH;
            action_.slot = id - REM0;
        }
        break;
    default: break;
    }
}

void Menu::update(float dt, bool pauseDown) {
    clock_ += dt;
    (void)pauseDown;
    hover_[0] = hover_[1] = -1;
    if (!isOpen()) return;
    for (Btn& b : btns_) b.hot = false;
    for (int h = 0; h < 2; ++h) {
        const glm::vec3 o = hands_[h].pos;
        const glm::vec3 d = glm::normalize(hands_[h].rot * glm::vec3(0, 0, -1));
        float tHit = 6.0f;
        const float denom = glm::dot(d, -n_);
        if (hands_[h].active && std::fabs(denom) > 1e-4f) {
            const float t = glm::dot(c_ - o, -n_) / denom;
            if (t > 0.03f && t < 6.0f) {
                const glm::vec3 p = o + d * t - c_;
                const float px = glm::dot(p, r_), py = p.y;
                tHit = t;
                for (Btn& b : btns_)
                    if (b.enabled && std::fabs(px - b.x) <= b.hw * 1.15f && std::fabs(py - b.y) <= b.hh * 1.25f) {
                        hover_[h] = b.id;
                        b.hot = true;
                    }
            }
        }
        laserEnd_[h] = o + d * tHit;
    }
    const int hv = hover_[0] >= 0 ? hover_[0] : hover_[1];
    if (hv != lastHover_ && hv >= 0) ev(SND_SELECT, 1.0f, 0.5f);
    lastHover_ = hv;
    for (int h = 0; h < 2; ++h) {
        const bool down = hands_[h].active && hands_[h].trigger > 0.8f;
        const bool click = down && !prevClick_[h];
        prevClick_[h] = down;
        if (click && hover_[h] >= 0) {
            StoryEvent e;
            e.type = StoryEvent::Haptic;
            e.id = h;
            e.amount = 0.4f;
            events_.push_back(e);
            activate(hover_[h]);
        }
    }
}

void Menu::buildDecor(const glm::vec3& eye, float time, DecorMesh& out) const {
    if (!isOpen() || !save_) return;
    DecorBuilder b(&out);
    const glm::vec3 up(0, 1, 0);
    auto text = [&](const std::string& s, float x, float y, float px, int col, bool glow = true, float z = 0.03f) { b.textCentered(s, at(x, y, z), r_, up, px, col, glow); };
    auto textL = [&](const std::string& s, float x, float y, float px, int col, bool glow = true, float z = 0.03f) {
        b.text(s, at(x, y, z) - up * (DecorBuilder::textHeight(px) * 0.5f), r_, up, px, col, glow);
    };
    auto rect = [&](float x, float y, float hw, float hh, float z, int col, bool glow = false) { b.boxM(basis(at(x, y, z), r_, up), {hw, hh, 0.004f}, col, glow); };
    // backing: a dark panel with a double border, like a dialogue box
    float hh = kHalfH;
    rect(0, 0, kHalfW + 0.04f, hh + 0.04f, -0.004f, DC_WHITE, true);
    rect(0, 0, kHalfW, hh, 0.0f, DC_BLACK);
    // little stars and petals drifting in the background
    for (int i = 0; i < 26; ++i) {
        const float fx = std::fmod(i * 0.381966f + 0.02f * time * (1 + i % 3), 1.0f), fy = std::fmod(i * 0.618034f - 0.015f * time * (1 + i % 2) + 10.0f, 1.0f);
        const bool petal = i % 4 == 0;
        b.box(at((fx * 2 - 1) * (kHalfW - 0.06f), (fy * 2 - 1) * (hh - 0.06f), 0.01f), {petal ? 0.022f : 0.008f, petal ? 0.012f : 0.008f, 0.002f}, time * 0.5f + i, petal ? DC_GOLD : DC_LAVENDER, true);
    }
    switch (screen_) {
    case SC_TITLE: {
        // the soul above the title, beating gently
        const float beat = 1.0f + 0.08f * std::sin(time * 4.0f);
        b.gem(glm::translate(glm::mat4(1.0f), at(0, 0.82f, 0.05f)) * glm::scale(glm::mat4(1.0f), glm::vec3(beat, beat, 0.25f)), 0.09f, DC_RUBY, true);
        text("PRIMAL SOUL", 0.012f, 0.52f - 0.012f, 0.031f, DC_DEEP_PURPLE, false, 0.026f);
        text("PRIMAL SOUL", 0, 0.52f, 0.031f, DC_GOLD, true, 0.034f);
        text("A TALE OF THE DEEP", 0, 0.34f, 0.0105f, DC_LAVENDER);
        // a golden flower at each lower corner
        for (int s : {-1, 1})
            for (int i = 0; i < 4; ++i) {
                const float x = s * (1.05f + 0.07f * i), y = -hh + 0.1f + 0.05f * (i % 2);
                b.box(at(x, y - 0.05f, 0.02f), {0.006f, 0.06f, 0.003f}, 0.0f, DC_MOSS);
                b.box(at(x, y + 0.03f, 0.025f), {0.034f, 0.034f, 0.004f}, time * 0.3f + i, DC_GOLD, true);
                b.box(at(x, y + 0.03f, 0.03f), {0.014f, 0.014f, 0.004f}, 0.0f, DC_ORANGE, true);
            }
        text(kFlavor[flavor_], 0, -0.82f, 0.0085f, DC_STONE);
        text("PRESS THE TRIGGER ON A BUTTON", 0, -0.92f, 0.0065f, DC_STONE);
        break;
    }
    case SC_FILES: {
        text("CHOOSE A FILE", 0, 0.88f, 0.014f, DC_YELLOW);
        for (int i = 0; i < kSaveSlots; ++i) {
            const SaveSlot& s = save_->slots[i];
            const float y = 0.45f - 0.4f * i;
            if (s.used) {
                textL("FILE " + std::to_string(i + 1) + "  " + s.name, -1.02f, y + 0.07f, 0.0125f, DC_WHITE);
                textL(areaName(s.star) + "   EMBERS " + std::to_string(s.embers), -1.02f, y - 0.07f, 0.0085f, DC_LAVENDER);
                const std::string t = playTime(s.seconds);
                textL(t, 0.78f - DecorBuilder::textWidth(t, 0.0125f), y + 0.07f, 0.0125f, DC_WHITE);
                textL(std::to_string(s.spared) + " SPARED " + std::to_string(s.killed) + " KILLED", 0.78f - DecorBuilder::textWidth(std::to_string(s.spared) + " SPARED " + std::to_string(s.killed) + " KILLED", 0.0075f), y - 0.07f, 0.0075f, DC_STONE);
            } else {
                text("FILE " + std::to_string(i + 1) + "   - NEW GAME -", -0.12f, y, 0.013f, DC_STONE);
            }
        }
        break;
    }
    case SC_CONFIRM_DELETE:
        text("DELETE THIS FILE?", 0, 0.35f, 0.015f, DC_RED);
        text("THIS CANNOT BE UNDONE.", 0, 0.15f, 0.009f, DC_WHITE);
        break;
    case SC_AVATAR: {
        text("WHO ARE YOU?", 0, 0.88f, 0.014f, DC_YELLOW);
        std::string nm = save_->settings.name;
        const bool blink = std::fmod(time, 1.0f) < 0.6f;
        text("NAME: " + nm + (blink && nm.size() < kMaxNameLen ? "_" : ""), 0, 0.68f, 0.016f, DC_WHITE);
        text("CHOOSE A COSMETIC", 0, -0.33f, 0.0095f, DC_LAVENDER);
        // the chosen cosmetic floats and spins to the right, on a ring
        {
            const glm::mat4 f = glm::translate(glm::mat4(1.0f), at(1.0f, -0.05f, 0.1f)) * glm::rotate(glm::mat4(1.0f), time, up);
            b.cylinder(glm::translate(glm::mat4(1.0f), at(1.0f, -0.17f, 0.08f)), 0.17f, 0.01f, 16, DC_GOLD, true);
            if (save_->settings.cosmetic != COS_NONE) Hub::addCosmetic(b, save_->settings.cosmetic, f, 0.9f);
        }
        break;
    }
    case SC_SETTINGS: {
        text("SETTINGS", 0, 0.85f, 0.016f, DC_YELLOW);
        const struct { const char* name; float y; float v; } rows[3] = {{"MUSIC", 0.5f, save_->settings.music}, {"SOUND", 0.28f, save_->settings.sfx}, {"TEXT SPEED", 0.06f, (save_->settings.textSpeed - 0.5f) / 1.5f}};
        for (const auto& r : rows) {
            textL(r.name, -1.2f, r.y, 0.011f, DC_WHITE);
            for (int i = 0; i < 10; ++i) {
                const bool lit = (float)i < r.v * 10.0f - 0.01f;
                rect(0.16f + 0.074f * (float)i + 0.05f, r.y, 0.026f, 0.05f, 0.02f, lit ? DC_GOLD : DC_STONE, lit);
            }
        }
        textL("DIFFICULTY", -1.2f, -0.2f, 0.011f, DC_WHITE);
        text(save_->settings.gentle ? "* FEWER, SLOWER BULLETS." : "* THE WAY IT WAS MEANT TO BE.", 0, -0.4f, 0.0075f, DC_STONE);
        break;
    }
    case SC_EXTRAS:
        text("EXTRAS", 0, 0.7f, 0.016f, DC_YELLOW);
        break;
    case SC_BESTIARY: {
        text("BESTIARY", 0, 0.88f, 0.016f, DC_YELLOW);
        const SaveSlot& s = save_->slots[save_->lastSlot];
        for (int i = 0; i < EN_COUNT; ++i) {
            const bool seen = (s.seen >> i) & 1u;
            if (!seen) continue;
            const char* st = ((s.sparedMask >> i) & 1u) ? "SPARED" : ((s.killedMask >> i) & 1u) ? "DEFEATED" : "MET";
            textL(st, -0.1f - DecorBuilder::textWidth(st, 0.007f), 0.62f - 0.15f * i, 0.007f, ((s.sparedMask >> i) & 1u) ? DC_YELLOW : DC_STONE);
        }
        if (bestSel_ >= 0) {
            const EnemyDef& d = enemyDef(bestSel_);
            textL(d.name, 0.2f, 0.64f, 0.0135f, DC_GREEN);
            textL("HP " + std::to_string(d.maxHp) + "  ATK " + std::to_string(d.atk) + "  DEF " + std::to_string(d.def), 0.2f, 0.5f, 0.0085f, DC_LAVENDER);
            const std::vector<std::string> ls = wrapText(d.check, 24);
            for (size_t i = 0; i < ls.size() && i < 9; ++i) textL(ls[i], 0.2f, 0.34f - 0.1f * (float)i, 0.0085f, DC_WHITE);
        } else {
            textL("* POINT AT A NAME.", 0.2f, 0.4f, 0.009f, DC_STONE);
        }
        break;
    }
    case SC_CREDITS: {
        for (int i = 0; i < 13; ++i) {
            const float y = 0.8f - 0.115f * (float)i;
            text(kCredits[i], 0, y, i == 0 ? 0.014f : 0.0095f, i == 0 ? DC_GOLD : i == 12 ? DC_YELLOW : DC_WHITE);
        }
        break;
    }
    case SC_PAUSE:
        text("PAUSED", 0, 0.7f, 0.018f, DC_YELLOW);
        text("* YOU TAKE A BREATH.", 0, -0.6f, 0.009f, DC_STONE);
        break;
    case SC_REMATCH:
        text("REMATCH HALL", 0, 0.88f, 0.016f, DC_VIOLET);
        text("* WHO WILL YOU FACE AGAIN?", 0, 0.76f, 0.0085f, DC_LAVENDER);
        text("NOTHING IS SAVED HERE. LOSE, AND YOU WAKE IN THE LOBBY.", 0, -0.62f, 0.0062f, DC_STONE);
        break;
    default: break;
    }
    // buttons
    for (const Btn& bt : btns_) {
        const int col = !bt.enabled ? DC_STONE : bt.hot ? DC_YELLOW : bt.color;
        const bool slotBtn = bt.id >= SLOT0 && bt.id < SLOT0 + kSaveSlots;
        const bool key = bt.id >= KEY0 || bt.id == KEY_DEL;
        rect(bt.x, bt.y, bt.hw + 0.012f, bt.hh + 0.012f, 0.012f, col, bt.hot);
        rect(bt.x, bt.y, bt.hw, bt.hh, 0.016f, DC_BLACK);
        if (!bt.label.empty()) {
            const float px = key ? 0.0105f : std::min(bt.hh * 1.3f / 7.0f, bt.hw * 1.8f / (6.0f * (float)bt.label.size()));
            text(bt.label, bt.x, bt.y, px, col, true, 0.03f);
        }
        if (bt.hot && !slotBtn && !key && bt.id != BACK) {  // the soul points at the choice
            b.gem(glm::translate(glm::mat4(1.0f), at(bt.x - bt.hw - 0.09f, bt.y, 0.04f)) * glm::scale(glm::mat4(1.0f), glm::vec3(1, 1, 0.3f)), 0.045f, DC_RUBY, true);
        }
    }
    // lasers
    for (int h = 0; h < 2; ++h) {
        if (!hands_[h].active) continue;
        const glm::vec3 a = hands_[h].pos, e = laserEnd_[h];
        const glm::vec3 dir = glm::normalize(e - a);
        glm::vec3 u = glm::cross(dir, up);
        u = glm::length(u) > 1e-4f ? glm::normalize(u) : glm::vec3(1, 0, 0);
        const glm::vec3 v = glm::cross(u, dir);
        const float len = glm::length(e - a);
        const glm::mat4 M(glm::vec4(u, 0), glm::vec4(v, 0), glm::vec4(dir, 0), glm::vec4((a + e) * 0.5f, 1));
        b.boxM(M, {0.003f, 0.003f, len * 0.5f}, DC_CYAN, true);
        b.box(e, glm::vec3(0.012f), 0.0f, DC_CYAN, true);
    }
    (void)eye;
}
