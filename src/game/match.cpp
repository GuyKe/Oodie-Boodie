#include "game/match.h"

#include "audio/audio.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);
static const char* const kNames[] = {"BANANNA", "GLORP", "TOE", "MR ARMS", "KONGO", "PEELY", "NOODLE", "VINNY", "SPUD", "MONKO", "JAMBO", "TWIG", "DUSTY", "BIG LEE", "COCO", "RAGU", "PIP", "ZOOMER"};
static vec3 dirOf(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }

int Match::alive() const { int n = 0; for (const Ape& a : apes) n += a.alive && !a.monster; return n; }

void Match::enter(const Map& lobby, const Save& s, Rng& r) {
    if (sandbox) leave();
    active = true;
    state = LOBBY;
    timer = kVoteTime;
    monster = -1;
    holding = false;
    black = red = 0;
    grabs[0] = grabs[1] = Grab();
    if (apes.empty()) {
        apes.resize(kSeats);
        std::vector<int> pool;
        for (int i = 0; i < (int)(sizeof(kNames) / sizeof(kNames[0])); ++i) pool.push_back(i);
        for (int i = 1; i < kSeats; ++i) { const int k = r.i((int)pool.size()); apes[i].name = kNames[pool[k]]; pool.erase(pool.begin() + k); apes[i].fur = r.i(kFurs); apes[i].hat = r.chance(0.7f) ? 1 + r.i(kEarlyHat - 1) : 0; }
    }
    apes[0].name = s.name;
    vec3 sp;
    float yaw;
    arrive(lobby, r, sp, yaw);
}

void Match::arrive(const Map& m, Rng& r, vec3& spawn, float& yaw) {
    for (int i = 0; i < (int)apes.size(); ++i) {
        Ape& a = apes[i];
        a.alive = true;
        a.parts = PART_ALL;
        a.monster = i == monster && state >= HIDE;
        a.gait = Gait();
        a.walk = Walker();
        a.stamina = 1;
        a.think = r.range(0, 2);
        a.stun = a.blood = a.bleedT = a.wet = a.heldT = 0;
        a.pullPart = 0;
        a.holder = -1;
        a.vote = -1;
        a.kills = 0;
        a.fleeing = false;
    }
    target_ = victim_ = -1;
    holding = false;
    spike_ = 0;
    if (state == LOBBY) {
        const Marker* s = m.marker("spawn");
        spawn = s->pos;
        yaw = 3.14159f;
        for (int i = 1; i < (int)apes.size(); ++i) { apes[i].walk.pos = m.nav.random(r); apes[i].walk.yaw = r.range(-3, 3); }
    } else {
        const vec3 lair = m.nav.nearest(m.rooms[0].r.mid());
        yaw = 0;
        for (int i = 0; i < (int)apes.size(); ++i) {
            vec3 p = lair;
            if (i != monster) { float best = -1; for (int k = 0; k < 14; ++k) { const vec3 q = m.nav.random(r); const float d = std::min(xzDist(q, lair), 26.0f) + r.range(0, 5); if (d > best && m.nav.connected(q, lair)) { best = d; p = q; } } }
            apes[i].walk.pos = p;
            apes[i].walk.yaw = yawOf(m.rooms[std::max(0, m.roomAt(p + Y))].r.mid() - p);
            if (i == 0) { spawn = p; yaw = apes[i].walk.yaw; }
        }
    }
    for (Ape& a : apes) a.eye = a.walk.pos + vec3(0, 0.95f, 0);
}
void Match::wear(int pick, Gore& gore) {
    release(gore, vec3(0));
    for (Grab& g : grabs) g = Grab();
    sandPick = std::clamp(pick, 0, kMonsters - 1);
    beast = monsterModel(sandPick);
    beastSkin = monsterSkin(sandPick);
}
void Match::standUp(int i, const Map& m, Rng& r) {
    Ape& a = apes[i];
    a = Ape();
    a.name = "DUMMY";
    a.fur = kFurs;   // the dummy's yellow
    const Marker* k = m.marker("dummy", i - 1);
    a.walk.pos = k->pos;
    a.walk.yaw = r.range(-0.6f, 0.6f);
    a.walk.look = dirOf(a.walk.yaw);
    a.think = r.range(0.5f, 4);
    a.eye = a.walk.pos + vec3(0, 0.95f, 0);
}
void Match::startSandbox(const Map& m, int pick, Gore& gore, Rng& r) {
    leave();
    active = sandbox = true;
    state = ROUND;
    timer = 1e9f;
    monster = 0;
    apes.resize(kSeats);
    for (int i = 1; i < kSeats; ++i) standUp(i, m, r);
    apes[0].monster = true;
    apes[0].eye = m.marker("spawn")->pos + vec3(0, 0.95f, 0);
    target_ = victim_ = -1;
    holding = false;
    black = red = 0;
    wear(pick, gore);
}
void Match::dummies(float dt, const Map& m, Gore& gore, Rng& r, std::vector<GameEvent>& ev) {
    timer = 1e9f;
    for (int i = 1; i < kSeats; ++i) {
        Ape& a = apes[i];
        if (!a.alive || (a.parts != PART_ALL && a.holder < 0 && a.bleedT > 8)) {   // a fresh one takes its place
            a.down += dt;
            if (!a.alive && a.down < 3.5f) continue;
            standUp(i, m, r);
            sfx(ev, SND_CONFIRM, a.eye, 0.5f, 0.7f);
        }
        if (apes[i].holder >= 0) continue;
        a.stun = std::max(0.0f, a.stun - dt);
        a.fleeing = false;
        if (!dummiesWalk) { a.walk.path.clear(); a.walk.wp = 0; }
        else if ((a.think -= dt) < 0) { a.walk.route(m, m.nav.random(r)); a.think = r.range(3, 7); }
        moveBot(i, dt, m, r, ev);
        wounded(i, dt, gore, r);
    }
}

void Match::setMonster(int seat) { monster = seat; for (int i = 0; i < (int)apes.size(); ++i) apes[i].monster = i == seat; }

bool Match::sees(const Map& m, int a, int b) const {
    const vec3 p = headOf(a), q = headOf(b);
    const float d = glm::length(q - p);
    if (d > 18) return false;
    if (d > 3.5f && a != 0 && glm::dot(flatDir(p, q), apes[a].walk.look) < 0.1f) return false;
    return !m.bakeWorld.blocked(p, q);
}
void Match::noise(const vec3& p, float loud) {
    if (state != ROUND || monster <= 0 || target_ >= 0 || victim_ >= 0) return;
    if (glm::length(p - headOf(monster)) < loud) { lastSeen_ = flat(p); lost_ = 5; hint_ = 4; }
}

// ---------------------------------------------------------------------------------------------- the round
bool Match::update(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, Save& save, std::vector<GameEvent>& ev) {
    if (!active) return false;
    timer -= dt;
    Ape& me = apes[0];
    me.eye = p.head;
    me.walk.pos = {p.head.x, 0, p.head.z};
    me.walk.look = flatDir(vec3(0), p.look * vec3(0, 0, 1));
    if (p.body) me.pose = *p.body;
    if (p.limbs) me.in = *p.limbs;
    if (state == ROUND && me.alive && !me.monster) wounded(0, dt, gore, r);
    if (sandbox) {
        playerHands(dt, m, gore, r, p, ev);
        dummies(dt, m, gore, r, ev);
        red = std::max(0.0f, red - dt * 0.7f);
        return false;
    }
    bool move = false;
    const int sec = (int)std::ceil(timer);
    if (sec != lastSec_) { lastSec_ = sec; if (sec > 0 && ((state == LOBBY && sec <= 5) || (state == HIDE && sec <= 5) || (state == ROUND && sec <= 10))) ev.push_back({GameEvent::Sfx, SND_BEEP, {}, sec == 1 ? 1.5f : 1.0f, 0.5f}); }
    switch (state) {
    case LOBBY: {
        me.vote = -1;
        for (int k = 0; k < btm::kMaps; ++k) if (xzDist(m.marker("vote", k)->pos, p.head) < 1.3f) me.vote = k;
        for (int i = 1; i < kSeats; ++i) {
            Ape& a = apes[i];
            if ((a.think -= dt) < 0) {   // drift about, then make up its mind
                if (timer < 17 && a.vote < 0) { a.vote = r.i(btm::kMaps); const vec3 q = m.marker("vote", a.vote)->pos; a.walk.route(m, q + vec3(r.range(-0.9f, 0.9f), 0, r.range(-0.7f, 0.9f))); }
                else if (a.vote < 0) a.walk.route(m, m.nav.random(r));
                a.think = r.range(2.5f, 7);
            }
            moveBot(i, dt, m, r, ev);
        }
        if (timer <= 0) {
            int best = -1;
            std::vector<int> top;
            for (int k = 0; k < btm::kMaps; ++k) { const int v = votes(k); if (v > best) { best = v; top = {k}; } else if (v == best) top.push_back(k); }
            map = top[r.i((int)top.size())];
            // the player is picked often enough to be worth waiting for
            monster = r.chance(chance()) ? 0 : 1 + r.i(kSeats - 1);
            sinceMonster_ = monster == 0 ? 0 : sinceMonster_ + 1;
            state = PICK;
            timer = kPickTime;
            step_ = 0;
            spin = r.i(kSeats);
            ev.push_back({GameEvent::Sfx, SND_GO});
        }
        break;
    }
    case PICK:
        for (int i = 1; i < kSeats; ++i) moveBot(i, dt, m, r, ev);
        if (timer > 1.6f) { if ((step_ -= dt) <= 0) { step_ = 0.05f + 0.35f * std::pow(1 - (timer - 1.6f) / (kPickTime - 1.6f), 2.0f); spin = (spin + 1) % kSeats; ev.push_back({GameEvent::Sfx, SND_CLICK, {}, 1.2f, 0.5f}); } }
        else if (spin != monster || step_ < 5) { spin = monster; step_ = 9; ev.push_back({GameEvent::Sfx, monster == 0 ? SND_ROAR : SND_ALARM, {}, 1, 0.7f}); }
        if (timer <= 0) {   // and which monster they will be: yours is the one you chose, a bot's is luck
            static const int kinds[3] = {MODEL_PLUSH, MODEL_HUSK, MODEL_NEEDLE};
            beast = monster == 0 ? monsterModel(save.monster) : kinds[r.i(3)];
            beastSkin = monster == 0 ? monsterSkin(save.monster) : r.i(3);
        }
        if (timer <= 0) { state = HIDE; timer = kHideTime; ++round; ++save.rounds; earned = 0; ev.push_back({GameEvent::Music, MUS_BASE}); move = true; }
        break;
    case HIDE:
        for (int i = 1; i < kSeats; ++i) if (i != monster) {
            Ape& a = apes[i];
            if ((a.think -= dt) < 0) { a.walk.route(m, m.nav.random(r)); a.think = r.range(6, 12); }
            moveBot(i, dt, m, r, ev);
        }
        if (monster == 0) { holding = true; hold = me.walk.pos + vec3(0, 0.95f, 0); black = 0.96f; }
        else moveMonster(0, m, gore, r, p, ev);
        if (timer <= 0) {
            state = ROUND;
            timer = kRoundTime;
            holding = false;
            black = 0;
            lost_ = 0;
            hint_ = 0;
            ev.push_back({GameEvent::Music, MUS_MONSTER});
            sfx(ev, SND_ROAR, headOf(monster), 1);
        }
        break;
    case ROUND: {
        if (monster == 0) playerHands(dt, m, gore, r, p, ev);
        else moveMonster(dt, m, gore, r, p, ev);
        for (int i = 1; i < kSeats; ++i) {
            Ape& a = apes[i];
            if (a.monster || !a.alive || a.holder >= 0) continue;
            a.stun = std::max(0.0f, a.stun - dt);
            const bool seen = sees(m, i, monster) || glm::length(headOf(i) - headOf(monster)) < 3.0f;
            a.stamina = std::clamp(a.stamina + dt * (a.fleeing ? -0.16f : 0.09f), 0.0f, 1.0f);
            a.think -= dt;
            if (seen && (!a.fleeing || a.think < 0)) {   // run: the farthest of a few spots, not past the monster
                float best = -1e9f;
                vec3 to = a.walk.pos;
                const vec3 mp = headOf(monster);
                for (int k = 0; k < 9; ++k) { const vec3 q = m.nav.random(r); const float s = std::min(xzDist(q, mp), 30.0f) - 0.35f * xzDist(q, a.walk.pos) - 9 * std::max(0.0f, glm::dot(flatDir(a.walk.pos, q), flatDir(a.walk.pos, mp))); if (s > best) { best = s; to = q; } }
                a.walk.route(m, to);
                if (!a.fleeing) sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, headOf(i), 0.7f, r.range(1.0f, 1.3f));
                a.fleeing = true;
                a.think = r.range(1.6f, 3.0f);
            } else if (!seen && a.think < -2.5f) {
                a.fleeing = false;
                if (r.chance(0.55f)) a.walk.route(m, m.nav.random(r));
                a.think = r.range(5, 12);
            }
            moveBot(i, dt, m, r, ev);
            wounded(i, dt, gore, r);
            if (monster == 0 && a.stun <= 0) for (Piece& q : gore.pieces) if (q.heldBy < 0 && !q.rest && q.age > 0.1f && glm::length(q.vel) > 4 && glm::length(q.pos - a.eye + vec3(0, 0.25f, 0)) < 0.5f) {   // hit by a piece of a friend
                a.stun = 1.6f;
                gore.burst(q.pos, q.vel * 0.1f + Y * 0.3f, 26, 2, r);
                q.vel *= -0.2f;
                sfx(ev, SND_SQUELCH, q.pos, 1, 0.9f);
                sfx(ev, SND_THUD, q.pos, 0.8f, 1.4f);
                sfx(ev, SND_SCREAM_B, a.eye, 0.8f, 1.2f);
                break;
            }
        }
        if (monster == 0) { if (alive() == 0) finish("YOU KILLED THEM ALL", true, save, ev); else if (timer <= 0) finish("THEY SURVIVED", false, save, ev); }
        else if (victim_ < 0) { if (alive() == 0) finish(apes[monster].name + " KILLED EVERYBODY", true, save, ev); else if (timer <= 0) finish(me.alive ? "YOU SURVIVED" : "THE SURVIVORS MADE IT", false, save, ev); }
        break;
    }
    case RESULT:
        for (int i = 1; i < kSeats; ++i) if (apes[i].alive && !apes[i].monster) moveBot(i, dt, m, r, ev);
        if (monster > 0) moveMonster(0, m, gore, r, p, ev);
        if (timer <= 0) { state = LOBBY; timer = kVoteTime; monster = -1; for (Ape& a : apes) a.monster = false; ev.push_back({GameEvent::Music, MUS_GAMES}); move = true; }
        break;
    }
    if (state != ROUND && state != HIDE) { black = 0; holding = false; }
    red = std::max(0.0f, red - dt * 0.7f);
    return move;
}
void Match::finish(const std::string& s, bool monsterWon, Save& save, std::vector<GameEvent>& ev) {
    result = s;
    state = RESULT;
    timer = kResultTime;
    holding = false;
    for (Grab& g : grabs) g = Grab();
    victim_ = -1;
    spike_ = 0;
    for (Ape& a : apes) if (a.holder >= 0) { a.holder = -1; a.walk.pos.y = 0; }
    earned = 10;
    if (monster == 0) { earned += apes[0].kills * 20 + (monsterWon ? 60 : 0); save.kills += apes[0].kills; }
    else if (apes[0].alive) earned += 90;
    if ((monster == 0) == monsterWon && (monster == 0 || apes[0].alive)) ++save.wins;
    save.coins += earned;
    ev.push_back({GameEvent::Music, MUS_NONE});
    ev.push_back({GameEvent::Sfx, SND_LEVELUP});
}

void Match::moveBot(int i, float dt, const Map& m, Rng& r, std::vector<GameEvent>& ev) {
    Ape& a = apes[i];
    float sp = state == LOBBY || state == PICK ? 1.7f : a.fleeing ? (a.stamina > 0.25f ? 4.3f : 3.1f) : 2.0f;
    if (!(a.parts & PART_ARM_L) || !(a.parts & PART_ARM_R)) sp *= 0.62f;
    if (a.stun > 0) sp = 0;
    a.walk.step(dt, sp, 7);
    vec3 look = a.walk.look;
    if (a.walk.done()) { const float w = a.walk.yaw + 0.7f * std::sin(a.gait.t * 0.6f + i * 2); look = {std::sin(w), 0.05f * std::sin(a.gait.t + i), std::cos(w)}; }
    a.gait.update(dt, a.walk.pos, a.walk.yaw, 1, [](const vec3&) { return 0.0f; });
    if (a.gait.stepped && r.chance(0.5f)) sfx(ev, SND_SLAP, a.gait.stepPos, 0.18f, r.range(0.9f, 1.3f));
    a.in = RigInput();
    a.gait.apply(a.in, a.walk.pos, a.walk.yaw, look, Rig::get(MODEL_PLAYER).eyeHeight(), 1);
    a.eye = a.in.eye;
    Rig::get(MODEL_PLAYER).pose(a.in, a.pose);
    if (a.blood > 0) a.blood -= dt;
}
void Match::wounded(int i, float dt, Gore& gore, Rng& r) {
    Ape& a = apes[i];
    const Rig& rig = Rig::get(MODEL_PLAYER);
    if (a.gait.stepped && i) {   // palms that went through blood leave prints
        a.wet = std::max(a.wet, gore.wetAt(a.gait.stepPos));
        if (a.wet > 0.15f) { gore.mark(vec3(a.gait.stepPos.x, 0, a.gait.stepPos.z), Y, dirOf(a.walk.yaw), 0.19f, 0.21f, D_HAND, std::min(0.9f, a.wet)); a.wet -= 0.16f; }
    }
    if (a.parts == PART_ALL) return;
    a.bleedT += dt;
    const bool left = !(a.parts & PART_ARM_L);
    const vec3 w = rig.wound(a.pose, left ? PART_ARM_L : PART_ARM_R), d = w - rig.point(a.pose, rig.chest());
    gore.bleed(w, d + vec3(0, 0.05f, 0), a.bleedT * 0.6f, 0.55f, dt, r);
    if (xzDist(w, a.trail) > 0.42f) {
        if (xzDist(w, a.trail) < 1.5f) gore.mark(vec3(w.x, 0, w.z), Y, w - a.trail, 0.32f * r.range(0.7f, 1.2f), 0.62f, r.chance(0.6f) ? D_SMEAR : D_BLOOD, std::max(0.35f, 0.95f - a.bleedT * 0.03f));
        a.trail = w;
        if (left) a.wet = 1;
    }
}
void Match::poseHeld(int i, float dt, const vec3& eye, float yaw) {
    Ape& a = apes[i];
    a.heldT += dt;
    a.eye = eye;
    a.walk.pos = {eye.x, 0, eye.z};
    a.walk.yaw = yaw;
    const vec3 f = dirOf(yaw), l(std::cos(yaw), 0, -std::sin(yaw));
    a.in = RigInput();
    a.in.eye = eye;
    a.in.yaw = yaw;
    a.in.lean = -0.05f + 0.1f * std::sin(a.heldT * 13);
    a.in.headRot = lookRot(f + l * (0.35f * std::sin(a.heldT * 9)) + vec3(0, 0.2f * std::sin(a.heldT * 11), 0));
    for (int h = 0; h < 2; ++h) {   // it struggles
        const float s = h ? -1.0f : 1.0f, w = a.heldT * 14 + h * 2;
        a.in.hand[h] = eye + l * (s * (0.42f + 0.1f * std::sin(w))) + f * (0.25f + 0.15f * std::sin(w * 0.8f)) + vec3(0, -0.40f + 0.22f * std::cos(w), 0);
        a.in.handBasis[h] = basisFT(f + vec3(0, 0.3f * std::sin(w), 0), h ? l : -l, h);
        a.in.curl[h] = 0.2f + 0.2f * std::sin(w);
    }
    Rig::get(MODEL_PLAYER).pose(a.in, a.pose);
}

// ---------------------------------------------------------------------------------------------- tearing apart
static Piece torn(const Ape& a, int keep, const vec3& wound, Rng& r) {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    Piece p;
    p.model = MODEL_PLAYER;
    p.skin = a.fur;
    p.keep = keep;
    p.pose = a.pose;
    p.limbs = a.in;
    p.wound = wound;
    p.origin = keep & PART_UPPER ? rig.point(a.pose, rig.chest()) : keep == PART_LOWER ? glm::mix(wound, rig.point(a.pose, rig.hips()), 0.8f) : keep == PART_HEAD ? rig.point(a.pose, rig.head()) + vec3(0, 0.08f, 0) : glm::mix(wound, rig.point(a.pose, rig.hand(keep == PART_ARM_L ? 0 : 1)), 0.55f);
    p.pos = p.origin;
    p.limp = keep & PART_UPPER;
    p.hat = keep & PART_HEAD ? a.hat : 0;
    p.radius = keep & PART_UPPER ? 0.17f : keep == PART_HEAD ? 0.13f : keep == PART_LOWER ? 0.12f : 0.055f;
    p.spin = r.unit() * (keep & PART_UPPER ? r.range(0.5f, 2.0f) : r.range(3, 9));
    p.bleed = keep & PART_UPPER ? 7.0f : 3.5f;
    return p;
}
void Match::rip(int v, RipKind k, const vec3& pull, Gore& gore, Rng& r, std::vector<GameEvent>& ev, int by, int hand, bool eaten) {
    Ape& a = apes[v];
    if (!a.alive) return;
    const Rig& rig = Rig::get(MODEL_PLAYER);
    const int part = k == RIP_ARM_L ? PART_ARM_L : k == RIP_ARM_R ? PART_ARM_R : k == RIP_HEAD ? PART_HEAD : PART_LOWER;
    if (!(a.parts & part)) return;
    if (a.pullPart) { rig.pose(a.in, a.pose); a.pullPart = 0; }
    const vec3 w = rig.wound(a.pose, part);
    const vec3 dir = glm::length(pull) > 0.01f ? glm::normalize(pull) : Y;
    uint32_t off = 0;
    if (!eaten) {
        Piece p = torn(a, part, w, r);
        p.vel = dir * 3.0f + vec3(0, 1.5f, 0);
        p.heldBy = hand;
        off = gore.add(p);
    }
    const vec3 body = k == RIP_HALF ? rig.point(a.pose, rig.chest()) - vec3(0, 0.1f, 0) : w;
    a.parts &= ~part;
    a.blood = 6;
    a.bleedT = 0;
    a.trail = w;
    gore.burst(w, dir, k == RIP_HALF ? 95 : 65, 3.2f, r);
    gore.burst(w, Y, k == RIP_HEAD ? 70 : 35, k == RIP_HEAD ? 3.4f : 2.4f, r);
    gore.chunks(w, dir * 0.6f + Y * 0.4f, k == RIP_HALF ? 22 : eaten ? 16 : 9, 2.6f, r);
    for (int i = 0; i < 3; ++i) gore.stain(vec3(w.x + r.range(-0.7f, 0.7f), 0, w.z + r.range(-0.7f, 0.7f)), Y, r.range(0.5f, 1.1f), i == 2 ? D_SPECK : D_BLOOD, r);
    sfx(ev, SND_RIP, w, 1);
    sfx(ev, SND_TEAR, w, 0.9f, 0.9f);
    sfx(ev, eaten ? SND_CRUNCH : SND_BONE, w, 0.9f, 0.85f);
    sfx(ev, SND_SQUELCH, w, 1, 0.8f);
    const bool dead = k == RIP_HEAD || k == RIP_HALF || !(a.parts & (PART_ARM_L | PART_ARM_R));
    if (v == 0) red = 1;
    if (v == 0 && dead) timer = std::min(timer, 45.0f);   // nobody wants to watch for three minutes
    if (!dead) {
        if (off) gore.sinew(w, w, off, w, r);
        sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, w, 1, r.range(0.9f, 1.15f));
        return;
    }
    sfx(ev, SND_GURGLE, w, 1);
    a.alive = false;
    a.holder = -1;
    if (by >= 0) ++apes[by].kills;
    Piece rest = torn(a, a.parts, w, r);
    rest.vel = -dir * 1.2f;
    const uint32_t trunk = gore.add(rest);
    if (off && k == RIP_HALF) for (int i = 0; i < 4; ++i) gore.gut(trunk, body + r.unit() * 0.05f, off, w - vec3(0, 0.03f, 0) + r.unit() * 0.05f, r.range(0.7f, 1.5f), r);
    else if (off) gore.gut(trunk, w, off, w, 0.22f, r);
}
void Match::smash(int v, const vec3& p, const vec3& n, Gore& gore, const CollisionWorld& w, Rng& r, std::vector<GameEvent>& ev, int by) {
    Ape& a = apes[v];
    if (!a.alive) return;
    const Rig& rig = Rig::get(MODEL_PLAYER);
    gore.splash(p, n, 1.7f, w, r);
    gore.burst(p + n * 0.15f, n, 150, 4.2f, r);
    gore.chunks(p + n * 0.15f, n, 34, 3.6f, r);
    uint32_t id[2] = {0, 0};
    for (int part : {PART_UPPER, PART_LOWER, PART_HEAD, PART_ARM_L, PART_ARM_R}) {
        if (!(a.parts & part)) continue;
        Piece q = torn(a, part, part == PART_UPPER ? rig.wound(a.pose, PART_LOWER) : rig.wound(a.pose, part), r);
        q.pos += n * 0.12f;
        q.vel = n * r.range(1.0f, 3.5f) + r.unit() * 2.2f + Y * r.range(0.5f, 2.5f);
        const uint32_t i = gore.add(q);
        if (part & (PART_UPPER | PART_LOWER)) id[part == PART_LOWER] = i;
    }
    const vec3 c = rig.point(a.pose, rig.chest()) - vec3(0, 0.1f, 0), l = rig.wound(a.pose, PART_LOWER);
    if (id[0]) for (int i = 0; i < 3; ++i) gore.gut(id[0], c, id[1], l, r.range(0.6f, 1.2f), r);
    a.parts = 0;
    a.alive = false;
    a.holder = -1;
    a.pullPart = 0;
    if (by >= 0) ++apes[by].kills;
    if (v == 0) { red = 1; timer = std::min(timer, 45.0f); }
    sfx(ev, SND_THUD, p, 1, 0.8f);
    sfx(ev, SND_CRUNCH, p, 1, 0.8f);
    sfx(ev, SND_SPLAT, p, 1, 0.7f);
    sfx(ev, SND_BONE, p, 1, 0.8f);
    sfx(ev, SND_SQUELCH, p, 1, 0.7f);
}

void Match::impale(int v, const vec3& dir, Gore& gore, Rng& r, std::vector<GameEvent>& ev, int by, int holder) {
    Ape& a = apes[v];
    if (!a.alive) return;
    const Rig& rig = Rig::get(MODEL_PLAYER);
    const vec3 d = glm::length(dir) > 0.01f ? glm::normalize(dir) : Y, c = rig.point(a.pose, rig.chest());
    Piece p = torn(a, a.parts, c + d * 0.13f, r);   // the hole is where the point came out
    p.heldBy = holder;
    p.spin *= 0.2f;
    const uint32_t id = gore.add(p);
    if (holder == 20) { spike_ = id; spikeT_ = 0; }
    gore.burst(c + d * 0.15f, d, 110, 3.6f, r);
    gore.burst(c - d * 0.12f, -d + Y * 0.4f, 45, 2.0f, r);
    gore.chunks(c + d * 0.15f, d + Y * 0.3f, 14, 2.8f, r);
    for (int i = 0; i < 3; ++i) gore.stain(vec3(c.x + r.range(-0.7f, 0.7f), 0, c.z + r.range(-0.7f, 0.7f)), Y, r.range(0.5f, 1.1f), i == 2 ? D_SPECK : D_BLOOD, r);
    sfx(ev, SND_RIP, c, 1, 1.15f);
    sfx(ev, SND_SQUELCH, c, 1, 0.7f);
    sfx(ev, SND_BONE, c, 1, 1.1f);
    sfx(ev, SND_GURGLE, c, 1);
    a.alive = false;
    a.holder = -1;
    a.pullPart = 0;
    if (by >= 0) ++apes[by].kills;
    if (v == 0) { red = 1; timer = std::min(timer, 45.0f); }
}
void Match::release(Gore& gore, const vec3& vel) {
    for (Piece& q : gore.pieces) if (q.heldBy >= 20) { q.heldBy = -1; q.vel = vel; }
    spike_ = 0;
}

// The player is the monster: grip takes hold of a body part, pulling tears it.
void Match::playerHands(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, std::vector<GameEvent>& ev) {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    auto point = [&](const Ape& a, int part) {
        switch (part) {
        case PART_HEAD: return rig.point(a.pose, rig.head()) + vec3(0, 0.12f, 0);
        case PART_ARM_L: return glm::mix(rig.point(a.pose, rig.hand(0)), rig.wound(a.pose, PART_ARM_L), 0.35f);
        case PART_ARM_R: return glm::mix(rig.point(a.pose, rig.hand(1)), rig.wound(a.pose, PART_ARM_R), 0.35f);
        case PART_LOWER: return rig.point(a.pose, rig.hips());
        default: return rig.point(a.pose, rig.chest()) + vec3(0, 0.05f, 0);
        }
    };
    for (Ape& a : apes) if (a.holder >= 0) a.holder = -1;
    for (int h = 0; h < 2; ++h) {
        const HandIn& in = p.hands[h];
        Grab& g = grabs[h];
        if (beast == MODEL_NEEDLE && h == 1) continue;   // that arm is a needle: it holds nothing
        if (!in.gripping() || (g.seat >= 0 && (!apes[g.seat].alive || !(apes[g.seat].parts & g.part)))) {
            const bool drop = !in.gripping();
            g = Grab();
            if (drop) { for (Piece& q : gore.pieces) if (q.heldBy == h) { q.heldBy = -1; q.vel = in.vel; } continue; }
        }
        if (g.seat < 0) {
            bool full = false;
            for (const Piece& q : gore.pieces) full |= q.heldBy == h;
            float best = 0.42f;
            if (!full) for (int i = 1; i < kSeats; ++i) if (apes[i].alive) for (int part : {PART_HEAD, PART_ARM_L, PART_ARM_R, PART_UPPER, PART_LOWER}) {
                if (!(apes[i].parts & part)) continue;
                const float d = glm::length(point(apes[i], part) - in.pos);
                if (d < best) { best = d; g.seat = i; g.part = part; }
            }
            if (g.seat >= 0) {
                g.t = 0;
                sfx(ev, SND_BITE, in.pos, 0.7f, 0.8f);
                sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, in.pos, 1, r.range(1.0f, 1.25f));
                ev.push_back({GameEvent::Haptic, h, {}, 0.9f});
                const Grab& o = grabs[1 - h];
                const float d = glm::length(p.hands[0].pos - p.hands[1].pos);
                if (o.seat == g.seat) { g.start = d; grabs[1 - h].start = d; }
            }
        } else g.t += dt;
    }
    if (beast == MODEL_NEEDLE) {   // stab: the point of the needle is where the right hand is
        const HandIn& in = p.hands[1];
        const vec3 tip = in.pos, along = in.rot * glm::normalize(vec3(0, -0.25f, -1));
        if (!spike_) {
            if (glm::length(in.vel) > 1.4f) for (int i = 1; i < kSeats; ++i) {
                if (!apes[i].alive) continue;
                if (glm::length(point(apes[i], PART_UPPER) - tip) > 0.3f && glm::length(point(apes[i], PART_HEAD) - tip) > 0.22f && glm::length(point(apes[i], PART_LOWER) - tip) > 0.25f) continue;
                for (Grab& g : grabs) if (g.seat == i) g = Grab();
                impale(i, in.vel, gore, r, ev, 0, 20);
                sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, tip, 1, r.range(1.0f, 1.25f));
                ev.push_back({GameEvent::Haptic, 1, {}, 1.0f});
                break;
            }
        } else {
            spikeT_ += dt;
            for (Piece& q : gore.pieces) if (q.id == spike_) { q.pos = glm::mix(q.pos, tip - along * 0.22f, std::min(1.0f, dt * 30)); q.rest = false; q.vel = in.vel; }
            if ((spikeT_ > 0.4f && glm::length(in.vel) > 3.2f) || spikeT_ > 4) release(gore, in.vel);   // flick it off
        }
    }
    // carry whoever is held
    for (int h = 0; h < 2; ++h) {
        const Grab g = grabs[h];
        if (g.seat < 0 || apes[g.seat].holder >= 0) continue;
        Ape& a = apes[g.seat];
        a.holder = 0;
        if (a.pullPart) { rig.pose(a.in, a.pose); a.pullPart = 0; }   // the grip is measured on the body as it was
        const vec3 off = p.hands[h].pos - point(a, g.part);
        vec3 eye = a.eye + off;
        // swung against a wall or the floor
        if (g.t > 0.35f && (g.part & (PART_UPPER | PART_LOWER)) && glm::length(p.hands[h].vel) > 5.0f) {
            const vec3 mv = p.hands[h].vel * std::max(dt, 0.011f), from = a.eye - vec3(0, 0.2f, 0), dirv = glm::normalize(mv);
            CastHit c;
            if (m.bakeWorld.raycast(from, dirv, glm::length(mv) + 0.28f, c) && glm::dot(dirv, c.normal) < -0.35f) {
                smash(g.seat, c.point, c.normal, gore, m.bakeWorld, r, ev, 0);
                for (int q = 0; q < 2; ++q) { ev.push_back({GameEvent::Haptic, q, {}, 1.0f}); if (grabs[q].seat == g.seat) grabs[q] = Grab(); }
                continue;
            }
        }
        eye.y = std::max(eye.y, 0.35f);
        poseHeld(g.seat, dt, eye, yawOf(flatDir(eye, p.head)));
        // bitten: the head is at the monster's mouth and the jaw (trigger) shuts
        const vec3 mouth = p.head + p.look * vec3(0, -0.14f, 0.18f), skull = rig.point(a.pose, rig.head()) + vec3(0, 0.08f, 0);
        if (g.t > 0.3f && (a.parts & PART_HEAD) && glm::length(skull - mouth) < 0.34f && (p.hands[0].shooting() || p.hands[1].shooting())) {
            rip(g.seat, RIP_HEAD, vec3(0, 1, 0) - p.look * vec3(0, 0, 0.6f), gore, r, ev, 0, -1, true);
            sfx(ev, SND_BITE, mouth, 1, 0.8f);
            for (int q = 0; q < 2; ++q) { ev.push_back({GameEvent::Haptic, q, {}, 1.0f}); if (grabs[q].seat == g.seat) grabs[q] = Grab(); }
            red = std::max(red, 0.6f);
            continue;
        }
        if (r.chance(dt * 0.8f)) sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, a.eye, 0.8f, r.range(1.0f, 1.3f));
    }
    // and pull
    const Grab a = grabs[0], b = grabs[1];
    if (a.seat >= 0 && a.seat == b.seat) {
        const vec3 d = p.hands[1].pos - p.hands[0].pos;
        const float stretch = glm::length(d) - std::max(a.start, 0.12f);
        if (stretch > 0.05f) for (int h = 0; h < 2; ++h) ev.push_back({GameEvent::Haptic, h, {}, std::min(1.0f, stretch * 2.5f)});
        int h = -1;
        RipKind k = RIP_HALF;
        {
            for (int q = 0; q < 2; ++q) if (grabs[q].part & (PART_ARM_L | PART_ARM_R)) { h = q; k = grabs[q].part == PART_ARM_L ? RIP_ARM_L : RIP_ARM_R; }
            for (int q = 0; q < 2; ++q) if (grabs[q].part == PART_HEAD) { h = q; k = RIP_HEAD; }
            if (h < 0) h = a.part == PART_LOWER ? 0 : 1;
        }
        const int part = k == RIP_ARM_L ? PART_ARM_L : k == RIP_ARM_R ? PART_ARM_R : k == RIP_HEAD ? PART_HEAD : PART_LOWER;
        if (stretch > 0.06f && stretch <= 0.32f && (apes[a.seat].parts & part)) {   // the wound opens before it gives
            Ape& v = apes[a.seat];
            const float t = (stretch - 0.06f) / 0.26f;
            const vec3 out = glm::normalize(d) * (h ? 1.0f : -1.0f), w = rig.wound(v.pose, part);
            v.pull = out * (0.13f * t);
            v.pullPart = part;
            rig.pull(v.pose, part, v.pull);
            gore.strain(w + v.pull * 0.5f, out, t);
            if (r.chance(dt * 26 * t)) gore.burst(w, out * 0.4f + vec3(0, 0.3f, 0), 3, 1.5f, r);
            if (r.chance(dt * (1 + 4 * t))) sfx(ev, r.chance(0.6f) ? SND_TEAR : SND_BONE, w, 0.35f + 0.4f * t, r.range(0.8f, 1.2f));
        }
        if (stretch > 0.32f) {
            rip(a.seat, k, d * (h ? 1.0f : -1.0f), gore, r, ev, 0, h);
            for (int q = 0; q < 2; ++q) ev.push_back({GameEvent::Haptic, q, {}, 1.0f});
            grabs[h] = Grab();
        }
    } else for (int h = 0; h < 2; ++h) {
        const Grab g = grabs[h];
        if (g.seat < 0 || g.t < 0.35f || !(g.part & (PART_HEAD | PART_ARM_L | PART_ARM_R)) || glm::length(p.hands[h].vel) < 4.2f) continue;
        rip(g.seat, g.part == PART_HEAD ? RIP_HEAD : g.part == PART_ARM_L ? RIP_ARM_L : RIP_ARM_R, p.hands[h].vel, gore, r, ev, 0, h);
        grabs[h] = Grab();
        ev.push_back({GameEvent::Haptic, h, {}, 1.0f});
    }
    for (int i = 1; i < kSeats; ++i) if (apes[i].alive && apes[i].holder < 0 && apes[i].heldT > 0) { apes[i].heldT = 0; apes[i].pullPart = 0; apes[i].fleeing = true; apes[i].stun = 0.4f; apes[i].think = 0; apes[i].gait = Gait(); apes[i].walk.path.clear(); apes[i].walk.wp = 0; apes[i].walk.pos.y = 0; }
}

// ---------------------------------------------------------------------------------------------- a bot as the monster
void Match::moveMonster(float dt, const Map& m, Gore& gore, Rng& r, const PlayerView& p, std::vector<GameEvent>& ev) {
    Ape& a = apes[monster];
    const Rig& rig = Rig::get(beast);
    const float S = kPlushScale;
    a.stun = std::max(0.0f, a.stun - dt);
    float jaw = 0.25f + 0.2f * std::sin(a.gait.t * 3);
    if (victim_ >= 0) {   // ------------------------------------------------ busy with somebody
        Ape& v = apes[victim_];
        killT_ += dt;
        const vec3 l = glm::cross(Y, killFace_);
        const vec3 face = killEye_ + killFace_ * (0.80f * S) + vec3(0, -0.02f, 0);
        const float up = smooth01(killT_ / 0.7f);
        const bool spear = plan_ == RIP_IMPALE;
        const float ripAt = spear ? 0.8f : 2.1f, end = plan_ == RIP_HEAD ? 3.5f : spear ? 2.8f : 3.0f;
        vec3 at = glm::mix(camFrom_, face, up);
        const float strain = killT_ > 1.4f && killT_ < ripAt ? (killT_ - 1.4f) / (ripAt - 1.4f) : 0;
        at += l * (0.02f * strain * std::sin(killT_ * 60));
        if (bite_) at = glm::mix(at, killEye_ + killFace_ * (0.36f * S) + vec3(0, -0.10f, 0), smooth01(strain * 1.05f));   // into the mouth
        jaw = killT_ < ripAt ? smooth01((killT_ - 0.5f) / 0.5f) : 0.6f;
        if (bite_) jaw = killT_ < ripAt - 0.06f ? std::max(jaw, 0.3f + 0.7f * smooth01(strain * 1.6f)) : 0.05f + 0.25f * std::fabs(std::sin((killT_ - ripAt) * 7)) * (killT_ < ripAt + 1.2f);
        vec3 h0 = at + l * 0.24f + vec3(0, -0.34f, 0), h1 = at - l * 0.24f + vec3(0, -0.34f, 0);
        const float apart = killT_ > ripAt ? smooth01((killT_ - ripAt) / 0.18f) : strain * 0.12f;
        const float lift = spear ? smooth01((killT_ - ripAt - 0.25f) / 0.7f) * 0.4f : 0;
        if (spear) {   // it draws the needle back, runs them through and holds them up on it
            const vec3 chest = at + vec3(0, -0.36f, 0);
            jaw = killT_ < ripAt ? smooth01(killT_ / 0.6f) : 0.55f + 0.2f * std::sin(killT_ * 9);
            h0 = at + l * 0.24f + vec3(0, -0.34f, 0);
            h1 = glm::mix(chest - killFace_ * 0.45f - l * 0.3f, chest + killFace_ * 0.3f, smooth01((killT_ - ripAt + 0.14f) / 0.14f)) + vec3(0, lift, 0);
            at.y += lift;
        } else if (bite_) { h0 = at + l * 0.2f + vec3(0, -0.36f, 0); h1 = at - l * 0.2f + vec3(0, -0.36f, 0); }
        else switch (plan_) {   // the monster faces the victim, so its left hand is on the victim's right
        case RIP_ARM_R: h0 = at + l * (0.45f + apart * 0.6f) + vec3(0, -0.35f - 0.2f * apart, 0); break;
        case RIP_ARM_L: h1 = at - l * (0.45f + apart * 0.6f) + vec3(0, -0.35f - 0.2f * apart, 0); break;
        case RIP_HEAD: h0 = at + l * 0.17f + vec3(0, 0.02f + apart * 0.55f, 0); h1 = at - l * 0.2f + vec3(0, -0.4f - apart * 0.2f, 0); break;
        default: h0 = at + l * 0.12f + vec3(0, -0.25f + apart * 0.35f, 0); h1 = at - l * 0.12f + vec3(0, -0.70f - apart * 0.45f, 0); break;
        }
        if (killT_ < ripAt) {
            if (victim_ == 0) { holding = true; hold = at; }
            else poseHeld(victim_, dt, at, yawOf(-killFace_));
            if (strain > 0 && !bite_ && !spear) {
                const int part = plan_ == RIP_ARM_L ? PART_ARM_L : plan_ == RIP_ARM_R ? PART_ARM_R : plan_ == RIP_HEAD ? PART_HEAD : PART_LOWER;
                const vec3 out = plan_ == RIP_HEAD ? Y : plan_ == RIP_ARM_L ? -l : plan_ == RIP_ARM_R ? l : -Y;
                if (v.parts & part) {
                    const Rig& pr = Rig::get(MODEL_PLAYER);
                    const vec3 w = pr.wound(v.pose, part);
                    if (victim_ != 0) { pr.pull(v.pose, part, out * (0.13f * strain)); v.pullPart = part; }
                    gore.strain(w + out * (0.065f * strain), out, strain);
                    if (r.chance(dt * 26 * strain)) gore.burst(w, out * 0.4f + vec3(0, 0.3f, 0), 3, 1.5f, r);
                    if (r.chance(dt * 4)) sfx(ev, SND_TEAR, w, 0.6f, r.range(0.8f, 1.2f));
                }
            }
        } else if (!ripped_) {
            ripped_ = true;
            if (spear) impale(victim_, killFace_, gore, r, ev, monster, 21);
            else rip(victim_, plan_, plan_ == RIP_HEAD ? Y : plan_ == RIP_ARM_L ? -l : plan_ == RIP_ARM_R ? l : -Y, gore, r, ev, monster, 10 + (plan_ == RIP_ARM_L || plan_ == RIP_HALF), bite_);
            if (victim_ == 0) ev.push_back({GameEvent::Haptic, -1, {}, 1.0f});
            sfx(ev, SND_ROAR, a.eye, 1, 1.1f);
            if (v.alive) { v.stun = 0.5f; v.holder = -1; v.fleeing = true; v.think = 0; if (victim_ != 0) { v.gait = Gait(); v.walk.path.clear(); v.walk.wp = 0; v.walk.pos.y = 0; v.heldT = 0; } else holding = false; }
        } else if (victim_ == 0 && !v.alive) {   // the last thing they see
            holding = true;
            hold = bite_ || spear ? at : plan_ == RIP_HEAD ? h0 : vec3(at.x, std::max(0.25f, at.y - 4.9f * (killT_ - ripAt) * (killT_ - ripAt)), at.z);
            black = smooth01((killT_ - ripAt - (bite_ ? 0.05f : 0.35f)) / (bite_ ? 0.15f : 0.8f));
        }
        a.in = RigInput();
        a.in.scale = S;
        a.in.yaw = yawOf(killFace_);
        a.in.lean = 0.15f;
        a.in.eye = killEye_ + killFace_ * (0.1f * up);
        a.in.headRot = lookRot(glm::normalize(at - a.in.eye)) * glm::angleAxis(0.25f * std::sin(killT_ * 2.2f), vec3(0, 0, 1));
        a.in.hand[0] = h0 - killFace_ * 0.12f;
        a.in.hand[1] = spear ? h1 : h1 - killFace_ * 0.12f;
        a.in.handBasis[0] = basisFT(killFace_, Y, 0);
        a.in.handBasis[1] = basisFT(killFace_, Y, 1);
        a.in.curl[0] = a.in.curl[1] = 0.7f;
        a.in.jaw = jaw;
        rig.pose(a.in, a.pose);
        if (bite_ && killT_ > ripAt && killT_ < ripAt + 1.2f && r.chance(dt * 12)) { gore.burst(a.in.eye + killFace_ * (0.3f * S) + vec3(0, -0.2f, 0), killFace_ * 0.3f - Y * 0.4f, 5, 1.4f, r); if (r.chance(0.35f)) { gore.chunks(a.in.eye + killFace_ * (0.3f * S) + vec3(0, -0.2f, 0), -Y, 1, 1, r); sfx(ev, SND_CRUNCH, a.in.eye, 0.6f, r.range(0.9f, 1.3f)); } }
        for (Piece& q : gore.pieces) if (q.heldBy == 21) { q.pos = glm::mix(q.pos, rig.tip(a.pose, 1) - killFace_ * 0.25f, std::min(1.0f, dt * 30)); q.rest = false; }
        if (spear && killT_ > end) release(gore, killFace_ * 2.5f + Y);
        for (Piece& q : gore.pieces) if (q.heldBy >= 10 && q.heldBy < 20) { const int h = q.heldBy - 10; q.pos = glm::mix(q.pos, rig.point(a.pose, rig.hand(h)) + killFace_ * 0.12f, std::min(1.0f, dt * 25)); if (killT_ > end) { q.heldBy = -1; q.vel = killFace_ * 1.2f + (h ? -l : l) * 1.5f; } }
        if (killT_ > end) {
            if (victim_ == 0 && !v.alive) { holding = false; black = 0; }
            victim_ = target_ = -1;
            a.stun = v.alive ? 2.2f : 0.8f;   // it admires what it tore off
            a.gait = Gait();
            a.fleeing = false;
        }
        return;
    }
    // ------------------------------------------------------------------ looking for somebody
    if (dt > 0 && a.stun <= 0) {
        int best = -1;
        float bd = 1e9f;
        for (int i = 0; i < kSeats; ++i) {
            if (i == monster || !apes[i].alive) continue;
            if (!sees(m, monster, i)) continue;
            const float d = glm::length(headOf(i) - a.eye) - (i == target_ ? 3.0f : 0.0f);
            if (d < bd) { bd = d; best = i; }
        }
        a.think -= dt;
        lost_ -= dt;
        hint_ -= dt;
        if (best >= 0) {
            if (target_ < 0) sfx(ev, SND_ROAR, a.eye, 0.9f, 1.15f);
            if (best == 0 && target_ != 0) ev.push_back({GameEvent::Music, MUS_CHASE});
            target_ = best;
            lastSeen_ = flat(headOf(best));
            lost_ = 4;
        } else if (target_ >= 0 && lost_ < 0) { if (target_ == 0) ev.push_back({GameEvent::Music, MUS_MONSTER}); target_ = -1; hint_ = r.range(3, 7); }
        if (target_ >= 0 && a.think < 0) { a.walk.route(m, lastSeen_); a.think = 0.3f; }
        if (target_ < 0 && (a.walk.done() || hint_ < 0)) {   // it has a feeling where they are
            std::vector<int> l;
            for (int i = 0; i < kSeats; ++i) if (i != monster && apes[i].alive) l.push_back(i);
            vec3 to = m.nav.random(r);
            if (lost_ > 0) to = lastSeen_;
            else if (!l.empty() && r.chance(0.7f)) to = m.nav.nearest(flat(headOf(l[r.i((int)l.size())])) + vec3(r.range(-6, 6), 0, r.range(-6, 6)));
            a.walk.route(m, to);
            hint_ = r.range(8, 13);
        }
        a.walk.step(dt, target_ >= 0 ? 4.55f : 2.7f, 8);
        if (r.chance(dt * 0.25f)) sfx(ev, SND_GROWL, a.eye, 0.9f, 1.1f);
        for (int i = 0; i < kSeats; ++i) {
            if (i == monster || !apes[i].alive || apes[i].stun > 0) continue;
            const vec3 d = headOf(i) - (a.walk.pos + vec3(0, 0.9f, 0));
            if (std::hypot(d.x, d.z) > 1.05f || std::fabs(d.y) > 1.3f || m.bakeWorld.blocked(a.eye, headOf(i))) continue;
            victim_ = i;
            killT_ = 0;
            ripped_ = false;
            apes[i].holder = monster;
            apes[i].heldT = 0;
            const bool two = (apes[i].parts & PART_ARM_L) && (apes[i].parts & PART_ARM_R);
            plan_ = two && r.chance(0.4f) ? (r.chance(0.5f) ? RIP_ARM_L : RIP_ARM_R) : r.chance(0.5f) ? RIP_HEAD : RIP_HALF;
            bite_ = plan_ == RIP_HEAD && r.chance(0.5f);
            if (beast == MODEL_NEEDLE) { plan_ = RIP_IMPALE; bite_ = false; }
            camFrom_ = headOf(i);
            vec3 f = flatDir(a.walk.pos, headOf(i));
            if (i == 0) {   // always in view: it steps in front of the player's eyes when there is room
                const vec3 lk = flatDir(vec3(0), p.look * vec3(0, 0, 1));
                CastHit h;
                if (!m.bakeWorld.raycast(p.head, lk, 1.5f, h)) { f = -lk; a.walk.pos = flat(p.head + lk * 1.1f); }
            }
            killFace_ = f;
            a.walk.yaw = yawOf(f);
            CastHit c;
            const float ceil = m.bakeWorld.raycast(a.walk.pos + vec3(0, 0.6f, 0), Y, 5, c) ? c.point.y : 5.0f;
            killEye_ = a.walk.pos + vec3(0, std::min(1.62f, ceil - 0.5f), 0);
            sfx(ev, SND_ROAR, a.eye, 1);
            sfx(ev, r.chance(0.5f) ? SND_SCREAM_A : SND_SCREAM_B, headOf(i), 1, 1.1f);
            if (i == 0) ev.push_back({GameEvent::Haptic, -1, {}, 1.0f});
            break;
        }
    }
    a.gait.update(std::max(dt, 1e-4f), a.walk.pos, a.walk.yaw, S, [](const vec3&) { return 0.0f; });
    if (a.gait.stepped) sfx(ev, SND_THUD, a.gait.stepPos, 0.45f, 1.1f);
    a.in = RigInput();
    a.gait.apply(a.in, a.walk.pos, a.walk.yaw, a.walk.look + vec3(0, -0.08f, 0), rig.eyeHeight(), S);
    a.in.jaw = target_ >= 0 ? 0.7f + 0.3f * std::sin(a.gait.t * 9) : jaw;
    if (beast == MODEL_NEEDLE) a.in.handBasis[1] = basisFT(dirOf(a.walk.yaw) - Y * 0.9f, Y, 1);   // it walks on the point
    a.eye = a.in.eye;
    rig.pose(a.in, a.pose);
}
