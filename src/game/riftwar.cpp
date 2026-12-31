// INCURSION: two worlds are falling into each other, and five robots live on each. Missiles go up from the silos, spacecoins buy
// the hero, and the hero can break the other world - or push both apart. If nobody does anything, nobody is left.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/rift.h"
#include "game/game.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kOurs(0.30f, 0.72f, 1.0f), kTheirs(1.0f, 0.26f, 0.18f), kAmber(1.0f, 0.70f, 0.26f), kGreen(0.35f, 1.0f, 0.55f), kGrey(0.66f, 0.72f, 0.80f), kGold(1.0f, 0.82f, 0.40f);

namespace rift {
using cosmos::Seen;
static const vec3 kMidBase(kBaseMid, 0, kBaseMid);
static vec3 teamCol(int t) { return t ? kTheirs : kOurs; }
static vec3 siloMouth(const Map& m, int i) { return m.marker("silo", i)->pos + Y * 1.2f; }

float War::portal() const { return state == INTRO ? smooth01((t - 0.9f) / 2.3f) * (1 - smooth01((t - 10.2f) / 1.7f)) : 0.0f; }
float War::left() const { return closing > 0.02f ? gap / closing : 999; }
void War::boom(Ctx& c, const vec3& p, float size, const vec3& col, bool foeSide, float loud) {
    if (fx.size() > 40) fx.erase(fx.begin());
    Fx f;
    f.pos = foeSide ? p - foePos() : p;
    f.size = size;
    f.col = col;
    f.life = 0.7f + size * 0.05f;
    f.foe = foeSide;
    fx.push_back(f);
    const float d = glm::length(p - c.head);
    c.sound(SND_BOOM, loud * std::clamp(26.0f / (d + 12), 0.08f, 1.0f), foeSide ? 0.75f : 1.0f);
    if (!foeSide) c.shake = std::max(c.shake, std::clamp(14.0f / (d + 6), 0.0f, 1.2f));
}
bool War::buy(Ctx& c, float cost, const vec3& at) {
    if (energy < cost) { c.soundAt(SND_BUZZ, at, 0.8f); c.tell("You need " + std::to_string((int)std::ceil(cost - energy)) + " more energy", 2); return false; }
    energy -= cost;
    c.soundAt(SND_CONFIRM, at, 0.8f);
    return true;
}
bool War::launch(Ctx& c, const Map& m, int team, int from, bool nova, bool mine) {
    if (state != FIGHT || rockets.size() > 14) return false;
    Rocket r;
    r.team = team;
    r.nova = nova;
    r.mine = mine;
    r.size = nova ? 2.2f : 1.5f;
    if (team == 0) {
        if (silo[from] > 0) return false;
        silo[from] = nova ? 9.0f : 5.0f;
        r.from = siloMouth(m, from);
        r.to = c.rng->unit() * 22.0f;   // round the middle of their base
        r.life = 8.5f;
        c.soundAt(SND_LAUNCH, r.from, 1.0f, nova ? 0.8f : 1.0f);
        boom(c, r.from - Y * 0.8f, 2.6f, {1.0f, 0.6f, 0.25f}, false, 0.25f);
    } else {
        r.from = c.rng->unit() * 18.0f;
        const float a = c.rng->range(0, 6.28f), d = c.rng->range(6, 25);
        r.to = kMidBase + vec3(std::sin(a) * d, 0, std::cos(a) * d);
        r.life = 11.0f;
    }
    r.pos = team == 0 ? r.from : foeBase() + r.from;
    rockets.push_back(r);
    return true;
}
void War::hurt(Ctx& c, int team, float k) {
    if (state != FIGHT) return;
    side[team].hp = std::max(0.0f, side[team].hp - k);
    if (team == 0) red = std::max(red, 0.35f);
    if (side[team].hp <= 0) finish(c, team ? WE_WON : WE_LOST);
}
void War::finish(Ctx& c, How h) {
    if (state == END) return;
    state = END;
    how = h;
    endT = 0;
    hero = hero && h != WE_LOST && h != BOTH_LOST;
    beaming = 0;
    pushing = 0;
    turret = -1;
    Save& s = *c.save;
    ++s.incursions;
    earned = (h == STOPPED ? 400 : h == WE_WON ? 300 : h == WE_LOST ? 100 : 60) + std::min(80, 2 * (int)dealt) + std::min(80, 2 * (int)pushed) + stopped * 10;
    if (h == STOPPED) { ++s.incSaved; c.banner("INCURSION STOPPED", "both worlds live  -  +" + std::to_string(earned) + " spacecoins", 9, kGreen); c.sound(SND_LEVELUP, 1, 0.8f); flash = 0.7f; }
    else if (h == WE_WON) { ++s.incWon; c.banner("YOUR WORLD LIVES", "the other one does not  -  +" + std::to_string(earned) + " spacecoins", 9, kOurs); shatter(c, 1); }
    else if (h == WE_LOST) { c.banner("YOUR WORLD IS GONE", "+" + std::to_string(earned) + " spacecoins", 9, kTheirs); shatter(c, 0); }
    else { c.banner("BOTH WORLDS ARE GONE", "somebody should have pushed  -  +" + std::to_string(earned) + " spacecoins", 9, kTheirs); shatter(c, 1); shatter(c, 0); }
    s.coins += earned;
    c.saveWanted = true;
}
void War::shatter(Ctx& c, int team) {
    flash = 1;
    c.shake = team ? 1.0f : 2.2f;
    c.sound(SND_BOOM, 1, team ? 0.6f : 0.45f);
    c.sound(SND_RUMBLE, 1, 0.8f);
    const vec3 o = team ? foePos() : kMidBase;
    for (int i = 0; i < 46; ++i) {
        Debris d;
        const vec3 n = c.rng->unit();
        if (team) { d.pos = o + n * (kPlanetR * c.rng->range(0.25f, 0.95f)); d.vel = n * c.rng->range(5, 26); d.size = c.rng->range(5, 26); }
        else { d.pos = o + vec3(n.x, 0, n.z) * 34.0f; d.vel = vec3(n.x * 3, c.rng->range(4, 16), n.z * 3); d.size = c.rng->range(0.3f, 2.0f); }
        d.spin = c.rng->range(-1, 1);
        debris.push_back(d);
    }
}
void War::becomeHero(Ctx& c) {
    hero = true;
    heroHp = 100;
    novaCool = 0;
    beaming = 0;
    turret = -1;
    c.banner("YOU ARE THE HERO", "A to fly  -  right trigger: beam  -  both grips: push", 7, kGold);
    c.sound(SND_LEVELUP, 1, 0.7f);
    c.sound(SND_SPARKLE, 1, 0.9f);
    flash = std::max(flash, 0.35f);
}

void War::enter(Ctx& c, const Map& m) {
    begin(pair, home, foe);   // home and foe were set by the vote
    nameBots(bots, kTeam - 1, *c.rng);
    for (int i = 0; i < (int)bots.size(); ++i) { bots[i].place(m.nav.nearest(kMidBase + vec3((i - 1.5f) * 2.0f, 0, 3.6f)), 3.14159f); bots[i].paint = i % 2 ? 2 : 0; bots[i].cape = 2; bots[i].wait = 0.5f * i; bots[i].speed = 2.5f; }
    for (int i = 0; i < m.markerCount("cell"); ++i) { Cell q; q.pos = m.marker("cell", i)->pos; cells.push_back(q); }
    side[0].nextHero = c.rng->range(132, 172);
    side[1].nextHero = c.rng->range(92, 132);
    side[1].nextShot = c.rng->range(8, 14);
    side[0].purse = 40;
    gap = kGap + kFar;
    c.banner("LOOK UP", "something is coming through", 5, kAmber);
    c.sound(SND_ALARM, 0.45f, 0.8f);
}

// ---------------------------------------------------------------------------------------------- the frame
void War::updateFlight(Ctx& c, const Map& m) {
    fly.delta = vec3(0);
    if (!hero) {
        if (fly.on) {   // the armour gave out in the air: it carries you down
            const vec3 to = kMidBase + Y * 0.7f - c.head;
            const float d = glm::length(to);
            const vec3 step = to * std::min(1.0f, c.dt * (4 + 30 / std::max(1.0f, d)));
            fly.delta = step;
            c.head += step;
            for (HandIn& h : c.hands) h.pos += step;
            if (d < 1.2f) { fly.on = fly.cruise = false; }
        }
        fly.vel = vec3(0);
        return;
    }
    const vec3 aim = c.hands[1].active ? c.aim(1) : c.gaze();
    if (c.a && !c.uiBusy) {
        if (!fly.on) { fly.on = fly.cruise = true; fly.vel = Y * 7.0f; fly.t = 0; c.sound(SND_LAUNCH, 0.6f, 1.6f); }
        else fly.cruise = !fly.cruise;
        c.sound(SND_SELECT, 0.6f, fly.cruise ? 1.4f : 0.8f);
        c.buzz(1, 0.6f);
    }
    if (!fly.on) return;
    fly.t += c.dt;
    const bool busy = beaming || pushing > 0;
    const vec3 want = fly.cruise && !busy ? aim * 21.0f : vec3(0);
    fly.vel += (want - fly.vel) * std::min(1.0f, c.dt * (fly.cruise && !busy ? 1.9f : 3.2f));
    vec3 h = c.head + fly.vel * c.dt;
    // not further than the air goes, not into either world
    const vec3 o = h - (kMidBase + Y * 20.0f);
    if (glm::length(o) > 72) h = kMidBase + Y * 20.0f + glm::normalize(o) * 72.0f;
    { const vec3 d = h - homePos(); const float low = kPlanetR + 1.6f; if (glm::length(d) < low) h = homePos() + glm::normalize(d) * low; }
    if (state != END || how == STOPPED) { const vec3 d = h - foePos(); const float low = kPlanetR + 9; if (glm::length(d) < low) h = foePos() + glm::normalize(d) * low; }
    if (xzDist(h, kMidBase) < kBase + 3) {   // over the base: not through a roof
        CastHit hit;
        const vec3 d = h - c.head;
        const float l = glm::length(d);
        if (l > 1e-5f && m.bakeWorld.raycast(c.head, d / l, l + 0.35f, hit)) { h = c.head; fly.vel *= 0.4f; }
        if (h.y < 1.0f) { h.y = 1.0f; fly.vel.y = std::max(0.0f, fly.vel.y); }
        if (fly.t > 1.0f && h.y < 1.35f && (!fly.cruise || aim.y < -0.25f)) { fly.on = fly.cruise = false; fly.vel = vec3(0); c.sound(SND_THUD, 0.8f, 0.8f); }
        else if (!fly.cruise && !busy && h.y < 5) h.y -= c.dt * 1.8f;   // close to the ground, stopping means landing
    } else if (!fly.cruise && fly.t > 1 && h.y < 1.5f) h.y = 1.5f;
    fly.delta = h - c.head;
    c.head = h;
    for (HandIn& q : c.hands) q.pos += fly.delta;
}
void War::updatePowers(Ctx& c, const Map&) {
    novaCool = std::max(0.0f, novaCool - c.dt);
    hurtT = std::max(0.0f, hurtT - c.dt);
    beaming = 0;
    pushing = 0;
    if (!hero || state != FIGHT || c.uiBusy) return;
    heroHp = std::min(100.0f, heroHp + (hurtT > 0 ? 0 : 5) * c.dt);
    const vec3 fc = foePos(), from = c.hands[1].pos + c.aim(1) * 0.12f, dir = c.aim(1);
    // both grips, and the hands held towards it: push
    const vec3 toFoe = glm::normalize(fc - c.head);
    const bool up = fly.on || c.head.y > 6;
    if (c.hands[0].gripping() && c.hands[1].gripping()) {
        const bool aimed = glm::dot(c.gaze(), toFoe) > 0.80f || (glm::dot(c.aim(0), toFoe) > 0.75f && glm::dot(c.aim(1), toFoe) > 0.75f);
        if (aimed && up && c.head.y > 14) {
            pushing = 1;
            pushed += c.dt * 0.6f;
            if ((sound -= c.dt) < 0) { sound = 0.9f; c.sound(SND_RUMBLE, 0.7f, 1.5f); }
            c.buzz(-1, 0.25f);
        } else if (!told[4]) { told[4] = true; c.tell(c.head.y < 14 ? "Fly higher first, then push with both hands" : "Face the other world to push it", 4); }
    } else if (c.hands[1].shooting()) {   // the beam
        beamT += c.dt;
        beaming = 3;
        beamEnd = from + dir * 150.0f;
        float best = 1e9f;
        for (Champion& h : heroes) {
            if (h.hp <= 0 || h.team == 0) continue;
            const vec3 d = h.pos - from;
            const float along = glm::dot(d, dir), off = glm::length(d - dir * along);
            if (along > 0 && along < best && off < 1.2f + along * 0.04f) { best = along; beaming = 2; beamEnd = h.pos; }
        }
        for (Rocket& r : rockets) {
            if (r.team == 0 || r.t >= r.life) continue;
            const vec3 d = r.pos - from;
            const float along = glm::dot(d, dir), off = glm::length(d - dir * along);
            if (along > 0 && along < 170 && along < best && off < 1.4f + along * 0.05f) { best = along; beaming = 3; beamEnd = r.pos; r.t = 1e9f; ++stopped; energy += 25; boom(c, r.pos, r.size * 2, kAmber, false, 0.6f); }
        }
        if (beaming == 2) { for (Champion& h : heroes) if (h.team == 1 && h.pos == beamEnd) { h.hp -= 26 * c.dt; h.stun = 0.2f; } }
        else if (best > 1e8f) {   // does the line meet the other world?
            const vec3 o = from - fc;
            const float b = glm::dot(o, dir), q = b * b - (glm::dot(o, o) - kPlanetR * kPlanetR);
            if (q > 0 && -b - std::sqrt(q) > 0) {
                beaming = 1;
                beamEnd = from + dir * (-b - std::sqrt(q));
                const float k = 1.15f * c.dt;
                dealt += k;
                hurt(c, 1, k);
                if ((sound -= c.dt) < 0) { sound = 0.28f; if (fx.size() < 30) { Fx f; f.pos = beamEnd - fc; f.size = 9; f.life = 0.5f; f.col = {1.0f, 0.55f, 0.2f}; f.foe = true; fx.push_back(f); } }
            }
        }
        if ((rumble -= c.dt) < 0) { rumble = 0.42f; c.sound(SND_LASER, 0.5f, 1.0f); }
        c.buzz(1, 0.3f);
    } else { beamT = 0; rumble = 0; }
    if (c.b && novaCool <= 0) {   // everything at once
        novaCool = 18;
        flash = std::max(flash, 0.55f);
        c.sound(SND_BOOM, 1, 1.2f);
        c.sound(SND_SPARKLE, 1, 0.6f);
        c.shake = 0.8f;
        for (Rocket& r : rockets) if (r.team == 1 && glm::length(r.pos - c.head) < 90 && r.t < r.life) { r.t = 1e9f; ++stopped; energy += 25; boom(c, r.pos, r.size * 2, kAmber, false, 0.3f); }
        for (Champion& h : heroes) if (h.team == 1 && h.hp > 0 && glm::length(h.pos - c.head) < 40) { h.hp -= 40; h.vel += glm::normalize(h.pos - c.head) * 25.0f; }
        Fx f;
        f.pos = c.head + c.gaze() * 2.0f;
        f.size = 16;
        f.life = 1.1f;
        f.col = kGold;
        fx.push_back(f);
        if (glm::dot(c.gaze(), toFoe) > 0.85f && up) { dealt += 7; boom(c, foeBase(), 34, kGold, true); hurt(c, 1, 7); }
    } else if (c.b) c.tell("Nova burst in " + std::to_string((int)std::ceil(novaCool)) + " s", 1.5f);
    if (heroHp <= 0) {
        hero = false;
        armour = kArmourMend;
        told[6] = false;
        c.banner("YOUR ARMOUR IS BROKEN", "it will be mended in " + std::to_string((int)kArmourMend) + " seconds", 5, kTheirs);
        c.sound(SND_GLASS, 1, 0.6f);
        red = 1;
    }
}
void War::updateRockets(Ctx& c, const Map& m) {
    for (float& s : silo) s = std::max(0.0f, s - c.dt);
    for (size_t i = 0; i < rockets.size();) {
        Rocket& r = rockets[i];
        r.t += c.dt;
        if (r.t > 1e8f) { rockets[i] = rockets.back(); rockets.pop_back(); continue; }   // shot down
        const vec3 fb = foeBase(), fn = glm::normalize(kMidBase - foePos());
        const vec3 a = r.team == 0 ? r.from : fb + r.from, d = r.team == 0 ? fb + r.to - fn * 0.0f : r.to;
        const vec3 p1 = a + (r.team == 0 ? Y : fn) * (r.team == 0 ? 45.0f : gap * 0.4f), p2 = d + (r.team == 0 ? fn * (gap * 0.4f) : Y * 40.0f);
        const float k = std::pow(std::clamp(r.t / r.life, 0.0f, 1.0f), r.team == 0 ? 1.55f : 1.1f), u = 1 - k;
        const vec3 p = a * (u * u * u) + p1 * (3 * u * u * k) + p2 * (3 * u * k * k) + d * (k * k * k);
        const vec3 v = (p1 - a) * (3 * u * u) + (p2 - p1) * (6 * u * k) + (d - p2) * (3 * k * k);
        r.pos = p;
        r.dir = glm::normalize(v + Y * 1e-4f);
        if (r.t < r.life) { ++i; continue; }
        const float power = r.nova ? 20.0f : 6.0f;
        const int hit = 1 - r.team;
        const bool nova = r.nova, mine = r.mine;
        rockets[i] = rockets.back();
        rockets.pop_back();
        if (side[hit].shield > 0) {
            side[hit].shield -= nova ? 2 : 1;
            boom(c, p, 10, {0.4f, 0.8f, 1.0f}, hit == 1, 0.6f);
            c.sound(SND_ZAP, 0.6f, 0.7f);
            continue;
        }
        boom(c, p, hit == 1 ? (nova ? 40.0f : 18.0f) : nova ? 12.0f : 6.0f, {1.0f, 0.55f, 0.18f}, hit == 1);
        if (mine) { dealt += power; c.tell(nova ? "NOVA HIT!" : "DIRECT HIT", 1.5f); }
        if (hit == 0 && !hero && xzDist(p, c.head) < 3.5f) { red = 1; c.tell("That was close!", 2); }
        if (hit == 0) for (Bot& a2 : bots) if (xzDist(a2.walk.pos, p) < 3.0f && a2.down <= 0) { a2.down = 3.5f; a2.speak("Ouch! My everything!", 3); }
        hurt(c, hit, power);
        if (state != FIGHT) break;
        (void)m;
    }
}
void War::updateCrew(Ctx& c, const Map& m) {
    // yours: they fetch cells, fill the silos, man a gun
    static const char* const goes[5] = {"Missile away!", "Eat this, sky!", "Silo is hot!", "Cover your ears!", "Knock knock."};
    Side& s = side[0];
    if (state == FIGHT) s.purse += 1.4f * c.dt;
    for (size_t i = 0; i < bots.size(); ++i) {
        Bot& a = bots[i];
        a.down = std::max(0.0f, a.down - c.dt);
        const bool gun = i == 0;
        if (state == FIGHT && a.down <= 0 && a.walk.done()) {
            if (a.job >= 100) {   // stands where the cell was
                Cell& q = cells[a.job - 100];
                if (q.off <= 0) { q.off = 14; s.purse += 16; c.soundAt(SND_PICKUP, q.pos, 0.3f, 1.2f); }
                a.job = 0;
            } else if (a.job >= 10) {
                if (s.purse >= kMissileCost && launch(c, m, 0, a.job - 10, false, false)) { s.purse -= kMissileCost; a.speak(goes[c.rng->i(5)], 2.5f); }
                a.job = 0;
            }
            if (gun) {   // the gunner stays by the left gun
                const vec3 post = m.marker("turret", 0)->pos;
                if (xzDist(a.walk.pos, post) > 2.4f) a.walk.route(m, m.nav.nearest(flat(post) + vec3(-1.9f, 0, 0.6f)));
                for (Rocket& r : rockets) if (r.team == 1 && r.t > r.life * 0.62f && r.t < r.life && (a.wait -= c.dt) < 0) {
                    a.wait = 0.9f;
                    const bool hit = c.rng->chance(0.10f);
                    Fx f;
                    f.pos = r.pos;
                    f.size = 2;
                    f.life = 0.4f;
                    f.col = kAmber;
                    fx.push_back(f);
                    c.soundAt(SND_ZAP, post, 0.4f, 1.3f);
                    if (hit) { r.t = 1e9f; boom(c, r.pos, r.size * 2, kAmber, false, 0.5f); a.speak("Got one!", 2); }
                    break;
                }
            } else if ((a.wait -= c.dt) < 0) {
                a.wait = c.rng->range(0.4f, 1.6f);
                if (s.purse >= kMissileCost) { const int k = c.rng->i(kSilos); const Marker& w = *m.marker("silopanel", k); if (silo[k] <= 0 && a.walk.route(m, m.nav.nearest(flat(w.pos) + vec3(std::sin(w.yaw), 0, std::cos(w.yaw)) * 0.8f))) a.job = 10 + k; }
                else {
                    int best = -1;
                    float near = 1e9f;
                    for (size_t k = 0; k < cells.size(); ++k) { const float d = xzDist(cells[k].pos, a.walk.pos) + (k % 3 == i % 3 ? 0 : 8); if (cells[k].off <= 0 && d < near) { near = d; best = (int)k; } }
                    if (best >= 0 && a.walk.route(m, m.nav.nearest(flat(cells[best].pos)))) a.job = 100 + best;
                }
            }
        }
        vec3 look = foePos();
        if (state == INTRO) look = c.head;
        const float dt = c.dt;
        if (a.down > 0) { const Walker keep = a.walk; a.walk.path.clear(); a.walk.wp = 0; a.step(c, m, look); a.walk.path = keep.path; a.walk.wp = keep.wp; }
        else a.step(c, m, look);
        c.dt = dt;
    }
    if (state == FIGHT && t > s.nextHero && !hero) {   // nobody took the armour: one of the robots does
        s.nextHero = t + c.rng->range(80, 110);
        bool any = false;
        for (const Champion& h : heroes) any |= h.team == 0;
        if (!any) { Champion h; h.team = 0; h.name = bots[1].name; h.suit = 0; h.pos = kMidBase + vec3(-10, 4, 3); h.goal = kMidBase + vec3(-12, 40, -20); heroes.push_back(h); c.tell(h.name + " bought the hero!", 3); c.sound(SND_LEVELUP, 0.7f, 0.8f); }
    }
}
void War::updateFoes(Ctx& c, const Map& m) {
    Side& s = side[1];
    if ((s.nextShot -= c.dt) < 0) {
        const bool nova = t > 60 && c.rng->chance(0.10f);
        launch(c, m, 1, 0, nova, false);
        s.nextShot = c.rng->range(9.5f, 15.0f) * (nova ? 1.6f : 1.0f);
        if (!told[5]) { told[5] = true; c.tell("Incoming! Stand at a gun and hold the trigger to shoot it down", 6); c.sound(SND_ALARM, 0.6f); }
        else if (nova) c.tell("NOVA MISSILE INCOMING", 3);
    }
    if (s.shield <= 0 && c.rng->chance(c.dt / 85)) { s.shield = 3; c.tell("They have raised a shield: it takes three hits", 4); }
    if (t > s.nextHero) {
        s.nextHero = 1e9f;
        static const char* const names[4] = {"THE CRIMSON COMET", "GENERAL RUST", "DOCTOR VOLTAGE", "LADY ENTROPY"};
        Champion h;
        h.team = 1;
        const int who = c.rng->i(4);
        h.suit = who < 2 ? 3 : 1;   // the red armour or the black one
        h.name = names[who];
        h.pos = foeBase();
        h.goal = kMidBase + vec3(8, 42, -34);
        h.hp = 100;
        heroes.push_back(h);
        c.banner(h.name, "their hero is coming", 4, kTheirs);
        c.sound(SND_SIREN, 0.7f, 1.2f);
    }
}
void War::updateHeroes(Ctx& c, const Map& m) {
    for (size_t i = 0; i < heroes.size();) {
        Champion& h = heroes[i];
        h.t += c.dt;
        h.stun = std::max(0.0f, h.stun - c.dt);
        if (h.hp <= 0) {
            boom(c, h.pos, 8, h.team ? kTheirs : kOurs, false);
            if (h.team == 1) { side[1].nextHero = t + c.rng->range(45, 70); c.tell(h.name + " is down!  +80 energy", 4); energy += 80; } else side[0].nextHero = t + c.rng->range(50, 80);
            heroes[i] = heroes.back();
            heroes.pop_back();
            continue;
        }
        if ((h.think -= c.dt) < 0) {
            h.think = c.rng->range(2.5f, 5.0f);
            const float x = c.rng->range(-34, 34), y = c.rng->range(24, 52), z = c.rng->range(-44, -14);
            h.goal = kMidBase + vec3(x, y, z);
            // ours pushes when time is short; so does theirs, sometimes: they want to live too
            h.pushing = h.team == 0 ? gap < 95 || c.rng->chance(0.35f) : c.rng->chance(gap < 60 ? 0.45f : 0.12f);
        }
        const vec3 to = h.goal - h.pos;
        const float far = glm::length(to);
        const vec3 want = far > 1 ? to / far * std::min(20.0f, far * 0.9f) : vec3(0);
        h.vel += (want - h.vel) * std::min(1.0f, c.dt * 1.6f);
        h.pos += h.vel * c.dt * (h.stun > 0 ? 0.4f : 1.0f);
        if (state != FIGHT) { ++i; continue; }
        h.fire = 0;
        if (h.pushing) { h.aimAt = h.team == 0 ? foePos() : kMidBase; ++i; continue; }
        // whom does it shoot at?
        Champion* other = nullptr;
        for (Champion& q : heroes) if (q.team != h.team && q.hp > 0) other = &q;
        const float phase = std::fmod(h.t, 5.0f);
        if (h.team == 1 && hero && fly.on && glm::length(h.pos - c.head) < 75 && phase < 2.6f) {
            const vec3 lag = c.head - fly.vel * 0.25f;
            h.aimAt = lag;
            h.fire = phase > 0.8f ? 1.0f : 0.0f;   // it takes aim first
            if (h.fire > 0 && glm::length(lag - c.head) < 3.2f) { heroHp -= 11 * c.dt; hurtT = 3; red = std::max(red, 0.4f); }
        } else if (other && phase < 2.2f) { h.aimAt = other->pos; h.fire = 1; other->hp -= 9 * c.dt; }
        else if (phase > 2.8f) {
            h.fire = 1;
            if (h.team == 0) { h.aimAt = foeBase() + vec3(std::sin(h.t * 0.7f) * 20, std::cos(h.t * 0.9f) * 20, 0); hurt(c, 1, 0.5f * c.dt); }
            else {
                h.aimAt = kMidBase + vec3(std::sin(h.t * 0.8f) * 17, 0, std::cos(h.t * 0.6f) * 17);
                if (side[0].shield <= 0) hurt(c, 0, 0.75f * c.dt);
                if ((h.stun <= 0) && c.rng->chance(c.dt * 2)) boom(c, h.aimAt, 2.4f, kTheirs, false, 0.35f);
            }
            if (state != FIGHT) break;
        }
        if (h.fire > 0 && std::fmod(h.t, 0.5f) < c.dt) c.sound(SND_LASER, std::clamp(9.0f / (glm::length(h.pos - c.head) + 5), 0.03f, 0.5f), h.team ? 0.7f : 0.9f);
        ++i;
    }
    (void)m;
}
void War::panels(Ctx& c, const Map& m) {
    Ui& ui = *c.ui;
    Builder& b = *c.panel;
    const std::string e = std::to_string((int)energy) + " ENERGY";
    for (int i = 0; i < kSilos; ++i) {
        const Marker& k = *m.marker("silopanel", i);
        if (xzDist(k.pos, c.head) > 7) continue;
        ui.begin(b, k.pos, k.yaw, 1.25f, 0.80f, std::string("SILO ") + (char)('A' + i), kOurs);
        ui.text(0, 0.24f, 0.075f, e, kAmber, 0, 1.4f);
        const bool ready = silo[i] <= 0;
        if (ui.button(-0.31f, -0.02f, 0.58f, 0.26f, ready ? "MISSILE" : "LOADING", kOurs, ready && state == FIGHT)) if (buy(c, kMissileCost, k.pos)) { launch(c, m, 0, i, false, true); ++shots; }
        if (ui.button(0.31f, -0.02f, 0.58f, 0.26f, ready ? "NOVA" : "LOADING", kGold, ready && state == FIGHT)) if (buy(c, kNovaCost, k.pos)) { launch(c, m, 0, i, true, true); ++shots; }
        ui.text(-0.31f, -0.21f, 0.05f, std::to_string((int)kMissileCost), kGrey);
        ui.text(0.31f, -0.21f, 0.05f, std::to_string((int)kNovaCost), kGrey);
        ui.bar(0, -0.32f, 1.1f, 0.03f, ready ? 1.0f : 1 - silo[i] / 9, kOurs);
        ui.end();
    }
    const Marker& k = *m.marker("shop");
    if (xzDist(k.pos, c.head) < 8) {
        ui.begin(b, k.pos, k.yaw, 1.75f, 1.45f, "HERO SHOP", kGold);
        ui.text(0, 0.56f, 0.085f, e, kAmber, 0, 1.4f);
        auto row = [&](float y, const std::string& n, const char* about, float cost, bool on, const vec3& col) {
            const bool hit = ui.button(-0.20f, y, 1.25f, 0.19f, n, col, on && state == FIGHT, on && energy >= cost);
            ui.text(0.66f, y + 0.01f, 0.062f, std::to_string((int)cost), energy >= cost ? kGreen : kGrey, 0, 1.0f);
            ui.text(-0.20f, y - 0.125f, 0.034f, about, kGrey);
            return hit && buy(c, cost, k.pos);
        };
        bool ally = false;
        for (const Champion& h : heroes) ally |= h.team == 0;
        {   // the hero: spacecoins, once
            Save& s = *c.save;
            const bool own = s.hero > 0, ready = armour <= 0, can = own ? ready : s.coins >= kHeroPrice;
            const std::string n = hero ? "YOU ARE THE HERO" : !own ? "BUY THE HERO" : ready ? "PUT ON THE ARMOUR" : "ARMOUR READY IN " + std::to_string((int)std::ceil(armour));
            const bool hit = ui.button(-0.20f, 0.36f, 1.25f, 0.19f, n, kGold, !hero && state == FIGHT && (!own || ready), can && !hero);
            ui.text(0.66f, own ? 0.37f : 0.385f, own ? 0.052f : 0.062f, own ? "YOURS" : std::to_string(kHeroPrice), can ? kGreen : kGrey, 0, 1.0f);
            if (!own) ui.text(0.66f, 0.325f, 0.030f, "SPACECOINS", can ? kGreen : kGrey, 0, 1.0f);
            ui.text(-0.20f, 0.235f, 0.034f, own ? "fly, burn their world, or push it away" : "yours for good. you have " + std::to_string(s.coins) + " spacecoins", kGrey);
            if (hit && !own) {
                if (s.coins < kHeroPrice) { c.soundAt(SND_BUZZ, k.pos, 0.8f); c.tell("You need " + std::to_string(kHeroPrice - s.coins) + " more spacecoins. Every incursion pays", 3); }
                else { s.coins -= kHeroPrice; s.hero = 1; c.saveWanted = true; c.soundAt(SND_COIN, k.pos, 1); becomeHero(c); }
            } else if (hit && ready) becomeHero(c);
        }
        if (row(0.06f, side[0].shield > 0 ? "SHIELD: " + std::to_string((int)std::ceil(side[0].shield)) + " HITS LEFT" : "PLANET SHIELD", "takes the next three missiles", kShieldCost, side[0].shield <= 0, kOurs)) { side[0].shield = 3; c.sound(SND_SWELL, 0.7f, 1.4f); }
        if (row(-0.24f, gens < 4 ? "GENERATOR  " + std::to_string(gens) + "/4" : std::string("GENERATOR: FULL"), "more energy for you, every second", kGenCost, gens < 4, kGreen)) { ++gens; c.sound(SND_GEN, 0.8f); }
        if (row(-0.54f, "REPAIR THE PLANET", "gives your world 15 health back", kRepairCost, side[0].hp < 99, {1.0f, 0.5f, 0.6f})) { side[0].hp = std::min(100.0f, side[0].hp + 15); c.sound(SND_LEVELUP, 0.7f, 1.2f); }
        ui.end();
        (void)ally;
    }
}
void War::update(Ctx& c, const Map& m) {
    t += c.dt;
    flash = std::max(0.0f, flash - c.dt * 0.55f);
    red = std::max(0.0f, red - c.dt * 0.9f);
    updateFlight(c, m);
    for (size_t i = 0; i < fx.size();) { fx[i].t += c.dt; if (fx[i].t >= fx[i].life) { fx[i] = fx.back(); fx.pop_back(); } else ++i; }
    for (Debris& d : debris) { d.pos += d.vel * c.dt; d.spin += c.dt * 0.3f; d.hot = std::max(0.0f, d.hot - c.dt * 0.12f); }
    if (state == INTRO) {
        updateCrew(c, m);
        base = kGap / kTime;
        closing = base;
        // a hole opens in the sky, a world comes out of it, and the hole falls shut behind it
        const float out = smooth01((t - 3.0f) / 7.0f);
        gap = kGap + kFar * (1 - out);
        if (cue == 0 && t > 0.8f) { ++cue; c.sound(SND_SWELL, 0.9f, 0.6f); c.sound(SND_SPARKLE, 0.8f, 0.6f); }
        if (cue == 1 && t > 3.0f) { ++cue; c.sound(SND_BOOM, 0.8f, 0.45f); c.sound(SND_RUMBLE, 1, 0.7f); c.buzz(-1, 0.8f); }
        if (cue == 2 && t > 5.6f) { ++cue; c.sound(SND_RUMBLE, 1, 0.6f); c.sound(SND_MOAN, 0.5f, 0.5f); }
        if (cue == 3 && t > 8.6f) { ++cue; c.sound(SND_SIREN, 0.7f, 0.8f); c.banner(std::string(kWorldNames[home]) + "  VS  " + (home == foe ? std::string(kWorldNames[foe]) + " II" : std::string(kWorldNames[foe])), "stop the incursion. any way you can.", 5, kAmber); }
        if (cue == 4 && t > 11.7f) { ++cue; c.sound(SND_BOOM, 0.7f, 0.7f); flash = std::max(flash, 0.35f); c.shake = std::max(c.shake, 0.8f); }
        if (out > 0 && out < 1) c.shake = std::max(c.shake, 0.30f * std::sin(out * 3.14159f));
        if (t > kIntro) { gap = kGap; state = FIGHT; c.sound(SND_GO, 0.9f); c.tell("Launch missiles from a silo, or push it away as the hero. Blue cells are energy.", 7); }
        panels(c, m);
        return;
    }
    if (state == END) {
        endT += c.dt;
        updateCrew(c, m);
        updateHeroes(c, m);
        if (how == STOPPED) { gap += (4 + endT * 9) * c.dt; }
        else if (how == BOTH_LOST) c.shake = std::max(c.shake, 1.5f * std::max(0.0f, 1 - endT / 6));
        else if (how == WE_LOST) c.shake = std::max(c.shake, 1.8f * std::max(0.0f, 1 - endT / 7));
        if (endT > 10) c.go = Z_STAGE;
        return;
    }
    if (broke >= 0) { const int k = broke; broke = -1; side[k].hp = 0.01f; hurt(c, k, 1); return; }
    // ---- energy
    energy += (4.0f + 2.5f * gens) * c.dt;
    for (Cell& q : cells) {
        if (q.off > 0) { q.off -= c.dt; continue; }
        float d = xzDist(q.pos, c.head) - 0.15f;
        for (const HandIn& h : c.hands) if (h.active) d = std::min(d, glm::length(h.pos - q.pos));
        if (d < 0.5f && c.head.y < 3) { q.off = 13; energy += 25; c.soundAt(SND_PICKUP, q.pos, 0.7f, 1.3f); c.soundAt(SND_ZAP, q.pos, 0.3f, 1.8f); c.buzz(-1, 0.4f); }
    }
    armour = std::max(0.0f, armour - c.dt);
    if (!told[6] && !hero && (c.save->hero ? armour <= 0 : t > kIntro + 14 && c.save->coins >= kHeroPrice)) { told[6] = true; c.tell(c.save->hero ? "Your armour is ready! The shop is on the left" : "You can afford the hero! The shop is on the left", 5); c.sound(SND_QUEST, 0.7f); }
    // ---- the guns: stand at one, aim, hold the trigger
    turret = -1;
    if (!hero && !c.uiBusy) for (int i = 0; i < 2; ++i) {
        if (xzDist(m.marker("turret", i)->pos, c.head) > 1.7f) continue;
        turret = i;
        const int h = c.hands[1].shooting() ? 1 : c.hands[0].shooting() ? 0 : -1;
        if ((turretT -= c.dt) < 0 && h >= 0) {
            turretT = 0.16f;
            const vec3 dir = c.aim(h), from = m.marker("turret", i)->pos + Y * 0.3f;
            c.soundAt(SND_ZAP, from, 0.55f, 1.0f + 0.1f * c.rng->f());
            c.buzz(h, 0.35f);
            beamEnd = from + dir * 120.0f;
            for (Rocket& r : rockets) {
                const vec3 d = r.pos - c.head;
                const float along = glm::dot(d, dir), off = glm::length(d - dir * along);
                if (r.team != 1 || r.t >= r.life || along < 2 || along > 230 || off > 1.6f + along * 0.075f) continue;
                beamEnd = r.pos;
                if (!c.rng->chance(r.nova ? 0.22f : 0.45f)) break;
                r.t = 1e9f;
                ++stopped;
                energy += 25;
                boom(c, r.pos, r.size * 2.4f, kAmber, false, 0.8f);
                c.tell("Shot down!  +25 energy", 1.8f);
                break;
            }
            for (Champion& q : heroes) { const vec3 d = q.pos - c.head; const float along = glm::dot(d, dir); if (q.team == 1 && along > 0 && glm::length(d - dir * along) < 1.5f + along * 0.05f) { q.hp -= 3; q.stun = 0.15f; beamEnd = q.pos; } }
        }
    }
    updatePowers(c, m);
    updateRockets(c, m);
    if (state == FIGHT) updateCrew(c, m);
    if (state == FIGHT) updateFoes(c, m);
    if (state == FIGHT) updateHeroes(c, m);
    if (state != FIGHT) return;
    // ---- the two worlds
    float push = pushing > 0 ? 1.25f : 0.0f;
    for (const Champion& h : heroes) if (h.pushing && h.t > 3) push += 0.55f;
    const float want = base * (1.0f + 0.25f * (1 - gap / kGap)) - push * 1.35f;
    closing += (want - closing) * std::min(1.0f, c.dt * 1.2f);
    gap -= closing * c.dt;
    if (gap <= 0) { gap = 0; finish(c, BOTH_LOST); return; }
    if (gap >= kEscape) { finish(c, STOPPED); return; }
    const float s = left();
    if (!told[0] && s < 120) { told[0] = true; c.tell("Two minutes until they touch", 4); c.sound(SND_ALARM, 0.5f); }
    if (!told[1] && s < 60) { told[1] = true; c.banner("ONE MINUTE", "push them apart, or break the other one", 4, kTheirs); c.sound(SND_SIREN, 0.8f); }
    if (s < 45 && (whenT -= c.dt) < 0) { whenT = 5; c.sound(SND_RUMBLE, 0.8f, 0.9f); c.shake = std::max(c.shake, 0.35f); }
    panels(c, m);
}

// ---------------------------------------------------------------------------------------------- the picture
static void wave(Builder& b, const vec3& p, const vec3& n, float size, const vec3& col, float a) { b.decal(p, -n, std::fabs(n.y) > 0.95f ? Z : Y, size, size, D_HALO, col, a, 3, 2); }
void War::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head;
    const float near = std::clamp(1 - gap / kGap, 0.0f, 1.0f);
    cosmos::SkyStyle sky;
    sky.air = 1;
    sky.gas = 0;
    sky.galaxy = 0.8f;
    if (home == cosmos::LOOK_EARTH) { sky.up = {0.016f, 0.040f, 0.135f}; sky.down = {0.36f, 0.41f, 0.50f}; }
    else if (home == cosmos::LOOK_LAVA) { sky.up = {0.070f, 0.034f, 0.030f}; sky.down = {0.50f, 0.21f, 0.09f}; sky.sunCol = {1.0f, 0.72f, 0.45f}; }
    else if (home == cosmos::LOOK_ICE) { sky.up = {0.016f, 0.045f, 0.12f}; sky.down = {0.36f, 0.50f, 0.62f}; }
    else { sky.up = {0.014f, 0.010f, 0.030f}; sky.down = {0.15f, 0.09f, 0.23f}; }
    const float doom = smooth01((near - 0.15f) / 0.70f), open = portal();   // the closer they are, the redder and darker the air
    sky.down = glm::mix(sky.down, vec3(0.40f, 0.095f, 0.022f), doom * 0.94f) * (1 - 0.35f * open);
    sky.up = glm::mix(sky.up, vec3(0.050f, 0.011f, 0.007f), doom * 0.94f) * (1 - 0.35f * open);
    const float height = std::clamp((eye.y - 8) / 70, 0.0f, 1.0f);
    sky.down *= 1 - 0.6f * height;
    sky.up *= 1 - 0.7f * height;
    { const float q = kPlanetR / (kPlanetR + std::max(0.0f, eye.y - 1)); sky.dip = std::sqrt(std::max(0.0f, 1 - q * q)); }
    s.power *= 1 - 0.38f * doom - 0.18f * open;   // and the other world stands in the light
    cosmos::sky(b, eye, c.time, sky);

    // ---- the other world
    const vec3 fc = foePos(), sun = sky.sun, fn = glm::normalize(kMidBase - fc), fb = fc + fn * kPlanetR;
    const float ps = cosmos::seen(eye, fc).k;
    const bool gone = state == END && (how == WE_WON || how == BOTH_LOST), homeGone = state == END && (how == WE_LOST || how == BOTH_LOST);
    if (!gone) {
        cosmos::PlanetDraw d;
        d.pos = fc;
        d.r = kPlanetR;
        d.look = foe;
        d.which = 1;
        d.hurt = std::clamp((1 - side[1].hp / 100) * 0.75f + near * near * 0.15f, 0.0f, 1.0f);
        d.spin = 2.6f + c.time * 0.002f;
        d.heat = smooth01((near - 0.30f) / 0.65f);
        d.through = &sky;
        cosmos::planet(b, eye, c.time, d, sun);
        if (open > 0.01f) {   // the hole it comes out of
            const vec3 at = homePos() + kSkyDir * (kGap + 2 * kPlanetR + 126), pn = -kSkyDir;
            cosmos::PortalDraw q;
            const float R = 152 * ps;
            q.pos = cosmos::seenWith(eye, at, ps).pos - Y * (R * 3);
            q.lift = R * 3;
            q.n = pn;
            q.r = R;
            q.power = open;
            q.mirror = false;
            q.sparks = 620;
            q.inside = {0.10f, 0.035f, 0.008f};
            cosmos::portal(b, eye, c.time, q);
            b.decal(cosmos::seenWith(eye, at - pn * 5.0f, ps).pos, pn, Y, R * 5.0f * open, R * 5.0f * open, D_SOFT, {1.0f, 0.42f, 0.10f}, 0.40f * open, 3, 2);   // behind it: only what shines past the ring
            s.lights[3] = DynLight();
            s.lights[3].pos = kMidBase + vec3(0, 26, -26);
            s.lights[3].radius = 90;
            s.lights[3].color = {1.0f, 0.50f, 0.18f};
            s.lights[3].intensity = 420 * open * (0.92f + 0.08f * std::sin(c.time * 23));
        } else if (near > 0.3f) {
            s.lights[3] = DynLight();
            s.lights[3].pos = kMidBase + vec3(0, 26, -26);
            s.lights[3].radius = 90;
            s.lights[3].color = {1.0f, 0.30f, 0.09f};
            s.lights[3].intensity = 620 * smooth01((near - 0.3f) / 0.7f) * (0.90f + 0.10f * std::sin(c.time * 9));
        }
        // what stands on it: seen from below, upside down
        vec3 u = glm::normalize(glm::cross(fn, X)), v = glm::cross(fn, u);
        Rng g(99 + foe);
        const vec3 lit = foe == cosmos::LOOK_LAVA ? vec3(1.0f, 0.5f, 0.15f) : foe == cosmos::LOOK_DARK ? vec3(0.85f, 0.3f, 1.0f) : foe == cosmos::LOOK_ICE ? vec3(0.5f, 0.9f, 1.0f) : vec3(1.0f, 0.82f, 0.5f);
        for (int i = 0; i < 46; ++i) {
            const float a = g.range(0, 6.28f), r = 4 + 34 * std::sqrt(g.f()), h = g.range(0.8f, 3.2f), w = g.range(0.4f, 1.0f), glow = g.f();
            const vec3 n = glm::normalize(fn * kPlanetR + (u * std::cos(a) + v * std::sin(a)) * r), q = fc + n * (kPlanetR + 0.4f);
            const Seen e0 = cosmos::seenWith(eye, q, ps), e1 = cosmos::seenWith(eye, q + n * h, ps);
            if (near > 0.45f) b.cyl(e0.pos, e1.pos, w * ps, w * ps * 0.7f, 5, Mat(M_PANEL, vec3(0.30f, 0.29f, 0.30f), 0.2f, 1, 0.05f), false);   // too small to see from far away
            if (glow > 0.35f && near > 0.2f) b.billboard(cosmos::seenWith(eye, q + n * h * 0.8f, ps).pos, eye, 1.7f * ps, D_SOFT, lit, 0.55f * smooth01((near - 0.2f) * 4), 3);
        }
        for (int i = 0; i < 3; ++i) {   // their silos
            const float a = i * 2.094f + 0.5f;
            const vec3 n = glm::normalize(fn * kPlanetR + (u * std::cos(a) + v * std::sin(a)) * 15.0f);
            const Seen e = cosmos::seenWith(eye, fc + n * (kPlanetR + 1), ps);
            b.billboard(e.pos, eye, 6.5f * ps, D_SOFT, kTheirs, 0.55f + 0.45f * std::sin(c.time * 3 + i * 2), 3);   // the warning lights round them
        }
        if (side[1].shield > 0) { cosmos::limb(b, eye, cosmos::seen(eye, fc).pos, kPlanetR * ps * 1.03f, 0.10f, kTheirs, fn, 1.0f); b.billboard(cosmos::seenWith(eye, fb + fn * 4.0f, ps).pos, eye, 150 * ps, D_HALO, kTheirs, 0.30f + 0.05f * std::sin(c.time * 5), 3); }
        // the air between them catches fire
        if (near > 0.45f) {
            const float k = (near - 0.45f) / 0.55f;
            b.billboard(cosmos::seenWith(eye, fb + fn * 3.0f, ps).pos, eye, (90 + 90 * k) * ps, D_SOFT, {1.0f, 0.38f, 0.08f}, 0.42f * k, 3);
            for (int i = 0; i < 14; ++i) {   // and lightning walks from one to the other
                const float w = std::fmod(c.time * 1.3f + i * 0.71f, 2.0f);
                if (w > 0.16f * (1 + k)) continue;
                Rng q((uint32_t)(i * 31 + (int)(c.time * 1.3f + i * 0.71f) * 7 + 3));
                const float a = q.range(0, 6.28f), r = q.range(10, 60);
                vec3 p0 = fc + glm::normalize(fn * kPlanetR + (u * std::cos(a) + v * std::sin(a)) * r) * kPlanetR;
                const vec3 end = kMidBase + vec3(std::cos(a) * (r + 30), -3, std::sin(a) * (r + 30));
                const vec3 d0 = (end - p0) / 7.0f;
                for (int j = 0; j < 7; ++j) { const vec3 jit = q.unit() * (j < 6 ? glm::length(d0) * 0.35f : 0.0f), p1 = p0 + d0 + jit; cosmos::streak(b, eye, cosmos::seen(eye, p0).pos, cosmos::seen(eye, p1).pos, 0.55f, {0.72f, 0.80f, 1.0f}, 0.95f); p0 = p1 - jit * 0.3f; }
            }
            Rng rk(5);
            for (int i = 0; i < 24; ++i) {   // the ground lets go
                const float a = rk.range(0, 6.28f), r = rk.range(31, 60), sp = rk.range(0.4f, 1.4f), size = rk.range(0.2f, 1.1f);
                const float y = std::fmod(c.time * sp * 2 + i * 3.7f, 30.0f);
                b.rock(kMidBase + vec3(std::sin(a) * r, y - 4, std::cos(a) * r), vec3(size * k), rk.next(), Mat(M_ROCK, vec3(0.4f, 0.32f, 0.3f), 0, 1, 0.1f), 1);
            }
        }
    }
    // weather. Where the other world leans on it, it is blown open
    if (!homeGone) {
        const vec3 to = glm::normalize(fc - eye);
        const float amount = home == cosmos::LOOK_EARTH ? 0.80f : home == cosmos::LOOK_ICE ? 0.55f : home == cosmos::LOOK_LAVA ? 0.50f : 0.28f;
        cosmos::overcast(b, eye, homePos(), kPlanetR + 40, c.time * (1 + 2 * near), sky, amount, to, open > 0 ? 0.42f * open : 0.12f + 0.75f * near);
    }
    // stones that fall burning, more and more of them
    if (state == FIGHT && near > 0.12f) for (int i = 0; i < 9; ++i) {
        const float every = 7.0f - 3.5f * near, clock = c.time / every + i * 0.37f, k = (clock - std::floor(clock)) * every / 1.6f;
        if (k > 1 || i > 2 + near * 7) continue;
        Rng q((uint32_t)(i * 97 + (int)std::floor(clock) * 13 + 5));
        const float a = q.range(0, 6.28f), r = q.range(45, 130), h = q.range(70, 120);
        const vec3 end = kMidBase + vec3(std::sin(a) * r, -6, std::cos(a) * r), from = end + glm::normalize(vec3(0, 1, -0.7f)) * h, p = glm::mix(from, end, k), d = glm::normalize(end - from);
        const Seen v = cosmos::seen(eye, p), tail = cosmos::seen(eye, p - d * 26.0f);
        cosmos::streak(b, eye, tail.pos, v.pos, 1.5f * v.k, {1.0f, 0.42f, 0.12f}, 0.8f);
        cosmos::streak(b, eye, cosmos::seen(eye, p - d * 9.0f).pos, v.pos, 0.7f * v.k, {1.0f, 0.88f, 0.65f}, 1);
        b.billboard(v.pos, eye, 3.4f * v.k, D_SOFT, {1.0f, 0.7f, 0.35f}, 0.9f, 3);
    }
    if (near > 0.35f && state != END) for (int i = 0; i < 70; ++i) {   // embers and ash, drawn upwards
        const float k = (near - 0.35f) / 0.65f;
        if (i > 20 + 50 * k) break;
        Rng q(400 + i);
        const float a = q.range(0, 6.28f), r = q.range(1.5f, 15.0f), sp = q.range(0.5f, 1.6f), off = q.range(0, 12);
        const float y = std::fmod(off + c.time * sp, 12.0f), w = std::sin(c.time * 0.8f + i) * 0.6f;
        const vec3 p(eye.x + std::sin(a) * r + w, eye.y - 2.5f + y, eye.z + std::cos(a) * r - y * 0.4f), d = vec3(w * 0.1f, sp, -0.4f) * 0.06f;
        cosmos::streak(b, eye, p - d, p + d, 0.022f, i % 3 ? vec3(1.0f, 0.45f, 0.12f) : vec3(1.0f, 0.75f, 0.4f), std::min(1.0f, y * 0.5f) * (1 - y / 12) * (0.5f + 0.5f * k));
    }
    // your own world, from above
    if (eye.y > 3.5f && !homeGone) {
        cosmos::PlanetDraw d;
        d.pos = homePos() - Y * 1.6f;
        d.r = kPlanetR;
        d.look = home;
        d.hurt = std::clamp((1 - side[0].hp / 100) * 0.9f, 0.0f, 1.0f);
        d.spin = -1.19f;
        d.lying = true;
        d.relief = 0.05f;
        cosmos::planetTrue(b, d, sun);
    }
    if (side[0].shield > 0) cosmos::shield(b, eye, kMidBase - Y * 4.0f, kBase + 5, kOurs, 0.35f + 0.1f * side[0].shield, c.time);

    // ---- everything in the air
    for (const Rocket& r : rockets) {
        if (r.t > 1e8f) continue;
        const Seen v = cosmos::seen(eye, r.pos);
        const float far = glm::length(r.pos - eye);
        cosmos::missile(b, eye, v.pos, r.dir, r.size * v.k * (1 + far * 0.006f), teamCol(r.team), r.nova, c.time);
        if (r.team == 1 && far < 220) {   // a mark to aim at
            const vec3 to = glm::normalize(eye - v.pos), sd = glm::normalize(glm::cross(Y, to)), up = glm::cross(to, sd);
            const float w = 0.035f * glm::length(v.pos - eye);
            for (int k = 0; k < 4; ++k) { const vec3 o = (k & 1 ? sd : -sd) * w + (k & 2 ? up : -up) * w; cosmos::streak(b, eye, v.pos + o, v.pos + o * 0.55f, w * 0.12f, kTheirs, 1); }
        }
    }
    for (const Fx& f : fx) {
        const vec3 p = f.foe ? fc + f.pos : f.pos;
        const Seen v = f.foe ? cosmos::seenWith(eye, p, ps) : cosmos::seen(eye, p);
        cosmos::blast(b, eye, v.pos, f.t / f.life, f.size * v.k, f.col);
    }
    for (const Debris& d : debris) {
        const Seen v = cosmos::seen(eye, d.pos);
        if (glm::length(v.pos - eye) > 150) continue;
        b.rock(v.pos, vec3(d.size * v.k, d.size * v.k * 0.8f, d.size * v.k * 0.9f), (uint32_t)(d.size * 1000), Mat(M_ROCK, vec3(0.45f, 0.32f, 0.28f), 0, 1, 0.9f * d.hot), 1);
        if (d.hot > 0.05f) b.billboard(v.pos, eye, d.size * v.k * 4.5f, D_SOFT, {1.0f, 0.42f, 0.10f}, 0.6f * d.hot, 3);
    }
    if (gone) { const Seen v = cosmos::seen(eye, fc); cosmos::blast(b, eye, v.pos, std::min(0.999f, endT / 5), 110 * v.k, {1.0f, 0.5f, 0.15f}); b.billboard(v.pos, eye, 330 * v.k * smooth01(endT / 4), D_HALO, {1.0f, 0.55f, 0.3f}, 0.7f * std::max(0.0f, 1 - endT / 9), 3); }
    // ---- heroes
    for (const Champion& h : heroes) {
        const Seen v = cosmos::seen(eye, h.pos);
        RigPose p;
        const vec3 dir = glm::length(h.vel) > 2 ? h.vel : h.aimAt - h.pos + vec3(0, 0, 0.01f), aim = h.aimAt - h.pos + vec3(0, 0.01f, 0);
        const float S = 2.2f * v.k;   // larger than life, so that you can see them up there
        CharDraw d = cosmos::flyer(MODEL_HERO, h.suit, v.pos, dir, aim, h.fire > 0 || h.pushing, S, c.time, p);
        d.fuzz = 0;
        s.chars.push_back(d);
        const vec3 col = teamCol(h.team);
        b.billboard(v.pos, eye, S * 5, D_SOFT, col, 0.45f, 3);
        const vec3 fwd = glm::normalize(aim), hand = v.pos + fwd * (0.9f * S);
        if (h.fire > 0) cosmos::beam(b, eye, hand, cosmos::seen(eye, h.aimAt).pos, 0.10f * S, h.team ? vec3(1.0f, 0.25f, 0.35f) : vec3(0.35f, 0.75f, 1.0f), c.time);
        if (h.pushing) for (int i = 0; i < 5; ++i) { const float k = std::fmod(c.time * 0.8f + i * 0.2f, 1.0f); const Seen q = cosmos::seen(eye, h.pos + fwd * (3 + k * 50)); wave(b, q.pos, fwd, (4.5f + k * 20) * q.k, glm::mix(vec3(1), kGold, k), 0.75f * (1 - k)); }
        if (glm::length(h.vel) > 5) for (int i = 0; i < 6; ++i) { const vec3 q = v.pos - glm::normalize(h.vel) * (S * (0.5f + i * 0.6f)); b.billboard(q, eye, S * (0.7f - i * 0.09f), D_SOFT, col, 0.6f - i * 0.09f, 3); }
        sign(b, eye, v.pos + Y * (1.1f * S), h.name, std::clamp(0.02f * glm::length(v.pos - eye), 0.05f, 1.2f), col, 1.6f);
    }
    for (const Bot& a : bots) drawBot(a, c, s, b, 7);

    // ---- on the ground
    for (size_t i = 0; i < cells.size(); ++i) {
        const Cell& q = cells[i];
        if (q.off > 0 || glm::length(q.pos - eye) > 45) continue;
        const vec3 p = q.pos + Y * (0.06f * std::sin(c.time * 2 + i));
        b.gem(p, 0.13f, 0.34f, 6, Glow({0.35f, 0.85f, 1.0f}, 3.2f));
        b.torus(p, glm::normalize(vec3(std::sin(c.time + i), 1.5f, std::cos(c.time + i))), 0.22f, 0.010f, 20, 4, Glow(kOurs, 3));
        b.billboard(p, eye, 0.9f, D_SOFT, kOurs, 0.55f, 3);
    }
    for (int i = 0; i < kSilos; ++i) {   // a missile rises out of every silo that is ready
        const Marker& k = *m.marker("silo", i);
        const float up = silo[i] > 0 ? std::max(0.0f, 1 - silo[i] / 2.5f) : 1.0f;
        if (up > 0.01f) {
            const vec3 p = k.pos + Y * (-2.2f + 4.4f * smooth01(up));
            b.cyl(p - Y * 1.1f, p + Y * 1.5f, 0.42f, 0.42f, 16, Mat(M_PANEL, vec3(0.88f), 0.3f, 1.2f));
            b.cyl(p + Y * 1.5f, p + Y * 2.5f, 0.42f, 0.02f, 16, Mat(M_PLAIN, kOurs * 0.8f, 0.3f, 1, 0.4f), false);
            b.cyl(p + Y * 0.9f, p + Y * 1.05f, 0.43f, 0.43f, 16, Glow(kOurs, 2.4f), false);
            for (int f = 0; f < 4; ++f) { auto q = b.at(p - Y * 0.9f, f * 1.5708f + 0.4f); b.box({0, 0.2f, 0.62f}, {0.03f, 0.45f, 0.24f}, Mat(M_PLAIN, kOurs * 0.6f, 0.3f), 0.01f); }
        }
        const float smoke = silo[i] > 0 ? std::min(1.0f, silo[i] / 4) : 0.12f;
        for (int f = 0; f < 6; ++f) { const float w = std::fmod(c.time * 0.4f + f * 0.17f, 1.0f); b.billboard(k.pos + vec3(std::sin(f * 2.4f) * 1.2f, 0.8f + w * 2.2f, std::cos(f * 2.4f) * 1.2f), eye, 1.2f + w * 1.6f, D_SOFT, vec3(0.75f, 0.78f, 0.85f), 0.22f * smoke * (1 - w), 2); }
    }
    {   // the generator's heart
        const vec3 p = m.marker("core")->pos;
        const float r = 0.42f + 0.06f * gens + 0.03f * std::sin(c.time * 5);
        b.sphere(p, vec3(r), Glow({0.6f, 0.9f, 1.0f}, 3.4f), 10, 14);
        for (int i = 0; i < 2 + gens; ++i) b.torus(p, glm::normalize(vec3(std::sin(c.time * 0.9f + i * 1.3f), std::cos(c.time * 0.7f + i), std::sin(c.time * 0.5f + i * 2))), r + 0.22f + i * 0.10f, 0.018f, 32, 5, Glow(i % 2 ? kAmber : kOurs, 3));
        b.billboard(p, eye, r * 6, D_SOFT, kOurs, 0.6f, 3);
        s.lights[1] = DynLight();
        s.lights[1].pos = p;
        s.lights[1].radius = 9;
        s.lights[1].color = kOurs;
        s.lights[1].intensity = 1.6f + 0.4f * std::sin(c.time * 5);
    }
    if (!hero && glm::length(eye - m.marker("herostand")->pos) < 40) {   // the armour in the shop
        const Marker& k = *m.marker("herostand");
        RigPose p;
        CharDraw d = cosmos::stand(MODEL_HERO, c.save->suit, k.pos, k.yaw + std::sin(c.time * 0.5f) * 0.5f, 1.0f, c.time, p, &eye);
        d.fuzz = 0;
        s.chars.push_back(d);
        b.billboard(k.pos + Y * 0.7f, eye, 2.6f, D_SOFT, kGold, 0.35f, 3);
        b.torus(k.pos + Y * (0.1f + std::fmod(c.time * 0.5f, 1.2f)), Y, 0.55f, 0.012f, 30, 4, Glow(kGold, 2.6f));
    }
    for (int i = 0; i < 2; ++i) {   // guns
        const vec3 p = m.marker("turret", i)->pos;
        vec3 dir = glm::normalize(vec3(std::sin(c.time * 0.4f + i) * 0.4f, 0.75f, -1));
        if (turret == i) dir = c.hands[1].active ? c.aim(1) : c.gaze();
        else for (const Rocket& r : rockets) if (r.team == 1 && r.t < r.life && r.t > r.life * 0.5f) { dir = glm::normalize(r.pos - p); break; }
        b.sphere(p, vec3(0.26f), Mat(M_METAL, vec3(0.4f, 0.44f, 0.52f), 0.6f, 1), 8, 12);
        const vec3 sd = glm::normalize(glm::cross(dir, Y));
        for (int e = -1; e <= 1; e += 2) { b.cyl(p + sd * (0.15f * e) + dir * 0.1f, p + sd * (0.15f * e) + dir * 1.15f, 0.065f, 0.045f, 10, Mat(M_METAL, vec3(0.22f, 0.24f, 0.3f), 0.7f, 1)); b.cyl(p + sd * (0.15f * e) + dir * 1.08f, p + sd * (0.15f * e) + dir * 1.17f, 0.055f, 0.055f, 10, Glow(kAmber, 2.4f)); }
        if (turret == i && turretT > 0.06f) for (int e = -1; e <= 1; e += 2) cosmos::streak(b, eye, p + sd * (0.15f * e) + dir * 1.2f, cosmos::seen(eye, beamEnd).pos, 0.09f, kAmber, 1);
        if (turret != i && glm::length(p - eye) < 12) sign(b, eye, p + Y * 0.75f, "STAND HERE, HOLD TRIGGER", 0.09f, kAmber, 1.2f);
    }
    // ---- your own powers
    if (hero && beaming) {
        const vec3 from = c.hands[1].pos + c.aim(1) * 0.12f;
        const vec3 col = c.save->suit == 1 ? vec3(0.80f, 0.35f, 1.0f) : c.save->suit == 2 ? vec3(1.0f, 0.72f, 0.20f) : vec3(0.30f, 0.78f, 1.0f);
        cosmos::beam(b, eye, from, beaming == 1 ? cosmos::seenWith(eye, beamEnd, ps).pos : cosmos::seen(eye, beamEnd).pos, 0.055f, col, c.time);
        s.lights[2] = DynLight();
        s.lights[2].pos = from;
        s.lights[2].radius = 7;
        s.lights[2].color = col;
        s.lights[2].intensity = 2.5f;
    }
    if (hero && pushing > 0) {
        const vec3 mid = (c.hands[0].pos + c.hands[1].pos) * 0.5f, dir = glm::normalize(fc - mid);
        for (int i = 0; i < 9; ++i) { const float k = std::fmod(c.time * 0.7f + i / 9.0f, 1.0f); const Seen q = cosmos::seen(eye, mid + dir * (0.6f + k * k * gap * 0.9f)); wave(b, q.pos, dir, (0.7f + k * 46) * q.k, glm::mix(vec3(1), kGold, std::min(1.0f, k * 2)), 0.65f * (1 - k * 0.75f)); }
        for (int h = 0; h < 2; ++h) b.billboard(c.hands[h].pos + dir * 0.1f, eye, 0.5f, D_SOFT, kGold, 0.9f, 3);
        b.billboard(cosmos::seenWith(eye, fb, ps).pos, eye, 80 * ps, D_SOFT, kGold, 0.5f + 0.15f * std::sin(c.time * 9), 3);
    }
    if (hero && fly.on && glm::length(fly.vel) > 9) {   // the wind
        Rng q((uint32_t)(c.time * 30) / 3 * 7 + 1);
        const vec3 d = glm::normalize(fly.vel);
        for (int i = 0; i < 16; ++i) { const vec3 r = q.unit(), p = eye + glm::normalize(r - d * glm::dot(r, d) + vec3(1e-3f)) * q.range(1.6f, 5.0f) + d * q.range(-3, 9); cosmos::streak(b, eye, p, p - d * 1.8f, 0.02f, vec3(0.8f, 0.9f, 1.0f), 0.35f); }
        if (c.save->comfort) { const vec3 f = c.gaze(), u = c.look * Y; for (int i = -1; i <= 1; i += 2) { b.decal(eye + f * 0.19f, -f, u * (float)i, 0.80f, 0.80f, D_EDGE, vec3(0), 0.9f, 2); b.decal(eye + f * 0.19f, -f, glm::cross(u, f) * (float)i, 0.80f, 0.80f, D_EDGE, vec3(0), 0.9f, 2); } }
    }
    // ---- the state of the war: over the silos, or before the hero's eyes
    const std::string clock = state == END ? "" : state == INTRO ? "STAND BY" : closing <= 0.02f ? "MOVING APART" : clockOf(left());
    auto board = [&](const vec3& p, const vec3& x, const vec3& y, float k) {
        const vec3 n = glm::cross(x, y);
        auto bar = [&](float cx, float cy, float w, float v, const vec3& col) {
            const vec3 q[4] = {p + x * ((cx - w) * k) + y * ((cy - 0.12f) * k), p + x * ((cx + w) * k) + y * ((cy - 0.12f) * k), p + x * ((cx + w) * k) + y * ((cy + 0.12f) * k), p + x * ((cx - w) * k) + y * ((cy + 0.12f) * k)};
            b.decalQuad(q, D_PANE, col * 0.35f, 0.65f, 2, 0.2f);
            const vec3 r[4] = {q[0] + n * (0.01f * k), glm::mix(q[0], q[1], v) + n * (0.01f * k), glm::mix(q[3], q[2], v) + n * (0.01f * k), q[3] + n * (0.01f * k)};
            if (v > 0.003f) b.decalQuad(r, D_PANE, col, 0.95f, 2, 1.3f);
        };
        const vec3 z = n * (-0.02f * k), back[4] = {p - x * (5.5f * k) - y * (1.05f * k) + z, p + x * (5.5f * k) - y * (1.05f * k) + z, p + x * (5.5f * k) + y * (1.55f * k) + z, p - x * (5.5f * k) + y * (1.55f * k) + z};
        b.decalQuad(back, D_SOFT, vec3(0.004f, 0.007f, 0.014f), 0.62f, 2, 0, {0.5f, 0.5f, 0.5f, 0.5f});   // readable before a burning sky
        b.text(state == INTRO ? "" : closing > 0.02f ? "COLLISION IN" : "", p + y * (1.25f * k), x, y, 0.26f * k, kGrey, 1.0f);
        b.text(clock, p + y * (0.72f * k), x, y, (closing > 0.02f && state != INTRO ? 0.72f : 0.36f) * k, left() < 60 ? kTheirs : closing <= 0.02f ? kGreen : kAmber, 2.4f);
        b.text(kWorldNames[home], p + x * (-3.3f * k) + y * (0.42f * k), x, y, 0.30f * k, kOurs, 1.6f);
        b.text(home == foe ? std::string(kWorldNames[foe]) + " II" : std::string(kWorldNames[foe]), p + x * (3.3f * k) + y * (0.42f * k), x, y, 0.30f * k, kTheirs, 1.6f);
        bar(-3.3f, 0.0f, 1.9f, side[0].hp / 100, kOurs);
        bar(3.3f, 0.0f, 1.9f, side[1].hp / 100, kTheirs);
        b.text(std::to_string((int)std::ceil(side[0].hp)) + "%", p + x * (-3.3f * k) - y * (0.36f * k), x, y, 0.22f * k, vec3(1), 1.0f);
        b.text(std::to_string((int)std::ceil(side[1].hp)) + "%", p + x * (3.3f * k) - y * (0.36f * k), x, y, 0.22f * k, vec3(1), 1.0f);
        bar(0, -0.02f, 1.2f, std::clamp(gap / kEscape, 0.0f, 1.0f), closing > 0.02f ? kAmber : kGreen);   // how far apart; full: free
        b.text(closing > 0.02f ? "DISTANCE" : "PUSH!  FULL = SAVED", p - y * (0.36f * k), x, y, 0.17f * k, kGrey, 0.9f);
        if (!hero) b.text("YOUR ENERGY " + std::to_string((int)energy), p - y * (0.78f * k), x, y, 0.28f * k, kOurs, 1.6f);
    };
    if (state != END) {
        if (!hero || eye.y < 6) board(kMidBase + vec3(0, 9.0f, -27), X, glm::normalize(vec3(0, 1, 0.2f)), 1.9f);
        else { const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u); board(eye + f * 2.2f - u * 0.80f, r, u, 0.17f); }
    }
    if (hero && state == FIGHT) {
        const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u), p = eye + f * 2.0f + u * 0.78f;
        b.text(std::string("ARMOUR ") + std::to_string((int)std::ceil(std::max(0.0f, heroHp))) + "    NOVA " + (novaCool > 0 ? std::to_string((int)std::ceil(novaCool)) + " s" : std::string("READY (B)")), p, r, u, 0.045f, heroHp < 35 ? kTheirs : kGold, 1.4f);
        if (!fly.on) b.text("A: FLY", p - u * 0.07f, r, u, 0.05f, vec3(1), 1.4f);
        else if (pushing <= 0 && beaming == 0) b.text(fly.cruise ? "A: STOP" : "A: FLY   TRIGGER: BEAM   BOTH GRIPS: PUSH", p - u * 0.065f, r, u, 0.034f, kGrey, 1.0f);
    }
    // ---- the light of the end
    const float white = homeGone ? std::clamp(endT < 6 ? flash : (endT - 5) / 3, 0.0f, 1.0f) : flash * flash * 0.85f;
    if (white > 0.01f) { const vec3 f = c.gaze(), u = c.look * Y; whiteout(b, eye, f, u, homeGone ? vec3(1.0f, 0.75f, 0.55f) : vec3(1.0f, 0.95f, 0.88f), white * (homeGone ? 1.0f : 0.8f)); }
    if (red > 0.01f) { const vec3 f = c.gaze(), u = c.look * Y; for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.9f, 0.9f, D_EDGE, {0.9f, 0.05f, 0.02f}, red * 0.6f, 2); }
}
}  // namespace rift
