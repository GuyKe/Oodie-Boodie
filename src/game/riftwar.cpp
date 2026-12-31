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
static constexpr float kSeen = 5.4f;   // seconds you watch your own world end from its ground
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
vec3 War::foeSiloAt(int i) const {
    const vec3 fc = foePos(), fn = glm::normalize(kMidBase - fc), u = glm::normalize(glm::cross(fn, X)), v = glm::cross(fn, u);
    const float a = i * 2.094f + 0.5f;
    return fc + glm::normalize(fn * kPlanetR + (u * std::cos(a) + v * std::sin(a)) * 17.0f) * (kPlanetR + 1);
}
vec3 War::foeGunAt(int i) const {
    const vec3 fc = foePos(), fn = glm::normalize(kMidBase - fc), u = glm::normalize(glm::cross(fn, X)), v = glm::cross(fn, u);
    const float a = i * 2.094f + 1.547f;   // between their silos, further out
    return fc + glm::normalize(fn * kPlanetR + (u * std::cos(a) + v * std::sin(a)) * 30.0f) * (kPlanetR + 1);
}
void War::down(Ctx& c, Rocket& r, float loud) {
    r.t = 1e9f;
    ++stopped;
    energy += 25;
    boom(c, r.pos, r.size * 2.4f, kAmber, false, loud);
}
bool War::buy(Ctx& c, float cost, const vec3& at) {
    if (energy < cost) { c.soundAt(SND_BUZZ, at, 0.8f); c.tell("You need " + std::to_string((int)std::ceil(cost - energy)) + " more energy", 2); return false; }
    energy -= cost;
    c.soundAt(SND_CONFIRM, at, 0.8f);
    return true;
}
bool War::launch(Ctx& c, const Map& m, int team, int from, bool nova, bool mine) {
    if (state != FIGHT || rockets.size() > 26) return false;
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
        if (foeSilo[from] > 0) return false;
        foeSilo[from] = nova ? 9.0f : 5.0f;
        r.from = foeSiloAt(from) - foeBase();
        const float a = c.rng->range(0, 6.28f), d = c.rng->range(6, kCity - 6);
        r.to = kMidBase + vec3(std::sin(a) * d, 0, std::cos(a) * d);
        CastHit h;
        if (m.bakeWorld.raycast(r.to + Y * 17.5f, -Y, 17.4f, h)) r.to.y = 17.5f - h.distance;   // whatever stands there is what it hits
        r.life = 11.0f;
        boom(c, foeSiloAt(from), nova ? 16.0f : 11.0f, {1.0f, 0.6f, 0.25f}, true, 0.10f);
    }
    r.pos = team == 0 ? r.from : foeBase() + r.from;
    rockets.push_back(r);
    ++fired[team];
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
    c.sayFor = -1;   // nobody needs a hint now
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
void War::shatter(Ctx& c, int team) {   // the picture does the rest (cosmos::breaking)
    flash = 1;
    c.shake = team ? 1.0f : 2.2f;
    c.sound(SND_BOOM, 1, team ? 0.6f : 0.45f);
    c.sound(SND_RUMBLE, 1, 0.8f);
}
void War::becomeHero(Ctx& c, int as) {
    hero = true;
    kind = as;
    pull = false;
    marked = -1;
    heroHp = 100;
    novaCool = 0;
    beaming = 0;
    turret = -1;
    for (Gun& g : guns) if (g.hand >= 0) { g.hand = -1; g.pos = g.home; }   // the armour has better ones
    if (kind == REGENT) c.banner("YOU ARE REGENT", "both grips: move the worlds (B: apart or together)  -  point at a world, trigger: throw a missile", 9, {0.95f, 0.25f, 0.3f});
    else if (kind == POLARITY) c.banner("YOU ARE POLARITY", "A to fly  -  point at their missile, pull the trigger: 100 energy sends it home", 8, kGreen);
    else c.banner("YOU ARE THE HERO", "A to fly  -  right trigger: beam  -  both grips: push", 7, kGold);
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
    side[1].nextShot = c.rng->range(2, 5);
    side[0].purse = side[1].purse = 40;
    {   // the guns lie on other roofs every time
        std::vector<int> at;
        for (int i = 0; i < m.markerCount("gun"); ++i) at.push_back(i);
        for (size_t i = at.size(); i > 1; --i) std::swap(at[i - 1], at[c.rng->i((int)i)]);
        for (size_t i = 0; i < at.size() && i < 9; ++i) { const Marker& k = *m.marker("gun", at[i]); Gun g; g.kind = (int)i % GUNS; g.home = g.pos = k.pos; g.yaw = k.yaw; guns.push_back(g); }
    }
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
    const vec3 want = fly.cruise && !busy ? aim * (kind == REGENT ? 34.0f : 21.0f) : vec3(0);
    fly.vel += (want - fly.vel) * std::min(1.0f, c.dt * (fly.cruise && !busy ? 1.9f : 3.2f));
    vec3 h = c.head + fly.vel * c.dt;
    // not further than the air goes, not into either world
    const vec3 o = h - (kMidBase + Y * 20.0f);
    if (glm::length(o) > 72) h = kMidBase + Y * 20.0f + glm::normalize(o) * 72.0f;
    { const vec3 d = h - homePos(); const float low = kPlanetR + 1.6f; if (glm::length(d) < low) h = homePos() + glm::normalize(d) * low; }
    if (state != END || how == STOPPED) { const vec3 d = h - foePos(); const float low = kPlanetR + 9; if (glm::length(d) < low) h = foePos() + glm::normalize(d) * low; }
    if (xzDist(h, kMidBase) < kCity + 2) {   // over the city: not through a roof
        CastHit hit;
        const vec3 d = h - c.head;
        const float l = glm::length(d);
        if (l > 1e-5f && m.bakeWorld.raycast(c.head, d / l, l + 0.35f, hit)) { h = c.head; fly.vel *= 0.4f; }
        if (h.y < 1.0f) { h.y = 1.0f; fly.vel.y = std::max(0.0f, fly.vel.y); }
        if (fly.t > 1.0f && h.y < 1.35f && (!fly.cruise || aim.y < -0.25f)) { fly.on = fly.cruise = false; fly.vel = vec3(0); c.sound(SND_THUD, 0.8f, 0.8f); }
        else if (!fly.cruise && !busy && h.y < 5) h.y -= c.dt * 1.8f;   // close to the ground, stopping means landing
    } else if (xzDist(h, kMidBase) < kCity + 42) h.y = std::max(h.y, 1.5f);
    fly.delta = h - c.head;
    c.head = h;
    for (HandIn& q : c.hands) q.pos += fly.delta;
}
void War::updatePowers(Ctx& c, const Map&) {
    novaCool = std::max(0.0f, novaCool - c.dt);
    teleCool = std::max(0.0f, teleCool - c.dt);
    hurtT = std::max(0.0f, hurtT - c.dt);
    beaming = 0;
    pushing = 0;
    marked = -1;
    if (!hero || state != FIGHT || c.uiBusy) return;
    heroHp = std::min(100.0f, heroHp + (hurtT > 0 ? 0 : 5) * c.dt);
    if (kind == POLARITY) { updatePolarity(c); return; }
    if (kind == REGENT) { updateRegent(c); return; }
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
            if (along > 0 && along < 170 && along < best && off < 1.4f + along * 0.05f) { best = along; beaming = 3; beamEnd = r.pos; down(c, r, 0.6f); }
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
        for (Rocket& r : rockets) if (r.team == 1 && glm::length(r.pos - c.head) < 90 && r.t < r.life) down(c, r, 0.3f);
        for (Champion& h : heroes) if (h.team == 1 && h.hp > 0 && glm::length(h.pos - c.head) < 40) { h.hp -= 40; h.vel += glm::normalize(h.pos - c.head) * 25.0f; }
        Fx f;
        f.pos = c.head + c.gaze() * 2.0f;
        f.size = 16;
        f.life = 1.1f;
        f.col = kGold;
        fx.push_back(f);
        if (glm::dot(c.gaze(), toFoe) > 0.85f && up) { dealt += 7; boom(c, foeBase(), 34, kGold, true); hurt(c, 1, 7); }
    } else if (c.b) c.tell("Nova burst in " + std::to_string((int)std::ceil(novaCool)) + " s", 1.5f);
    wornOut(c);
}
void War::wornOut(Ctx& c) {
    if (heroHp <= 0) {
        hero = false;
        armour = kArmourMend;
        told[6] = false;
        c.banner(kind == POLARITY ? "POLARITY IS DOWN" : kind == REGENT ? "REGENT HAS FALLEN" : "YOUR ARMOUR IS BROKEN", std::string(kind ? "ready again in " : "it will be mended in ") + std::to_string((int)kArmourMend) + " seconds", 5, kTheirs);
        c.sound(SND_GLASS, 1, 0.6f);
        red = 1;
    }
}
// Polarity's power: take hold of a missile of theirs and send it back to the silo it came from
void War::updatePolarity(Ctx& c) {
    const vec3 from = c.hands[1].pos, dir = c.aim(1);
    float best = 0.14f;   // how far off your pointing may be (radians, about)
    for (size_t i = 0; i < rockets.size(); ++i) {
        const Rocket& r = rockets[i];
        if (r.team != 1 || r.t >= r.life) continue;
        const float off = glm::length(glm::normalize(r.pos - from) - dir);
        if (off < best) { best = off; marked = (int)i; }
    }
    if (c.pull[1] && !(bomb.state == 2 && bomb.hand == 1)) {
        if (marked < 0) c.tell("Point at one of their missiles", 1.5f);
        else if (energy < kControlCost) { c.soundAt(SND_EMPTY, from, 0.8f); c.tell("You need 100 energy to take hold of it", 2); }
        else {
            energy -= kControlCost;
            Rocket& r = rockets[marked];
            const vec3 home = r.from;   // where it was launched, from the middle of their ground
            r.team = 0;
            r.turned = r.mine = true;
            r.doom = 2;
            r.from = r.pos;
            r.to = home;
            r.t = 0;
            r.life = 4.5f;
            r.trail.clear();
            c.soundAt(SND_ZAP, r.pos, 1.0f, 0.5f);
            c.sound(SND_SPARKLE, 0.8f, 1.4f);
            c.buzz(1, 1);
            c.tell("Yours now. Back it goes", 2);
            marked = -1;
        }
    }
    wornOut(c);
}
// Regent: moves the worlds with his mind, and once a minute throws a missile at whichever of them he points at
void War::updateRegent(Ctx& c) {
    const vec3 from = c.hands[1].pos + c.aim(1) * 0.12f, dir = c.aim(1);
    if (c.b) {
        pull = !pull;
        c.sound(SND_SELECT, 0.8f, pull ? 0.7f : 1.3f);
        c.tell(pull ? "Your grips now draw the worlds TOGETHER" : "Your grips now force the worlds APART", 3);
    }
    if (c.hands[0].gripping() && c.hands[1].gripping()) {
        pushing = 1;
        if (!pull) pushed += c.dt * 0.6f;
        if ((sound -= c.dt) < 0) { sound = 0.9f; c.sound(SND_RUMBLE, 0.8f, pull ? 0.7f : 1.5f); }
        c.buzz(-1, 0.3f);
    } else if (c.pull[1] && !(bomb.state == 2 && bomb.hand == 1)) {
        // which world is the hand on? theirs in the sky, or yours under your feet
        auto meets = [&](const vec3& centre) { const vec3 o = from - centre; const float b = glm::dot(o, dir), q = b * b - (glm::dot(o, o) - kPlanetR * kPlanetR); return q > 0 && -b - std::sqrt(q) > 0; };
        const int at = meets(foePos()) ? 1 : meets(homePos()) ? 0 : -1;
        if (at < 0) c.tell("Point at a world", 1.5f);
        else if (teleCool > 0) { c.soundAt(SND_EMPTY, from, 0.8f); c.tell("Your mind needs " + std::to_string((int)std::ceil(teleCool)) + " s more", 1.5f); }
        else {
            teleCool = kTeleWait;
            Rocket r;
            r.mine = r.turned = r.nova = true;
            r.doom = 2;
            r.size = 2.4f;
            r.life = 4.5f;
            const vec3 u = c.rng->unit();
            if (at == 1) { r.team = 0; r.from = from; r.to = glm::normalize(u + vec3(-1, -1, -1)) * 22.0f; }
            else { r.team = 1; r.from = from - foeBase(); r.to = kMidBase + vec3(u.x * 16, 0, u.z * 16); }
            r.pos = from;
            r.dir = dir;
            rockets.push_back(r);
            c.soundAt(SND_ZAP, from, 1.0f, 0.4f);
            c.sound(SND_LAUNCH, 0.9f, 0.7f);
            c.buzz(1, 1);
            c.tell(at == 1 ? "A missile out of nothing, for them" : "A missile out of nothing, for your own world", 3);
        }
    }
    wornOut(c);
}
// the bomb: the button in the middle of the square makes it, only Polarity can lift it, and it has to be thrown at their world
void War::updateBomb(Ctx& c) {
    if (state != FIGHT) { bomb = Bomb(); return; }
    const vec3 button = buttonAt(), rest = button + Y * 0.55f;
    bomb.t += c.dt;
    if (bomb.state == 0) {
        for (int h = 0; h < 2; ++h) {
            if (!c.hands[h].active || glm::length(c.hands[h].pos - button) > 0.28f || bomb.t < 1) continue;
            bomb.t = 0;
            if (energy < kBombCost) { c.soundAt(SND_BUZZ, button, 0.9f); c.tell("The bomb needs " + std::to_string((int)kBombCost) + " energy. You have " + std::to_string((int)energy), 3); break; }
            energy -= kBombCost;
            bomb.state = 1;
            bomb.pos = rest;
            c.soundAt(SND_GEN, button, 1, 0.6f);
            c.sound(SND_ALARM, 0.7f);
            c.banner("THE BOMB IS OUT", "only Polarity can lift it. Grip it, and throw it at the other world", 7, kAmber);
            c.buzz(h, 1);
        }
        return;
    }
    if (bomb.state == 1) {
        bomb.pos += (rest - bomb.pos) * std::min(1.0f, c.dt * 3);
        for (int h = 0; h < 2; ++h) {
            if (!c.grab[h] || glm::length(c.hands[h].pos - bomb.pos) > 0.6f) continue;
            if (!hero || kind != POLARITY) { c.tell("It will not move. Only Polarity can lift it", 3); c.soundAt(SND_BUZZ, bomb.pos, 0.8f); continue; }
            bomb.state = 2;
            bomb.hand = h;
            bomb.vel = vec3(0);
            bomb.last = c.hands[h].pos;
            c.grab[h] = false;
            c.soundAt(SND_PICKUP, bomb.pos, 1, 0.5f);
            c.buzz(h, 1);
            c.tell("Swing it towards the other world and let go", 4);
        }
        return;
    }
    if (bomb.state == 2) {
        if (!hero || kind != POLARITY) { bomb.state = 1; bomb.hand = -1; return; }
        const HandIn& h = c.hands[bomb.hand];
        const vec3 moved = h.pos - bomb.last - fly.delta;   // your arm's swing, not your flying
        bomb.last = h.pos;
        bomb.vel += (moved / std::max(c.dt, 1e-3f) - bomb.vel) * std::min(1.0f, c.dt * 14);
        bomb.pos = h.pos + c.aim(bomb.hand) * 0.18f;
        c.buzz(bomb.hand, 0.12f);
        if (h.gripping()) return;
        const vec3 to = glm::normalize(foePos() - bomb.pos);
        const bool swung = glm::length(bomb.vel) > 1.2f && glm::dot(glm::normalize(bomb.vel), to) > 0.45f;
        const bool aimed = glm::dot(c.aim(bomb.hand), to) > 0.8f;
        bomb.hand = -1;
        if (!swung && !aimed) { bomb.state = 1; c.tell("Throw it at the other world", 3); c.soundAt(SND_DROP, bomb.pos, 1); return; }
        bomb.state = 3;
        bomb.from = bomb.pos;
        bomb.t = 0;
        c.sound(SND_LAUNCH, 1, 0.5f);
        c.sound(SND_SWELL, 0.8f, 1.2f);
        c.banner("THE BOMB IS AWAY", "", 3, kAmber);
        return;
    }
    // on its way: nothing stops it, no gun and no shield
    const float k = std::min(1.0f, bomb.t / 3.5f);
    bomb.pos = glm::mix(bomb.from, foeBase(), k * k * 0.6f + k * 0.4f) + Y * std::sin(k * 3.14159f) * 4.0f;
    if (k < 1) return;
    bomb = Bomb();
    flash = 1;
    c.shake = std::max(c.shake, 1.5f);
    boom(c, foeBase(), 60, {1.0f, 0.85f, 0.5f}, true, 1.0f);
    c.sound(SND_BOOM, 1, 0.35f);
    dealt += side[1].hp;
    hurt(c, 1, 1000);
}
void War::updateRockets(Ctx& c, const Map& m) {
    for (float& s : silo) s = std::max(0.0f, s - c.dt);
    for (float& s : foeSilo) s = std::max(0.0f, s - c.dt);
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
        if ((r.puff -= c.dt) < 0) { r.puff = 0.13f; r.trail.push_back(p); if (r.trail.size() > 30) r.trail.erase(r.trail.begin()); }
        if (r.t < r.life) { ++i; continue; }
        const float power = r.nova ? 18.0f : r.team ? 4.0f : 5.0f;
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
        if (fires.size() > 11) fires.erase(fires.begin());
        fires.push_back({hit ? p - foePos() : p, 0, hit == 1});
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
    const float had = s.purse + (state == FIGHT ? 0.0f : 1e6f);
    float spent = 0;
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
                if (s.purse >= kMissileCost && launch(c, m, 0, a.job - 10, false, false)) { s.purse -= kMissileCost; spent += kMissileCost; a.speak(goes[c.rng->i(5)], 2.5f); }
                a.job = 0;
            }
            if (gun) {   // the gunner stays by the left gun
                const vec3 stand = kMidBase + vec3(-3.4f, 0, -5.0f), post = a.eye;
                if (xzDist(a.walk.pos, stand) > 2.4f) a.walk.route(m, m.nav.nearest(stand));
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
                    tracers.push_back({post, r.pos, kAmber, 0, 0.12f});
                    if (hit) { r.t = 1e9f; boom(c, r.pos, r.size * 2, kAmber, false, 0.5f); a.speak("Got one!", 2); }
                    break;
                }
            } else if ((a.wait -= c.dt) < 0) {
                a.wait = c.rng->range(0.4f, 1.6f);
                if (s.purse >= kMissileCost) { const int k = c.rng->i(kSilos); const Marker& w = *m.marker("silopanel", k); if (silo[k] <= 0 && a.walk.route(m, m.nav.nearest(flat(w.pos) + vec3(std::sin(w.yaw), 0, std::cos(w.yaw)) * 0.8f))) a.job = 10 + k; }
                else {
                    int best = -1;
                    float near = 1e9f;
                    for (size_t k = 0; k < cells.size() && k < (size_t)kCells; ++k) { const float d = xzDist(cells[k].pos, a.walk.pos) + (k % 3 == i % 3 ? 0 : 8); if (cells[k].off <= 0 && d < near) { near = d; best = (int)k; } }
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
    if (state == FIGHT) side[1].purse += std::max(0.0f, s.purse + spent - had) + 0.6f * c.dt;   // over there they work just as hard as here
    if (state == FIGHT && t > s.nextHero && !hero) {   // nobody took the armour: one of the robots does
        s.nextHero = t + c.rng->range(80, 110);
        bool any = false;
        for (const Champion& h : heroes) any |= h.team == 0;
        if (!any) { Champion h; h.team = 0; h.name = bots[1].name; h.suit = 0; h.pos = kMidBase + vec3(-10, 4, 3); h.goal = kMidBase + vec3(-12, 40, -20); heroes.push_back(h); c.tell(h.name + " bought the hero!", 3); c.sound(SND_LEVELUP, 0.7f, 0.8f); }
    }
}
void War::updateFoes(Ctx& c, const Map& m) {
    Side& s = side[1];
    if ((s.nextShot -= c.dt) < 0 && s.purse >= s.price) {
        const bool nova = s.price > kMissileCost;
        s.nextShot = c.rng->range(0.5f, 2.2f);
        const int from = c.rng->i(kSilos);
        if (!launch(c, m, 1, from, nova, false)) return;
        s.purse -= s.price;
        s.price = t > 60 && c.rng->chance(0.10f) ? 150.0f : kMissileCost;
        if (!told[5]) { told[5] = true; c.tell("Incoming! There are guns on the roofs: follow a ramp or a green pad up", 6); c.sound(SND_ALARM, 0.6f); }
        else if (nova) c.tell("NOVA MISSILE INCOMING", 3);
    }
    for (Rocket& r : rockets) {   // their guns go after ours on the way in: a stream of shots that you can follow, some of which find it
        if (r.team != 0 || r.t >= r.life) continue;
        const float k = r.t / r.life;
        if (k < 0.48f) continue;
        if (!r.doom) r.doom = c.rng->chance(flak * (r.nova ? 0.5f : 1.0f)) ? 1 : 2;
        const float until = r.doom == 1 ? 0.78f : 0.86f;
        int gun = 0;
        for (int i = 1; i < 3; ++i) if (glm::length(foeGunAt(i) - r.pos) < glm::length(foeGunAt(gun) - r.pos)) gun = i;
        if (k < until) {
            if ((r.fire -= c.dt) > 0) continue;
            r.fire = 0.07f;
            const vec3 from = foeGunAt(gun);
            const float wide = r.doom == 1 ? r.size * 2.5f * (until - k) / 0.30f : r.size * 3.0f;   // the ones that hit walk onto it
            tracers.push_back({from, r.pos + c.rng->unit() * wide, {1.0f, 0.90f, 0.25f}, 0, 2.2f});
            boom(c, from, 3.0f, {1.0f, 0.75f, 0.2f}, true, 0.04f);
        } else if (r.doom == 1) {
            tracers.push_back({foeGunAt(gun), r.pos, {1.0f, 0.95f, 0.5f}, 0, 3.5f});
            r.t = 1e9f;
            ++theyStopped;
            boom(c, r.pos, r.size * 5, kTheirs, true, 0.6f);
            if (r.mine) c.tell("Their guns shot your missile down", 2.5f);
        }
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
vec3 War::padThrow(const vec3& head, const vec3& roof) {
    const float g = 9.8f, up = std::max(0.5f, roof.y + 0.6f - head.y) + 2.1f, vy = std::sqrt(2 * g * up), time = vy / g + std::sqrt(2 * 2.1f / g);
    return {(roof.x - head.x) / time, vy, (roof.z - head.z) / time};
}
void War::track(Ctx& c) {
    for (size_t i = 0; i < fires.size();) { if ((fires[i].t += c.dt) > 16) fires.erase(fires.begin() + i); else ++i; }
    for (size_t i = 0; i < tracers.size();) { if ((tracers[i].t += c.dt) > 0.16f) { tracers[i] = tracers.back(); tracers.pop_back(); } else ++i; }
}
// what lies on the roofs. The grip takes one and the grip puts it down again; in between the hand is free to climb with
void War::updateGuns(Ctx& c, const Map& m) {
    static const char* const what[GUNS] = {"PULSE RIFLE: hold the trigger", "RAIL CANNON: one shot, one missile. It even reaches their world", "ROCKET LAUNCHER: fires at their world, 15 energy each"};
    if (hero) return;
    for (Gun& g : guns) {
        g.cool = std::max(0.0f, g.cool - c.dt);
        if (g.hand < 0) {
            for (int h = 0; h < 2; ++h) {
                bool full = false;
                for (const Gun& q : guns) full |= q.hand == h;
                if (full || !c.grab[h] || glm::length(c.hands[h].pos - g.pos) > 0.55f) continue;
                g.hand = h;
                c.grab[h] = false;
                c.soundAt(SND_PICKUP, g.pos, 1, 0.8f);
                c.buzz(h, 0.7f);
                c.tell(std::string(what[g.kind]) + ". Grip again to put it down", 5);
                break;
            }
            continue;
        }
        const int h = g.hand;
        if (!c.hands[h].active) continue;
        const vec3 dir = c.aim(h), from = c.hands[h].pos + dir * 0.42f;
        g.pos = c.hands[h].pos;
        if (c.grab[h]) {   // down it goes, to whatever is under it
            CastHit q;
            g.hand = -1;
            c.grab[h] = false;
            g.pos.y = m.bakeWorld.raycast(g.pos, -Y, 20, q) ? g.pos.y - q.distance + 0.16f : 0.3f;
            g.yaw = std::atan2(-dir.x, -dir.z);
            c.soundAt(SND_DROP, g.pos, 0.8f);
            continue;
        }
        if (c.uiBusy || state != FIGHT || g.cool > 0 || !(g.kind == RIFLE ? c.hands[h].shooting() : c.pull[h])) continue;
        if (g.kind == ROCKETS) {
            g.cool = 1.4f;
            if (energy < kRocketCost) { c.soundAt(SND_EMPTY, from, 0.8f); c.tell("The launcher needs 15 energy", 2); continue; }
            if (glm::dot(dir, glm::normalize(foePos() - c.head)) < 0.75f) { c.soundAt(SND_EMPTY, from, 0.8f); c.tell("Aim the launcher at the other world", 2); continue; }
            energy -= kRocketCost;
            Rocket r;
            r.from = r.pos = from;
            r.to = c.rng->unit() * 20.0f;
            r.life = 6;
            r.size = 0.7f;
            r.mine = true;
            rockets.push_back(r);
            c.soundAt(SND_LAUNCH, from, 0.9f, 1.5f);
            c.buzz(h, 1);
            continue;
        }
        const bool rail = g.kind == RAIL;
        g.cool = rail ? 1.1f : 0.13f;
        c.soundAt(rail ? SND_LASER : SND_ZAP, from, rail ? 1.0f : 0.5f, rail ? 0.6f : 1.2f + 0.1f * c.rng->f());
        c.buzz(h, rail ? 1.0f : 0.35f);
        vec3 end = from + dir * 200.0f;
        CastHit wall;
        const bool blocked = m.bakeWorld.raycast(from, dir, 120, wall);
        const float reach = blocked ? wall.distance : 230.0f;
        if (blocked) end = from + dir * wall.distance;
        bool struck = false;
        for (Rocket& r : rockets) {
            const vec3 d = r.pos - from;
            const float along = glm::dot(d, dir), off = glm::length(d - dir * along);
            if (r.team != 1 || r.t >= r.life || along < 1 || along > reach || off > 1.4f + along * (rail ? 0.055f : 0.065f)) continue;
            end = r.pos;
            struck = true;
            if (!c.rng->chance(rail ? (r.nova ? 0.6f : 1.0f) : r.nova ? 0.14f : 0.34f)) break;
            down(c, r, 0.8f);
            c.tell("Shot down!  +25 energy", 1.8f);
            break;
        }
        if (!struck) for (Champion& q : heroes) { const vec3 d = q.pos - from; const float along = glm::dot(d, dir); if (q.team == 1 && along > 0 && along < reach && glm::length(d - dir * along) < 1.4f + along * 0.05f) { q.hp -= rail ? 20.0f : 2.4f; q.stun = 0.15f; end = q.pos; struck = true; break; } }
        if (rail && !struck && !blocked) {
            const vec3 o = from - foePos();
            const float b = glm::dot(o, dir), q = b * b - (glm::dot(o, o) - kPlanetR * kPlanetR);
            if (q > 0 && b < 0) { end = from + dir * (-b - std::sqrt(q)); boom(c, end, 7, kOurs, true, 0.2f); dealt += 0.3f; hurt(c, 1, 0.3f); }
        }
        tracers.push_back({from, end, rail ? kOurs : kGreen, 0, rail ? 0.16f : 0.05f});
        if (state != FIGHT) return;
    }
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
        ui.begin(b, k.pos, k.yaw, 1.75f, c.save->regent ? 2.30f : 2.04f, "HERO SHOP", kGold);
        ui.text(0, 0.74f, 0.085f, e, kAmber, 0, 1.4f);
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
            const bool hit = ui.button(-0.20f, 0.52f, 1.25f, 0.19f, n, kGold, !hero && state == FIGHT && (!own || ready), can && !hero);
            ui.text(0.66f, own ? 0.53f : 0.545f, own ? 0.052f : 0.062f, own ? "YOURS" : std::to_string(kHeroPrice), can ? kGreen : kGrey, 0, 1.0f);
            if (!own) ui.text(0.66f, 0.485f, 0.030f, "SPACECOINS", can ? kGreen : kGrey, 0, 1.0f);
            ui.text(-0.20f, 0.395f, 0.034f, own ? "fly, burn their world, or push it away" : "yours for good. you have " + std::to_string(s.coins) + " spacecoins", kGrey);
            if (hit && !own) {
                if (s.coins < kHeroPrice) { c.soundAt(SND_BUZZ, k.pos, 0.8f); c.tell("You need " + std::to_string(kHeroPrice - s.coins) + " more spacecoins. Every incursion pays", 3); }
                else { s.coins -= kHeroPrice; s.hero = 1; c.saveWanted = true; c.soundAt(SND_COIN, k.pos, 1); becomeHero(c); }
            } else if (hit && ready) becomeHero(c);
        }
        if (Save& s = *c.save; s.regent) {   // the one nobody can buy
            const bool ready = armour <= 0;
            const std::string n = hero && kind == REGENT ? "YOU ARE REGENT" : ready ? "BECOME REGENT" : "REGENT READY IN " + std::to_string((int)std::ceil(armour));
            if (ui.button(-0.20f, -1.05f, 1.25f, 0.17f, n, {0.95f, 0.25f, 0.3f}, !hero && state == FIGHT && ready, ready && !hero)) becomeHero(c, REGENT);
            if (ui.button(0.66f, -1.05f, 0.34f, 0.09f, s.regentSkin == 1 ? "OBSIDIAN" : s.regentSkin == 2 ? "PEARL" : "CRIMSON", kGrey, true)) { s.regentSkin = (s.regentSkin + 1) % 3; c.saveWanted = true; }
        }
        {   // Polarity: dearer, and a different kind of hero
            Save& s = *c.save;
            const bool own = s.polarity > 0, ready = armour <= 0, can = own ? ready : s.coins >= kPolarPrice;
            const std::string n = hero && kind == POLARITY ? "YOU ARE POLARITY" : !own ? "BUY POLARITY" : ready ? "BECOME POLARITY" : "POLARITY READY IN " + std::to_string((int)std::ceil(armour));
            const bool hit = ui.button(-0.20f, -0.80f, 1.25f, 0.19f, n, kGreen, !hero && state == FIGHT && (!own || ready), can && !hero);
            ui.text(0.66f, own ? -0.79f : -0.775f, own ? 0.052f : 0.062f, own ? "YOURS" : std::to_string(kPolarPrice), can ? kGreen : kGrey, 0, 1.0f);
            if (!own) ui.text(0.66f, -0.835f, 0.030f, "SPACECOINS", can ? kGreen : kGrey, 0, 1.0f);
            ui.text(-0.20f, -0.925f, 0.034f, own ? "fly, turn their missiles round, lift the bomb" : "flies, turns missiles round, lifts the bomb", kGrey);
            if (own && ui.button(0.66f, -0.91f, 0.34f, 0.08f, s.polarSkin == 1 ? "GRAPHITE" : s.polarSkin == 2 ? "IVORY" : "VERDIGRIS", kGrey, true)) { s.polarSkin = (s.polarSkin + 1) % 3; c.saveWanted = true; }
            if (hit && !own) {
                if (s.coins < kPolarPrice) { c.soundAt(SND_BUZZ, k.pos, 0.8f); c.tell("You need " + std::to_string(kPolarPrice - s.coins) + " more spacecoins. Every incursion pays", 3); }
                else { s.coins -= kPolarPrice; s.polarity = 1; c.saveWanted = true; c.soundAt(SND_COIN, k.pos, 1); becomeHero(c, POLARITY); }
            } else if (hit && ready) becomeHero(c, POLARITY);
        }
        if (row(0.19f, side[0].shield > 0 ? "SHIELD: " + std::to_string((int)std::ceil(side[0].shield)) + " HITS LEFT" : "PLANET SHIELD", "takes the next three missiles", kShieldCost, side[0].shield <= 0, kOurs)) { side[0].shield = 3; c.sound(SND_SWELL, 0.7f, 1.4f); }
        if (row(-0.14f, gens < 4 ? "GENERATOR  " + std::to_string(gens) + "/4" : std::string("GENERATOR: FULL"), "more energy for you, every second", kGenCost, gens < 4, kGreen)) { ++gens; c.sound(SND_GEN, 0.8f); }
        if (row(-0.47f, "REPAIR THE PLANET", "gives your world 15 health back", kRepairCost, side[0].hp < 99, {1.0f, 0.5f, 0.6f})) { side[0].hp = std::min(100.0f, side[0].hp + 15); c.sound(SND_LEVELUP, 0.7f, 1.2f); }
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
    track(c);
    updateGuns(c, m);
    for (int i = 0; i < m.markerCount("pad") && !fly.on; ++i) {   // green plates throw you onto the roof beside them
        const vec3 p = m.marker("pad", i)->pos, to = m.marker("padto", i)->pos;
        if (xzDist(p, c.head) > 0.75f || c.head.y - p.y > 1.4f || padT > 0) continue;
        padT = 1.2f;
        c.ev->push_back({GameEvent::Launch, 0, padThrow(c.head, to)});
        c.sound(SND_LAUNCH, 0.6f, 1.8f);
        c.buzz(-1, 0.9f);
    }
    padT = std::max(0.0f, padT - c.dt);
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
        if (t > kIntro) { gap = kGap; state = FIGHT; c.sound(SND_GO, 0.9f); c.tell("Find a gun on the roofs, launch missiles from the silos on the square, or become the hero.", 8); }
        panels(c, m);
        return;
    }
    if (state == END) {
        endT += c.dt;
        updateCrew(c, m);
        updateHeroes(c, m);
        if (how == STOPPED) { gap += (4 + endT * 9) * c.dt; }
        else if (how == BOTH_LOST || how == WE_LOST) {
            if (how == BOTH_LOST) gap -= 7.0f * c.dt;   // they go on, into each other
            c.shake = std::max(c.shake, 1.0f + 0.8f * std::min(1.0f, endT / 3));
            if ((sound -= c.dt) < 0) { sound = 0.8f; c.sound(SND_RUMBLE, 1, 0.55f + 0.2f * c.rng->f()); c.sound(c.rng->chance(0.5f) ? SND_CRACK : SND_BOOM, 0.8f, 0.4f + 0.2f * c.rng->f()); c.buzz(-1, 0.8f); }
            if (endT > kSeen) { c.go = Z_ORBIT; return; }   // the rest is seen from outside
        } else if (how == WE_WON && endT - c.dt < cosmos::kBurst && endT >= cosmos::kBurst) { flash = 1; c.shake = 1.2f; c.sound(SND_BOOM, 1, 0.45f); }
        if (endT > 12) c.go = Z_STAGE;
        return;
    }
    if (broke >= 0) { const int k = broke; broke = -1; side[k].hp = 0.01f; hurt(c, k, 1); return; }
    // ---- energy
    energy += (4.0f + 2.5f * gens) * (hero && kind == REGENT ? 2.0f : 1.0f) * c.dt;
    for (Cell& q : cells) {
        if (q.off > 0) { q.off -= c.dt; continue; }
        float d = xzDist(q.pos, c.head) - 0.15f;
        for (const HandIn& h : c.hands) if (h.active) d = std::min(d, glm::length(h.pos - q.pos));
        if (d < 0.5f && c.head.y < 3) { q.off = 13; energy += hero && kind == REGENT ? 50 : 25; c.soundAt(SND_PICKUP, q.pos, 0.7f, 1.3f); c.soundAt(SND_ZAP, q.pos, 0.3f, 1.8f); c.buzz(-1, 0.4f); }
    }
    armour = std::max(0.0f, armour - c.dt);
    if (!told[6] && !hero && (c.save->hero ? armour <= 0 : t > kIntro + 14 && c.save->coins >= kHeroPrice)) { told[6] = true; c.tell(c.save->hero ? "Your armour is ready! The shop is on the left" : "You can afford the hero! The shop is on the left", 5); c.sound(SND_QUEST, 0.7f); }
    // ---- the guns: stand at one, aim, hold the trigger
    turret = -1;
    if (!hero && !c.uiBusy) for (int i = 0; i < 2; ++i) {
        if (xzDist(m.marker("turret", i)->pos, c.head) > 1.7f || std::fabs(m.marker("turret", i)->pos.y - c.head.y) > 1.6f) continue;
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
                down(c, r, 0.8f);
                c.tell("Shot down!  +25 energy", 1.8f);
                break;
            }
            for (Champion& q : heroes) { const vec3 d = q.pos - c.head; const float along = glm::dot(d, dir); if (q.team == 1 && along > 0 && glm::length(d - dir * along) < 1.5f + along * 0.05f) { q.hp -= 3; q.stun = 0.15f; beamEnd = q.pos; } }
        }
    }
    updatePowers(c, m);
    updateRockets(c, m);
    updateBomb(c);
    if (state == FIGHT) updateCrew(c, m);
    if (state == FIGHT) updateFoes(c, m);
    if (state == FIGHT) updateHeroes(c, m);
    if (state != FIGHT) return;
    // ---- the two worlds
    float push = pushing > 0 ? (hero && kind == REGENT ? (pull ? -2.2f : 2.0f) : 1.25f) : 0.0f;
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
    // the sky is drawn nearer and smaller than it is. What flies between here and the other world has to stay in front of it
    const float sky1 = std::max(1.0f, glm::length(fc - eye) - kPlanetR), sky2 = ps * sky1, sky0 = std::min(40.0f, sky2 * 0.5f);
    auto air = [&](const vec3& p) {
        const float d = glm::length(p - eye);
        return cosmos::seenWith(eye, p, d < sky0 ? 1.0f : d > sky1 ? ps : (sky0 + (d - sky0) * (sky2 - sky0) / (sky1 - sky0)) / d);
    };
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
            s.lights[3].radius = 110;
            s.lights[3].color = {1.0f, 0.50f, 0.18f};
            s.lights[3].intensity = 420 * open * (0.92f + 0.08f * std::sin(c.time * 23));
        } else if (near > 0.3f) {
            s.lights[3] = DynLight();
            s.lights[3].pos = kMidBase + vec3(0, 26, -26);
            s.lights[3].radius = 110;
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
        for (int i = 0; i < kSilos; ++i) {   // their silos: as busy as yours
            const vec3 at = foeSiloAt(i), n = glm::normalize(at - fc);
            const Seen e = cosmos::seenWith(eye, at, ps);
            const float up = foeSilo[i] > 0 ? std::max(0.0f, 1 - foeSilo[i] / 2.5f) : 1.0f, hot = foeSilo[i] > 0 ? std::min(1.0f, foeSilo[i] / 5) : 0.0f;
            b.billboard(e.pos, eye, 6.5f * ps, D_SOFT, kTheirs, 0.55f + 0.45f * std::sin(c.time * 3 + i * 2), 3);   // the warning lights round them
            b.cyl(cosmos::seenWith(eye, at - n * 1.5f, ps).pos, cosmos::seenWith(eye, at + n * 1.0f, ps).pos, 3.4f * ps, 2.6f * ps, 14, Mat(M_CONCRETE, vec3(0.5f, 0.46f, 0.46f), 0, 1, 0.12f));
            b.torus(cosmos::seenWith(eye, at + n * 1.1f, ps).pos, n, 2.0f * ps, 0.22f * ps, 20, 4, Glow(kTheirs, 2.8f));
            if (up > 0.02f) {   // the next one, on its rails
                const vec3 q = at + n * (-3.0f + 5.5f * smooth01(up));
                b.cyl(cosmos::seenWith(eye, q, ps).pos, cosmos::seenWith(eye, q + n * 3.4f, ps).pos, 0.8f * ps, 0.8f * ps, 10, Mat(M_PANEL, vec3(0.88f), 0.3f, 1.2f, 0.15f));
                b.cyl(cosmos::seenWith(eye, q + n * 3.4f, ps).pos, cosmos::seenWith(eye, q + n * 5.4f, ps).pos, 0.8f * ps, 0.05f * ps, 10, Glow(kTheirs, 1.8f), false);
            }
            if (hot > 0) for (int f = 0; f < 7; ++f) { const float w = std::fmod(c.time * 0.5f + f * 0.143f, 1.0f); b.billboard(cosmos::seenWith(eye, at + n * (2 + w * 16) + (u * std::sin(f * 2.4f) + v * std::cos(f * 2.4f)) * (1 + 4 * w), ps).pos, eye, (5 + w * 10) * ps, D_SOFT, glm::mix(vec3(1.0f, 0.6f, 0.25f), vec3(0.5f, 0.45f, 0.45f), std::min(1.0f, w * 2)), 0.55f * hot * (1 - w), 3); }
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
                const float a = rk.range(0, 6.28f), r = rk.range(12, kCity + 20), sp = rk.range(0.4f, 1.4f), size = rk.range(0.2f, 1.1f);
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
        const float a = q.range(0, 6.28f), r = q.range(kCity + 10, 140), h = q.range(70, 120);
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
    if (side[0].shield > 0) cosmos::shield(b, eye, kMidBase - Y * 6.0f, kCity + 4, kOurs, 0.35f + 0.1f * side[0].shield, c.time);

    // ---- everything in the air
    for (const Rocket& r : rockets) {
        if (r.t > 1e8f) continue;
        const Seen v = air(r.pos);
        const float far = glm::length(r.pos - eye);
        for (size_t i = 0; i + 1 < r.trail.size(); ++i) {   // smoke hangs where it flew
            const float old = (float)(r.trail.size() - i) / 30;
            const Seen s0 = air(r.trail[i]), s1 = air(r.trail[i + 1]);
            const float wide = r.size * (1.6f + 4.6f * old) * s0.k * (1 + far * 0.008f);
            cosmos::smoke(b, eye, s0.pos, s1.pos, wide, glm::mix(vec3(1.0f, 0.93f, 0.86f), vec3(0.46f, 0.43f, 0.46f), std::min(1.0f, old * 1.6f)), 0.95f * (1 - old * old));
            if (old < 0.3f) cosmos::streak(b, eye, s0.pos, s1.pos, wide * 0.6f, {1.0f, 0.55f, 0.2f}, 1 - old / 0.3f);
        }
        cosmos::missile(b, eye, v.pos, r.dir, r.size * 1.5f * v.k * (1 + far * 0.010f), teamCol(r.team), r.nova, c.time);
        if (r.team == 1 && far < 220) {   // a mark to aim at
            const vec3 to = glm::normalize(eye - v.pos), sd = glm::normalize(glm::cross(Y, to)), up = glm::cross(to, sd);
            const float w = 0.045f * glm::length(v.pos - eye);
            for (int k = 0; k < 4; ++k) { const vec3 o = (k & 1 ? sd : -sd) * w + (k & 2 ? up : -up) * w; cosmos::streak(b, eye, v.pos + o, v.pos + o * 0.55f, w * 0.22f, kTheirs, 1); }
        }
    }
    for (const Fx& f : fx) {
        const vec3 p = f.foe ? fc + f.pos : f.pos;
        const Seen v = f.foe ? cosmos::seenWith(eye, p, ps) : air(p);
        cosmos::blast(b, eye, v.pos, f.t / f.life, f.size * v.k, f.col);
    }
    for (const Fire& f : fires) {   // burning where one came down
        const vec3 p = f.foe ? fc + f.pos : f.pos, up = f.foe ? glm::normalize(f.pos) : Y;
        const float q = f.foe ? ps : air(p).k, S = f.foe ? 7.0f : 1.0f, fade = std::min(1.0f, (16 - f.t) / 5);
        if (f.foe && gone) continue;
        for (int i = 0; i < 5; ++i) { const float w = std::fmod(c.time * 1.1f + i * 0.2f, 1.0f); b.billboard(cosmos::seenWith(eye, p + up * (S * (0.15f + 1.3f * w)) + vec3(std::sin(i * 2.4f + c.time), 0, std::cos(i * 2.4f)) * (S * 0.35f), q).pos, eye, S * q * (1.1f - 0.7f * w), D_SOFT, glm::mix(vec3(1.0f, 0.75f, 0.35f), vec3(1.0f, 0.22f, 0.04f), w), 0.9f * (1 - w) * fade, 3); }
        for (int i = 0; i < 4; ++i) { const float w = std::fmod(c.time * 0.22f + i * 0.25f, 1.0f); b.billboard(cosmos::seenWith(eye, p + up * (S * (1.2f + 6.0f * w)) + vec3(1.4f * w * S, 0, 0), q).pos, eye, S * q * (1.2f + 3.2f * w), D_SOFT, vec3(0.10f, 0.09f, 0.09f), 0.45f * (1 - w) * std::min(1.0f, w * 5) * fade, 2); }
    }
    for (const Shot& q : tracers) {
        const float k = 1 - q.t / 0.16f;
        const Seen v = air(q.b);
        cosmos::streak(b, eye, air(q.a).pos, v.pos, q.w, q.col, k);
        cosmos::streak(b, eye, air(q.a).pos, v.pos, q.w * 0.35f, vec3(1), k);
        b.billboard(v.pos, eye, q.w * 9, D_SOFT, q.col, k, 3);
    }
    // ---- the end of a world, or of two
    if (gone || homeGone) {
        const vec3 at = homePos() + kSkyDir * (kPlanetR + gap * 0.5f);
        if (gone) {
            cosmos::Breaking w;
            w.pos = fc;
            w.r = kPlanetR;
            w.look = foe;
            w.which = 1;
            w.spin = 2.6f + c.time * 0.002f;
            w.age = endT;
            w.hit = how == BOTH_LOST ? -kSkyDir : fn;
            w.through = &sky;
            w.k = ps;
            cosmos::breaking(b, eye, c.time, w, sun);
        }
        if (homeGone) {
            cosmos::Breaking w;
            w.pos = homePos();
            w.r = kPlanetR;
            w.look = home;
            w.spin = -1.19f;
            w.lying = w.hollow = true;
            w.age = endT * 1.25f;
            w.hit = kSkyDir;
            w.spare = 0.80f;   // the plate under your feet
            w.through = &sky;
            cosmos::breaking(b, eye, c.time, w, sun);
            Rng g(31);
            for (int i = 0; i < 16; ++i) {   // and in the streets the ground opens
                const float a = g.range(0, 6.28f), d = g.range(7, kCity - 8), at0 = g.range(0.2f, 3.2f), high = g.range(9, 24), age = endT - at0;
                if (age < 0) continue;
                const vec3 p = kMidBase + vec3(std::sin(a) * d, 0, std::cos(a) * d);
                b.billboard(p + Y * 0.6f, eye, 7, D_SOFT, {1.0f, 0.40f, 0.10f}, 0.8f, 3);
                for (int j = 0; j < 9; ++j) {
                    const float q = std::fmod(age * 0.9f + j * 0.111f, 1.0f), y = high * 4 * q * (1 - q), side = q * (1.5f + j * 0.35f);
                    if (age * 0.9f + j * 0.111f < 1.0f && q < j * 0.111f) continue;
                    const vec3 o(std::sin(j * 2.4f + i) * side, y, std::cos(j * 2.4f + i) * side);
                    cosmos::streak(b, eye, p + o * 0.93f, p + o, 0.7f, glm::mix(vec3(1.0f, 0.85f, 0.45f), vec3(1.0f, 0.25f, 0.04f), q), 1);
                    if (j % 3 == 0) b.rock(p + o, vec3(0.35f + 0.1f * (j % 4)), (uint32_t)(i * 9 + j), Glow({1.0f, 0.36f, 0.08f}, 2.2f), 1);
                }
            }
            s.lights[3] = DynLight();
            s.lights[3].pos = kMidBase + vec3(0, 22, -20);
            s.lights[3].radius = 100;
            s.lights[3].color = {1.0f, 0.38f, 0.10f};
            s.lights[3].intensity = 700 * smooth01(endT / 2) * (0.85f + 0.15f * std::sin(c.time * 17));
        }
        if (how == BOTH_LOST) cosmos::impact(b, eye, at, kSkyDir, kPlanetR, ps, endT);
    }
    // ---- heroes
    for (const Champion& h : heroes) {
        const Seen v = air(h.pos);
        RigPose p;
        const vec3 dir = glm::length(h.vel) > 2 ? h.vel : h.aimAt - h.pos + vec3(0, 0, 0.01f), aim = h.aimAt - h.pos + vec3(0, 0.01f, 0);
        const float S = 2.2f * v.k;   // larger than life, so that you can see them up there
        CharDraw d = cosmos::flyer(MODEL_HERO, h.suit, v.pos, dir, aim, h.fire > 0 || h.pushing, S, c.time, p);
        d.fuzz = 0;
        s.chars.push_back(d);
        const vec3 col = teamCol(h.team);
        b.billboard(v.pos, eye, S * 5, D_SOFT, col, 0.45f, 3);
        const vec3 fwd = glm::normalize(aim), hand = v.pos + fwd * (0.9f * S);
        if (h.fire > 0) cosmos::beam(b, eye, hand, air(h.aimAt).pos, 0.10f * S, h.team ? vec3(1.0f, 0.25f, 0.35f) : vec3(0.35f, 0.75f, 1.0f), c.time);
        if (h.pushing) for (int i = 0; i < 5; ++i) { const float k = std::fmod(c.time * 0.8f + i * 0.2f, 1.0f); const Seen q = air(h.pos + fwd * (3 + k * 50)); wave(b, q.pos, fwd, (4.5f + k * 20) * q.k, glm::mix(vec3(1), kGold, k), 0.75f * (1 - k)); }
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
        // and beside it, the other one
        const vec3 q = k.pos + vec3(std::sin(k.yaw), 0, std::cos(k.yaw)) * 1.15f + vec3(std::cos(k.yaw), 0, -std::sin(k.yaw)) * 0.55f;   // in front of the armour, clear of the panel
        b.cyl({q.x, 0, q.z}, {q.x, q.y, q.z}, 0.42f, 0.36f, 20, Mat(M_METAL, vec3(0.20f, 0.24f, 0.28f), 0.6f, 1));
        b.torus({q.x, q.y, q.z}, Y, 0.37f, 0.015f, 28, 4, Glow(kGreen, 2.4f));
        RigPose p2;
        CharDraw d2 = cosmos::stand(MODEL_POLARITY, c.save->polarSkin, q, k.yaw + std::sin(c.time * 0.5f + 2) * 0.5f, 1.0f, c.time, p2, &eye);
        d2.fuzz = 0;
        s.chars.push_back(d2);
        b.billboard(q + Y * 0.7f, eye, 2.2f, D_SOFT, kGreen, 0.28f, 3);
        if (glm::length(eye - q) < 9) sign(b, eye, q + Y * 1.55f, "POLARITY", 0.10f, kGreen, 1.5f);
    }
    // the button in the middle of the square, and the bomb
    {
        const vec3 at = buttonAt();
        const bool ready = energy >= kBombCost && bomb.state == 0;
        const float press = bomb.state ? 0.05f : 0.0f;
        b.cyl({at.x, 0, at.z}, {at.x, at.y - 0.12f, at.z}, 0.30f, 0.22f, 16, Mat(M_METAL, vec3(0.25f, 0.27f, 0.33f), 0.7f, 1));
        b.cyl({at.x, at.y - 0.12f, at.z}, {at.x, at.y - 0.08f, at.z}, 0.26f, 0.26f, 20, Glow(kAmber, 1.6f));
        b.cyl({at.x, at.y - 0.08f, at.z}, {at.x, at.y - press, at.z}, 0.18f, 0.16f, 20, Glow({1.0f, 0.10f, 0.06f}, ready ? 2.6f + std::sin(c.time * 5) : 1.2f));
        if (glm::length(eye - at) < 16 && bomb.state == 0) {
            sign(b, eye, at + Y * 0.40f, "BOMB  -  " + std::to_string((int)kBombCost) + " ENERGY", 0.065f, ready ? kGreen : kAmber, 1.6f);
            sign(b, eye, at + Y * 0.30f, "only Polarity can lift it", 0.042f, vec3(0.8f), 1.2f);
        }
        // theirs, in the middle of their ground
        const Seen t = air(foeBase());
        if (state != END) b.billboard(t.pos, eye, 3.0f * t.k + 0.4f, D_SOFT, {1.0f, 0.15f, 0.08f}, 0.55f + 0.35f * std::sin(c.time * 4), 3);
    }
    if (bomb.state) {
        const bool far = bomb.state == 3;
        const Seen v = far ? air(bomb.pos) : Seen{bomb.pos, 1.0f};
        const float r = (far ? 0.9f : 0.14f) * v.k;
        b.sphere(v.pos, vec3(r), Mat(M_METAL, vec3(0.10f, 0.10f, 0.13f), 0.8f, 1), 12, 16);
        const float beat = 0.5f + 0.5f * std::sin(c.time * (far ? 22.0f : 8.0f));
        for (int i = 0; i < 3; ++i) b.torus(v.pos, i == 0 ? Y : i == 1 ? X : Z, r * 1.04f, r * 0.07f, 24, 4, Glow({1.0f, 0.25f + 0.3f * beat, 0.08f}, 2.0f + beat));
        b.billboard(v.pos, eye, r * (5.0f + 2.0f * beat), D_SOFT, {1.0f, 0.45f, 0.15f}, 0.55f, 3);
        if (bomb.state == 1) cosmos::streak(b, eye, bomb.pos, bomb.pos + Y * 12.0f, 0.18f, kAmber, 0.5f);
        if (bomb.state == 1 && glm::length(eye - bomb.pos) < 10) sign(b, eye, bomb.pos + Y * 0.27f, hero && kind == POLARITY ? "GRIP TO LIFT IT" : "TOO HEAVY FOR YOU", 0.05f, kAmber, 1.5f);
        if (far) for (int i = 1; i < 14; ++i) { const float k = std::max(0.0f, std::min(1.0f, bomb.t / 3.5f) - i * 0.018f); const Seen q = air(glm::mix(bomb.from, foeBase(), k * k * 0.6f + k * 0.4f) + Y * std::sin(k * 3.14159f) * 4.0f); b.billboard(q.pos, eye, r * (4.0f - i * 0.22f), D_SOFT, {1.0f, 0.5f, 0.2f}, 0.6f * (1 - i / 14.0f), 3); }
    }
    // what Polarity is about to take hold of, and what he already has
    for (size_t i = 0; i < rockets.size(); ++i) {
        const Rocket& r = rockets[i];
        if (r.t >= r.life || !(r.turned || (hero && kind == POLARITY && (int)i == marked))) continue;
        const Seen v = air(r.pos);
        const float size = r.size * 3.2f * v.k * (1 + glm::length(r.pos - eye) * 0.008f);
        for (int j = 0; j < 2; ++j) b.decal(v.pos, glm::normalize(eye - v.pos), glm::normalize(vec3(std::sin(c.time * 3 + j * 1.57f), std::cos(c.time * 3 + j * 1.57f), 0)), size * (1 + 0.25f * j), size * (1 + 0.25f * j), D_HALO, r.turned ? vec3(0.3f, 1.0f, 0.8f) : energy >= kControlCost ? kGreen : kGrey, 0.9f, 3, 2);
    }
    for (int i = 0; i < 2; ++i) {   // guns
        const vec3 p = m.marker("turret", i)->pos;
        vec3 dir = glm::normalize(vec3(std::sin(c.time * 0.4f + i) * 0.4f, 0.75f, -1));
        if (turret == i) dir = c.hands[1].active ? c.aim(1) : c.gaze();
        else for (const Rocket& r : rockets) if (r.team == 1 && r.t < r.life && r.t > r.life * 0.5f) { dir = glm::normalize(r.pos - p); break; }
        b.sphere(p, vec3(0.26f), Mat(M_METAL, vec3(0.4f, 0.44f, 0.52f), 0.6f, 1), 8, 12);
        const vec3 sd = glm::normalize(glm::cross(dir, Y));
        for (int e = -1; e <= 1; e += 2) { b.cyl(p + sd * (0.15f * e) + dir * 0.1f, p + sd * (0.15f * e) + dir * 1.15f, 0.065f, 0.045f, 10, Mat(M_METAL, vec3(0.22f, 0.24f, 0.3f), 0.7f, 1)); b.cyl(p + sd * (0.15f * e) + dir * 1.08f, p + sd * (0.15f * e) + dir * 1.17f, 0.055f, 0.055f, 10, Glow(kAmber, 2.4f)); }
        if (turret == i && turretT > 0.06f) for (int e = -1; e <= 1; e += 2) cosmos::streak(b, eye, p + sd * (0.15f * e) + dir * 1.2f, air(beamEnd).pos, 0.09f, kAmber, 1);
        if (turret != i && glm::length(p - eye) < 12) sign(b, eye, p + Y * 0.75f, "STAND HERE, HOLD TRIGGER", 0.09f, kAmber, 1.2f);
    }
    for (const Gun& g : guns) {   // the ones you can carry
        const bool held = g.hand >= 0;
        const float far = glm::length(g.pos - eye);
        const vec3 col = g.kind == RIFLE ? kGreen : g.kind == RAIL ? kOurs : kAmber;
        if (hero) continue;
        if (!held) {   // a thin light over the roof says: here
            b.billboard(g.pos, eye, 1.1f, D_SOFT, col, 0.6f, 3);
            cosmos::streak(b, eye, g.pos, g.pos + Y * 16.0f, 0.22f + far * 0.004f, col, 0.55f + 0.2f * std::sin(c.time * 2 + g.home.x));
            if (far < 7) sign(b, eye, g.pos + Y * 0.45f, g.kind == RIFLE ? "PULSE RIFLE  -  GRIP" : g.kind == RAIL ? "RAIL CANNON  -  GRIP" : "ROCKET LAUNCHER  -  GRIP", 0.08f, col, 1.4f);
            if (far > 45) continue;
        }
        const glm::mat4 at = held ? glm::translate(glm::mat4(1), c.hands[g.hand].pos) * glm::mat4_cast(c.hands[g.hand].rot) * glm::rotate(glm::mat4(1), -0.336f, X) * glm::translate(glm::mat4(1), vec3(0, 0.02f, -0.10f)) * glm::scale(glm::mat4(1), vec3(1.7f)) : glm::translate(glm::mat4(1), g.pos + Y * (g.pos == g.home ? 0.05f * std::sin(c.time * 1.5f + g.home.z) : 0.0f)) * glm::rotate(glm::mat4(1), g.yaw + (g.pos == g.home ? c.time * 0.6f : 0.0f), Y) * glm::scale(glm::mat4(1), vec3(1.7f));
        auto q = b.with(at);
        const Mat steel(M_METAL, vec3(0.30f, 0.33f, 0.40f), 0.7f, 0.6f), pale(M_PANEL, vec3(0.80f, 0.82f, 0.86f), 0.4f, 0.5f);
        const float kick = g.cool > 0 && held ? std::min(0.06f, g.cool * 0.08f) : 0.0f;
        auto k = b.at({0, 0, kick});
        b.box({0, -0.07f, 0.03f}, {0.018f, 0.055f, 0.026f}, steel, 0.008f);   // the grip
        if (g.kind == RIFLE) {
            b.box({0, 0.012f, -0.08f}, {0.030f, 0.036f, 0.15f}, pale, 0.012f);
            b.cyl({0, 0.018f, -0.22f}, {0, 0.018f, -0.42f}, 0.016f, 0.013f, 10, steel);
            for (int i = 0; i < 3; ++i) b.torus({0, 0.018f, -0.26f - i * 0.05f}, Z, 0.024f, 0.006f, 14, 4, Glow(col, 3));
            b.box({0, 0.055f, -0.06f}, {0.008f, 0.010f, 0.07f}, steel, 0.003f);
        } else if (g.kind == RAIL) {
            b.box({0, 0.010f, -0.02f}, {0.034f, 0.042f, 0.12f}, steel, 0.012f);
            for (int e = -1; e <= 1; e += 2) b.box({0, 0.012f + e * 0.022f, -0.34f}, {0.014f, 0.008f, 0.24f}, pale, 0.004f);
            b.box({0, 0.012f, -0.34f}, {0.005f, 0.006f, 0.23f}, Glow(g.cool > 0 && held ? kTheirs : col, 3.2f), 0);
            b.cyl({0, 0.075f, -0.06f}, {0, 0.075f, 0.08f}, 0.018f, 0.018f, 10, steel);
            b.box({0, 0.045f, 0.12f}, {0.022f, 0.050f, 0.05f}, pale, 0.01f);
        } else {
            b.cyl({0, 0.045f, 0.20f}, {0, 0.045f, -0.36f}, 0.062f, 0.062f, 14, Mat(M_METAL, vec3(0.34f, 0.40f, 0.30f), 0.4f, 0.8f));
            b.torus({0, 0.045f, -0.36f}, Z, 0.066f, 0.012f, 18, 5, Glow(col, 2.8f));
            b.torus({0, 0.045f, 0.20f}, Z, 0.066f, 0.010f, 18, 5, steel);
            b.cyl({0, 0.045f, -0.36f}, {0, 0.045f, -0.44f}, 0.045f, 0.0f, 12, Glow(kTheirs, 2.0f), false);
            b.box({0, 0.12f, -0.10f}, {0.012f, 0.02f, 0.04f}, pale, 0.004f);
        }
    }
    for (int i = 0; i < m.markerCount("pad"); ++i) {
        const vec3 p = m.marker("pad", i)->pos;
        if (glm::length(p - eye) > 40) continue;
        for (int k = 0; k < 3; ++k) { const float w = std::fmod(c.time * 0.9f + k / 3.0f, 1.0f); b.torus(p + Y * (0.1f + w * 1.1f), Y, 0.60f - 0.15f * w, 0.012f, 24, 4, Glow(kGreen, 2.4f * (1 - w) + 0.6f)); }
        b.billboard(p + Y * 0.3f, eye, 1.6f, D_SOFT, kGreen, 0.35f, 3);
    }
    // ---- your own powers
    if (hero && beaming) {
        const vec3 from = c.hands[1].pos + c.aim(1) * 0.12f;
        const vec3 col = c.save->suit == 1 ? vec3(0.80f, 0.35f, 1.0f) : c.save->suit == 2 ? vec3(1.0f, 0.72f, 0.20f) : vec3(0.30f, 0.78f, 1.0f);
        cosmos::beam(b, eye, from, beaming == 1 ? cosmos::seenWith(eye, beamEnd, ps).pos : air(beamEnd).pos, 0.055f, col, c.time);
        s.lights[2] = DynLight();
        s.lights[2].pos = from;
        s.lights[2].radius = 7;
        s.lights[2].color = col;
        s.lights[2].intensity = 2.5f;
    }
    if (hero && pushing > 0) {
        const vec3 mid = (c.hands[0].pos + c.hands[1].pos) * 0.5f, dir = glm::normalize(fc - mid);
        for (int i = 0; i < 9; ++i) { const float k = std::fmod(c.time * 0.7f + i / 9.0f, 1.0f); const Seen q = air(mid + dir * (0.6f + k * k * gap * 0.9f)); wave(b, q.pos, dir, (0.7f + k * 46) * q.k, glm::mix(vec3(1), kGold, std::min(1.0f, k * 2)), 0.65f * (1 - k * 0.75f)); }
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
        if (!hero || eye.y < 6) { board(kMidBase + vec3(0, 9.0f, -27), X, glm::normalize(vec3(0, 1, 0.2f)), 1.9f); if (eye.z > kBaseMid + 22) board(kMidBase + vec3(0, 7.4f, 25.0f), X, Y, 0.85f); }   // and one at the end of the street you start in
        else { const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u); board(eye + f * 2.2f - u * 0.80f, r, u, 0.17f); }
    }
    if (hero && state == FIGHT) {
        const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u), p = eye + f * 2.0f + u * 0.78f;
        b.text(std::string("ARMOUR ") + std::to_string((int)std::ceil(std::max(0.0f, heroHp))) + (kind == REGENT ? "    MIND " + (teleCool > 0 ? std::to_string((int)std::ceil(teleCool)) + " s" : std::string("READY")) + "    ENERGY " + std::to_string((int)energy) : kind == POLARITY ? "    ENERGY " + std::to_string((int)energy) : "    NOVA " + (novaCool > 0 ? std::to_string((int)std::ceil(novaCool)) + " s" : std::string("READY (B)"))), p, r, u, 0.045f, heroHp < 35 ? kTheirs : kind == POLARITY ? kGreen : kind == REGENT ? vec3(1.0f, 0.4f, 0.45f) : kGold, 1.4f);
        if (!fly.on) b.text("A: FLY", p - u * 0.07f, r, u, 0.05f, vec3(1), 1.4f);
        else if (pushing <= 0 && beaming == 0) b.text(fly.cruise ? "A: STOP" : kind == REGENT ? (pull ? "A: FLY   BOTH GRIPS: PULL TOGETHER   TRIGGER ON A WORLD: MISSILE   B: PUSH" : "A: FLY   BOTH GRIPS: PUSH APART   TRIGGER ON A WORLD: MISSILE   B: PULL") : kind == POLARITY ? "A: FLY   TRIGGER ON A MISSILE: SEND IT BACK (100)" : "A: FLY   TRIGGER: BEAM   BOTH GRIPS: PUSH", p - u * 0.065f, r, u, 0.034f, kGrey, 1.0f);
    }
    // ---- the light of the end
    const float white = homeGone ? std::clamp(std::max(flash * flash, (endT - kSeen + 1.1f) / 0.9f), 0.0f, 1.0f) : flash * flash * 0.85f;
    if (white > 0.01f) { const vec3 f = c.gaze(), u = c.look * Y; whiteout(b, eye, f, u, homeGone ? vec3(1.0f, 0.75f, 0.55f) : vec3(1.0f, 0.95f, 0.88f), white * (homeGone ? 1.0f : 0.8f)); }
    if (red > 0.01f) { const vec3 f = c.gaze(), u = c.look * Y; for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.9f, 0.9f, D_EDGE, {0.9f, 0.05f, 0.02f}, red * 0.6f, 2); }
}
}  // namespace rift
