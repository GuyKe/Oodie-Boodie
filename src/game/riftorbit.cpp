// THE SANDBOX: a small deck in space with two worlds in front of it. You start incursions, watch them from the side, stop them, break
// things, or have a world sent straight at you. A match that you lose ends here as well: you see from outside what became of both.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/game.h"
#include "game/rift.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kBlue(0.30f, 0.72f, 1.0f), kRed(1.0f, 0.26f, 0.18f), kAmber(1.0f, 0.70f, 0.26f), kGreen(0.35f, 1.0f, 0.55f), kGrey(0.66f, 0.72f, 0.80f), kGold(1.0f, 0.82f, 0.40f), kViolet(0.75f, 0.42f, 1.0f);

namespace rift {
using cosmos::Seen;
static const vec3 kDeckAt(Orbit::kMid, 0, Orbit::kMid);
static vec3 lookCol(int look) { return look == cosmos::LOOK_LAVA ? vec3(1.0f, 0.5f, 0.2f) : look == cosmos::LOOK_ICE ? vec3(0.6f, 0.9f, 1.0f) : look == cosmos::LOOK_DARK ? kViolet : vec3(0.35f, 0.75f, 1.0f); }

void Orbit::boom(Ctx& c, const vec3& p, float size, const vec3& col) {
    if (fx.size() > 40) fx.erase(fx.begin());
    Fx f;
    f.pos = p;
    f.size = size;
    f.col = col;
    f.life = 0.7f + size * 0.05f;
    fx.push_back(f);
    c.sound(SND_BOOM, std::clamp(40.0f / (glm::length(p - c.head) + 12), 0.08f, 1.0f), 0.75f);
}
void Orbit::clear() {
    for (World& q : w) q = World();
    shots.clear();
    gap = kFarGap;
    rate = 0;
    crash = -1;
    doneT = 0;
}
void Orbit::spawn(Ctx& c) {
    clear();
    for (int i = 0; i < 2; ++i) { w[i].on = true; w[i].look = pick[i]; w[i].which = i; w[i].out = 0; }
    rate = 9.5f;
    c.sound(SND_SWELL, 0.9f, 0.6f);
    c.sound(SND_SPARKLE, 0.9f, 0.7f);
    c.tell("Two worlds, one collision course", 3);
}
void Orbit::sendOne(Ctx& c) {
    World& q = w[2];
    q = World();
    q.on = true;
    q.look = c.rng->i(kLooks);
    q.which = c.rng->i(2);
    q.out = 0;
    const float side = c.rng->range(-0.35f, 0.35f);
    q.pos = kDeckAt + glm::normalize(vec3(side, 0.42f, -1)) * 430.0f;
    q.vel = glm::normalize(kDeckAt + Y * 2.0f - q.pos) * 34.0f;
    c.banner("LOOK OUT", std::string(kWorldNames[q.look]) + " is coming for you", 4, kRed);
    c.sound(SND_ALARM, 0.8f);
    c.sound(SND_SWELL, 0.9f, 0.5f);
}
void Orbit::apart(Ctx& c) {
    bool any = false;
    if (w[0].on && w[1].on && crash < 0) { rate = -26; any = true; }
    if (w[2].on && w[2].age < 0) { w[2].vel = -glm::normalize(w[2].vel) * 42.0f; any = true; }
    if (!any) { c.sound(SND_BUZZ, 0.6f); c.tell("There is nothing to pull apart", 2); return; }
    flash = std::max(flash, 0.4f);
    c.sound(SND_SWELL, 1, 1.3f);
    c.sound(SND_BOOM, 0.6f, 1.4f);
}
void Orbit::breakOne(Ctx& c, int k, const vec3& hit) {
    World& q = w[k];
    if (!q.on || q.age >= 0) return;
    q.age = 0;
    q.hit = hit;
    flash = std::max(flash, 0.8f);
    c.shake = std::max(c.shake, 1.0f);
    c.sound(SND_BOOM, 1, 0.5f);
    c.sound(SND_CRACK, 1, 0.4f);
}
void Orbit::enter(Ctx& c, const Map&) {
    const int how = replay, coins = earned, a = pick[0], d = pick[1];
    *this = Orbit();
    if (how) {   // the last seconds again, from out here
        replay = how;
        earned = coins;
        for (int i = 0; i < 2; ++i) { w[i].on = true; w[i].look = i ? d : a; w[i].which = i; }
        gap = how == War::BOTH_LOST ? 16.0f : 90.0f;
        rate = how == War::BOTH_LOST ? 9.0f : 0.0f;
        flash = 1;
        c.banner("SEEN FROM ORBIT", how == War::BOTH_LOST ? "the last thing both worlds did" : "the end of your world", 5, kAmber);
        c.sound(SND_SPARKLE, 0.8f, 0.7f);
        return;
    }
    for (int i = 0; i < 2; ++i) { w[i].on = true; w[i].look = pick[i]; w[i].which = i; }
    c.banner("INCURSION SANDBOX", "the console starts and stops everything", 5, kAmber);
}
void Orbit::updateFlight(Ctx& c, const Map& m) {
    fly.delta = vec3(0);
    beaming = -1;
    pushing = 0;
    if (!hero || forge >= 2) { fly.on = fly.cruise = false; fly.vel = vec3(0); return; }
    throwCool = std::max(0.0f, throwCool - c.dt);
    if (hero == 3 && c.b) { pulling = !pulling; c.tell(pulling ? "Your grips now draw the worlds TOGETHER" : "Your grips now force the worlds APART", 3); }
    const vec3 aim = c.hands[1].active ? c.aim(1) : c.gaze();
    if (c.a && !c.uiBusy) {
        if (!fly.on) { fly.on = fly.cruise = true; fly.vel = Y * 7.0f; fly.t = 0; c.sound(SND_LAUNCH, 0.6f, 1.6f); }
        else fly.cruise = !fly.cruise;
        c.buzz(1, 0.6f);
    }
    if (!fly.on) return;
    fly.t += c.dt;
    // ---- both grips push, the right trigger burns
    const vec3 from = c.hands[1].pos + aim * 0.12f;
    if (hero != 2 && held < 0 && c.hands[0].gripping() && c.hands[1].gripping()) {
        pushing = 1;
        const float way = hero == 3 && pulling ? -1.0f : 1.0f;
        if (w[0].on && w[1].on && crash < 0) rate = std::clamp(rate - 14 * way * c.dt, -22.0f, 26.0f);
        if (w[2].on && w[2].age < 0) w[2].vel += glm::normalize(w[2].pos - c.head) * (20 * way * c.dt);
        c.buzz(-1, 0.25f);
        if ((hum -= c.dt) < 0) { hum = 0.9f; c.sound(SND_RUMBLE, 0.7f, 1.5f); }
    } else if (hero == 3 && c.pull[1]) {   // Regent throws a missile at the world he points at
        int at = -1;
        for (int i = 0; i < 2; ++i) {
            const vec3 oc = from - w[i].pos;
            const float bq = glm::dot(oc, aim);
            if (w[i].on && w[i].age < 0 && bq < 0 && bq * bq - (glm::dot(oc, oc) - kR * kR) > 0) at = i;
        }
        if (at >= 0 && throwCool <= 0 && w[1 - at].on) {
            throwCool = 2.5f;
            Shot q;
            q.by = 1 - at;
            q.from = from - w[1 - at].pos;
            q.to = glm::normalize(from - w[at].pos) * kR;
            q.life = 2.5f;
            q.harm = 35;
            q.pos = from;
            shots.push_back(q);
            c.soundAt(SND_LAUNCH, from, 1, 0.7f);
            c.buzz(1, 1);
        }
    } else if (hero == 1 && c.hands[1].shooting()) {
        beaming = 3;
        beamEnd = from + aim * 400.0f;
        float best = 1e9f;
        for (int i = 0; i < 3; ++i) {
            if (!w[i].on || w[i].age >= 0) continue;
            const vec3 o = from - w[i].pos;
            const float b = glm::dot(o, aim), q = b * b - (glm::dot(o, o) - kR * kR);
            if (q <= 0 || b >= 0 || -b - std::sqrt(q) >= best) continue;
            best = -b - std::sqrt(q);
            beaming = i;
            beamEnd = from + aim * best;
        }
        if (beaming < 3) { World& q = w[beaming]; q.hp -= 11 * c.dt; if (c.rng->chance(c.dt * 4)) boom(c, beamEnd, 5, {1.0f, 0.55f, 0.2f}); if (q.hp <= 0) breakOne(c, beaming, glm::normalize(beamEnd - q.pos)); }
        c.buzz(1, 0.3f);
        if ((hum -= c.dt) < 0) { hum = 0.42f; c.sound(SND_LASER, 0.5f, 1.0f); }
    } else hum = 0;
    const bool busy = beaming >= 0 || pushing > 0;
    const vec3 want = fly.cruise && !busy ? aim * (hero == 3 ? 46.0f : 30.0f) : vec3(0);
    fly.vel += (want - fly.vel) * std::min(1.0f, c.dt * (fly.cruise && !busy ? 1.6f : 3.0f));
    vec3 h = c.head + fly.vel * c.dt;
    if (glm::length(h - kDeckAt) > 260) h = kDeckAt + glm::normalize(h - kDeckAt) * 260.0f;
    for (const World& q : w) if (q.on && q.age < 0) { const vec3 d = h - q.pos; if (glm::length(d) < kR + 4) h = q.pos + glm::normalize(d) * (kR + 4); }
    if (xzDist(h, kDeckAt) < kDeckR + 2 && h.y > -4 && h.y < 9) {
        CastHit hit;
        const vec3 d = h - c.head;
        const float l = glm::length(d);
        if (l > 1e-5f && m.bakeWorld.raycast(c.head, d / l, l + 0.35f, hit)) { h = c.head; fly.vel *= 0.4f; }
        if (c.head.y > -0.5f && xzDist(h, kDeckAt) < kDeckR - 0.4f) {
            if (h.y < 1.0f) { h.y = 1.0f; fly.vel.y = std::max(0.0f, fly.vel.y); }
            if (fly.t > 1 && h.y < 1.4f && (!fly.cruise || aim.y < -0.25f)) { fly.on = fly.cruise = false; fly.vel = vec3(0); c.sound(SND_THUD, 0.8f, 0.8f); }
            else if (!fly.cruise && !busy && h.y < 5) h.y -= c.dt * 1.8f;
        }
    }
    fly.delta = h - c.head;
    c.head = h;
    for (HandIn& q : c.hands) q.pos += fly.delta;
}
void Orbit::panel(Ctx& c, const Map& m) {
    const Marker& k = *m.marker("console");
    if (xzDist(k.pos, c.head) > 9 || fly.on) return;
    Ui& ui = *c.ui;
    ui.begin(*c.panel, k.pos, k.yaw, 2.9f, 1.95f, "INCURSION SANDBOX", kAmber);
    for (int i = 0; i < 2; ++i) {   // which two
        const float y = 0.62f - i * 0.21f;
        ui.text(-1.33f, y - 0.01f, 0.050f, i ? "RIGHT WORLD" : "LEFT WORLD", kGrey, 1);
        for (int l = 0; l < kLooks; ++l) if (ui.button(-0.40f + l * 0.46f, y, 0.42f, 0.16f, kWorldNames[l], lookCol(l), true, pick[i] == l)) { pick[i] = l; if (w[i].on && w[i].age < 0) w[i].look = l; }
    }
    const float r0 = 0.15f, r1 = -0.09f, r2 = -0.33f, r3 = -0.57f, W = 0.86f, H = 0.19f;
    const bool pair = w[0].on && w[1].on && crash < 0 && w[0].age < 0 && w[1].age < 0;
    if (ui.button(-0.94f, r0, W, H, "START INCURSION", kAmber, true)) spawn(c);
    if (ui.button(0.0f, r0, W, H, "SEND ONE AT ME", kRed, !w[2].on)) sendOne(c);
    if (ui.button(0.94f, r0, W, H, "PULL APART", kGreen, pair || (w[2].on && w[2].age < 0))) apart(c);
    if (ui.button(-0.94f, r1, W, H, "CRASH NOW", kRed, pair)) { gap = std::min(gap, 20.0f); rate = 16; for (int i = 0; i < 2; ++i) w[i].out = 1; }
    if (ui.button(0.0f, r1, W, H, "BREAK LEFT", kViolet, w[0].on && w[0].age < 0)) breakOne(c, 0, axis());
    if (ui.button(0.94f, r1, W, H, "BREAK RIGHT", kViolet, w[1].on && w[1].age < 0)) breakOne(c, 1, -axis());
    if (ui.button(-0.94f, r2, W, H, "MISSILES", kBlue, true, missiles)) missiles = !missiles;
    if (ui.button(0.0f, r2, W, H, "HEROES", kGold, true, heroes)) heroes = !heroes;
    if (ui.button(0.94f, r2, W, H, "METEORS", kAmber, true, meteors)) meteors = !meteors;
    if (hero && ui.button(-0.94f, r3, W, H, "STOP BEING HERO", kGold, true, true)) hero = 0;
    if (!hero) ui.text(-0.94f, r3, 0.045f, "HEROES: THE PADS ->", kGold);
    if (ui.button(0.0f, r3, W, H, speed < 0.5f ? "TIME: SLOW" : speed > 1.5f ? "TIME: FAST" : "TIME: NORMAL", kBlue, true)) speed = speed < 0.5f ? 1.0f : speed > 1.5f ? 0.25f : 2.5f;
    if (ui.button(0.94f, r3, W, H, "CLEAR THE SKY", kGrey, true)) { clear(); fx.clear(); }
    ui.text(0, -0.80f, 0.045f, crash >= 0 ? "BOTH WORLDS LOST" : pair && rate > 0.1f ? "IMPACT IN " + std::to_string((int)std::ceil(gap / rate / std::max(0.01f, speed))) + " SECONDS" : pair && rate < -0.1f ? "THEY ARE SAFE" : "NOTHING IS FALLING", kGrey);
    ui.end();
}
void Orbit::update(Ctx& c, const Map& m) {
    const float dt = c.dt * speed;
    t += c.dt;
    flash = std::max(0.0f, flash - c.dt * 1.1f);
    shield = std::max(0.0f, shield - c.dt * 0.35f);
    if (!replay) {
        updateFlight(c, m);
        if (forge < 2) { updateTrial(c, m); panel(c, m); }
        if (forge == 0 && hero >= 2) for (const World& q : w) if (q.on && q.age > 1.5f) { startForge(c); break; }
        if (forge) updateForge(c, m);
        if (forge < 2 && t > 0.8f && !fly.on && through(*m.marker("back"), 1.7f, c.head)) { c.sound(SND_SPARKLE, 1, 1.1f); c.go = Z_NEXUS; return; }
    }
    for (size_t i = 0; i < fx.size();) { fx[i].t += dt; if (fx[i].t >= fx[i].life) { fx[i] = fx.back(); fx.pop_back(); } else ++i; }
    // ---- the pair
    const vec3 ax = axis();
    bool coming = false;
    for (int i = 0; i < 2; ++i) {
        if (!w[i].on) continue;
        w[i].out = std::min(1.0f, w[i].out + dt / 4.5f);
        coming |= w[i].out < 1;
        w[i].spin += dt * (i ? -0.02f : 0.025f);
        w[i].pos = mid() + ax * ((i ? 1.0f : -1.0f) * (kR + gap / 2)) + glm::normalize(mid() - kDeckAt) * (230 * (1 - smooth01(w[i].out)));
    }
    if (w[0].on && w[1].on && !coming) {
        if (crash >= 0) gap -= (gap > -kR * 0.55f ? 6.0f : 0.5f) * dt;
        else {
            gap = std::min(gap - rate * dt, 230.0f);
            if (gap > 200 && rate < 0) rate *= std::max(0.0f, 1 - dt);
            if (rate > 0.1f && gap < 60 && (sound -= c.dt) < 0) { sound = 2.2f; c.sound(SND_RUMBLE, 0.7f, 0.8f); c.shake = std::max(c.shake, 0.25f); }
            if (gap <= 0 && w[0].age < 0 && w[1].age < 0) {   // and there it is
                crash = 0;
                breakOne(c, 0, ax);
                breakOne(c, 1, -ax);
                flash = 1;
                c.shake = 2;
                c.sound(SND_RUMBLE, 1, 0.5f);
            }
        }
    }
    if (crash >= 0) crash += dt;
    for (int i = 0; i < 3; ++i) if (w[i].on && w[i].age >= 0) {
        const float was = w[i].age;
        w[i].age += dt;
        if (was < cosmos::kBurst && w[i].age >= cosmos::kBurst) { flash = std::max(flash, 0.85f); c.shake = std::max(c.shake, 1.4f); c.sound(SND_BOOM, 1, 0.42f + 0.1f * i); c.sound(SND_RUMBLE, 1, 0.6f); }
        else if ((int)(was * 1.6f) != (int)(w[i].age * 1.6f) && w[i].age < 5) { c.sound(SND_CRACK, 0.7f, 0.35f + 0.2f * c.rng->f()); c.shake = std::max(c.shake, 0.4f); }
        if (w[i].age > 26) w[i] = World();
    }
    if (crash > 26) clear();
    // ---- the one that comes for you
    if (World& q = w[2]; q.on) {
        q.out = std::min(1.0f, q.out + dt / 3.0f);
        q.spin += dt * 0.03f;
        q.pos += q.vel * dt;
        if (q.age < 0) {
            const float left = glm::length(q.pos - kDeckAt) - kR;
            if (left < 120 && glm::dot(q.vel, kDeckAt - q.pos) > 0) { c.shake = std::max(c.shake, 0.9f * (1 - left / 120)); if ((sound -= c.dt) < 0) { sound = 0.8f; c.sound(SND_RUMBLE, 0.9f, 0.7f); c.buzz(-1, 0.4f); } }
            if (left < kDeckR + 7) {   // the deck's shield holds. The world does not
                breakOne(c, 2, glm::normalize(kDeckAt - q.pos));
                q.vel = -glm::normalize(q.vel) * 1.5f;
                shield = 1;
                flash = 1;
                c.shake = 2.2f;
                c.sound(SND_ZAP, 1, 0.5f);
                c.tell("The deck's shield held. The world did not", 4);
            }
            if (left > 520) q = World();
        }
    }
    // ---- missiles, both ways
    if (missiles && w[0].on && w[1].on && w[0].age < 0 && w[1].age < 0 && !coming) for (int i = 0; i < 2; ++i) if ((next[i] -= dt) < 0) {
        next[i] = c.rng->range(0.5f, 1.6f);
        const vec3 n = i ? -ax : ax, a0 = c.rng->unit(), a1 = c.rng->unit();
        Shot q;
        q.by = i;
        q.from = glm::normalize(n * 1.1f + a0) * (kR + 0.5f);
        q.to = glm::normalize(-n * 1.3f + a1) * kR;
        q.life = 3.0f + gap * 0.018f;
        q.pos = w[i].pos + q.from;
        shots.push_back(q);
        boom(c, q.pos, 3.5f, {1.0f, 0.65f, 0.3f});
    }
    for (size_t i = 0; i < shots.size();) {
        Shot& q = shots[i];
        const World &a = w[q.by], &d = w[1 - q.by];
        q.t += dt;
        const float k = std::min(1.0f, q.t / q.life), u = 1 - k;
        const vec3 p0 = a.pos + q.from, p3 = d.pos + q.to, p1 = p0 + glm::normalize(q.from) * (12 + gap * 0.3f), p2 = p3 + glm::normalize(q.to) * (12 + gap * 0.3f);
        const vec3 p = p0 * (u * u * u) + p1 * (3 * u * u * k) + p2 * (3 * u * k * k) + p3 * (k * k * k);
        if (glm::length(p - q.pos) > 1e-4f) q.dir = glm::normalize(p - q.pos);
        q.pos = p;
        if ((q.puff -= dt) < 0) { q.puff = 0.09f; q.trail.push_back(p); if (q.trail.size() > 22) q.trail.erase(q.trail.begin()); }
        if (k < 1 && a.on && d.on && d.age < 0) { ++i; continue; }
        const int hit = 1 - q.by;
        const vec3 where = glm::normalize(q.to);
        const bool land = k >= 1 && d.on && d.age < 0;
        const float harm = q.harm;
        shots[i] = shots.back();
        shots.pop_back();
        if (land) { boom(c, p, harm > 4 ? 18.0f : 10.0f, {1.0f, 0.55f, 0.2f}); w[hit].hp -= harm; if (w[hit].hp <= 0) breakOne(c, hit, where); }
    }
    if (replay) {   // nothing to do but look
        doneT += c.dt;
        if (replay == War::WE_LOST && doneT > 1.6f) breakOne(c, 0, ax);
        if (doneT > 15.5f || (doneT > 3 && c.a)) c.go = Z_STAGE;
    }
}
void Orbit::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head, ax = axis();
    cosmos::SkyStyle sky;
    sky.gasA = {0.16f, 0.05f, 0.10f};
    sky.gasB = {0.04f, 0.06f, 0.16f};
    sky.galaxy = 0.8f;
    cosmos::sky(b, eye, c.time, sky);
    const float ps = cosmos::seen(eye, mid()).k;
    const bool pair = w[0].on && w[1].on;
    const float near = pair && crash < 0 && w[0].age < 0 && w[1].age < 0 ? smooth01(1 - gap / 80) : 0.0f;
    for (int i = 0; i < 3; ++i) {
        const World& q = w[i];
        if (!q.on) continue;
        const float k = i < 2 && q.out >= 1 ? ps : cosmos::seen(eye, q.pos).k;
        const vec3 away = glm::normalize(q.pos - eye);
        if (q.out < 1) {   // its portal
            const float open = smooth01(q.out * 5) * (1 - smooth01((q.out - 0.72f) / 0.28f));
            const vec3 to = i < 2 ? mid() + ax * ((i ? 1.0f : -1.0f) * (kR + gap / 2)) : q.pos - glm::normalize(q.vel) * 40.0f, at = i < 2 ? to + glm::normalize(to - kDeckAt) * 95.0f : to;
            const Seen v = cosmos::seen(eye, at);
            cosmos::PortalDraw p;
            const float R = kR * 1.55f * v.k;
            p.n = glm::normalize(eye - at);
            p.r = R;
            p.lift = R * 3;
            p.pos = v.pos - Y * (R * 3);
            p.power = open;
            p.mirror = false;
            p.sparks = 420;
            p.inside = {0.10f, 0.035f, 0.008f};
            cosmos::portal(b, eye, c.time, p);
            b.decal(cosmos::seenWith(eye, at - p.n * 5.0f, v.k).pos, p.n, Y, R * 5 * open, R * 5 * open, D_SOFT, {1.0f, 0.42f, 0.10f}, 0.40f * open, 3, 2);
        }
        if (q.age < 0) {
            cosmos::PlanetDraw d;
            d.pos = q.pos;
            d.r = kR;
            d.look = q.look;
            d.which = q.which;
            d.spin = q.spin;
            d.hurt = std::clamp((1 - q.hp / 100) * 0.8f + 0.25f * near, 0.0f, 1.0f);
            if (i < 2) { d.hit = i ? -ax : ax; d.scorch = near; }
            else {
                const float left = glm::length(q.pos - kDeckAt) - kR, h = glm::dot(q.vel, kDeckAt - q.pos) > 0 ? smooth01(1 - left / 150) : 0.0f;
                d.heat = h;
                d.hurt = std::max(d.hurt, h * 0.6f);
            }
            if (q.out < 1) d.halo = q.out;
            cosmos::planet(b, eye, c.time, d, sky.sun);
        } else {
            cosmos::Breaking d;
            d.pos = q.pos;
            d.r = kR;
            d.look = q.look;
            d.which = q.which;
            d.spin = q.spin;
            d.age = q.age;
            d.hit = q.hit;
            d.k = k;
            cosmos::breaking(b, eye, c.time, d, sky.sun);
            DynLight& l = s.lights[i];
            l = DynLight();
            l.pos = kDeckAt + away * 34.0f + Y * 8.0f;
            l.radius = 80;
            l.color = {1.0f, 0.45f, 0.15f};
            l.intensity = 210 * smooth01(q.age / 1.5f) * std::exp(-std::max(0.0f, q.age - cosmos::kBurst) * 0.16f) * (0.92f + 0.08f * std::sin(c.time * 21 + i));
        }
    }
    if (pair && crash < 0) cosmos::tide(b, eye, c.time, w[0].pos, kR, w[1].pos, kR, ps, near);
    if (crash >= 0) cosmos::impact(b, eye, mid(), ax, kR, ps, crash);
    for (const Shot& q : shots) {
        const Seen v = cosmos::seenWith(eye, q.pos, ps);
        const vec3 col = q.by ? kRed : kBlue;
        for (size_t i = 0; i + 1 < q.trail.size(); ++i) {
            const float old = (float)(q.trail.size() - i) / 22;
            const vec3 a = cosmos::seenWith(eye, q.trail[i], ps).pos, z = cosmos::seenWith(eye, q.trail[i + 1], ps).pos;
            cosmos::smoke(b, eye, a, z, (2.0f + 3.4f * old) * ps, glm::mix(vec3(0.95f, 0.80f, 0.68f), vec3(0.55f, 0.53f, 0.58f), std::min(1.0f, old * 2)), 0.6f * (1 - old));
            if (old < 0.35f) cosmos::streak(b, eye, a, z, 2.0f * ps, glm::mix(vec3(1.0f, 0.6f, 0.3f), col, 0.4f), 1 - old / 0.35f);
        }
        cosmos::missile(b, eye, v.pos, q.dir, 5.0f * ps, col, false, c.time);
    }
    for (const Fx& f : fx) cosmos::blast(b, eye, cosmos::seenWith(eye, f.pos, ps).pos, f.t / f.life, f.size * ps, f.col);
    if (heroes) for (int i = 0; i < 2; ++i) {   // two of them have it out, close enough to see
        const float a = c.time * 0.5f + i * 2.6f, a2 = c.time * 0.5f + (1 - i) * 2.6f;
        auto at = [&](float q, int e) { return kDeckAt + vec3(std::sin(q * 1.3f + e) * 15.0f, 9 + 4.5f * std::sin(q * 0.9f + e * 2), -27 + 7 * std::cos(q + e)); };
        const vec3 p = at(a, i), o = at(a2, 1 - i), v = at(a + 0.05f, i) - p;
        RigPose r;
        const bool fire = std::fmod(c.time + i * 1.7f, 3.4f) < 1.3f;
        CharDraw d = cosmos::flyer(MODEL_HERO, i ? 3 : 0, p, v, o - p, fire, 2.0f, c.time, r);
        d.fuzz = 0;
        s.chars.push_back(d);
        const vec3 col = i ? kRed : kBlue;
        b.billboard(p, eye, 6, D_SOFT, col, 0.4f, 3);
        if (fire) cosmos::beam(b, eye, p + glm::normalize(o - p) * 1.6f, o, 0.16f, col, c.time);
        for (int j = 1; j < 7; ++j) b.billboard(at(a - j * 0.045f, i), eye, 1.6f - j * 0.2f, D_SOFT, col, 0.5f - j * 0.07f, 3);
    }
    if (meteors) for (int i = 0; i < 12; ++i) {
        const float every = 2.6f, clock = c.time * std::max(0.25f, speed) / every + i * 0.37f, k = (clock - std::floor(clock)) * every / 1.9f;
        if (k > 1) continue;
        Rng q((uint32_t)(i * 97 + (int)std::floor(clock) * 13 + 5));
        const float x = q.range(-70, 70), y = q.range(-25, 40), z = q.range(-110, -24), lean = q.range(-0.5f, 0.5f), size = q.range(0.5f, 1.7f);
        const vec3 dir = glm::normalize(vec3(-1, -0.7f, 0.25f + lean)), p = kDeckAt + vec3(x, y, z) + dir * ((k - 0.5f) * 110);
        const Seen v = cosmos::seen(eye, p);
        b.rock(v.pos, vec3(size * v.k), (uint32_t)i * 7 + 3, Glow({1.0f, 0.42f, 0.12f}, 2.0f), 1);
        cosmos::streak(b, eye, cosmos::seen(eye, p - dir * 22.0f).pos, v.pos, size * 1.6f * v.k, {1.0f, 0.42f, 0.12f}, 0.8f);
        cosmos::streak(b, eye, cosmos::seen(eye, p - dir * 8.0f).pos, v.pos, size * 0.8f * v.k, {1.0f, 0.9f, 0.7f}, 1);
    }
    if (shield > 0.01f || (w[2].on && w[2].age < 0 && glm::length(w[2].pos - kDeckAt) < kR + 90)) cosmos::shield(b, eye, kDeckAt - Y * 1.5f, kDeckR + 3, kBlue, 0.35f + 0.65f * shield, c.time);
    if (!replay) {
        cosmos::PortalDraw p;
        p.pos = m.marker("back")->pos;
        p.n = -Z;
        p.r = 1.7f;
        p.lift = 1.2f;
        p.hot = {0.7f, 0.92f, 1.0f};
        p.cool = {0.12f, 0.5f, 1.0f};
        p.inside = {0.01f, 0.05f, 0.10f};
        p.sparks = 180;
        if (glm::length(p.pos - eye) < 40) cosmos::portal(b, eye, c.time, p);
        sign(b, eye, p.pos + Y * 3.2f, "NEXUS", 0.22f, kBlue, 2.0f);
    }
    drawForge(c, m, s, b);
    if (hero && fly.on) {
        const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u), p = eye + f * 2.0f + u * 0.78f;
        b.text(fly.cruise ? "A: STOP   -   LAND ON THE DECK TO USE THE CONSOLE" : hero == 2 ? "A: FLY   POINT AT A PIECE OF CRUST AND HOLD GRIP" : hero == 3 ? "A: FLY   GRIPS: MOVE THE WORLDS   TRIGGER ON A WORLD: MISSILE" : "A: FLY   TRIGGER: BEAM   BOTH GRIPS: PUSH", p, r, u, 0.034f, kGrey, 1.0f);
        if (beaming >= 0) cosmos::beam(b, eye, c.hands[1].pos + c.aim(1) * 0.12f, beaming < 2 ? cosmos::seenWith(eye, beamEnd, ps).pos : cosmos::seen(eye, beamEnd).pos, 0.055f, kBlue, c.time);
        if (pushing > 0) { const vec3 mid2 = (c.hands[0].pos + c.hands[1].pos) * 0.5f, dir = glm::normalize((w[2].on ? w[2].pos : mid()) - mid2); for (int i = 0; i < 9; ++i) { const float k = std::fmod(c.time * 0.7f + i / 9.0f, 1.0f); const Seen q = cosmos::seen(eye, mid2 + dir * (0.6f + k * k * 130)); b.decal(q.pos, -dir, Y, (0.7f + k * 40) * q.k, (0.7f + k * 40) * q.k, D_HALO, glm::mix(vec3(1), kGold, std::min(1.0f, k * 2)), 0.65f * (1 - k * 0.75f), 3, 2); } }
    }
    if (replay) sign(b, eye, kDeckAt + vec3(0, 6.6f, -11), (replay == War::BOTH_LOST ? std::string("BOTH WORLDS ARE GONE") : std::string("YOUR WORLD IS GONE")) + "   +" + std::to_string(earned) + " SPACECOINS", 0.42f, kAmber, 2.2f);
    const float white = flash * flash * 0.8f;
    if (white > 0.01f) whiteout(b, eye, c.gaze(), c.look * Y, {1.0f, 0.93f, 0.84f}, white);
}
}  // namespace rift
