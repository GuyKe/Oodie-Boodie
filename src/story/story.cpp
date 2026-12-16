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
constexpr int kBoxChars = 24;

float easeOutBack(float t) {
    const float c1 = 1.4f, c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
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
    boxPlaced_ = false;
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
    arenaSnappy_ = L_.arenaCenter + glm::vec3(0.72f * L_.arenaHalf.x, 0, 0);
}

void Story::emit(StoryEvent::Type t, int id, glm::vec3 pos, float amount) {
    StoryEvent e;
    e.type = t;
    e.id = id;
    e.pos = pos;
    e.amount = amount;
    events_.push_back(e);
}

void Story::say(const std::string& text, Voice v) { queue_.push_back({text, v}); dialogueIdle_ = false; }

void Story::queueIntro() {
    for (const char* s : {"Hello there!", "Sorry if I scared you.", "Anyways, I'm Snappy!", "Hmm, you don't look familiar.", "You must be... a human.",
                          "Welp, you're new here so let me show you some basics down here!"})
        say(s, VOICE_NORMAL);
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

void Story::updateDialogue(float dt, bool press) {
    talk_ = std::max(0.0f, talk_ - dt * 6.0f);
    if (!boxVisible_) {
        if (next_ < queue_.size()) {  // open the next box
            sentence_ = queue_[next_].text;
            voice_ = queue_[next_].voice;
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
        if (press) {  // skip to the end of the sentence
            shown_ = total_;
            return;
        }
        typeClock_ += dt;
        while (typeClock_ >= kTypeSecondsPerChar && shown_ < total_) {
            typeClock_ -= kTypeSecondsPerChar;
            // character at index shown_ across the lines (each line counted without its wrap space)
            int idx = shown_, li = 0;
            while (li < (int)lines_.size() && idx >= (int)lines_[li].size()) idx -= (int)lines_[li++].size();
            char c = li < (int)lines_.size() ? lines_[li][idx] : ' ';
            ++shown_;
            if (std::isalpha((unsigned char)c)) {  // every letter makes the flower's sound
                rng_ = rng_ * 1664525u + 1013904223u;
                int id = voice_ == VOICE_SWEET ? 4 : voice_ == VOICE_EVIL ? 5 + (int)((rng_ >> 16) & 1) : (int)((rng_ >> 16) & 3);
                emit(StoryEvent::Blip, id);
                talk_ = 1.0f;
            }
        }
        return;
    }
    holdClock_ += dt;
    if (press || holdClock_ >= kHoldSeconds) {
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
            emit(StoryEvent::Haptic, 0, glm::vec3(0), 1.0f);
            pellets_.clear();  // the rest stop
            return;
        }
        if (gone) pellets_.erase(pellets_.begin() + i);
        else ++i;
    }
}

void Story::update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool press) {
    clock_ += dt;
    t_ += dt;
    // Snappy always faces the player
    if (snappyVisible_) {
        glm::vec3 d = head - snappyPos_;
        if (std::fabs(d.x) + std::fabs(d.z) > 1e-3f) yaw_ = std::atan2(d.x, d.z);
    }
    // the dialogue box floats in front of the face and eases along
    {
        glm::vec3 f(headForward.x, 0, headForward.z);
        f = glm::length(f) > 1e-3f ? glm::normalize(f) : glm::vec3(0, 0, -1);
        glm::vec3 target = head + f * 1.45f + glm::vec3(0, 0.15f, 0);
        if (!boxPlaced_) {
            boxPos_ = target;
            boxPlaced_ = true;
        } else {
            boxPos_ += (target - boxPos_) * (1.0f - std::exp(-4.0f * dt));
        }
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
            emit(StoryEvent::Haptic, 0, glm::vec3(0), 0.5f);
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
        updateDialogue(dt, press);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_ARENA);
        break;
    case BLINK_OUT_ARENA:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && inArena_ == false) {
            inArena_ = true;
            snappyPos_ = arenaSnappy_;
            rise_ = 0;
            emit(StoryEvent::Teleport, 0, arenaStart_);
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
        if (t_ > 0.5f) updateDialogue(dt, press);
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
        updateDialogue(dt, press);
        if (dialogueIdle_ && !boxVisible_) goto_(BLINK_OUT_COURT);
        break;
    case BLINK_OUT_COURT:
        blackout_ = true;
        if (t_ >= kBlackSeconds * 0.5f && inArena_) {
            inArena_ = false;
            snappyPos_ = L_.snappySpot;
            rise_ = 1.0f;
            emit(StoryEvent::Teleport, 0, returnPoint_);
        }
        if (t_ >= kBlackSeconds) {
            blackout_ = false;
            say("Good job, advance to the next room and I'll teach you a bit more.", VOICE_SWEET);
            goto_(CLOSING);
        }
        break;
    case CLOSING:
        updateDialogue(dt, press);
        if (dialogueIdle_ && !boxVisible_) goto_(DONE);
        break;
    case DONE:
        break;
    }
    if (phase_ == DONE || phase_ == CLOSING) rise_ = 1.0f;
}

void buildStoryDecor(const Story& s, const glm::vec3& eye, float time, DecorMesh& out) {
    out.clear();
    DecorBuilder b(&out);
    for (const Pellet& p : s.pellets()) {
        b.box(p.pos, glm::vec3(0.075f), time * 3.0f + p.age, DC_GREEN, true);
        b.box(p.pos, glm::vec3(0.11f, 0.04f, 0.11f), -time * 2.0f, DC_GREEN, true);
    }
    if (s.blackout()) b.box(eye, glm::vec3(0.4f), 0.0f, DC_BLACK, false);
    if (s.boxVisible()) {
        const float px = 0.011f;
        const std::vector<std::string>& lines = s.boxLines();
        const int n = (int)lines.size();
        const float lineH = 10.0f * px;
        const float w = kBoxChars * 6.0f * px + 0.16f, h = n * lineH + 0.26f;
        glm::vec3 c = s.boxCenter();
        glm::vec3 nrm(eye.x - c.x, 0, eye.z - c.z);
        nrm = glm::length(nrm) > 1e-3f ? glm::normalize(nrm) : glm::vec3(0, 0, 1);
        const glm::vec3 right(nrm.z, 0, -nrm.x), up(0, 1, 0);
        const float yaw = std::atan2(nrm.x, nrm.z);
        b.box(c - nrm * 0.0f, glm::vec3(w * 0.5f + 0.025f, h * 0.5f + 0.025f, 0.012f), yaw, DC_WHITE, true);
        b.box(c + nrm * 0.01f, glm::vec3(w * 0.5f, h * 0.5f, 0.012f), yaw, DC_BLACK, false);
        const glm::vec3 front = c + nrm * 0.026f;
        // name tag
        b.text("SNAPPY", front + right * (-w * 0.5f + 0.06f) + up * (h * 0.5f - 0.075f), right, up, px * 0.7f, DC_GREEN, true);
        int remaining = s.shownChars();
        const glm::vec3 origin = front + right * (-w * 0.5f + 0.08f) + up * (h * 0.5f - 0.1f - 8.0f * px);
        for (int i = 0; i < n && remaining > 0; ++i) {
            const std::string part = lines[i].substr(0, (size_t)std::min<int>(remaining, (int)lines[i].size()));
            remaining -= (int)lines[i].size();
            b.text(part, origin - up * (i * lineH), right, up, px, DC_WHITE, true);
        }
    }
}
