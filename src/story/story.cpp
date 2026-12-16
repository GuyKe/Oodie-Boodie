#include "story.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"

namespace {
constexpr float kTypeSecondsPerChar = 0.05f;   // typewriter speed
constexpr float kHoldSeconds = 1.5f;           // pause after a sentence before the next box
constexpr float kRiseSeconds = 2.2f;
constexpr float kBlackSeconds = 0.55f;         // how long the view stays covered around a teleport
constexpr float kSnappyScale = 0.75f;
constexpr float kPelletSpeed = 3.0f;
constexpr float kPelletInterval = 0.85f;
constexpr float kPelletRadius = 0.09f;
constexpr int kBoxChars = 22;
constexpr float kSkillPeriod = 1.5f;           // seconds for the cursor to sweep across and back

float easeOutBack(float t) {
    const float c1 = 1.4f, c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
}
glm::vec3 flat(glm::vec3 v) {
    v.y = 0;
    return glm::length(v) > 1e-4f ? glm::normalize(v) : glm::vec3(0, 0, 1);
}
}  // namespace

std::vector<std::string> wrapText(const std::string& text, int width) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&] {
        if (word.empty()) return;
        if (!line.empty() && (int)(line.size() + 1 + word.size()) > width) {
            lines.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    };
    for (char c : text) {
        if (c == ' ') flushWord();
        else word += c;
    }
    flushWord();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void Story::init(const MapLayout& layout) {
    L_ = layout;
    restart();
}

void Story::restart() {
    phase_ = WAIT;
    t_ = 0;
    events_.clear();
    snappyVisible_ = inArena_ = false;
    rise_ = 0;
    queue_.clear();
    next_ = 0;
    boxVisible_ = false;
    sentence_.clear();
    lines_.clear();
    shown_ = total_ = spoken_ = 0;
    dialogueIdle_ = true;
    pellets_.clear();
    fired_ = 0;
    hit_ = false;
    blackout_ = false;
    snappyPos_ = L_.snappySpot;
    arenaStart_ = L_.arenaCenter + glm::vec3(-0.72f * L_.arenaHalf.x, 0, 0);
    arenaFar_ = L_.arenaCenter + glm::vec3(0.72f * L_.arenaHalf.x, 0, 0);
    dummyPos_ = arenaFar_;
    dummyVisible_ = spareReady_ = spared_ = laserWanted_ = false;
    hp_ = kDummyHp;
    actsDone_ = 0;
    wobble_ = 0;
    buttons_.clear();
}

void Story::emit(StoryEvent::Type t, int id, glm::vec3 pos, float amount) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.pos = pos;
    e.amount = amount;
    events_.push_back(e);
}

void Story::say(const std::string& text, Voice v, Speaker who) {
    queue_.push_back({text, v, who});
    dialogueIdle_ = false;
}

void Story::queueIntro() {
    for (const char* s : {"Hello there!", "Sorry if I scared you.", "Anyways, I'm Snappy!", "Hmm, you don't look familiar.", "You must be... a human.",
                          "Welp, you're new here so let me show you some basics down here!"})
        say(s, VOICE_NORMAL);
}

glm::vec3 Story::boxAnchor() const {
    if (speaker_ == SP_DUMMY || phase_ >= B_INTRO) return dummyPos_ + glm::vec3(0, 1.95f, 0);
    return snappyPos_ + glm::vec3(0, 1.81f * kSnappyScale + 0.25f, 0);
}

glm::mat4 Story::snappyMatrix() const {
    const float e = std::clamp(rise_, 0.0f, 1.0f);
    const float eased = e >= 1.0f ? 1.0f : easeOutBack(e);
    const float pulse = talk_;
    const float sway = rise_ >= 1.0f ? 0.04f * std::sin(clock_ * 2.1f) : 0.0f;
    glm::mat4 m(1.0f);
    m = glm::translate(m, snappyPos_ - glm::vec3(0, (1.0f - eased) * 2.0f * kSnappyScale, 0));
    m = glm::rotate(m, yaw_ + sway, glm::vec3(0, 1, 0));
    // stretches tall while shooting out of the ground, bobs a little when it speaks
    const float stretch = 1.0f + 0.25f * std::sin(std::min(e, 1.0f) * 3.14159f) + 0.07f * pulse;
    const float squash = 1.0f - 0.08f * std::sin(std::min(e, 1.0f) * 3.14159f) - 0.03f * pulse;
    m = glm::scale(m, glm::vec3(squash, stretch, squash) * kSnappyScale);
    return m;
}

void Story::updateDialogue(float dt, bool skip) {
    talk_ = std::max(0.0f, talk_ - dt * 6.0f);
    if (!boxVisible_) {
        if (next_ < queue_.size()) {  // open the next box
            sentence_ = queue_[next_].text;
            voice_ = queue_[next_].voice;
            speaker_ = queue_[next_].who;
            ++next_;
            lines_ = wrapText(sentence_, kBoxChars);
            total_ = 0;
            for (const std::string& l : lines_) total_ += (int)l.size();
            shown_ = 0;
            typeClock_ = holdClock_ = 0;
            boxVisible_ = true;
        } else {
            dialogueIdle_ = true;
        }
        return;
    }
    if (shown_ < total_) {
        if (skip) {  // skip to the end of the sentence
            shown_ = total_;
            return;
        }
        typeClock_ += dt;
        while (typeClock_ >= kTypeSecondsPerChar && shown_ < total_) {
            typeClock_ -= kTypeSecondsPerChar;
            int idx = shown_, li = 0;
            while (li < (int)lines_.size() && idx >= (int)lines_[li].size()) idx -= (int)lines_[li++].size();
            char c = li < (int)lines_.size() ? lines_[li][idx] : ' ';
            ++shown_;
            if (std::isalpha((unsigned char)c) && voice_ != VOICE_NONE) {  // every letter makes the flower's sound
                rng_ = rng_ * 1664525u + 1013904223u;
                int id = voice_ == VOICE_SWEET ? 4 : voice_ == VOICE_EVIL ? 5 + (int)((rng_ >> 16) & 1) : voice_ == VOICE_DUMMY ? 1 : (int)((rng_ >> 16) & 3);
                emit(StoryEvent::Blip, id, glm::vec3(0), voice_ == VOICE_DUMMY ? 0.6f : 0.0f);
                if (speaker_ == SP_SNAPPY) talk_ = 1.0f;
                else wobble_ = std::max(wobble_, 0.25f);
            }
        }
        return;
    }
    holdClock_ += dt;
    if (skip || holdClock_ >= kHoldSeconds) {
        boxVisible_ = false;
        ++spoken_;
    }
}

void Story::startArenaPellets() {
    pellets_.clear();
    fired_ = 0;
    fireClock_ = 1.2f;  // a moment to take it in
    hit_ = false;
}

void Story::updatePellets(float dt, const glm::vec3& head) {
    fireClock_ -= dt;
    if (fired_ < kPelletCount && fireClock_ <= 0.0f) {
        fireClock_ += kPelletInterval;
        const glm::vec3 from = snappyPos_ + glm::vec3(0, 0.9f, 0);
        // alternate between the head and the chest so ducking helps as much as stepping aside
        glm::vec3 aim = head - glm::vec3(0, (fired_ % 3 == 2) ? 0.35f : 0.0f, 0);
        glm::vec3 d = aim - from;
        float len = glm::length(d);
        d = len > 1e-3f ? d / len : glm::vec3(-1, 0, 0);
        Pellet p;
        p.pos = from;
        p.vel = d * kPelletSpeed;
        pellets_.push_back(p);
        ++fired_;
    }
    const glm::vec3 chest = head - glm::vec3(0, 0.3f, 0);
    for (size_t i = 0; i < pellets_.size();) {
        Pellet& p = pellets_[i];
        p.pos += p.vel * dt;
        p.age += dt;
        bool gone = p.age > 6.0f || std::fabs(p.pos.x - L_.arenaCenter.x) > L_.arenaHalf.x || std::fabs(p.pos.z - L_.arenaCenter.z) > L_.arenaHalf.z;
        if (!hit_ && (glm::distance(p.pos, head) < kPelletRadius + 0.16f || glm::distance(p.pos, chest) < kPelletRadius + 0.14f)) {
            hit_ = true;
            emit(StoryEvent::Thump);
            emit(StoryEvent::Haptic, -1, glm::vec3(0), 1.0f);
            pellets_.clear();  // the rest stop
            return;
        }
        if (gone) pellets_.erase(pellets_.begin() + i);
        else ++i;
    }
}

// ---------------------------------------------------------------------------------------------
// Battle interface
// ---------------------------------------------------------------------------------------------
void Story::placeBoard() {
    glm::vec3 d = flat(dummyPos_ - head_);
    board_ = head_ + d * 1.6f + glm::vec3(0, -0.1f, 0);
    boardRight_ = glm::vec3(-d.z, 0, d.x);
}

void Story::layoutButtons() {
    buttons_.clear();
    const bool menu = phase_ == B_MENU, act = phase_ == B_ACT_MENU, skill = phase_ == B_SKILL;
    if (!(menu || act || skill)) return;
    // ACT on the left wrist, FIGHT on the right: billboarded toward the eyes
    for (int h = 0; h < 2; ++h) {
        if (!hands_[h].active) continue;
        const glm::vec3 p = hands_[h].pos + hands_[h].rot * glm::vec3(0.0f, 0.08f, 0.11f);
        glm::vec3 n = head_ - p;
        n = glm::length(n) > 1e-4f ? glm::normalize(n) : glm::vec3(0, 0, 1);
        glm::vec3 right = glm::cross(glm::vec3(0, 1, 0), n);
        right = glm::length(right) > 1e-4f ? glm::normalize(right) : glm::vec3(1, 0, 0);
        StoryButton b;
        b.id = h == 0 ? BTN_ACT : BTN_FIGHT;
        b.label = h == 0 ? "ACT" : "FIGHT";
        b.center = p;
        b.right = right;
        b.up = glm::cross(n, right);
        b.halfW = 0.085f;
        b.halfH = 0.04f;
        b.enabled = menu;
        b.hot = false;
        b.color = h == 0 ? DC_AMBER : DC_RED;
        buttons_.push_back(b);
    }
    if (act) {
        std::vector<std::pair<int, std::string>> items = {{ACT_CHECK, "CHECK"}, {ACT_TALK, "TALK"}, {ACT_COMPLIMENT, "COMPLIMENT"}, {ACT_DANCE, "DANCE"}};
        if (spareReady_) items.push_back({ACT_SPARE, "SPARE"});
        items.push_back({ACT_BACK, "BACK"});
        const float gap = 0.3f;
        for (size_t i = 0; i < items.size(); ++i) {
            StoryButton b;
            b.id = items[i].first;
            b.label = items[i].second;
            b.center = board_ + glm::vec3(0, ((float)(items.size() - 1) * 0.5f - (float)i) * gap, 0);
            b.right = boardRight_;
            b.up = glm::vec3(0, 1, 0);
            b.halfW = 0.55f;
            b.halfH = 0.12f;
            b.enabled = true;
            b.hot = false;
            b.color = items[i].first == ACT_SPARE ? DC_YELLOW : items[i].first == ACT_BACK ? DC_STONE : DC_WHITE;
            buttons_.push_back(b);
        }
    }
}

void Story::updatePointers() {
    laserWanted_ = phase_ == B_MENU || phase_ == B_SKILL || phase_ == B_ACT_MENU;
    hover_[0] = hover_[1] = -1;
    for (int h = 0; h < 2; ++h) {
        const glm::vec3 o = hands_[h].pos;
        const glm::vec3 d = glm::normalize(hands_[h].rot * glm::vec3(0, 0, -1));
        float best = 3.0f;
        if (hands_[h].active && laserWanted_)
            for (const StoryButton& b : buttons_) {
                if (!b.enabled) continue;
                if ((b.id == BTN_ACT && h == 0) || (b.id == BTN_FIGHT && h == 1)) continue;  // a hand cannot point at its own wrist
                const glm::vec3 n = glm::cross(b.right, b.up);
                const float denom = glm::dot(d, n);
                if (std::fabs(denom) < 1e-4f) continue;
                const float t = glm::dot(b.center - o, n) / denom;
                if (t < 0.03f || t > best) continue;
                const glm::vec3 p = o + d * t - b.center;
                const float grow = b.halfW < 0.2f ? 1.5f : 1.1f;  // wrist buttons are small: be generous
                if (std::fabs(glm::dot(p, b.right)) <= b.halfW * grow && std::fabs(glm::dot(p, b.up)) <= b.halfH * grow) {
                    best = t;
                    hover_[h] = b.id;
                }
            }
        laserEnd_[h] = o + d * best;
    }
    for (StoryButton& b : buttons_) b.hot = b.id == hover_[0] || b.id == hover_[1];
    for (int h = 0; h < 2; ++h) {
        const bool down = hands_[h].active && hands_[h].trigger > 0.8f;
        clickNow_[h] = down && !prevClick_[h];
        prevClick_[h] = down;
        if (clickNow_[h] && hover_[h] >= 0 && laserWanted_) {
            activate(hover_[h]);
            clickNow_[h] = false;  // used
            emit(StoryEvent::Haptic, h, glm::vec3(0), 0.4f);
        }
    }
}

void Story::finishSkill() {
    const float a = std::fabs(cursor_);
    int dmg = a < 0.12f ? 14 : a < 0.35f ? 9 : a < 0.65f ? 5 : a < 0.9f ? 2 : 0;
    lastDamage_ = (float)dmg;
    hp_ = std::max(0, hp_ - dmg);
    if (dmg > 0) {
        wobble_ = 1.0f;
        emit(StoryEvent::Hit, 0, glm::vec3(0), dmg >= 9 ? 1.0f : 0.6f);
        emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.5f);
        say(dmg >= 14 ? "* PERFECT! You hit the dummy for 14 damage!" : "* You hit the dummy for " + std::to_string(dmg) + " damage!", VOICE_NONE, SP_DUMMY);
        if (hp_ > 0) say(dmg >= 9 ? "Ouch! That one hurt!" : "Hey, careful!", VOICE_DUMMY, SP_DUMMY);
    } else {
        say("* You missed!", VOICE_NONE, SP_DUMMY);
        say("Ha! Missed me!", VOICE_DUMMY, SP_DUMMY);
    }
    phase_ = B_RESULT;
    t_ = 0;
}

void Story::actOn(int id) {
    auto count = [&] { return __builtin_popcount(actsDone_ & 0x7u); };
    const int before = count();
    auto once = [&](unsigned bit, const char* narration, const char* reply) {
        if (actsDone_ & bit) {
            say("* The dummy already liked that.", VOICE_NONE, SP_DUMMY);
            return;
        }
        actsDone_ |= bit;
        say(narration, VOICE_NONE, SP_DUMMY);
        say(reply, VOICE_DUMMY, SP_DUMMY);
    };
    switch (id) {
    case ACT_CHECK: say("* DUMMY - ATK 0 DEF 0. Just a practice dummy.", VOICE_NONE, SP_DUMMY); break;
    case ACT_TALK: once(1, "* You chat with the dummy.", "Oh! Hello. Nobody talks to me."); break;
    case ACT_COMPLIMENT: once(2, "* You say its stuffing looks great.", "Aww, you really think so?"); break;
    case ACT_DANCE: once(4, "* You dance around the dummy.", "Wow, you can really move!"); break;
    case ACT_SPARE:
        if (!spareReady_) return;
        spared_ = true;
        say("* You spared the dummy.", VOICE_NONE, SP_DUMMY);
        say("Thanks, friend!", VOICE_DUMMY, SP_DUMMY);
        break;
    default: break;
    }
    if (before < 3 && count() == 3) {
        spareReady_ = true;
        say("* The dummy looks happy. You can SPARE it now.", VOICE_NONE, SP_DUMMY);
    }
    phase_ = B_RESULT;
    t_ = 0;
}

void Story::activate(int id) {
    if (phase_ == B_MENU) {
        if (id == BTN_FIGHT) {
            skillT_ = 0;
            cursor_ = -1.0f;
            placeBoard();
            phase_ = B_SKILL;
            t_ = 0;
        } else if (id == BTN_ACT) {
            placeBoard();
            phase_ = B_ACT_MENU;
            t_ = 0;
        }
    } else if (phase_ == B_ACT_MENU) {
        if (id == ACT_BACK) {
            phase_ = B_MENU;
            t_ = 0;
        } else if (id >= ACT_CHECK && id <= ACT_SPARE) {
            actOn(id);
        }
    }
}

void Story::update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool skip) {
    clock_ += dt;
    t_ += dt;
    head_ = head;
    headFwd_ = headForward;
    skipNow_ = skip;
    wobble_ = std::max(0.0f, wobble_ - dt * 1.5f);
    // Snappy always faces the player
    if (snappyVisible_) {
        glm::vec3 d = head - snappyPos_;
        if (std::fabs(d.x) + std::fabs(d.z) > 1e-3f) yaw_ = std::atan2(d.x, d.z);
    }
    auto goto_ = [&](Phase p) { phase_ = p; t_ = 0; };

    switch (phase_) {
    case WAIT:
        if (head.x > L_.tunnelEnd.x + 0.4f && head.x < L_.courtCenter.x + L_.courtRadius) {
            returnPoint_ = glm::vec3(head.x, L_.tunnelEnd.y, head.z);
            snappyVisible_ = true;
            inArena_ = false;
            snappyPos_ = L_.snappySpot;
            rise_ = 0;
            emit(StoryEvent::Music, MUS_FRIENDLY);
            emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.5f);
            goto_(RISE);
        }
        break;
    case RISE:
        rise_ = std::min(t_ / kRiseSeconds, 1.0f);
        if (t_ >= kRiseSeconds + 0.4f) {
            queueIntro();
            goto_(INTRO);
        }
        break;
    case INTRO:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_ARENA);
        break;
    case BLINK_OUT_ARENA:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && inArena_ == false) {
            inArena_ = true;
            snappyPos_ = arenaFar_;
            rise_ = 0;
            emit(StoryEvent::Teleport, 0, arenaStart_, 1.0f);
        }
        if (t_ >= kBlackSeconds) {
            blackout_ = false;
            say("Down here, you can gain LVL by attacking monsters!", VOICE_NORMAL);
            say("They can attack back, which is why you can dodge, here, dodge these pellets!", VOICE_NORMAL);
            goto_(ARENA_TALK);
        }
        break;
    case ARENA_TALK:
        rise_ = std::min(t_ / 1.2f, 1.0f);
        if (t_ > 0.5f) updateDialogue(dt, skip);
        if (t_ > 0.5f && dialogueIdle_ && !boxVisible_) {
            startArenaPellets();
            goto_(PELLETS);
        }
        break;
    case PELLETS:
        updatePellets(dt, head);
        if (hit_) {
            say("Oops, that was probably on accident.", VOICE_EVIL);
            goto_(RESULT_TALK);
        } else if (fired_ >= kPelletCount && pellets_.empty()) {
            say("Nice job!", VOICE_SWEET);
            goto_(RESULT_TALK);
        }
        break;
    case RESULT_TALK:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_COURT);
        break;
    case BLINK_OUT_COURT:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && inArena_) {
            inArena_ = false;
            snappyPos_ = L_.snappySpot;
            rise_ = 1.0f;
            emit(StoryEvent::Teleport, 0, returnPoint_, 0.0f);
        }
        if (t_ >= kBlackSeconds) {
            blackout_ = false;
            say("Good job, advance to the next room and I'll teach you a bit more.", VOICE_SWEET);
            goto_(CLOSING);
        }
        break;
    case CLOSING:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(WAIT2);
        break;

    // ---- part 2: the second room and the dummy ----
    case WAIT2:
        if (snappyVisible_ && head.x > L_.tunnel2Start.x + 1.0f) snappyVisible_ = false;  // he has gone back down
        if (head.x > L_.tunnel2End.x + 0.6f && head.x < L_.room2Center.x + L_.room2Radius) {
            returnPoint2_ = glm::vec3(head.x, L_.tunnel2End.y, head.z);
            snappyVisible_ = true;
            snappyPos_ = L_.snappy2Spot;
            rise_ = 0;
            emit(StoryEvent::Haptic, -1, glm::vec3(0), 0.5f);
            goto_(RISE2);
        }
        break;
    case RISE2:
        rise_ = std::min(t_ / 1.8f, 1.0f);
        if (t_ >= 2.1f) {
            say("Ready?", VOICE_NORMAL);
            goto_(READY_TALK);
        }
        break;
    case READY_TALK:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_BATTLE);
        break;
    case BLINK_OUT_BATTLE:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && !inArena_) {
            inArena_ = true;
            snappyVisible_ = false;
            dummyVisible_ = true;
            hp_ = kDummyHp;
            actsDone_ = 0;
            spareReady_ = spared_ = false;
            emit(StoryEvent::Teleport, 0, arenaStart_, 1.0f);
        }
        if (t_ >= kBlackSeconds) {
            blackout_ = false;
            say("* A practice dummy blocks the way!", VOICE_NONE, SP_DUMMY);
            goto_(B_INTRO);
        }
        break;
    case B_INTRO:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(B_MENU);
        break;
    case B_MENU:
        break;
    case B_SKILL: {
        skillT_ += dt;
        const float u = std::fmod(skillT_ / kSkillPeriod, 2.0f);
        cursor_ = u < 1.0f ? -1.0f + 2.0f * u : 1.0f - 2.0f * (u - 1.0f);
        bool stop = skip || skillT_ > 8.0f;
        for (int h = 0; h < 2; ++h) {
            const bool down = hands_[h].active && hands_[h].trigger > 0.8f;
            if (down && !prevClick_[h] && skillT_ > 0.3f) stop = true;  // (updatePointers runs after: use the raw edge here)
        }
        if (stop && skillT_ > 0.3f) finishSkill();
        break;
    }
    case B_ACT_MENU:
        break;
    case B_RESULT:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) {
            if (hp_ <= 0 || spared_) {
                if (hp_ <= 0 && !spared_) say("* The dummy fell apart.", VOICE_NONE, SP_DUMMY);
                say("* YOU WON! You earned 0 EXP and 0 gold.", VOICE_NONE, SP_DUMMY);
                goto_(B_WIN_TALK);
            } else {
                goto_(B_MENU);
            }
        }
        break;
    case B_WIN_TALK:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_ROOM2);
        break;
    case BLINK_OUT_ROOM2:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && inArena_) {
            inArena_ = false;
            dummyVisible_ = false;
            snappyVisible_ = true;
            snappyPos_ = L_.snappy2Spot;
            rise_ = 1.0f;
            emit(StoryEvent::Teleport, 0, returnPoint2_, 0.0f);
        }
        if (t_ >= kBlackSeconds) {
            blackout_ = false;
            say("You're ready!", VOICE_SWEET);
            goto_(END_TALK);
        }
        break;
    case END_TALK:
        updateDialogue(dt, skip);
        if (dialogueIdle_ && !boxVisible_) goto_(SINK);
        break;
    case SINK:
        rise_ = std::max(0.0f, 1.0f - t_ / 1.6f);
        if (t_ >= 1.7f) {
            snappyVisible_ = false;
            goto_(DONE);
        }
        break;
    case DONE:
        break;
    }
    if (phase_ == CLOSING || phase_ == WAIT2) rise_ = 1.0f;

    layoutButtons();
    updatePointers();
}

// ---------------------------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------------------------
namespace {
glm::mat4 basis(const glm::vec3& c, const glm::vec3& right, const glm::vec3& up) {
    const glm::vec3 n = glm::cross(right, up);
    return glm::mat4(glm::vec4(right, 0), glm::vec4(up, 0), glm::vec4(n, 0), glm::vec4(c, 1));
}
}  // namespace

void buildStoryDecor(const Story& s, const glm::vec3& eye, float time, DecorMesh& out) {
    out.clear();
    DecorBuilder b(&out);
    for (const Pellet& p : s.pellets()) {
        b.box(p.pos, glm::vec3(0.075f), time * 3.0f + p.age, DC_GREEN, true);
        b.box(p.pos, glm::vec3(0.11f, 0.04f, 0.11f), -time * 2.0f, DC_GREEN, true);
    }
    if (s.blackout()) b.box(eye, glm::vec3(0.4f), 0.0f, DC_BLACK, false);

    // ---- the dummy ----
    if (s.battleOn()) {
        const glm::vec3 P = s.dummyPos();
        glm::vec3 d = s.head() - P;
        const float yaw = std::atan2(d.x, d.z);
        glm::mat4 M = glm::translate(glm::mat4(1.0f), P) * glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0, 1, 0));
        const float wob = s.dummyWobble() * 0.35f * std::sin(time * 22.0f);
        M = M * glm::rotate(glm::mat4(1.0f), wob, glm::vec3(0, 0, 1));
        auto part = [&](glm::vec3 c, glm::vec3 h, int col, bool glow = false) { b.boxM(M * glm::translate(glm::mat4(1.0f), c), h, col, glow); };
        part({0, 0.03f, 0}, {0.3f, 0.03f, 0.3f}, DC_WOOD_DARK);
        part({0, 0.55f, 0}, {0.04f, 0.5f, 0.04f}, DC_WOOD);
        part({0, 0.95f, 0}, {0.45f, 0.04f, 0.04f}, DC_WOOD);
        part({0, 0.8f, 0}, {0.2f, 0.28f, 0.14f}, DC_TAN);
        part({0, 1.3f, 0}, {0.18f, 0.18f, 0.18f}, DC_TAN);
        part({-0.07f, 1.34f, 0.185f}, {0.03f, 0.03f, 0.012f}, DC_BLACK);
        part({0.07f, 1.34f, 0.185f}, {0.03f, 0.03f, 0.012f}, DC_BLACK);
        part({0, 1.24f, 0.185f}, {0.08f, 0.014f, 0.012f}, DC_BLACK);
        // health bar
        glm::vec3 n = flat(eye - (P + glm::vec3(0, 1.65f, 0)));
        const glm::vec3 right(n.z, 0, -n.x), up(0, 1, 0);
        const glm::vec3 c = P + glm::vec3(0, 1.65f, 0);
        const float frac = (float)s.dummyHp() / (float)Story::kDummyHp;
        b.boxM(basis(c, right, up), {0.42f, 0.055f, 0.006f}, DC_WHITE, true);
        b.boxM(basis(c + n * 0.006f, right, up), {0.4f, 0.04f, 0.006f}, DC_RED, true);
        if (frac > 0) b.boxM(basis(c + n * 0.012f - right * (0.4f * (1.0f - frac)), right, up), {0.4f * frac, 0.04f, 0.006f}, DC_GREEN, true);
    }

    // ---- buttons on the wrists, the ACT list ----
    for (const StoryButton& bt : s.buttons()) {
        const glm::mat4 M = basis(bt.center, bt.right, bt.up);
        const glm::vec3 n = glm::cross(bt.right, bt.up);
        const int col = !bt.enabled ? DC_STONE : bt.hot ? DC_YELLOW : bt.color;
        b.boxM(M, {bt.halfW + 0.012f, bt.halfH + 0.012f, 0.004f}, col, true);
        b.boxM(basis(bt.center + n * 0.004f, bt.right, bt.up), {bt.halfW, bt.halfH, 0.006f}, DC_BLACK, false);
        const float px = std::min(bt.halfH * 1.2f / 7.0f, bt.halfW * 1.8f / (6.0f * (float)bt.label.size()));
        b.textCentered(bt.label, bt.center + n * 0.014f, bt.right, bt.up, px, col, true);
    }
    // ---- the timing bar ----
    if (s.skillActive()) {
        const glm::vec3 c = s.boardCenter(), right = s.boardRight(), up(0, 1, 0);
        const glm::vec3 n = glm::cross(right, up);
        const float hw = 1.2f;
        b.boxM(basis(c, right, up), {hw + 0.03f, 0.25f, 0.004f}, DC_WHITE, true);
        b.boxM(basis(c + n * 0.004f, right, up), {hw, 0.22f, 0.006f}, DC_BLACK, false);
        const float zones[4] = {0.9f, 0.65f, 0.35f, 0.12f};
        const int cols[4] = {DC_RED, DC_AMBER, DC_YELLOW, DC_GREEN};
        for (int i = 0; i < 4; ++i) b.boxM(basis(c + n * (0.012f + 0.003f * i), right, up), {hw * zones[i], 0.16f, 0.002f}, cols[i], true);
        b.boxM(basis(c + n * 0.03f + right * (s.skillCursor() * hw), right, up), {0.025f, 0.2f, 0.01f}, DC_WHITE, true);
        b.textCentered("STOP IT IN THE MIDDLE! TRIGGER OR A", c + up * 0.37f + n * 0.01f, right, up, 0.012f, DC_WHITE, true);
    }
    // ---- lasers ----
    for (int h = 0; h < 2; ++h) {
        if (!s.laserOn(h)) continue;
        const glm::vec3 a = s.hand(h).pos, e = s.laserEnd(h);
        const glm::vec3 dir = glm::normalize(e - a);
        glm::vec3 u = glm::cross(dir, glm::vec3(0, 1, 0));
        u = glm::length(u) > 1e-3f ? glm::normalize(u) : glm::vec3(1, 0, 0);
        const glm::vec3 v = glm::cross(u, dir);
        const float len = glm::length(e - a);
        glm::mat4 M(glm::vec4(u, 0), glm::vec4(v, 0), glm::vec4(dir, 0), glm::vec4((a + e) * 0.5f, 1));
        b.boxM(M, {0.003f, 0.003f, len * 0.5f}, DC_CYAN, true);
        b.box(e, glm::vec3(0.012f), 0.0f, DC_CYAN, true);
    }

    // ---- the dialogue box, above whoever speaks ----
    if (s.boxVisible()) {
        const glm::vec3 anchor = s.boxAnchor();
        const float dist = glm::length(eye - anchor);
        const float px = std::clamp(0.0042f * dist, 0.013f, 0.034f);  // bigger when far away, so it stays readable
        const std::vector<std::string>& lines = s.boxLines();
        const int n = (int)lines.size();
        const float pad = 8.0f * px, lineH = 10.0f * px;
        const bool label = s.voice() != Story::VOICE_NONE;
        const float w = kBoxChars * 6.0f * px + 2 * pad, h = n * lineH + (label ? 9.0f * px : 0.0f) + 2 * pad;
        const glm::vec3 c = anchor + glm::vec3(0, h * 0.5f, 0);
        const glm::vec3 nrm = flat(eye - c);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        const float yaw = std::atan2(nrm.x, nrm.z);
        const float edge = 3.0f * px;
        b.box(c, glm::vec3(w * 0.5f + edge, h * 0.5f + edge, 0.012f), yaw, DC_WHITE, true);
        b.box(c + nrm * 0.01f, glm::vec3(w * 0.5f, h * 0.5f, 0.012f), yaw, DC_BLACK, false);
        const glm::vec3 front = c + nrm * 0.026f;
        float top = h * 0.5f - pad;
        if (label) {
            b.text(s.voice() == Story::VOICE_DUMMY ? "DUMMY" : "SNAPPY", front + right * (-w * 0.5f + pad) + up * (top - 7.0f * px * 0.7f), right, up, px * 0.7f, DC_GREEN, true);
            top -= 9.0f * px;
        }
        int remaining = s.shownChars();
        const glm::vec3 origin = front + right * (-w * 0.5f + pad) + up * (top - 7.0f * px);
        for (int i = 0; i < n && remaining > 0; ++i) {
            const std::string part = lines[i].substr(0, (size_t)std::min<int>(remaining, (int)lines[i].size()));
            remaining -= (int)lines[i].size();
            b.text(part, origin - up * (i * lineH), right, up, px, DC_WHITE, true);
        }
    }
}
