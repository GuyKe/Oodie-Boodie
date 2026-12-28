#include "game/fright.h"

#include <algorithm>
#include <cmath>

#include "audio/audio.h"

using glm::vec3;
using glm::vec4;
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

void Fright::reset(uint32_t seed) { const float p = pace; const std::string n = name; *this = Fright(); pace = p; name = n; r_ = Rng(seed); }

float Fright::light() const {
    if (dark_ > 0) {
        const float gone = darkFor_ - dark_;
        const bool stutter = (gone < 0.7f || dark_ < 1.0f) && std::sin(gone * 43) * std::sin(gone * 17) > 0.1f;
        return stutter ? 0.75f : 0.04f;
    }
    if (close_ > 8.6f) return std::sin(close_ * 47) * std::sin(close_ * 19) > 0 ? 1.0f : 0.25f;   // they come back stuttering
    return blink_ > 0 ? 0.15f : 1.0f;
}
// lamp after lamp, from the far end of the hall towards you
constexpr float kRings = 7, kRingTime = 0.72f, kCloseEnd = 9.4f;
vec4 Fright::closing() const {
    if (close_ < 0 || close_ > 8.6f) return vec4(0);
    const float n = std::min(kRings, std::floor(close_ / kRingTime) + 1);
    return vec4(closeAt_, 27.0f - n * 3.3f);
}

void Fright::startBlackout(std::vector<GameEvent>& ev) {
    dark_ = darkFor_ = r_.range(6, 9);
    growled_ = false;
    ev.push_back({GameEvent::Sfx, SND_FUSE, {}, 0.6f, 0.9f});
}
void Fright::startClosing(const vec3& head, std::vector<GameEvent>& ev) {
    close_ = 0;
    rings_ = 0;
    closeAt_ = head;
    ev.push_back({GameEvent::Sfx, SND_RUMBLE, {}, 1.0f, 0.8f});
}

void Fright::poseStand(const vec3& head, float reach) {
    const float yaw = yawOf(flatDir(at_, head));
    const vec3 ahead(std::sin(yaw), 0, std::cos(yaw)), side(std::cos(yaw), 0, -std::sin(yaw));
    const Rig& rig = Rig::get(MODEL_HUSK);
    RigInput in;   // upright, arms hanging, head on one side
    in.scale = Husk::kScale;
    in.yaw = yaw;
    in.lean = 0.05f + 0.35f * reach;
    in.eye = at_ + Y * (rig.eyeHeight() * Husk::kScale);
    vec3 look = glm::mix(ahead - Y * 0.1f, head - in.eye, reach);
    in.headRot = lookRot(glm::normalize(look + ahead * 0.01f)) * glm::angleAxis(0.55f, vec3(0, 0, 1));
    for (int h = 0; h < 2; ++h) {
        const float s = h ? -1.0f : 1.0f;
        in.hand[h] = at_ + side * (0.42f * s) + ahead * 0.35f + Y * 0.08f;
        in.handBasis[h] = basisFT(-Y + ahead * 0.2f, side * s, h);
        if (reach > 0) { in.hand[h] = glm::mix(in.hand[h], at_ + side * (0.6f * s) + ahead * 0.65f + Y * 1.35f, reach); in.handBasis[h] = basisFT(ahead + Y * 0.6f, -side * s, h); in.curl[h] = 0.35f; }
    }
    rig.pose(in, pose_);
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
        kind_ = WATCH;
        watch_ = true;
        age_ = stared_ = 0;
        poseStand(head, 0);
        return true;
    }
    return false;
}
bool Fright::sneak(const Map& m, const vec3& head, const vec3& forward) {
    const vec3 f = flatDir(vec3(0), forward);
    const vec3 p = flat(head) - f * 1.35f;
    const int room = m.roomAt(p + Y * 0.5f);
    if (room < 0 || m.rooms[room].safe || !m.nav.walkable(p) || m.bakeWorld.blocked(head, p + Y * 1.4f)) return false;
    at_ = p;
    kind_ = BEHIND;
    watch_ = true;
    age_ = stared_ = 0;
    poseStand(head, 1);
    return true;
}
bool Fright::dash(const Map& m, const vec3& head, const vec3& forward) {
    const vec3 f = flatDir(vec3(0), forward);
    for (int k = 0; k < 16; ++k) {
        const float a = yawOf(f) + r_.range(-0.35f, 0.35f), far = r_.range(7, 14);
        const vec3 c = m.nav.nearest({head.x + std::sin(a) * far, 0, head.z + std::cos(a) * far});
        const int room = m.roomAt(c + Y * 0.5f);
        if (xzDist(c, head) < 6 || room < 0 || m.rooms[room].safe || glm::dot(flatDir(head, c), f) < 0.8f || m.bakeWorld.blocked(head, c + Y)) continue;
        vec3 end[2];   // from one hidden place to another, through c
        int n = 0;
        for (int j = 0; j < 14 && n < 2; ++j) {
            const vec3 q = m.nav.nearest(c + vec3{r_.range(-7, 7), 0, r_.range(-7, 7)});
            if (xzDist(q, c) < 2 || xzDist(q, head) < 5 || !m.bakeWorld.blocked(head, q + Y) || (n && xzDist(q, end[0]) < 4)) continue;
            end[n++] = q;
        }
        if (n < 2) continue;
        const std::vector<vec3> p1 = m.nav.path(end[0], c), p2 = m.nav.path(c, end[1]);
        if (p1.empty() || p2.empty() || p1.size() + p2.size() > 40) continue;
        walk_ = Walker();
        walk_.pos = end[0];
        walk_.path = p1;
        walk_.path.insert(walk_.path.end(), p2.begin(), p2.end());
        gait_ = Gait();
        at_ = end[0];
        kind_ = RUN;
        watch_ = true;
        age_ = stared_ = 0;
        poseStand(head, 0);
        return true;
    }
    return false;
}
bool Fright::write(const Map& m, const vec3& head, const vec3& forward, bool ahead) {
    static const char* const kWords[10] = {"IT HEARS YOU", "BEHIND YOU", "#", "DO NOT BLINK", "RUN, #", "YOU LEFT US HERE", "STAY WITH US", "WE CAN SEE YOU, #", "COUNT US AGAIN", "# IS NEXT"};
    const vec3 f = flatDir(vec3(0), forward);
    for (int k = 0; k < 12; ++k) {
        const float a = yawOf(f) + (ahead ? r_.range(-0.5f, 0.5f) : (r_.chance(0.5f) ? 1.0f : -1.0f) * r_.range(1.3f, 2.6f));
        const vec3 d(std::sin(a), 0, std::cos(a)), from(head.x, 2.5f, head.z);   // above the boards and signs
        CastHit h;
        if (m.bakeWorld.blocked(head, from) || !m.bakeWorld.raycast(from, d, 9, h) || h.distance < 1.2f || std::fabs(h.normal.y) > 0.05f || glm::dot(h.normal, d) > -0.55f) continue;
        const vec3 n = h.normal, side = glm::cross(Y, n);
        float wide = 0;   // how much flat wall there is
        for (float w = 0.4f; w <= 1.7f; w += 0.2f) {
            bool flatWall = true;
            for (int s = -1; s <= 1; s += 2) for (float up : {-0.25f, 0.25f}) { CastHit q; flatWall &= m.bakeWorld.raycast(h.point + n * 0.6f + side * (s * w) + Y * up, -n, 1, q) && std::fabs(q.distance - 0.6f) < 0.05f; }
            if (!flatWall) break;
            wide = w;
        }
        if (wide < 0.8f) continue;
        std::string s = kWords[r_.i(10)];
        const size_t at = s.find('#');
        if (at != std::string::npos) s.replace(at, 1, name);
        ink1_ = s;
        inkAt_ = h.point;
        inkN_ = n;
        inkSize_ = std::min(0.40f, 1.9f * wide / std::max(1.0f, Builder::textWidth(s, 1.0f)));
        ink_ = 45;
        return true;
    }
    return false;
}
void Fright::draw(Builder& b, const vec3& eye) const {
    if (ink_ <= 0 || glm::length(eye - inkAt_) > 20) return;
    const vec3 side = glm::cross(Y, inkN_), q = inkAt_ + inkN_ * 0.012f;
    const float w = Builder::textWidth(ink1_, inkSize_), k = std::min(1.0f, ink_);
    Rng r(777);
    b.decal(q, inkN_, Y, w * 1.25f, inkSize_ * 3.2f, D_SMEAR, vec3(0.8f), 0.55f * k, 4);
    for (int i = 0; i < 2; ++i) b.text(ink1_, q + inkN_ * (0.004f + 0.003f * i) + side * (0.012f * i) - Y * (0.01f * i), side, Y, inkSize_, vec3(0.42f, 0.015f, 0.015f) * k, 0, 0, true);
    for (int i = 0; i < 9; ++i) { const float x = r.range(-0.5f, 0.5f) * w, l = r.range(0.25f, 0.8f); b.decal(q + inkN_ * 0.008f + side * x - Y * (inkSize_ * 0.3f + l * 0.5f), inkN_, Y, 0.07f, l, D_DRIP, vec3(0.9f), 0.9f * k, 4); }
}

void Fright::vanish(std::vector<GameEvent>& ev) {
    watch_ = false;
    blink_ = 0.35f;
    nextWatch_ = r_.range(30, 60) / (pace * (1 + fear));
    if (kind_ == WATCH) { ev.push_back({GameEvent::Sfx, SND_SHRIEK, at_ + Y, 1.5f, 0.3f}); jolt_ += 0.12f; }
    if (kind_ == BEHIND) { ev.push_back({GameEvent::Sfx, SND_STINGER, {}, 1.0f, 1.0f}); ev.push_back({GameEvent::Sfx, SND_SHRIEK, {}, 0.9f, 0.7f}); ev.push_back({GameEvent::Haptic, -1, {}, 1.0f}); jolt_ += 0.35f; }
}

void Fright::update(float dt, const Map& m, const vec3& head, const vec3& forward, bool on, std::vector<GameEvent>& ev) {
    blink_ = std::max(0.0f, blink_ - dt);
    if (!on) { dark_ = 0; close_ = -1; watch_ = false; steps_ = 0; ink_ = 0; return; }
    const float hurry = pace * (1 + 0.8f * fear);
    if (dark_ > 0) {
        dark_ -= dt;
        if (!growled_ && darkFor_ - dark_ > 2) { growled_ = true; ev.push_back({GameEvent::Sfx, SND_GROWL, head - flatDir(vec3(0), forward) * 2.5f, 0.7f, 0.6f}); }
        if (dark_ <= 0) { nextDark_ = r_.range(50, 100) / hurry; ev.push_back({GameEvent::Sfx, SND_FUSE, {}, 1.3f, 0.6f}); }
    } else if (close_ >= 0) {
        close_ += dt;
        const int n = std::min((int)kRings, (int)(close_ / kRingTime) + 1);
        if (n > rings_) {
            rings_ = n;
            const float far = 27.0f - n * 3.3f;
            sfx(ev, SND_BREAKER, closeAt_ + flatDir(vec3(0), forward) * far, 0.95f, 0.75f + 0.05f * n);
            ev.push_back({GameEvent::Haptic, -1, {}, 0.05f + 0.05f * n});
        }
        if (close_ > 6.2f && close_ - dt <= 6.2f) sfx(ev, SND_BREATH, head - flatDir(vec3(0), forward) * 0.8f, 1.0f, 0.55f);
        if (close_ > kCloseEnd) { close_ = -1; nextDark_ = r_.range(45, 85) / hurry; ev.push_back({GameEvent::Sfx, SND_FUSE, {}, 1.3f, 0.6f}); }
    } else if ((nextDark_ -= dt) <= 0) { if (r_.chance(0.6f)) startClosing(head, ev); else startBlackout(ev); }

    if (watch_) {
        age_ += dt;
        const vec3 to = glm::normalize(at_ + Y * 1.4f - head);
        const float seen = glm::dot(to, forward);
        if (kind_ == WATCH) {
            if (seen > 0.93f) stared_ += dt;
            if (stared_ > 0.9f || xzDist(at_, head) < 7 || age_ > 14) vanish(ev);
        } else if (kind_ == BEHIND) {
            if (seen > 0.62f) stared_ += dt;
            else if (stared_ <= 0) { if (int(age_ / 2.2f) != int((age_ - dt) / 2.2f)) sfx(ev, SND_BREATH, at_ + Y * 1.4f, 0.9f, 0.6f); poseStand(head, 1); }
            if (stared_ > 0.22f) vanish(ev);
            else if (xzDist(at_, head) > 2.6f || age_ > 11) { watch_ = false; nextWatch_ = r_.range(8, 20) / hurry; }
        } else {
            const bool there = walk_.step(dt, 8.2f, 30);
            at_ = walk_.pos;
            gait_.update(dt, walk_.pos, walk_.yaw, Husk::kScale, [](const vec3&) { return 0.0f; });
            if (gait_.stepped) sfx(ev, SND_SLAP, gait_.stepPos, 0.8f, 0.55f);
            RigInput in;
            gait_.apply(in, walk_.pos, walk_.yaw, walk_.look, Rig::get(MODEL_HUSK).eyeHeight(), Husk::kScale);
            Rig::get(MODEL_HUSK).pose(in, pose_);
            if (stared_ <= 0 && seen > 0.75f && !m.bakeWorld.blocked(head, at_ + Y)) { stared_ = 1; jolt_ += 0.15f; ev.push_back({GameEvent::Sfx, SND_STINGER, {}, 1.4f, 0.35f}); }
            if (there || age_ > 6) { watch_ = false; nextWatch_ = r_.range(25, 50) / hurry; }
        }
    } else if ((nextWatch_ -= dt) <= 0) {
        const float k = r_.f();
        const bool ok = k < 0.25f + 0.25f * fear ? sneak(m, head, forward) : k < 0.62f ? dash(m, head, forward) : summon(m, head, forward);
        if (!ok) nextWatch_ = 3;
    }

    if (ink_ > 0) {
        if (ink_ > 1 || glm::dot(glm::normalize(inkAt_ - head), forward) < 0.3f) ink_ -= dt;
        if (ink_ <= 0) nextInk_ = r_.range(30, 70) / hurry;
    } else if ((nextInk_ -= dt) <= 0) { if (write(m, head, forward)) sfx(ev, SND_SQUELCH, inkAt_, 0.5f, 0.5f); else nextInk_ = 3; }

    if (steps_ > 0) {   // bare hands on the floor, coming closer
        if ((step_ -= dt) <= 0) {
            step_ = 0.34f;
            --steps_;
            stepAt_ += stepDir_ * 0.7f;
            ev.push_back({GameEvent::Sfx, SND_SLAP, stepAt_, 0.6f, 0.45f});
        }
    } else if ((nextSound_ -= dt) <= 0) {
        nextSound_ = r_.range(11, 24) / hurry;
        const vec3 f = flatDir(vec3(0), forward), side(-f.z, 0, f.x);
        const float back = r_.range(3, 5), off = r_.range(-2, 2);
        const vec3 behind = head - f * back + side * off, far = head - f * (back * 3) + side * (off * 4);
        const float ear = off > 0 ? 0.4f : -0.4f;
        switch (r_.i(9)) {
        case 0: steps_ = 4; step_ = 0; stepAt_ = behind - f * 1.5f; stepDir_ = flatDir(stepAt_, head); break;
        case 1: sfx(ev, SND_BREATH, head - f * 0.4f + side * ear, 0.8f, 0.8f); break;
        case 2: sfx(ev, SND_DOLL, behind, 0.6f, 0.35f); break;
        case 3: case 4: sfx(ev, SND_WHISPER, head - f * 0.2f + side * ear, 0.9f, 0.85f); break;
        case 5: sfx(ev, SND_MOAN, far, 0.8f, 0.8f); break;
        case 6: sfx(ev, SND_GIGGLE, far, 0.7f, 0.8f); break;
        case 7: sfx(ev, SND_THUD, far, 1.0f, 0.5f); sfx(ev, SND_CLANG, far, 0.8f, 0.4f); break;   // a door, somewhere
        default: sfx(ev, SND_CLANG, behind, 0.55f, 0.3f); break;
        }
    }
}
