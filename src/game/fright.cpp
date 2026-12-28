#include "game/fright.h"

#include <algorithm>
#include <cmath>

#include "audio/audio.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

const char* const kNotes[kNoteCount][kNoteLines] = {
    {"DAY 1", "The new toy line starts Monday.", "Management wants it to \"feel alive\".", "I asked what they meant. No answer."},
    {"DAY 9", "Unit H came out of the press wrong.", "No eyes. It turns its head", "when anyone speaks."},
    {"DAY 12", "We are not to call it broken.", "We are to call it the Husk.", "Soft shoes from now on."},
    {"DAY 15", "Marta dropped a tray in the cafeteria.", "It was across the building.", "It took four seconds."},
    {"DAY 16", "It lifts them first. It looks at them.", "It cannot see them.", "What is it looking for?"},
    {"DAY 20", "Threw a wrench down the hall.", "It went after the wrench.", "THROW THINGS. It works."},
    {"DAY 23", "Something is beating in the Nest.", "Do not take it. Do not take it.", "Somebody is going to take it."},
    {"DAY 27", "The lights keep failing.", "I counted eight of us at roll call.", "There are only seven of us."},
    {"DAY 30", "I saw it standing at the end of the hall.", "Then I heard it behind me.", "It had not moved. It was not it."},
    {"LAST PAGE", "If you are reading this out loud,", "stop.", ""},
};

void Fright::reset(uint32_t seed) { *this = Fright(); r_ = Rng(seed); }

float Fright::light() const {
    if (dark_ > 0) {
        const float gone = darkFor_ - dark_;
        const bool stutter = (gone < 0.7f || dark_ < 1.0f) && std::sin(gone * 43) * std::sin(gone * 17) > 0.1f;
        return stutter ? 0.75f : 0.04f;
    }
    return blink_ > 0 ? 0.15f : 1.0f;
}

void Fright::startBlackout(std::vector<GameEvent>& ev) {
    dark_ = darkFor_ = r_.range(6, 9);
    growled_ = false;
    ev.push_back({GameEvent::Sfx, SND_FUSE, {}, 0.6f, 0.9f});
}

bool Fright::summon(const Map& m, const vec3& head, const vec3& forward) {
    const vec3 f = flatDir(vec3(0), forward);
    for (int k = 0; k < 120; ++k) {
        const float a = yawOf(f) + r_.range(-0.6f, 0.6f), far = r_.range(9, 19);
        const vec3 p = m.nav.nearest({head.x + std::sin(a) * far, 0, head.z + std::cos(a) * far});
        const float d = xzDist(p, head);
        const int room = m.roomAt(p + Y * 0.5f);
        if (d < 8 || d > 20 || room < 0 || m.rooms[room].safe || glm::dot(flatDir(head, p), f) < 0.6f || m.bakeWorld.blocked(head, p + Y * 1.3f)) continue;
        at_ = p;
        watch_ = true;
        age_ = stared_ = 0;
        const float yaw = yawOf(flatDir(p, head));
        const vec3 ahead(std::sin(yaw), 0, std::cos(yaw)), side(std::cos(yaw), 0, -std::sin(yaw));
        const Rig& rig = Rig::get(MODEL_HUSK);
        RigInput in;   // upright, arms hanging, head on one side
        in.scale = Husk::kScale;
        in.yaw = yaw;
        in.lean = 0.05f;
        in.eye = p + Y * (rig.eyeHeight() * Husk::kScale);
        in.headRot = lookRot(glm::normalize(ahead - Y * 0.1f)) * glm::angleAxis(0.55f, vec3(0, 0, 1));
        for (int h = 0; h < 2; ++h) {
            const float s = h ? -1.0f : 1.0f;
            in.hand[h] = p + side * (0.42f * s) + ahead * 0.35f + Y * 0.08f;
            in.handBasis[h] = basisFT(-Y + ahead * 0.2f, side * s, h);
        }
        rig.pose(in, pose_);
        return true;
    }
    return false;
}

void Fright::vanish(std::vector<GameEvent>& ev) {
    watch_ = false;
    blink_ = 0.35f;
    nextWatch_ = r_.range(35, 70);
    ev.push_back({GameEvent::Sfx, SND_SHRIEK, at_ + Y, 1.5f, 0.3f});
}

void Fright::update(float dt, const Map& m, const vec3& head, const vec3& forward, bool on, std::vector<GameEvent>& ev) {
    blink_ = std::max(0.0f, blink_ - dt);
    if (!on) { dark_ = 0; watch_ = false; steps_ = 0; return; }
    if (dark_ > 0) {
        dark_ -= dt;
        if (!growled_ && darkFor_ - dark_ > 2) { growled_ = true; ev.push_back({GameEvent::Sfx, SND_GROWL, head - flatDir(vec3(0), forward) * 2.5f, 0.7f, 0.6f}); }
        if (dark_ <= 0) { nextDark_ = r_.range(50, 100); ev.push_back({GameEvent::Sfx, SND_FUSE, {}, 1.3f, 0.6f}); }
    } else if ((nextDark_ -= dt) <= 0) startBlackout(ev);

    if (watch_) {
        age_ += dt;
        const vec3 to = glm::normalize(at_ + Y * 1.4f - head);
        if (glm::dot(to, forward) > 0.93f) stared_ += dt;
        if (stared_ > 0.9f || xzDist(at_, head) < 7 || age_ > 14) vanish(ev);
    } else if ((nextWatch_ -= dt) <= 0) {
        if (!summon(m, head, forward)) nextWatch_ = 4;
    }

    if (steps_ > 0) {   // bare hands on the floor, coming closer
        if ((step_ -= dt) <= 0) {
            step_ = 0.34f;
            --steps_;
            stepAt_ += stepDir_ * 0.7f;
            ev.push_back({GameEvent::Sfx, SND_SLAP, stepAt_, 0.6f, 0.45f});
        }
    } else if ((nextSound_ -= dt) <= 0) {
        nextSound_ = r_.range(13, 30);
        const vec3 f = flatDir(vec3(0), forward), side(-f.z, 0, f.x);
        const vec3 behind = head - f * r_.range(3, 5) + side * r_.range(-2, 2);
        switch (r_.i(4)) {
        case 0: steps_ = 4; step_ = 0; stepAt_ = behind - f * 1.5f; stepDir_ = flatDir(stepAt_, head); break;
        case 1: ev.push_back({GameEvent::Sfx, SND_BREATH, head - f * 0.4f + side * 0.5f, 0.8f, 0.8f}); break;
        case 2: ev.push_back({GameEvent::Sfx, SND_DOLL, behind, 0.6f, 0.35f}); break;
        default: ev.push_back({GameEvent::Sfx, SND_CLANG, behind, 0.55f, 0.3f}); break;
        }
    }
}
