#include "game/husk.h"

#include "audio/audio.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

void sfx(std::vector<GameEvent>& ev, int id, const vec3& pos, float gain, float pitch) {
    GameEvent e{GameEvent::Sfx, id, pos, pitch, gain};
    e.positional = true;
    ev.push_back(e);
}

bool Walker::route(const Map& m, const vec3& to) {
    const vec3 a = m.nav.nearest(flat(pos)), b = m.nav.nearest(flat(to));
    std::vector<vec3> p = m.nav.path(a, b);
    if (p.empty() && xzDist(a, b) > 0.8f) return false;
    path = std::move(p);
    if (path.empty()) path.push_back(b);
    wp = 0;
    goal = b;
    return true;
}
bool Walker::step(float dt, float speed, float turn) {
    float left = speed * dt;
    while (wp < path.size() && left > 0) {
        const float d = xzDist(pos, path[wp]);
        if (d < 0.05f || d <= left) { pos.x = path[wp].x; pos.z = path[wp].z; left -= d; ++wp; continue; }
        const vec3 dir = flatDir(pos, path[wp]);
        pos += dir * left;
        float dy = yawOf(dir) - yaw;
        dy = std::remainder(dy, 6.2831853f);
        yaw += std::clamp(dy, -turn * dt, turn * dt);
        break;
    }
    look = {std::sin(yaw), 0, std::cos(yaw)};
    return wp >= path.size();
}

// ------------------------------------------------------------------------------------------------ hunting
void Husk::reset(const Map& m, Rng& r, const vec3& away) {
    const float fu = fury, ke = keen;
    *this = Husk();
    fury = fu;
    keen = ke;
    float best = -1;
    for (int k = 0; k < m.markerCount("husk"); ++k) { const vec3 p = m.marker("husk", k)->pos; const float d = xzDist(p, away) + r.range(0, 12); if (d > best) { best = d; walk.pos = m.nav.nearest(p); } }
    walk.yaw = r.range(-3, 3);
    timer_ = 2;
    std::vector<GameEvent> none;
    poseWalk(0.01f, m, none);
}
bool Husk::hear(const Map& m, const vec3& p, float loud) {
    loud *= keen;
    if (state == SCARE) return false;
    const int room = m.roomAt(p);
    if (room >= 0 && m.rooms[room].safe) return false;          // the airlock holds
    const int h = room >= 0 ? m.hops(m.roomAt(walk.pos + vec3(0, 0.5f, 0)), room) : 0;
    const float d = glm::length(p - (walk.pos + vec3(0, y, 0))) + 2.5f * std::max(0, std::min(h, 12) - 1);
    if (d > loud) return false;
    const float sure = 1 - d / loud;
    heard_ = p;
    anger = std::min(1.0f, anger + 0.22f + sure * 0.55f);
    since_ = 0;
    const State was = state;
    if (d < 9 || anger > 0.62f) state = HUNT;
    else if (state != HUNT) { state = was == GO ? GO : LISTEN; timer_ = was == GO ? 0 : 0.7f; }
    repath_ = 0;
    if (state != was) cue_ = state == HUNT ? 2 : 1;
    wantRoll_ = 0.35f;
    return true;
}
void Husk::poseWalk(float dt, const Map& m, std::vector<GameEvent>& ev) {
    gait_.update(dt, walk.pos + vec3(0, y, 0), walk.yaw, kScale, [&](const vec3&) { return y; });
    if (gait_.stepped) sfx(ev, SND_SLAP, gait_.stepPos, state == HUNT ? 0.75f : 0.4f, state == HUNT ? 0.62f : 0.5f);
    RigInput in;
    // it turns its ear, not its eyes: the head hangs to one side and jerks
    vec3 look = walk.look + vec3(0, -0.16f, 0);
    if (state == LISTEN || state == SEARCH) { const float a = walk.yaw + std::sin(t * 1.3f) * 0.7f; look = {std::sin(a), -0.12f, std::cos(a)}; }
    if (since_ < 1.6f && xzDist(heard_, walk.pos) > 0.4f) { const vec3 d = heard_ - (walk.pos + vec3(0, y + 1.3f, 0)); float a = std::remainder(yawOf(d) - walk.yaw, 6.2831853f); a = walk.yaw + std::clamp(a, -1.3f, 1.3f); look = {std::sin(a), std::clamp(d.y * 0.2f, -0.4f, 0.4f), std::cos(a)}; }
    gait_.apply(in, walk.pos + vec3(0, y, 0), walk.yaw, look, Rig::get(MODEL_HUSK).eyeHeight(), kScale);
    in.headRot = in.headRot * glm::angleAxis(roll_ + twitch_, vec3(0, 0, 1)) * glm::angleAxis(twitch_ * 0.6f, vec3(0, 1, 0));
    if (y > 0.05f) in.lean = -0.5f;
    Rig::get(MODEL_HUSK).pose(in, pose);
}
bool Husk::update(float dt, const Map& m, Rng& r, const vec3* prey, std::vector<GameEvent>& ev) {
    if (state == SCARE) return false;
    t += dt;
    since_ += dt;
    timer_ -= dt;
    repath_ -= dt;
    anger = std::max(0.0f, anger - dt * (state == HUNT ? 0.10f : 0.05f));
    const vec3 mouth = walk.pos + vec3(0, y + 1.4f, 0);
    if ((breath_ -= dt) <= 0) {
        breath_ = state == HUNT ? r.range(0.8f, 1.4f) : r.range(2.2f, 4.5f);
        if (r.chance(0.4f)) sfx(ev, SND_CLICK, mouth, 0.8f, r.range(0.5f, 0.8f)); else sfx(ev, SND_BREATH, mouth, 0.8f, r.range(0.5f, 0.7f));
    }
    if (r.chance(dt * (state == HUNT ? 2.0f : 0.5f))) twitch_ = r.range(-0.45f, 0.45f);
    twitch_ *= std::exp(-dt * 7);
    if (since_ > 3) wantRoll_ = 0.12f * std::sin(t * 0.4f);
    roll_ += (wantRoll_ - roll_) * std::min(1.0f, dt * 5);
    if (cue_ == 1) sfx(ev, SND_GROWL, mouth, 1.0f, 0.75f);
    if (cue_ == 2) sfx(ev, SND_SHRIEK, mouth, 1.0f, 0.8f);
    cue_ = 0;
    auto danger = [&](const vec3& p) { const int k = m.roomAt(p); return k >= 0 && !m.rooms[k].safe; };
    auto wander = [&] {
        for (int k = 0; k < 12; ++k) { const vec3 p = m.nav.random(r); if (danger(p) && xzDist(p, walk.pos) > 6 && walk.route(m, p)) return; }
        walk.path.clear();
    };
    switch (state) {
    case WANDER:
        if (walk.done()) { if (timer_ > 0) break; wander(); timer_ = r.range(1.5f, 4.0f); }
        if (walk.step(dt, 1.35f * fury, 3)) timer_ = r.range(1.0f, 3.5f);
        break;
    case LISTEN:
        if (timer_ <= 0) { state = GO; repath_ = 0; }
        break;
    case GO:
    case HUNT: {
        if (repath_ <= 0) {
            // the fainter the sound, the worse its guess
            const float err = state == HUNT ? 0.3f : 1.6f;
            walk.route(m, heard_ + vec3(r.range(-err, err), 0, r.range(-err, err)));
            repath_ = 99;
        }
        const bool there = walk.step(dt, (state == HUNT ? 4.9f : 2.5f) * fury, state == HUNT ? 9.0f : 5.0f);
        // the thing it heard is above it: up the wall it goes
        const float want = there || xzDist(walk.pos, heard_) < 1.6f ? std::clamp(heard_.y - 0.7f, 0.0f, 6.0f) : 0.0f;
        y = approach(y, want, dt * (want > y ? 2.3f : 7.0f));
        if (there && std::fabs(y - want) < 0.1f) { state = SEARCH; timer_ = r.range(4.0f, 6.5f); wantRoll_ = 0.4f; }
        break;
    }
    case SEARCH:
        y = approach(y, 0, dt * 3);
        if (walk.done() && timer_ > 0.5f && r.chance(dt * 0.9f)) walk.route(m, m.nav.nearest(walk.pos + vec3(r.range(-4, 4), 0, r.range(-4, 4))));
        walk.step(dt, 1.9f, 5);
        if (timer_ <= 0) { state = WANDER; anger *= 0.4f; timer_ = 0; walk.path.clear(); walk.wp = 0; }
        break;
    default: break;
    }
    poseWalk(dt, m, ev);
    if (prey) {   // bumping into it is enough
        const vec3 c = walk.pos + vec3(0, y + 0.8f, 0);
        const vec3 d = *prey - c;
        if (std::hypot(d.x, d.z) < 0.85f && std::fabs(d.y) < 1.1f && !m.bakeWorld.blocked(c, *prey)) return true;
    }
    return false;
}

// ------------------------------------------------------------------------------------------------ the jumpscare
void Husk::startScare(const Map& m, const vec3& head, const vec3& look, std::vector<GameEvent>& ev) {
    state = SCARE;
    scareT = 0;
    cue_ = 0;
    holding = true;
    impact = scareDone = false;
    black = red = 0;
    hold = holdFrom_ = head;
    // it ends up right in front of the face, wherever that is pointing
    vec3 f = flat(look);
    f = glm::length(f) > 0.1f ? glm::normalize(f) : flatDir(head, walk.pos);
    CastHit h;
    if (m.bakeWorld.raycast(head, f, 1.35f, h)) {   // a wall in the way: step back from it, or turn
        const float need = 1.35f - h.distance;
        CastHit back;
        const bool room = !m.bakeWorld.raycast(head, -f, need + 0.3f, back);
        if (room) holdFrom_ = head - f * need;
        else { float best = 0; vec3 bf = f; for (int k = 0; k < 16; ++k) { const vec3 d(std::sin(k * 0.3927f), 0, std::cos(k * 0.3927f)); CastHit q; const float l = m.bakeWorld.raycast(head, d, 1.6f, q) ? q.distance : 1.6f; const float s = l + glm::dot(d, f) * 0.5f; if (l > 1.1f && s > best) { best = s; bf = d; } } f = bf; }
    }
    face_ = -f;                                      // the way it looks
    walk.pos = flat(holdFrom_ + f * 0.92f);
    CastHit up;
    const float ceil = m.bakeWorld.raycast(holdFrom_, Y, 6, up) ? up.point.y : holdFrom_.y + 6;
    y = std::max(0.0f, holdFrom_.y - 0.9f);
    faceAt_ = flat(holdFrom_) + vec3(0, std::min(y + 1.78f, ceil - 0.35f), 0);
    // and where they will be thrown: away from it, against something hard
    float best = 1e9f;
    for (int k = -4; k <= 4; ++k) {
        const vec3 d = glm::angleAxis(k * 0.3f, Y) * -f;
        CastHit q;
        if (!m.bakeWorld.raycast(faceAt_, d, 12, q) || q.distance < 0.8f) continue;
        const float s = std::fabs(q.distance - 4.0f) + std::abs(k) * 0.25f;
        if (s < best) { best = s; throwTo_ = q.point - d * 0.32f; wallPoint = q.point; wallNormal = q.normal; }
    }
    if (best > 1e8f) { throwTo_ = faceAt_ - f * 3.0f; wallPoint = throwTo_; wallNormal = f; }
    ev.push_back({GameEvent::Music, MUS_NONE});
    sfx(ev, SND_SHRIEK, walk.pos + vec3(0, 1.4f, 0), 1.0f, 1.0f);
    sfx(ev, SND_ROAR, walk.pos + vec3(0, 1.4f, 0), 1.0f, 1.25f);
    ev.push_back({GameEvent::Haptic, -1, {}, 1.0f});
}
void Husk::updateScare(float dt, const Map& m, Rng& r, const vec3&, bool comfort, std::vector<GameEvent>& ev) {
    if (state != SCARE) return;
    const float was = scareT;
    scareT += dt;
    t += dt;
    const float T = scareT;
    auto at = [&](float k) { return was < k && T >= k; };
    const vec3 side = glm::cross(Y, face_);          // its left
    vec3 eye;
    float roll = 0, reach = 1;
    // where the player is
    if (T < kGrab) hold = glm::mix(holdFrom_, holdFrom_ + vec3(0, 0.05f, 0), T / kGrab);
    else if (T < kLift) hold = glm::mix(holdFrom_ + vec3(0, 0.05f, 0), faceAt_, smooth01((T - kGrab) / (kLift - kGrab)));
    else if (T < kStare) hold = faceAt_ + vec3(0, 0.012f * std::sin(T * 2.2f), 0);
    else if (T < kWind) hold = faceAt_ + side * (0.28f * smooth01((T - kStare) / (kWind - kStare)));
    else if (T < kThrow) hold = glm::mix(faceAt_ + side * 0.28f, throwTo_, std::pow((T - kWind) / (kThrow - kWind), 1.3f));
    else {
        const float fall = std::min(throwTo_.y - 0.30f, 4.9f * (T - kThrow - 0.25f) * (T - kThrow - 0.25f));
        hold = throwTo_ - vec3(0, T > kThrow + 0.25f ? std::max(0.0f, fall) : 0.0f, 0);
    }
    if (!comfort && T < kGrab + 0.25f) hold += r.unit() * 0.012f;
    // sounds and hits
    if (at(kGrab)) { sfx(ev, SND_SQUELCH, hold, 0.9f, 0.8f); ev.push_back({GameEvent::Haptic, -1, {}, 1.0f}); }
    if (at(kLift)) sfx(ev, SND_BREATH, faceAt_, 1.0f, 0.45f);
    if (at(1.75f)) { sfx(ev, SND_BONE, faceAt_, 0.55f, 0.8f); ev.push_back({GameEvent::Haptic, -1, {}, 0.35f}); }
    if (at(2.0f)) sfx(ev, SND_CLICK, faceAt_, 1.0f, 0.6f);
    if (at(2.75f)) sfx(ev, SND_GROWL, faceAt_, 0.9f, 0.55f);
    if (at(kWind)) { sfx(ev, SND_ROAR, faceAt_, 1.0f, 0.9f); ev.push_back({GameEvent::Haptic, -1, {}, 1.0f}); }
    if (at(kThrow)) {
        impact = true;
        sfx(ev, SND_THUD, hold, 1.0f, 0.7f);
        sfx(ev, SND_BONE, hold, 1.0f, 0.7f);
        sfx(ev, SND_SPLAT, hold, 1.0f, 0.8f);
        ev.push_back({GameEvent::Haptic, -1, {}, 1.0f});
        red = 1;
    }
    if (T < kThrow) red = T < 0.5f ? 0.35f * (1 - T * 2) : 0; else red = std::max(0.25f, red - dt * 0.6f);
    black = T > kThrow + 0.7f ? smooth01((T - kThrow - 0.7f) / 1.1f) : 0;
    if (T >= kEnd) { scareDone = true; holding = false; }
    // the Husk itself: one arm holds the player up, the other props the body
    const float lift = smooth01((T - kGrab) / (kLift - kGrab));
    const vec3 stand = walk.pos + vec3(0, y, 0);
    eye = glm::mix(stand + vec3(0, 1.25f, 0), vec3(walk.pos.x, faceAt_.y + 0.04f, walk.pos.z), lift);
    eye += face_ * (T < kGrab ? -0.4f + 0.55f * T / kGrab : 0.12f);
    if (T > kLift && T < kStare) {
        const float k = smooth01((T - 1.7f) / 0.55f);
        roll = 0.52f * k + (T > 2.7f ? -0.10f * smooth01((T - 2.7f) / 0.12f) : 0.0f);   // the tilt, then one small jerk
        eye += face_ * (0.16f * smooth01((T - 2.2f) / 0.9f));                                // leaning in
        eye.y += 0.01f * std::sin(T * 5);
    } else if (T >= kStare) { roll = 0.42f * (1 - smooth01((T - kStare) / 0.2f)); eye += face_ * 0.16f; if (T < kWind) eye -= face_ * 0.10f; }
    const vec3 grip = hold + vec3(0, -0.30f, 0) - face_ * 0.02f;
    RigInput in;
    in.scale = kScale;
    in.yaw = yawOf(face_);
    in.lean = 0.25f + 0.25f * (1 - lift);
    in.eye = eye;
    in.headRot = lookRot(glm::normalize((T < kThrow ? hold : hold + vec3(0, 0.3f, 0)) - eye)) * glm::angleAxis(roll, vec3(0, 0, 1));
    if (T >= kThrow) reach = 0;
    // its right hand (1) does the holding
    const vec3 rest = stand + side * 0.55f + face_ * 0.35f;
    in.hand[0] = rest + vec3(0, 0.12f, 0);
    in.handBasis[0] = basisFT(face_ + vec3(0, -0.2f, 0), -side, 0);
    const vec3 letGo = eye + face_ * 0.75f - side * 0.25f + vec3(0, -0.35f, 0);
    in.hand[1] = T < kWind ? grip - face_ * 0.16f : glm::mix(letGo, stand - side * 0.55f + face_ * 0.35f + vec3(0, 0.12f, 0), smooth01((T - kThrow) / 0.8f));
    if (T < kGrab) in.hand[1] = glm::mix(stand - side * 0.5f + face_ * 0.2f + vec3(0, 0.9f, 0), in.hand[1], smooth01(T / kGrab));
    in.handBasis[1] = basisFT(face_ + vec3(0, 0.25f, 0), vec3(0, 1, 0) + side * 0.2f, 1);
    in.curl[0] = 0.1f;
    in.curl[1] = reach > 0 && T > kGrab * 0.7f ? 0.75f : 0.05f;
    in.tail = side * (std::sin(t * 2.4f) * 0.5f);
    Rig::get(MODEL_HUSK).pose(in, pose);
}
