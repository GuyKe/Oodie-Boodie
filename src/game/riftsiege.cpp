// LAST STAND: the sky over the city has torn open. Robots with light in their palms hold the plaza, wave after wave gives up one of
// six star shards, and whoever carries all six only has to close both fists.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/rift.h"
#include "game/game.h"
#include "game/things.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kBlue(0.35f, 0.78f, 1.0f), kAmber(1.0f, 0.70f, 0.26f), kGreen(0.35f, 1.0f, 0.55f), kRed(1.0f, 0.28f, 0.20f), kVoid(0.75f, 0.28f, 1.0f);

namespace rift {
static const vec3 kPlaza(32, 0, 32);
static constexpr float kEdge = 23.5f;
static float sizeOf(int kind) { return kind == Siege::DRONE ? 0.34f : kind == Siege::HUNTER ? 0.48f : kind == Siege::BRUTE ? 0.95f : 1.35f; }

void Siege::dusty(Ctx& c, const vec3& p, int n, const vec3& col, float speed, float life) {
    for (int i = 0; i < n && dust.size() < 700; ++i) {
        Dust d;
        d.pos = p + c.rng->unit() * 0.2f;
        d.vel = c.rng->unit() * (speed * c.rng->range(0.3f, 1.0f)) + Y * (speed * 0.2f);
        d.col = glm::mix(col, vec3(1), c.rng->range(0, 0.4f));
        d.life = life * c.rng->range(0.5f, 1.0f);
        d.size = c.rng->range(0.03f, 0.10f);
        dust.push_back(d);
    }
}
void Siege::enter(Ctx& c, const Map& m) {
    *this = Siege();
    nameBots(bots, 5, *c.rng);
    for (int i = 0; i < (int)bots.size(); ++i) { bots[i].place(m.nav.nearest(m.marker("post", i)->pos), 6.2831853f * i / 6 + 0.3f); bots[i].wait = i * 0.4f; bots[i].speed = 2.7f; }
    c.banner("LAST STAND", "keep the beacon alight. take back the six shards.", 6, kVoid);
    c.sound(SND_SIREN, 0.7f, 0.7f);
}
void Siege::next(Ctx& c, State s) {
    state = s;
    stateT = 0;
    if (s == WAVE) {
        ++wave;
        spawned = 0;
        toSpawn = 7 + wave * 4;
        spawnT = 0.5f;
        c.save->bestWave = std::max(c.save->bestWave, wave);
        static const char* const subs[kWaves] = {"they come from the rift. trigger: shoot. grip: palm shield.", "hunters shoot back: catch it with your palm", "brutes go for the beacon", "do not stand still", "the last one before the tyrant"};
        c.banner("WAVE " + std::to_string(wave), subs[std::min(wave, kWaves) - 1], 4.5f, kVoid);
        c.sound(SND_ALARM, 0.6f, 0.8f);
        c.sound(SND_RUMBLE, 0.8f);
    } else if (s == BOSS) {
        c.save->bestWave = std::max(c.save->bestWave, kWaves + 1);
        c.banner("THE HOLLOW KING", "it wears the last shard", 5, kRed);
        c.sound(SND_BOOM, 1, 0.6f);
        c.sound(SND_ROAR, 0.7f, 0.6f);
        c.shake = 1;
        spawn(c, TYRANT);
        toSpawn = 0;
    } else if (s == FIST) {
        c.banner("ALL SIX SHARDS", "make a fist with both hands", 8, kAmber);
        c.sound(SND_LEVELUP, 1, 0.7f);
        for (int i = 0; i < 12; ++i) spawn(c, i % 4 ? DRONE : HUNTER);   // they feel it
    } else if (s == WON || s == LOST) {
        earned = s == WON ? 300 + kills : 20 * std::max(0, wave - 1) + kills;
        c.save->coins += earned;
        if (s == WON) ++c.save->lastStands;
        c.saveWanted = true;
        if (s == WON) c.banner("THE CITY STANDS", "+" + std::to_string(earned) + " spacecoins", 8, kGreen);
        else { c.banner("THE BEACON IS OUT", "wave " + std::to_string(std::max(1, wave)) + "  -  +" + std::to_string(earned) + " spacecoins", 8, kRed); c.sound(SND_BOOM, 1, 0.5f); c.shake = 1.5f; }
    }
}
void Siege::spawn(Ctx& c, int kind) {
    if (foes.size() > 30) return;
    Foe f;
    f.kind = kind;
    f.seed = c.rng->range(0, 100);
    const float a = c.rng->range(-1.1f, 1.1f), up = c.rng->range(14, 26);
    f.pos = kPlaza + vec3(std::sin(a) * 34, up, -std::cos(a) * 34);
    f.maxHp = f.hp = kind == DRONE ? 2.0f : kind == HUNTER ? 5.0f : kind == BRUTE ? 24.0f : 190.0f;
    f.fire = c.rng->range(1.5f, 4.0f);
    if (kind == TYRANT) f.pos = kPlaza + vec3(0, 24, -40);
    f.goal = f.pos;
    foes.push_back(f);
}
void Siege::hit(Ctx& c, Foe& f, float k, const vec3& at, int by) {
    if (f.dead) return;
    f.hp -= k;
    f.flash = 0.12f;
    dusty(c, at, 4, {0.7f, 0.85f, 1.0f}, 2.0f, 0.5f);
    if (by == 0) { c.sound(SND_HITMARK, 0.5f, f.kind == TYRANT ? 0.8f : 1.2f); }
    if (f.hp > 0) return;
    f.dead = true;
    ++kills;
    const float s = sizeOf(f.kind);
    dusty(c, f.pos, f.kind == DRONE ? 16 : f.kind == TYRANT ? 160 : 34, kVoid, 3 + s * 4);
    War::Fx e;
    e.pos = f.pos;
    e.size = s * 2.6f;
    e.life = 0.5f + s * 0.3f;
    e.col = kVoid;
    fx.push_back(e);
    c.soundAt(SND_BOOM, f.pos, 0.35f + 0.3f * s, f.kind == TYRANT ? 0.6f : 1.6f - 0.4f * s);
    if (f.kind == TYRANT) { drop = f.pos; dropFrom = f.pos.y; dropped = true; c.shake = 1.4f; flash = 0.8f; c.tell("It dropped the last shard. Take it!", 5); }
}
void Siege::updateFoes(Ctx& c, const Map& m) {
    const vec3 beacon = m.marker("beacon")->pos;
    for (Foe& f : foes) {
        if (f.dead) continue;
        f.flash = std::max(0.0f, f.flash - c.dt);
        f.think -= c.dt;
        f.fire -= c.dt;
        const bool boss = f.kind == TYRANT;
        // whom does it want?
        vec3 prey = downT > 0 ? beacon : c.head;
        float near = glm::length(prey - f.pos);
        for (const Bot& a : bots) if (a.down <= 0) { const float d = glm::length(a.eye - f.pos) + 3; if (d < near) { near = d; prey = a.eye; } }
        if (f.kind == BRUTE || (f.kind == DRONE && std::fmod(f.seed, 3.0f) < 1.0f)) prey = beacon;
        if (f.think < 0) {
            f.think = boss ? c.rng->range(2.0f, 3.5f) : c.rng->range(0.8f, 2.2f);
            const float a = c.rng->range(0, 6.28f), r = f.kind == BRUTE ? 3.6f : boss ? c.rng->range(9, 15) : c.rng->range(4, 10), y = f.kind == BRUTE ? 2.4f : boss ? c.rng->range(2.6f, 6.5f) : c.rng->range(1.8f, 6.0f);
            f.goal = (f.kind == BRUTE || boss ? kPlaza : flat(prey)) + vec3(std::sin(a) * r, y, std::cos(a) * r);
            f.goal.x = std::clamp(f.goal.x, 32 - kEdge, 32 + kEdge);
            f.goal.z = std::clamp(f.goal.z, 32 - kEdge, 32 + kEdge);
        }
        const float top = f.kind == DRONE ? 7.5f : f.kind == HUNTER ? 6.0f : boss ? 7.0f : 3.2f;
        const vec3 to = f.goal - f.pos;
        const float d = glm::length(to);
        f.vel += ((d > 0.2f ? to / d * std::min(top, d * 1.5f) : vec3(0)) - f.vel) * std::min(1.0f, c.dt * 2.2f);
        f.pos += f.vel * c.dt + Y * (0.3f * std::sin(c.time * 2.6f + f.seed) * c.dt);
        if (glm::length(flat(f.pos - kPlaza)) < kEdge + 3) f.pos.y = std::max(f.pos.y, sizeOf(f.kind) + 0.3f);
        const float range = glm::length(prey - f.pos);
        if (f.kind == DRONE) {   // it dives and stings
            if (range < 1.0f && f.fire < 0) {
                f.fire = 1.6f;
                f.vel = glm::normalize(f.pos - prey + Y) * 7.0f;
                c.soundAt(SND_ZAP, f.pos, 0.7f, 1.6f);
                if (prey == beacon) core -= 1.6f;
                else if (prey == c.head) { hp -= 12; hurtT = 1; c.buzz(-1, 0.8f); }
                else for (Bot& a : bots) if (a.eye == prey && c.rng->chance(0.25f)) { a.down = 5; a.speak("Shutting... down...", 3); }
            } else if (f.fire < 0 && range < 9) { f.goal = prey; f.think = 1.2f; }
        } else if (f.fire < (boss ? 0.7f : 0.45f) && f.windup <= 0 && range < 34) { f.windup = 1; c.soundAt(SND_SWELL, f.pos, 0.2f, 2.8f); }
        else if (f.windup > 0 && f.fire < 0) {
            f.windup = 0;
            const vec3 dir = glm::normalize(prey - f.pos);
            const int n = boss ? 7 : f.kind == BRUTE ? 1 : 2;
            for (int i = 0; i < n; ++i) {
                Bolt q;
                q.by = -1;
                q.pos = f.pos + dir * (sizeOf(f.kind) * 1.1f);
                const vec3 wob = c.rng->unit();
                q.vel = glm::normalize(dir + wob * (boss ? 0.17f : 0.035f)) * (f.kind == BRUTE ? 7.0f : boss ? 10.0f : 11.0f);
                q.life = 4.5f;
                q.size = f.kind == BRUTE ? 0.22f : boss ? 0.15f : 0.09f;
                q.hurt = f.kind == BRUTE ? 5.0f : boss ? 12.0f : 9.0f;
                q.col = boss ? kRed : kVoid;
                bolts.push_back(q);
            }
            f.fire = boss ? (f.hp < f.maxHp * 0.5f ? 1.5f : 2.3f) : c.rng->range(2.2f, 4.2f);
            c.soundAt(SND_LASER, f.pos, 0.6f, boss ? 0.55f : 1.3f);
            if (boss && f.hp < f.maxHp * 0.6f && (int)foes.size() < 9 && c.rng->chance(0.35f)) { spawn(c, DRONE); foes.back().pos = foes[0].pos; return; }   // the list may have moved
        }
    }
    foes.erase(std::remove_if(foes.begin(), foes.end(), [](const Foe& f) { return f.dead; }), foes.end());
}
void Siege::updateBolts(Ctx& c, const Map& m) {
    const vec3 beacon = m.marker("beacon")->pos;
    for (size_t i = 0; i < bolts.size();) {
        Bolt& q = bolts[i];
        const vec3 from = q.pos;
        const float l = glm::length(q.vel) * c.dt;
        const vec3 dir = glm::normalize(q.vel);
        q.pos += q.vel * c.dt;
        bool out = (q.life -= c.dt) <= 0;
        CastHit h;
        if (!out && glm::length(flat(q.pos - kPlaza)) < 40 && m.bakeWorld.raycast(from, dir, l, h)) {
            out = true;
            q.pos = from + dir * h.distance;
            dusty(c, q.pos, 5, q.col, 1.6f, 0.4f);
            if (q.by < 0 && xzDist(q.pos, beacon) < 2.1f && state != WON && state != SNAP) core -= q.hurt * 0.35f;
        }
        auto passes = [&](const vec3& p, float r) { const vec3 d = p - from; return glm::length(d - dir * std::clamp(glm::dot(d, dir), 0.0f, l)) < r; };
        if (!out && q.by >= 0) {
            for (Foe& f : foes) if (!f.dead && passes(f.pos, sizeOf(f.kind) * 1.15f + q.size + (q.by == 0 ? 0.12f : 0))) { hit(c, f, q.hurt, q.pos, q.by); out = true; break; }
        } else if (!out) {
            for (int k = 0; k < 2; ++k) if (c.hands[k].gripping() && passes(c.hands[k].pos, 0.42f)) {   // caught in the palm, and sent back
                q.by = 0;
                q.vel = c.gaze() * 24.0f;
                q.hurt = 2.5f;
                q.col = kBlue;
                q.life = 3;
                c.soundAt(SND_ZAP, c.hands[k].pos, 0.9f, 1.4f);
                c.buzz(k, 0.8f);
                break;
            }
            if (q.by < 0 && downT <= 0 && passes(c.head - Y * 0.15f, 0.26f)) { hp -= q.hurt; hurtT = 1; out = true; c.sound(SND_HIT, 0.8f); c.buzz(-1, 1); }
            for (Bot& a : bots) if (!out && q.by < 0 && a.down <= 0 && passes(a.eye - Y * 0.15f, 0.3f)) { out = true; dusty(c, a.eye, 6, kAmber, 2); if (c.rng->chance(0.18f)) { a.down = 5; a.speak("Tell my toaster...", 3); } }
        }
        if (out) { bolts[i] = bolts.back(); bolts.pop_back(); } else ++i;
    }
}
void Siege::updateBots(Ctx& c, const Map& m) {
    static const char* const lines[8] = {"On your left!", "I count... too many.", "Palms hot!", "For the city!", "That one was mine!", "Behind you!", "Keep the beacon lit!", "Beep beep, beasties."};
    for (size_t i = 0; i < bots.size(); ++i) {
        Bot& a = bots[i];
        a.down = std::max(0.0f, a.down - c.dt);
        const Foe* best = nullptr;
        float near = 26;
        for (const Foe& f : foes) { const float d = glm::length(f.pos - a.eye); if (!f.dead && d < near) { near = d; best = &f; } }
        const bool ready = a.down <= 0;
        if (ready && a.walk.done() && (a.purse -= c.dt) < 0) { a.purse = c.rng->range(3, 9); const int k = c.rng->i(6); a.walk.route(m, m.nav.nearest(m.marker("post", k)->pos + flat(c.rng->unit()) * 2.0f)); }
        if (ready && best && (a.wait -= c.dt) < 0) {
            a.wait = c.rng->range(0.8f, 1.6f);
            Bolt q;
            q.by = 1 + (int)i;
            const vec3 off = c.rng->unit() * (0.45f + near * 0.065f);
            const vec3 dir = glm::normalize(best->pos + best->vel * (near / 26) + off - (a.eye - Y * 0.1f));
            q.pos = a.eye - Y * 0.12f + dir * 0.55f;
            q.vel = dir * 26.0f;
            q.hurt = 0.7f;
            q.col = kAmber;
            bolts.push_back(q);
            c.soundAt(SND_ZAP, q.pos, 0.22f, 1.1f);
            if (c.rng->chance(0.05f) && a.sayT <= 0) a.speak(lines[c.rng->i(8)], 2.5f);
        }
        const vec3 look = state == FIST || state == SNAP || state == WON ? c.head : best ? best->pos : m.marker("rift")->pos;
        if (!ready) { a.walk.path.clear(); a.walk.wp = 0; }
        a.step(c, m, look);
    }
}
void Siege::update(Ctx& c, const Map& m) {
    t += c.dt;
    stateT += c.dt;
    flash = std::max(0.0f, flash - c.dt * 0.5f);
    hurtT = std::max(0.0f, hurtT - c.dt * 0.5f);
    for (size_t i = 0; i < fx.size();) { fx[i].t += c.dt; if (fx[i].t >= fx[i].life) { fx[i] = fx.back(); fx.pop_back(); } else ++i; }
    for (size_t i = 0; i < dust.size();) {
        Dust& d = dust[i];
        d.pos += d.vel * c.dt;
        d.vel *= 1 - 1.5f * c.dt;
        if (state == SNAP || state == WON) d.vel += vec3(0.8f, 1.2f, -0.6f) * c.dt;
        if ((d.life -= c.dt) <= 0) { d = dust.back(); dust.pop_back(); } else ++i;
    }
    if (stateT > 0.8f) {
        const Marker& k = *m.marker("leave");
        if (std::fabs(c.head.z - k.pos.z) < 0.34f && std::fabs(c.head.x - k.pos.x) < 1.3f && c.head.y < 3) { c.sound(SND_SPARKLE, 1, 1.1f); c.go = Z_NEXUS; return; }
    }
    // ---- you
    const bool alive = downT <= 0 && state != LOST;
    if (downT > 0 && (downT -= c.dt) <= 0) { hp = 100; c.back = m.marker("spawn")->pos; flash = 0.3f; c.sound(SND_LEVELUP, 0.6f, 1.3f); }
    if (alive && hp <= 0) { downT = 4; ++downs; core -= 6; c.banner("YOU ARE DOWN", "back in a moment", 3.5f, kRed); c.sound(SND_GLASS, 1, 0.6f); }
    if (alive && hurtT <= 0) hp = std::min(100.0f, hp + 6 * c.dt);
    for (int h = 0; h < 2; ++h) {
        charge[h] = std::max(0.0f, charge[h] - c.dt);
        if (!alive || c.uiBusy || !c.hands[h].shooting() || c.hands[h].gripping() || charge[h] > 0 || state == SNAP) continue;
        charge[h] = 0.24f;
        Bolt q;
        q.by = 0;
        vec3 dir = c.aim(h);
        const vec3 from = c.hands[h].pos + dir * 0.15f;
        float best = 0.990f;   // a little help
        for (const Foe& f : foes) { const vec3 d = glm::normalize(f.pos + f.vel * (glm::length(f.pos - from) / 32) - from); const float k = glm::dot(d, c.aim(h)); if (k > best) { best = k; dir = d; } }
        q.pos = from;
        q.vel = dir * 32.0f;
        q.size = 0.11f + 0.012f * shards;
        q.hurt = 1.0f + 0.35f * shards;   // every shard makes you stronger
        q.col = shards ? cosmos::kShard[(shards - 1) % 6] : kBlue;
        bolts.push_back(q);
        c.soundAt(SND_LASER, from, 0.5f, 1.5f + 0.1f * c.rng->f());
        c.buzz(h, 0.35f);
    }
    if (state != LOST) updateBots(c, m);
    updateFoes(c, m);
    updateBolts(c, m);
    if (state <= FIST && core <= 0) { core = 0; next(c, LOST); return; }
    // ---- shards on the ground
    if (dropped) {
        const float floor = 0.75f;
        drop.y = std::max(floor, drop.y - c.dt * 3.5f);
        vec3 home = kPlaza + flat(drop - kPlaza);
        const float r = glm::length(flat(drop - kPlaza));
        if (r > 14) home = kPlaza + flat(drop - kPlaza) * (14 / r);
        if (r < 3.2f) home = kPlaza + vec3(0, 0, 3.4f);
        drop += (vec3(home.x, drop.y, home.z) - drop) * std::min(1.0f, c.dt * 1.5f);
        dropFrom += c.dt * 0;
        float d = glm::length(drop - c.head) - 0.3f;
        for (const HandIn& h : c.hands) if (h.active) d = std::min(d, glm::length(h.pos - drop));
        if (stateT > 16 && drop.y <= floor + 0.01f) { const vec3 to = c.head - drop; drop += to * std::min(1.0f, c.dt * 2.0f); }   // it finds you
        if (d < 0.35f && alive) {
            dropped = false;
            ++shards;
            flash = 0.45f;
            c.sound(SND_LEVELUP, 1, 0.8f + 0.08f * shards);
            c.sound(SND_SPARKLE, 1, 1.0f);
            c.buzz(-1, 1);
            c.banner(std::string("THE ") + cosmos::kShardNames[shards - 1] + " SHARD", std::to_string(shards) + " of 6  -  your palms burn hotter", 4, cosmos::kShard[shards - 1]);
            dusty(c, drop, 40, cosmos::kShard[shards - 1], 3);
            if (shards >= 6) next(c, FIST); else next(c, REST);
        }
    }
    switch (state) {
    case READY: if (stateT > 7) next(c, WAVE); break;
    case WAVE:
        if (spawned < toSpawn && (spawnT -= c.dt) < 0 && foes.size() < 12u + wave) {
            spawnT = c.rng->range(0.5f, 1.5f);
            const bool brute = wave >= 3 && spawned % 8 == 5, hunter = wave >= 2 && spawned % 3 == 1;
            spawn(c, brute ? BRUTE : hunter ? HUNTER : DRONE);
            ++spawned;
        }
        if (spawned >= toSpawn && foes.empty() && !dropped) { dropped = true; drop = m.marker("rift")->pos * 0.35f + (kPlaza + vec3(0, 20, 8)) * 0.65f; drop = kPlaza + vec3(c.rng->range(-5, 5), 18, 6); stateT = 0; c.tell("A shard is falling from the rift. Catch it!", 5); c.sound(SND_SPARKLE, 1, 0.8f); }
        break;
    case REST: core = std::min(100.0f, core + 2.2f * c.dt); if (stateT > 7) next(c, shards >= 5 ? BOSS : WAVE); break;
    case BOSS: break;
    case FIST: {
        const bool fists = c.hands[0].gripping() && c.hands[1].gripping();
        fistT = fists && alive ? fistT + c.dt : std::max(0.0f, fistT - c.dt * 2);
        if (fists) { c.shake = std::max(c.shake, fistT * 0.6f); c.buzz(-1, std::min(1.0f, fistT)); }
        if (fistT > 1.3f) {
            next(c, SNAP);
            flash = 1;
            c.sound(SND_CRACK, 1, 0.7f);
            c.sound(SND_BOOM, 1, 0.5f);
            c.banner("", "", 0.1f, vec3(1));
        }
        break;
    }
    case SNAP:   // one after another they turn to dust
        if (stateT > 1.2f) for (Foe& f : foes) if (!f.dead && stateT > 1.2f + std::fmod(f.seed, 3.0f)) { f.dead = true; ++kills; dusty(c, f.pos, 60, {0.55f, 0.45f, 0.42f}, 1.6f, 3.5f); c.soundAt(SND_BREATH, f.pos, 0.8f, 1.4f); }
        if (stateT > 5.5f) { foes.clear(); next(c, WON); }
        break;
    case WON: if (stateT > 9) c.go = Z_NEXUS; break;
    case LOST: if (stateT > 7) c.go = Z_NEXUS; break;
    }
}

// ---------------------------------------------------------------------------------------------- the picture
static void drawFoe(Builder& b, const vec3& eye, const Siege::Foe& f, const vec3& aim, float t) {
    const float s = sizeOf(f.kind), yaw = yawOf(aim), pitch = -std::asin(std::clamp(aim.y, -1.0f, 1.0f));
    const vec3 lit = f.flash > 0 ? vec3(1) : kVoid;
    const Mat hull = f.flash > 0 ? Glow(vec3(1), 1.6f) : Mat(M_METAL, vec3(0.24f, 0.19f, 0.32f), 0.7f, 0.8f), dark = f.flash > 0 ? hull : Mat(M_PLAIN, vec3(0.07f, 0.05f, 0.10f), 0.5f), bone = f.flash > 0 ? hull : Mat(M_PLAIN, vec3(0.62f, 0.55f, 0.70f), 0.2f, 1, 0.08f);
    auto q = b.at(f.pos, yaw, pitch, std::sin(t * 2 + f.seed) * 0.15f);
    if (f.kind == Siege::DRONE) {   // an eye with three blades
        b.sphere({0, 0, 0}, vec3(s * 0.62f), hull, 8, 12);
        b.torus({0, 0, s * 0.42f}, Z, s * 0.40f, s * 0.07f, 16, 5, bone);
        b.sphere({0, 0, s * 0.48f}, vec3(s * 0.27f), Glow(f.fire < 0.4f ? kRed : lit, 3.6f), 6, 10);
        for (int i = 0; i < 3; ++i) { auto r = b.at({0, 0, 0}, 0, 0, i * 2.0944f + t * 2.2f + f.seed); b.cyl({0, s * 0.45f, -s * 0.1f}, {0, s * 1.35f, -s * 0.75f}, s * 0.16f, 0, 5, dark, false); b.box({0, s * 0.62f, -s * 0.16f}, {s * 0.03f, s * 0.12f, s * 0.05f}, Glow(lit, 2.4f), 0); }
    } else if (f.kind == Siege::HUNTER) {   // long and winged, with two guns
        b.sphere({0, 0, 0}, {s * 0.42f, s * 0.36f, s * 1.0f}, hull, 8, 12);
        b.sphere({0, s * 0.05f, s * 0.75f}, {s * 0.25f, s * 0.20f, s * 0.25f}, Glow(lit, 3.2f), 6, 10);
        const float flap = std::sin(t * 9 + f.seed) * 0.22f;
        for (int e = -1; e <= 1; e += 2) {
            const vec3 w0(e * s * 0.35f, s * 0.1f, s * 0.2f), w1(e * s * 1.6f, s * (0.35f + flap), -s * 0.3f), w2(e * s * 1.2f, s * (0.15f + flap * 0.6f), -s * 1.0f), w3(e * s * 0.3f, 0, -s * 0.5f);
            b.quad(w0, w1, w2, w3, bone); b.quad(w3, w2, w1, w0, bone.dim(0.6f));
            b.cyl(w0, w1, s * 0.05f, s * 0.02f, 5, Glow(lit, 2.0f), false);
            b.cyl({e * s * 0.42f, -s * 0.22f, 0}, {e * s * 0.42f, -s * 0.22f, s * 0.9f}, s * 0.10f, s * 0.07f, 8, dark);
            if (f.windup > 0) b.sphere({e * s * 0.42f, -s * 0.22f, s * 0.95f}, vec3(s * 0.13f), Glow(kRed, 4), 5, 8);
        }
        b.cyl({0, 0, -s * 0.8f}, {0, s * 0.25f, -s * 1.8f}, s * 0.16f, 0.0f, 6, dark, false);
    } else {   // a brute: a furnace with fists
        b.sphere({0, 0, 0}, {s * 0.75f, s * 0.70f, s * 0.60f}, hull, 9, 14);
        b.sphere({0, -s * 0.05f, s * 0.38f}, vec3(s * 0.32f), Glow(f.windup > 0 ? kRed : lit, 3.6f), 8, 12);
        b.torus({0, -s * 0.05f, s * 0.46f}, Z, s * 0.36f, s * 0.08f, 20, 6, bone);
        b.sphere({0, s * 0.62f, s * 0.18f}, {s * 0.24f, s * 0.20f, s * 0.26f}, dark, 6, 10);
        for (int e = -1; e <= 1; e += 2) {
            b.sphere({e * s * 0.10f, s * 0.64f, s * 0.42f}, vec3(s * 0.05f), Glow(kRed, 4), 4, 6);
            b.sphere({e * s * 0.85f, s * 0.30f, 0}, {s * 0.36f, s * 0.30f, s * 0.36f}, bone, 7, 10);
            const float sw = std::sin(t * 1.8f + e + f.seed) * 0.15f;
            b.cyl({e * s * 0.95f, s * 0.15f, 0}, {e * s * 1.1f, -s * 0.55f, s * (0.35f + sw)}, s * 0.15f, s * 0.20f, 8, hull);
            b.sphere({e * s * 1.1f, -s * 0.70f, s * (0.42f + sw)}, vec3(s * 0.27f), dark, 7, 10);
            b.torus({e * s * 1.1f, -s * 0.55f, s * (0.36f + sw)}, Y, s * 0.24f, s * 0.04f, 14, 4, Glow(lit, 2.6f));
            b.cyl({e * s * 0.5f, s * 0.55f, -s * 0.1f}, {e * s * 0.75f, s * 1.2f, -s * 0.3f}, s * 0.09f, 0, 5, bone, false);
        }
    }
    b.xf = glm::mat4(1);
    b.billboard(f.pos + aim * s * 0.5f, eye, s * 2.6f, D_SOFT, f.windup > 0 ? kRed : kVoid, 0.5f, 3);
}
void Siege::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head;
    const float calm = state == WON ? smooth01(stateT / 4) : state == SNAP ? 0.0f : 0.0f;
    cosmos::SkyStyle sky;
    sky.up = glm::mix(vec3(0.035f, 0.012f, 0.075f), vec3(0.05f, 0.16f, 0.42f), calm);
    sky.down = glm::mix(vec3(0.34f, 0.10f, 0.22f), vec3(0.95f, 0.62f, 0.38f), calm);
    sky.gasA = {0.22f, 0.04f, 0.26f};
    sky.gasB = {0.10f, 0.04f, 0.20f};
    sky.gas = 0.30f * (1 - calm);
    sky.stars = 0.7f;
    sky.sun = glm::normalize(vec3(0.75f, 0.16f, 0.4f));
    sky.sunCol = {1.0f, 0.52f, 0.30f};
    cosmos::sky(b, eye, c.time, sky);
    // ---- the tear in the sky: a ragged hole with another place behind it
    const float open = state == WON ? std::max(0.0f, 1 - stateT / 3) : 1.0f;
    if (open > 0.01f) {
        const vec3 o = m.marker("rift")->pos, n = glm::normalize(eye - o), sd = glm::normalize(glm::cross(Y, n)), up = glm::cross(n, sd);
        const float W = 58 * open, H = 15 * open;
        b.billboard(o - n * 0.5f, eye, W * 2.9f, D_SOFT, {0.55f, 0.10f, 0.85f}, 0.55f, 3);
        b.billboard(o - n * 0.4f, eye, W * 1.9f, D_NEBULA, {1.0f, 0.35f, 0.75f}, 0.5f, 3);
        constexpr int N = 40;
        auto rim = [&](int i, float k) { const float a = 6.2831853f * (i % N) / N; Rng r((uint32_t)(i % N) * 91 + 7); const float jag = 1 + r.range(-0.24f, 0.30f) + 0.05f * std::sin(c.time * 3 + i * 2.0f), cs = std::cos(a), sn = std::sin(a); return o + (sd * (cs * W * 0.5f) + up * (sn * H * (0.35f + 0.65f * (1 - std::fabs(cs))) + 4.0f * open * std::sin(cs * 2.6f))) * (jag * k); };
        for (int i = 0; i < N; ++i) {
            const vec3 p0 = rim(i, 1), p1 = rim(i + 1, 1), q0 = rim(i, 0.7f), q1 = rim(i + 1, 0.7f);
            b.quad(q0, p0, p1, q1, Glow({0.30f, 0.06f, 0.52f}, 1.7f));
            b.quad(o, q0, q1, o, Glow({0.05f, 0.012f, 0.12f}, 1.6f));
            cosmos::streak(b, eye, p0 + n * 0.3f, p1 + n * 0.3f, 2.4f * open, {0.90f, 0.45f, 1.0f}, 1);
            cosmos::streak(b, eye, p0 + n * 0.4f, p1 + n * 0.4f, 0.9f * open, vec3(1), 1);
        }
        for (int i = 0; i < 40; ++i) { Rng r((uint32_t)i * 53 + 11); const float a = r.range(0, 6.28f), k = std::sqrt(r.f()) * 0.62f; b.billboard(o + (sd * (std::cos(a) * W * 0.5f) + up * (std::sin(a) * H * 0.6f)) * k + n * 0.35f, eye, r.range(0.3f, 1.1f), D_SOFT, glm::mix(vec3(0.7f, 0.8f, 1.0f), vec3(1.0f, 0.5f, 0.9f), r.f()), 0.9f, 3); }
        for (int k = 0; k < 2; ++k) { cosmos::PlanetDraw d; d.pos = o + sd * (k ? 13.0f : -11.0f) * open + up * (k ? -1.0f : 1.5f) - n * -0.6f; d.r = (k ? 2.6f : 3.6f) * open; d.look = k ? cosmos::LOOK_LAVA : cosmos::LOOK_DARK; d.detail = 3; d.spin = c.time * 0.05f; cosmos::planetTrue(b, d, glm::normalize(vec3(0.5f, 0.6f, 0.8f))); }
        for (int i = 0; i < 9; ++i) {   // lightning out of it
            const float w = std::fmod(c.time * 0.8f + i * 0.53f, 3.0f);
            if (w > 0.22f) continue;
            Rng r((uint32_t)((int)(c.time * 0.8f + i * 0.53f) * 17 + i * 5 + 1));
            vec3 p = rim(r.i(N), 1);
            const vec3 end = kPlaza + vec3{r.range(-60, 60), r.range(8, 20), r.range(-70, -38)};
            for (int j = 0; j < 7; ++j) { const vec3 to = glm::mix(p, end, 1.0f / (7 - j)) + r.unit() * 2.5f; cosmos::streak(b, eye, p, to, 0.55f, {0.85f, 0.6f, 1.0f}, 1); p = to; }
        }
        for (int i = 0; i < 26; ++i) {   // what pours out, far away
            const float k = std::fmod(c.time * 0.06f + i * 0.31f, 1.0f), a = i * 2.4f;
            const vec3 p = glm::mix(o, kPlaza + vec3(std::sin(a) * 70, 16 + 10 * std::sin(a * 3), -50 + std::cos(a) * 30), k) + vec3(std::sin(c.time + i) * 3, std::cos(c.time * 1.3f + i) * 2, 0);
            if (state < SNAP) { b.sphere(p, vec3(0.5f, 0.22f, 0.7f), Mat(M_PLAIN, vec3(0.06f, 0.04f, 0.09f)), 3, 5); b.billboard(p, eye, 1.3f, D_SOFT, kVoid, 0.8f, 3); }
        }
    }
    for (int i = 0; i < m.markerCount("fire"); ++i) { const vec3 p = m.marker("fire", i)->pos; for (int k = 0; k < 6; ++k) { const float w = std::fmod(c.time * 0.35f + k / 6.0f + i * 0.13f, 1.0f); b.billboard(p + vec3(std::sin(w * 5 + i) * 1.5f + w * 4, w * 9, 0), eye, 3 + w * 6, D_SOFT, glm::mix(vec3(1.0f, 0.45f, 0.10f), vec3(0.12f, 0.09f, 0.12f), std::min(1.0f, w * 1.7f)), (1 - w) * 0.6f, w < 0.4f ? 3 : 2); } }
    for (int i = 0; i < m.markerCount("smoke"); ++i) { const vec3 p = m.marker("smoke", i)->pos; for (int k = 0; k < 5; ++k) { const float w = std::fmod(c.time * 0.3f + k / 5.0f, 1.0f); b.billboard(p + vec3(w * 0.7f, w * 3, std::sin(w * 4 + i) * 0.3f), eye, 0.7f + w * 1.6f, D_SOFT, vec3(0.10f, 0.09f, 0.11f), (1 - w) * 0.55f, 2); } b.billboard(p - Y * 0.1f, eye, 1.1f + 0.2f * std::sin(c.time * 11 + i), D_SOFT, {1.0f, 0.45f, 0.1f}, 0.7f, 3); }
    // ---- the beacon
    {
        const vec3 p = m.marker("beacon")->pos;
        const float k = core / 100;
        const vec3 col = glm::mix(kRed, kBlue, smooth01(k * 1.4f));
        if (core > 0) {
            b.sphere(p, vec3(0.45f + 0.03f * std::sin(c.time * 4)), Glow(glm::mix(col, vec3(1), 0.3f), 3.6f), 10, 16);
            for (int i = 0; i < 3; ++i) b.torus(p, glm::normalize(vec3(std::sin(c.time * 0.8f + i * 2), 1, std::cos(c.time * 0.6f + i * 2))), 0.75f + i * 0.13f, 0.025f, 36, 5, i == 1 ? Mat(M_GOLD, vec3(1), 0.8f, 1, 0.3f) : Glow(col, 3));
            b.billboard(p, eye, 5.0f, D_SOFT, col, 0.7f, 3);
            for (int i = 0; i < 2; ++i) { const vec3 q[4] = {p - X * 0.35f, p + X * 0.35f, p + X * 0.35f + Y * 60.0f, p - X * 0.35f + Y * 60.0f}; const vec3 r[4] = {p - Z * 0.35f, p + Z * 0.35f, p + Z * 0.35f + Y * 60.0f, p - Z * 0.35f + Y * 60.0f}; b.decalQuad(i ? r : q, D_SOFT, col, 0.35f, 3, 0, {0, 0.49f, 1, 0.51f}); }
            cosmos::shield(b, eye, kPlaza, 6.2f, col, 0.12f + 0.25f * k, c.time);
        }
        s.lights[0] = DynLight();
        s.lights[0].pos = p;
        s.lights[0].radius = 15;
        s.lights[0].color = col;
        s.lights[0].intensity = 2.0f * (0.2f + 0.8f * k);
        const vec3 to = flatDir(p, eye), sd(to.z, 0, -to.x), q = p + Y * 1.9f;
        b.text("BEACON " + std::to_string((int)std::ceil(std::max(0.0f, core))) + "%", q, sd, Y, 0.30f, col, 2.0f);
        const std::string sub = state == READY ? "THEY ARE COMING" : state == WAVE ? "WAVE " + std::to_string(wave) + " OF " + std::to_string(kWaves) + "   " + std::to_string((int)foes.size() + toSpawn - spawned) + " LEFT" : state == REST ? "BREATHE" : state == BOSS ? "THE HOLLOW KING" : state == FIST ? "MAKE A FIST WITH BOTH HANDS" : state == WON ? "THE CITY STANDS" : "";
        b.text(sub, q - Y * 0.34f, sd, Y, 0.17f, vec3(1), 1.4f);
        for (int i = 0; i < 6; ++i) { const vec3 g = q + Y * 0.55f + sd * ((i - 2.5f) * 0.42f); if (i < shards) cosmos::shard(b, eye, g, 0.13f, i, c.time); else b.torus(g, to, 0.10f, 0.010f, 16, 4, Mat(M_PLAIN, vec3(0.25f), 0, 1, 0.6f)); }
    }
    {
        const Marker& k = *m.marker("leave");
        cosmos::PortalDraw p;
        p.pos = k.pos;
        p.n = -Z;
        p.r = 1.5f;
        p.lift = 1.2f;
        p.hot = {0.65f, 0.88f, 1.0f};
        p.cool = {0.08f, 0.42f, 1.0f};
        p.inside = {0.01f, 0.05f, 0.14f};
        p.sparks = 110;
        cosmos::portal(b, eye, c.time, p);
        sign(b, eye, k.pos + Y * 3.0f, "LOBBY", 0.24f, kBlue, 2);
    }
    // ---- them
    for (const Foe& f : foes) {
        if (f.dead) continue;
        const vec3 aim = glm::normalize((f.kind == BRUTE ? m.marker("beacon")->pos : eye) - f.pos);
        const float fade = state == SNAP ? std::clamp(stateT - 0.4f - std::fmod(f.seed, 3.0f), 0.0f, 0.8f) : 0;
        if (f.kind != TYRANT) {
            Foe q = f;
            if (fade > 0) q.flash = 0;
            drawFoe(b, eye, q, aim, c.time);
            if (f.hp < f.maxHp && f.kind == BRUTE) { const vec3 to = glm::normalize(eye - f.pos), sd = glm::normalize(glm::cross(Y, to)), p = f.pos + Y * 1.5f; const float k = f.hp / f.maxHp; const vec3 r[4] = {p - sd * 0.8f, p - sd * (0.8f - 1.6f * k), p - sd * (0.8f - 1.6f * k) + Y * 0.09f, p - sd * 0.8f + Y * 0.09f}; b.decalQuad(r, D_PANE, kRed, 1, 2, 1.4f); }
            continue;
        }
        RigPose p;   // the king: a hollow suit of armour three times your size, and a crown
        const float S = 3.1f;
        CharDraw d = cosmos::flyer(MODEL_HERO, 1, f.pos, glm::length(f.vel) > 1.5f ? glm::normalize(f.vel * 0.15f + aim) : aim, aim, f.windup > 0, S, c.time, p);
        d.fuzz = 0;
        d.tint = f.flash > 0 ? vec3(2.2f) : vec3(0.75f, 0.62f, 0.85f);
        d.glow = 1.6f;
        d.radius = 6;
        s.chars.push_back(d);
        const Rig& rig = Rig::get(MODEL_HERO);
        {
            auto q = b.with(rig.hatFrame(p));
            b.torus({0, 0.02f, 0}, Y, 0.13f, 0.018f, 24, 6, Mat(M_GOLD, vec3(1), 0.9f, 1, 0.3f));
            for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; const vec3 o(std::sin(a) * 0.13f, 0.02f, std::cos(a) * 0.13f); b.cyl(o, o * 1.25f + Y * (i % 2 ? 0.11f : 0.17f), 0.022f, 0, 5, Mat(M_GOLD, vec3(1), 0.9f, 1, 0.3f), false); }
            b.gem({0, 0.06f, 0.145f}, 0.03f, 0.07f, 6, Glow(kRed, 4));
        }
        const float yaw = yawOf(aim);
        cosmos::cape(b, p, rig, yaw, f.vel, 1, c.time, 2);
        b.billboard(f.pos, eye, 8.5f, D_SOFT, kVoid, 0.45f, 3);
        cosmos::shard(b, eye, rig.point(p, rig.chest()) + aim * 1.0f, 0.3f, 5, c.time);
        if (f.windup > 0) b.billboard(f.pos + aim * 2.0f, eye, 2.4f, D_SOFT, kRed, 0.9f, 3);
        const vec3 to = glm::normalize(eye - f.pos), sd = glm::normalize(glm::cross(Y, to)), h = f.pos + Y * 3.4f;
        const float k = f.hp / f.maxHp;
        const vec3 r0[4] = {h - sd * 2.4f, h + sd * 2.4f, h + sd * 2.4f + Y * 0.22f, h - sd * 2.4f + Y * 0.22f}, r1[4] = {h - sd * 2.4f + to * 0.03f, h - sd * (2.4f - 4.8f * k) + to * 0.03f, h - sd * (2.4f - 4.8f * k) + Y * 0.22f + to * 0.03f, h - sd * 2.4f + Y * 0.22f + to * 0.03f};
        b.decalQuad(r0, D_PANE, vec3(0.2f, 0.02f, 0.04f), 0.8f, 2, 0.3f);
        b.decalQuad(r1, D_PANE, kRed, 1, 2, 1.6f);
        sign(b, eye, h + Y * 0.55f, "THE HOLLOW KING", 0.34f, kRed, 2);
    }
    for (const Bolt& q : bolts) { const vec3 d = glm::normalize(q.vel); cosmos::streak(b, eye, q.pos - d * (q.size * 7), q.pos, q.size * 1.7f, q.col, 1); cosmos::streak(b, eye, q.pos - d * (q.size * 4), q.pos, q.size * 0.7f, vec3(1), 1); b.billboard(q.pos, eye, q.size * 5, D_SOFT, q.col, 0.8f, 3); }
    for (const War::Fx& f : fx) cosmos::blast(b, eye, f.pos, f.t / f.life, f.size, f.col);
    for (const Dust& d : dust) b.billboard(d.pos, eye, d.size * 1.8f, D_SOFT, d.col, std::min(1.0f, d.life * 1.4f), state == SNAP || state == WON ? 2 : 3);
    if (dropped) {
        cosmos::shard(b, eye, drop, 0.17f, shards, c.time);
        const vec3 col = cosmos::kShard[shards % 6];
        const vec3 q[4] = {drop - X * 0.12f, drop + X * 0.12f, drop + X * 0.12f + Y * 30.0f, drop - X * 0.12f + Y * 30.0f}, r[4] = {drop - Z * 0.12f, drop + Z * 0.12f, drop + Z * 0.12f + Y * 30.0f, drop - Z * 0.12f + Y * 30.0f};
        b.decalQuad(q, D_SOFT, col, 0.7f, 3, 0, {0, 0.49f, 1, 0.51f});
        b.decalQuad(r, D_SOFT, col, 0.7f, 3, 0, {0, 0.49f, 1, 0.51f});
        s.lights[1] = DynLight();
        s.lights[1].pos = drop + Y * 0.3f;
        s.lights[1].radius = 7;
        s.lights[1].color = col;
        s.lights[1].intensity = 2.5f;
    }
    for (const Bot& a : bots) {
        drawBot(a, c, s, b, 6);
        if (a.down <= 0) for (int h = 0; h < 2; ++h) b.billboard(Rig::get(MODEL_ROBOT).point(a.pose, Rig::get(MODEL_ROBOT).hand(h)), eye, 0.16f, D_SOFT, kAmber, 0.7f, 3);
    }
    // ---- your hands
    for (int h = 0; h < 2; ++h) {
        const HandIn& q = c.hands[h];
        if (!q.active || downT > 0) continue;
        const vec3 col = shards ? cosmos::kShard[(shards - 1) % 6] : kBlue, aim = c.aim(h);
        b.billboard(q.pos + aim * 0.10f, eye, charge[h] > 0.12f ? 0.42f : 0.13f, D_SOFT, col, 0.85f, 3);
        if (q.gripping() && state != FIST) { for (int i = 0; i < 3; ++i) b.torus(q.pos + aim * 0.16f, aim, 0.12f + i * 0.09f, 0.006f, 28, 4, Glow(kBlue, 3)); b.decal(q.pos + aim * 0.16f, -aim, std::fabs(aim.y) > 0.9f ? X : Y, 0.75f, 0.75f, D_HALO, kBlue, 0.7f, 3); }
    }
    if (c.hands[0].active) {   // the shards you carry sit on the back of your left hand
        const glm::mat3 h = basisFromGrip(c.hands[0].rot, 0);
        for (int i = 0; i < shards; ++i) { const float a = (i - 2.5f) * 0.42f; const vec3 p = c.hands[0].pos + h[1] * 0.085f + (h[2] * std::cos(a) + h[0] * std::sin(a)) * 0.055f - h[2] * 0.02f; b.gem(p, 0.011f, 0.026f, 6, Glow(cosmos::kShard[i], 3.4f)); b.billboard(p, eye, 0.07f, D_SOFT, cosmos::kShard[i], 0.7f, 3); }
    }
    if (state == FIST) {
        const float k = std::min(1.0f, fistT / 1.3f);
        for (int h = 0; h < 2; ++h) for (int i = 0; i < 6; ++i) { const float a = c.time * (2 + 9 * k) + i * 1.0472f; const vec3 p = c.hands[h].pos + vec3(std::cos(a), 0.3f * std::sin(a * 2), std::sin(a)) * (0.34f - 0.24f * k); b.billboard(p, eye, 0.12f + 0.2f * k, D_SOFT, cosmos::kShard[i], 1, 3); cosmos::streak(b, eye, p, c.hands[h].pos, 0.02f, cosmos::kShard[i], 0.8f); }
    }
    // ---- what you see of yourself
    const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u);
    if (state != WON && state != LOST) {
        const vec3 p = eye + f * 2.0f - u * 0.92f;
        const float k = std::clamp(hp / 100, 0.0f, 1.0f);
        const vec3 q0[4] = {p - r * 0.30f, p + r * 0.30f, p + r * 0.30f + u * 0.028f, p - r * 0.30f + u * 0.028f}, q1[4] = {p - r * 0.30f - f * 0.004f, p - r * (0.30f - 0.60f * k) - f * 0.004f, p - r * (0.30f - 0.60f * k) + u * 0.028f - f * 0.004f, p - r * 0.30f + u * 0.028f - f * 0.004f};
        b.decalQuad(q0, D_PANE, vec3(0.05f, 0.10f, 0.14f), 0.7f, 2, 0.2f);
        if (k > 0) b.decalQuad(q1, D_PANE, k < 0.35f ? kRed : kBlue, 1, 2, 1.2f);
    }
    if (hurtT > 0 || downT > 0) for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.9f, 0.9f, D_EDGE, {0.9f, 0.05f, 0.05f}, downT > 0 ? 1.0f : hurtT * 0.6f, 2);
    if (flash > 0.01f) whiteout(b, eye, f, u, vec3(1.0f, 0.96f, 0.9f), flash * 0.9f);
}
}  // namespace rift
