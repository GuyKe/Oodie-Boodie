#include "game/stalker.h"

#include "audio/audio.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

void Stalker::reset() { const float f = fury; *this = Stalker(); fury = f; }

void Stalker::stand(float dt, const vec3& head, bool moving) {
    const Rig& rig = Rig::get(MODEL_PLUSH);
    const float d = xzDist(walk.pos, head);
    if (d > 0.2f) {   // it always faces you
        const float turn = std::remainder(yawOf(flatDir(walk.pos, head)) - walk.yaw, 6.2831853f);
        walk.yaw += moving ? std::clamp(turn, -dt * 9, dt * 9) : turn;
    }
    gait_.update(dt, walk.pos, walk.yaw, kScale, [](const vec3&) { return 0.0f; });
    RigInput in;
    const vec3 f(std::sin(walk.yaw), 0, std::cos(walk.yaw)), l(std::cos(walk.yaw), 0, -std::sin(walk.yaw));
    const vec3 eye = walk.pos + Y * (rig.eyeHeight() * kScale * 0.85f);
    vec3 look = head - eye;
    look.y = std::clamp(look.y, -1.2f, 0.8f);
    gait_.apply(in, walk.pos, walk.yaw, glm::length(look) > 0.1f ? glm::normalize(look) : f, rig.eyeHeight(), kScale);
    const float k = smooth01((5.0f - d) / 3.2f);   // the closer, the higher the arms
    in.headRot = in.headRot * glm::angleAxis(0.35f * k, vec3(0, 0, 1));
    for (int h = 0; h < 2; ++h) {
        const float s = h ? -1.0f : 1.0f;
        const vec3 up = walk.pos + l * (s * 0.55f * kScale) + f * (0.62f * kScale) + Y * (0.95f * kScale);
        in.hand[h] = glm::mix(in.hand[h], up, k);
        if (k > 0.3f) { in.handBasis[h] = basisFT(f + Y * 0.5f, -l * s, h); in.curl[h] = 0.4f; }
    }
    in.jaw = 0.25f + 0.75f * k;
    rig.pose(in, pose);
}

bool Stalker::place(const Map& m, const vec3& at, const vec3& head) {
    const vec3 p = m.nav.nearest(at);
    const int room = m.roomAt(p + Y * 0.5f);
    if (room < 0 || m.rooms[room].safe) return false;
    walk = Walker();
    walk.pos = p;
    gait_ = Gait();
    here = true;
    stare = unseen_ = repath_ = lost_ = 0;
    nextBlink_ = 1.5f;
    stand(0.01f, head, false);
    return true;
}

bool Stalker::update(float dt, const Map& m, Rng& r, const View& v, std::vector<GameEvent>& ev) {
    if (scare) return false;
    blink = std::max(0.0f, blink - dt);
    whisper_ -= dt;
    if (!v.on) { if (here) leave(r.range(12, 22) / fury); seen = false; return false; }
    if (!here) {
        if ((wait_ -= dt) > 0) return false;
        for (int k = 0; k < 14; ++k) {
            const vec3 p = m.nav.random(r);
            const float d = xzDist(p, v.head);
            const int room = m.roomAt(p + Y * 0.5f);
            if (d < 11 || d > 24 || room < 0 || m.rooms[room].safe || !m.bakeWorld.blocked(v.head, p + Y * 1.2f)) continue;
            if (!place(m, p, v.head)) continue;
            sfx(ev, SND_GIGGLE, walk.pos + Y, 0.7f, 0.8f);
            return false;
        }
        wait_ = 1;
        return false;
    }
    const vec3 eye = walk.pos + Y * 1.35f, chest = walk.pos + Y * 0.8f;
    const vec3 to = eye - v.head;
    const float d = glm::length(to), flatD = xzDist(walk.pos, v.head);
    const vec3 light = m.lightAt(walk.pos + Y);
    const bool lit = (v.lamp && d < 16) || flatD < 2.5f || (light.x + light.y + light.z) * v.power > 0.10f;
    // well inside the edge of what a headset shows, so nobody ever catches it moving
    const bool cone = glm::dot(to / std::max(d, 0.01f), v.look) > 0.52f;
    seen = blink <= 0 && cone && lit && d < 32 && (!m.bakeWorld.blocked(v.head, eye) || !m.bakeWorld.blocked(v.head, chest));
    if (seen) {
        unseen_ = 0;
        if (d < 14 && glm::dot(to / std::max(d, 0.01f), v.look) > 0.80f) stare += dt;
        if (stare > kStareDown) {   // stared down: it gives up, for now
            blink = 0.35f;
            leave(r.range(22, 42) / fury);
            sfx(ev, SND_GIGGLE, eye, 0.8f, 0.6f);
            seen = false;
            return false;
        }
        if (d < 12 && (nextBlink_ -= dt) <= 0) {   // the lights blink. it does not.
            nextBlink_ = r.range(1.3f, 2.2f);
            if (!v.comfort) blink = 0.16f;
            ev.push_back({GameEvent::Sfx, SND_BREAKER, {}, 1.5f, 0.4f});
            const float hop = std::min(0.9f, flatD - 1.7f);
            if (hop > 0.1f && walk.route(m, v.head)) { walk.step(1, hop, 99); stand(0.3f, v.head, false); }
            repath_ = 0;
        }
        return false;
    }
    unseen_ += dt;
    stare = std::max(0.0f, stare - dt * 0.35f);
    if (blink > 0) return false;
    if (flatD > 34 || (lost_ > 6)) { leave(r.range(3, 8)); return false; }
    if ((repath_ -= dt) <= 0) { repath_ = 0.45f; if (!walk.route(m, v.head)) lost_ += 0.45f; else lost_ = 0; }
    if (flatD > 0.75f) {
        const float speed = (flatD > 9 ? 3.0f : 2.2f) * fury;
        walk.step(dt, speed, 9);
        if ((drag_ -= dt) <= 0) { drag_ = 0.42f; if (flatD < 14) sfx(ev, SND_SKITTER, walk.pos, 0.28f, 0.5f); }
    }
    stand(dt, v.head, true);
    if (flatD < 4.5f && whisper_ <= 0) {   // the only warning
        whisper_ = 4.5f;
        sfx(ev, SND_WHISPER, eye, 1.0f, 0.9f);
        ev.push_back({GameEvent::Haptic, -1, {}, 0.35f});
    }
    return flatD < kReach && unseen_ > kGrace && std::fabs(v.head.y - 0.8f) < 1.5f && !m.bakeWorld.blocked(v.head, eye);
}

void Stalker::startScare(const Map& m, const vec3& head, const vec3& look, std::vector<GameEvent>& ev) {
    scare = true;
    scareT = black = red = 0;
    impact = scareDone = false;
    blink = 0;
    vec3 f = flat(look);
    f = glm::length(f) > 0.1f ? glm::normalize(f) : vec3(0, 0, 1);
    hold = head;
    CastHit h;
    if (m.bakeWorld.raycast(head, f, 0.95f, h) && !m.bakeWorld.blocked(head, head - f * 1.0f)) hold = head - f * (0.95f - h.distance);   // room for the face
    CastHit up;
    const float top = m.bakeWorld.raycast(hold, Y, 3, up) ? up.point.y - 0.4f : 9.0f;
    hold.y = std::min(std::max(hold.y, 0.75f), top);
    face = -f;
    walk.pos = flat(hold + f * 1.1f);
    walk.yaw = yawOf(face);
    ev.push_back({GameEvent::Music, MUS_NONE});
    sfx(ev, SND_BREAKER, head, 1, 0.8f);
    ev.push_back({GameEvent::Haptic, -1, {}, 0.6f});
}
void Stalker::updateScare(float dt, std::vector<GameEvent>& ev) {
    if (!scare) return;
    const float was = scareT, T = scareT += dt;
    auto at = [&](float k) { return was < k && T >= k; };
    if (at(0.2f)) sfx(ev, SND_BREATH, hold, 1.0f, 0.6f);
    if (at(kDark)) { ev.push_back({GameEvent::Sfx, SND_SHRIEK, {}, 1.25f, 1.0f}); ev.push_back({GameEvent::Sfx, SND_STINGER, {}, 1.0f, 1.0f}); ev.push_back({GameEvent::Haptic, -1, {}, 1.0f}); }
    if (at(1.1f)) ev.push_back({GameEvent::Sfx, SND_ROAR, {}, 1.5f, 0.8f});
    if (at(kBite)) { impact = true; red = 1; for (int s : {SND_CRUNCH, SND_BITE, SND_SPLAT}) ev.push_back({GameEvent::Sfx, s, {}, 0.8f, 1.0f}); ev.push_back({GameEvent::Haptic, -1, {}, 1.0f}); }
    if (at(2.0f)) ev.push_back({GameEvent::Sfx, SND_TEAR, {}, 0.7f, 0.9f});
    black = T < kDark ? 1.0f : T > 2.1f ? smooth01((T - 2.1f) / 0.35f) : 0.0f;
    if (T > kBite) red = std::max(0.4f, red - dt * 0.5f);
    if (T >= kEnd) scareDone = true;
    // its face, far too close, shaking
    const float lunge = smooth01((T - kDark) / 0.22f), bite = smooth01((T - kBite + 0.12f) / 0.12f);
    const vec3 side = glm::cross(Y, face);
    vec3 eye = hold - face * glm::mix(0.95f, 0.50f - 0.12f * bite, lunge) + Y * 0.02f;
    const float sh = T > kDark ? 0.022f * (1 - bite) : 0;
    eye += side * (sh * std::sin(T * 61)) + Y * (sh * std::sin(T * 73 + 1));
    RigInput in;
    in.scale = kScale;
    in.yaw = yawOf(face);
    in.lean = 0.45f;
    in.eye = eye;
    in.headRot = lookRot(glm::normalize(hold - eye)) * glm::angleAxis(0.28f * std::sin(T * 27) * (1 - bite), vec3(0, 0, 1));
    for (int h = 0; h < 2; ++h) { const float s = h ? -1.0f : 1.0f; in.hand[h] = hold + side * (s * 0.42f) - Y * 0.22f - face * 0.12f; in.handBasis[h] = basisFT(face + Y * 0.3f, -side * s, h); in.curl[h] = 0.6f; }
    in.jaw = T < kDark ? 0.2f : bite > 0 ? 1 - bite : 1.0f;
    Rig::get(MODEL_PLUSH).pose(in, pose);
}
