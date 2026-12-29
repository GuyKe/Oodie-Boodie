// CURSED KNUCKLES: three masters on a temple in the clouds.   SPIRIT APES: a free for all with an ape of light at your side.
// SIX SHINY STONES: a glove, six powers and one snap.   FRUIT ISLES: strange fruit, bandits, and something with three heads.
#include <algorithm>
#include <cmath>

#include "game/party.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static void dash(Ctx& c, const vec3& v) { c.ev->push_back({GameEvent::Launch, 0, v, 1}); }
static void meter(Builder& b, const Ctx& c, float k, const vec3& col, float hp) {   // two bars that ride on the left arm
    const HandIn& h = c.hands[0];
    if (!h.active) return;
    const vec3 p = h.pos + Y * 0.13f;
    bar(b, c.head, p, 0.18f, 0.018f, hp, {0.35f, 1.0f, 0.45f});
    bar(b, c.head, p - Y * 0.034f, 0.18f, 0.018f, k, col);
}
static void flame(Builder& b, const vec3& p, float s, float t, const vec3& hot, const vec3& cool) {
    for (int i = 0; i < 5; ++i) { const float k = std::fmod(t * 1.6f + i * 0.2f, 1.0f); b.sphere(p + vec3(std::sin(t * 5 + i * 2) * 0.12f, k * 0.9f, std::cos(t * 4 + i * 3) * 0.12f) * s, vec3(0.20f * s * (1 - k)), Glow(glm::mix(hot, cool, k), 3.5f), 5, 7); }
}
static void clawLight(Builder& b, const vec3& a, const vec3& e, const vec3& col, Rng& g, float w = 0.012f) {   // a bolt of lightning
    vec3 p = a;
    for (int i = 1; i <= 6; ++i) { vec3 q = glm::mix(a, e, i / 6.0f); if (i < 6) q += g.unit() * (0.07f * glm::length(e - a)); b.cyl(p, q, w, w, 4, Glow(col, 6), false); p = q; }
}

// ============================================================================================== CURSED KNUCKLES
struct Knuckles : More {
    Brawl f;
    int round = 0, boss = -1;
    float energy = 0, domain = 0, charge = 0, squeeze = 0, dashT = 0, nextT = 0, blinkT = 3, beam = 0, clock = 0;
    vec3 beamAt{0}, beamDir{0, 0, 1};
    static constexpr float kMid = 13;
    struct Master { const char* name; const char* says; float hp, scale, speed, dmg; bool ranged; int fur; vec3 tint, col; };
    static const Master& master(int i) {
        static const Master m[3] = {{"BOULDER TOBU", "Tobu hits. Tobu hits again.", 170, 1.5f, 1.5f, 12, false, 2, {2.6f, 1.9f, 1.5f}, {1.0f, 0.55f, 0.2f}},
                                    {"WHISPER WREN", "You will not see me twice in one place.", 190, 1.15f, 2.0f, 9, true, 3, {2.0f, 2.4f, 2.8f}, {0.35f, 0.8f, 1.0f}},
                                    {"MOJO, KING OF CURSES", "Kneel, little one. Or be flat.", 330, 2.1f, 1.7f, 16, false, 1, {1.7f, 1.0f, 1.3f}, {1.0f, 0.15f, 0.35f}}};
        return m[i];
    }
    int tune() const override { return MUS_ARENA; }
    void call(Ctx& c, const Map& m) {
        const Master& q = master(round);
        Foe& e = f.add(m, {kMid, 0, kMid - 6}, q.hp, q.scale);
        e.speed = q.speed; e.dmg = q.dmg; e.ranged = q.ranged; e.fur = q.fur; e.tint = q.tint; e.col = q.col; e.name = q.name; e.boss = true; e.every = round == 1 ? 1.0f : 1.5f; e.hat = round == 2 ? 4 : 0; e.stun = 1.5f;
        boss = e.id;
        blinkT = 3;
        c.banner(q.name, q.says, 3.5f, q.col);
        c.sound(SND_BELL, 1, 0.6f);
        c.soundAt(SND_ROAR, e.mid(), 0.7f, 1.2f - 0.2f * round);
    }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Knuckles();
        id = keep;
        call(c, m);
        c.tell("Slap to fill the blue bar. Right trigger: sparks. Left trigger: dash. Palms together, then open them: the great blast.", 11);
    }
    void update(Ctx& c, const Map& m) override {
        if (over(c, m)) { f.update(c, m); return; }
        clock += c.dt;
        dashT = std::max(0.0f, dashT - c.dt);
        beam = std::max(0.0f, beam - c.dt);
        const float mul = domain > 0 ? 2.0f : 1.0f;
        if (f.slap(c, 7 * mul)) energy = std::min(100.0f, energy + 7);
        if (click(c, 1) && energy >= 4) { energy -= 4; f.shoot(c, 1, 14, 6 * mul, 0.05f, {0.35f, 0.75f, 1.0f}); c.sound(SND_SHOT, 0.35f, 1.8f); }
        if (click(c, 0) && dashT <= 0) { dashT = 1.2f; vec3 d = aimOf(c.hands[0]); d.y = std::clamp(d.y, 0.0f, 0.5f) + 0.25f; dash(c, glm::normalize(d) * 5.5f); f.shield = std::max(f.shield, 0.35f); f.ring(flat(c.head) + Y * 0.1f, {0.5f, 0.8f, 1.0f}, 1.5f); c.sound(SND_SWELL, 0.3f, 2); }
        // the great blast: hands close together charge it, opening them lets it go
        const bool both = c.hands[0].active && c.hands[1].active;
        const float gap = both ? glm::length(c.hands[0].pos - c.hands[1].pos) : 9;
        if (gap < 0.24f && energy >= 30) { if (charge == 0) c.sound(SND_HUM, 0.6f, 1.5f); charge = std::min(1.0f, charge + c.dt * 1.3f); }
        else if (charge > 0 && gap >= 0.24f) {
            if (charge > 0.6f && energy >= 30) {
                energy -= 30;
                beam = 0.5f;
                beamAt = both ? (c.hands[0].pos + c.hands[1].pos) * 0.5f : c.head;
                const vec3 d = both ? aimOf(c.hands[0]) + aimOf(c.hands[1]) : c.forward();
                beamDir = glm::length(d) > 0.5f && glm::dot(d, c.forward()) > 0 ? glm::normalize(d) : c.forward();
                for (Foe& e : f.foes) { const vec3 q = e.mid() - beamAt; const float l = glm::dot(q, beamDir); if (l > 0 && l < 20 && glm::length(q - beamDir * l) < 0.9f + 0.4f * e.scale) { f.hurt(c, e, 38 * mul, beamAt, -1, 6); if (!e.boss || round < 2) e.stun = std::max(e.stun, 0.8f); f.ring(e.mid(), {0.8f, 0.4f, 1.0f}, 2.5f); } }
                c.sound(SND_SHOTGUN, 1, 0.6f);
                c.sound(SND_RUMBLE, 0.8f, 1.4f);
                c.buzz(-1, 1);
            }
            charge = 0;
        }
        // your own world
        const bool all = both && c.hands[0].shooting() && c.hands[1].shooting() && c.hands[0].gripping() && c.hands[1].gripping();
        squeeze = all && energy >= 100 ? squeeze + c.dt : 0;
        if (squeeze > 0.4f) { squeeze = 0; energy = 0; domain = 8; f.frozen = 3.5f; f.shield = 3.5f; c.banner("BANANA VOID", "your world, your rules", 2.5f, {0.8f, 0.5f, 1.0f}); c.sound(SND_SWELL, 1, 0.7f); c.sound(SND_BELL, 1, 0.4f); }
        domain = std::max(0.0f, domain - c.dt);
        f.update(c, m);
        if (f.hp <= 0) { lose(c, "FLATTENED", "the clouds catch you. Try again!"); return; }
        if (nextT > 0) { if ((nextT -= c.dt) <= 0) { ++round; call(c, m); } return; }
        Foe* e = nullptr;
        for (Foe& q : f.foes) if (q.id == boss) e = &q;
        if (!e) {
            for (Foe& q : f.foes) q.hp = 0;
            if (round == 2) { win(c, "THE CURSE IS LIFTED!", 250, std::max(1, (int)clock), false); return; }
            nextT = 3;
            f.hp = std::min(f.full, f.hp + 45);
            energy = std::min(100.0f, energy + 25);
            c.banner("DEFEATED!", round == 0 ? "the next one is quicker" : "the last one is the worst", 2.6f, {1.0f, 0.85f, 0.3f});
            c.coins(30);
            c.sound(SND_LEVELUP);
            return;
        }
        if ((blinkT -= c.dt) > 0 || e->stun > 0 || f.frozen > 0) return;
        if (round == 0) { blinkT = 5.5f; if (xzDist(e->w.pos, c.head) < 3.6f) { f.ring(e->w.pos + Y * 0.1f, e->col, 4); if (c.head.y < 0.95f && xzDist(e->w.pos, c.head) < 3) f.hurtMe(c, 8, e->id); c.soundAt(SND_THUD, e->w.pos, 1, 0.6f); c.buzz(-1, 0.8f); } }   // stamps: jump!
        else if (round == 1) {
            blinkT = c.rng->range(2.2f, 3.4f);
            f.sparks(c, e->mid(), e->col, 14);
            const float a = c.rng->range(0, 6.28f), r = c.rng->range(3, 6);
            e->w.pos = flat(m.nav.nearest(flat(c.head) + vec3(std::cos(a) * r, 0, std::sin(a) * r)));
            e->w.path.clear();
            f.sparks(c, e->mid(), e->col, 14);
            c.soundAt(SND_WHISPER, e->mid(), 1, 1.3f);
        } else {
            blinkT = 7;
            if (f.alive(1) < 4) for (int i = 0; i < 2; ++i) { const vec3 at = e->w.pos + vec3(i ? 1.6f : -1.6f, 0, 0.8f); Foe& s = f.add(m, at, 16, 0.65f); s.kind = 1; s.col = {0.75f, 0.1f, 0.5f}; s.speed = 1.9f; s.dmg = 5; for (Foe& q : f.foes) if (q.id == boss) e = &q; f.sparks(c, at + Y * 0.4f, {0.8f, 0.1f, 0.5f}, 10); }
            c.soundAt(SND_GROWL, e->mid(), 1, 0.6f);
        }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time, v = std::min(1.0f, domain);
        daylight(s, {kMid, 0, kMid}, glm::mix(vec3(0.75f, 0.75f, 1.0f), vec3(1.0f, 0.6f, 1.2f), v), 6);
        sky(b, c.head, glm::mix(vec3(0.05f, 0.06f, 0.20f), vec3(0.35f, 0.02f, 0.45f), v), glm::mix(vec3(0.55f, 0.30f, 0.75f), vec3(1.6f, 0.5f, 1.3f), v), {0.12f, 0.08f, 0.25f}, 1);
        const vec3 moon = c.head + glm::normalize(vec3(0.35f, 0.42f, -1)) * 140.0f;
        b.sphere(moon, vec3(17), Glow(v > 0 ? vec3(0.1f, 0.0f, 0.15f) : vec3(1.0f, 0.92f, 0.78f), 2.3f), 12, 22);
        if (v > 0) { b.torus(moon, glm::normalize(c.head - moon), 19, 1.2f, 44, 6, Glow({1.0f, 0.6f, 1.0f}, 5)); for (int i = 0; i < 14; ++i) { const float a = i * 0.449f + t * 0.5f; banana(b, c.head + vec3(std::cos(a) * 11, 3 + 2 * std::sin(i * 2.0f + t), std::sin(a) * 11), 1.6f, {1.0f, 0.8f, 0.3f}, 3, a + t); } }
        clouds(b, c.head, t, {0.40f, 0.34f, 0.62f}, 9, -4);
        f.draw(c, m, s, b);
        for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f + 0.39f; flame(b, {kMid + std::cos(a) * 9.6f, 1.05f, kMid + std::sin(a) * 9.6f}, 0.75f, t + i, {0.5f, 0.8f, 1.0f}, {0.35f, 0.2f, 1.0f}); }
        for (const HandIn& h : c.hands) if (h.active && energy > 4) for (int i = 0; i < 3; ++i) { const float a = t * 9 + i * 2.1f; b.billboard(h.pos + vec3(std::cos(a), std::sin(a * 1.3f), std::sin(a)) * 0.05f, c.head, 0.10f + 0.08f * energy / 100, D_SOFT, domain > 0 ? vec3(1.0f, 0.5f, 1.0f) : vec3(0.3f, 0.6f, 1.0f), 0.5f, 3); }
        if (charge > 0) { const vec3 p = (c.hands[0].pos + c.hands[1].pos) * 0.5f + c.forward() * 0.12f; b.sphere(p, vec3(0.03f + 0.08f * charge), Glow({0.8f, 0.45f, 1.0f}, 5), 8, 12); b.billboard(p, c.head, 0.6f * charge, D_SOFT, {0.7f, 0.3f, 1.0f}, 0.9f, 3); if (charge >= 0.6f) b.torus(p, c.forward(), 0.16f, 0.008f, 24, 5, Glow(vec3(1), 5)); }
        if (beam > 0) { const float k = beam / 0.5f; b.cyl(beamAt + beamDir * 0.3f, beamAt + beamDir * 20.0f, 0.10f * k, 0.55f * k, 14, Glow({0.75f, 0.35f, 1.0f}, 6), false); b.cyl(beamAt + beamDir * 0.3f, beamAt + beamDir * 20.0f, 0.05f * k, 0.28f * k, 10, Glow(vec3(1), 7), false); for (int i = 1; i < 9; ++i) b.torus(beamAt + beamDir * (i * 2.0f), beamDir, (0.3f + 0.08f * i) * (1.4f - k * 0.6f), 0.03f * k, 22, 5, Glow({0.9f, 0.7f, 1.0f}, 5)); }
        meter(b, c, energy / 100, energy >= 100 ? vec3(1.0f, 0.5f, 1.0f) : vec3(0.35f, 0.65f, 1.0f), f.hp / f.full);
        if (energy >= 100 && !phase && std::fmod(t, 1.0f) < 0.7f) sign(b, c.head, c.hands[0].pos + Y * 0.19f, "SQUEEZE EVERYTHING!", 0.022f, {1.0f, 0.6f, 1.0f}, 2.5f);
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string((int)f.hp) + " HP"; small = "MASTER " + std::to_string(round + 1) + " OF 3   ENERGY " + std::to_string((int)energy); }
    std::string objective() const override { return std::string("Beat ") + master(round).name; }
    bool tense() const override { return round == 2; }
    void bot(Ctx& c, const Map& m) override { f.bot(c, m, 3.0f); }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        f = Brawl();
        round = which == 0 ? 0 : 2;
        call(c, m);
        Foe& e = f.foes[0];
        e.w.pos = {kMid, 0, kMid - (which == 9 ? 1.6f : 2.6f)};
        e.w.yaw = 0;
        e.stun = 0;
        e.wind = which ? 0.3f : 0;
        head = {kMid + 0.3f, 0.75f, kMid + 1.9f};
        at = {kMid, which == 9 ? 1.5f : 1.3f, kMid - 3};
        energy = 100;
        c.hands[0].pos = head + vec3(-0.30f, -0.22f, -0.5f);
        c.hands[1].pos = head + vec3(0.36f, -0.12f, -0.55f);
        if (which) { beam = 0.4f; beamAt = c.hands[1].pos; beamDir = glm::normalize(e.mid() + X * 0.3f - beamAt); }
        if (which == 2) domain = 5;
        c.cardFor = 0;
    }
};
void buildKnuckles(Map& m) {
    outdoors(m, "Cursed Knuckles", "knuckles", 26, 311);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 mid(13, 0, 13);
    slab(b, -60, -60, 86, 86, -9, {0.30f, 0.26f, 0.50f}, 1.7f);
    for (int i = 0; i < 60; ++i) { const float a = g.range(0, 6.28f), r = g.range(17, 60), k = g.range(3, 7); b.sphere(mid + vec3(std::cos(a) * r, -8.0f + g.range(-1, 2), std::sin(a) * r), {k, k * 0.45f, k}, paint(vec3(0.48f, 0.42f, 0.72f) * g.range(0.8f, 1.15f), 1.9f), 6, 10); }
    for (int i = 0; i < 13; ++i) for (int j = 0; j < 13; ++j) { const float sh = g.range(0.80f, 1.0f); block(b, {i * 2.0f + 1, -0.10f, j * 2.0f + 1}, {0.985f, 0.11f, 0.985f}, vec3(0.42f, 0.43f, 0.58f) * sh, M_CONCRETE, 0.6f, false); }
    for (const float r : {3.0f, 3.25f, 7.8f}) b.torus(mid + Y * 0.012f, Y, r, 0.035f, 64, 4, paint({0.95f, 0.35f, 0.45f}, 2));
    for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f, q = a + 0.3927f; const vec3 d(std::cos(a), 0, std::sin(a)), e(std::cos(q), 0, std::sin(q)); b.box(mid + d * 5.4f + Y * 0.012f, {0.05f, 0.004f, 0.05f}, paint({0.95f, 0.35f, 0.45f}, 2), 0); b.cyl(mid + e * 3.2f + Y * 0.012f, mid + e * 7.8f + Y * 0.012f, 0.02f, 0.02f, 4, paint({0.95f, 0.35f, 0.45f}, 2), false); }
    for (int i = 0; i < 8; ++i) {   // stone bowls with blue fire
        const float a = i * 0.7854f + 0.39f;
        const vec3 p = mid + vec3(std::cos(a), 0, std::sin(a)) * 9.6f;
        b.lathe(p, {{0.30f, 0}, {0.32f, 0.10f}, {0.12f, 0.18f}, {0.10f, 0.70f}, {0.34f, 0.95f}, {0.38f, 1.05f}, {0.30f, 1.06f}, {0.05f, 0.98f}}, 12, paint({0.38f, 0.38f, 0.52f}, 2));
        b.cbox(p + Y * 0.5f, {0.22f, 0.5f, 0.22f});
        m.lampAt(p + Y * 1.7f, {0.35f, 0.55f, 1.0f}, 4, 8);
    }
    for (int e = 0; e < 4; ++e) {   // four gates
        const float a = e * 1.5708f;
        auto q = b.at(mid + vec3(std::sin(a), 0, std::cos(a)) * 12.0f, a);
        const vec3 red(0.85f, 0.18f, 0.20f), dark(0.16f, 0.12f, 0.22f);
        for (int k = -1; k <= 1; k += 2) { b.solid({k * 1.9f, 1.9f, 0}, {0.17f, 1.9f, 0.17f}, paint(red, 2.1f)); b.box({k * 1.9f, 0.15f, 0}, {0.26f, 0.15f, 0.26f}, paint(dark, 2), 0.03f); }
        b.box({0, 3.05f, 0}, {2.35f, 0.11f, 0.12f}, paint(red, 2.1f), 0.02f);
        for (int k = -4; k <= 4; ++k) b.box({k * 0.62f, 3.95f + 0.018f * k * k, 0}, {0.32f, 0.13f, 0.26f}, paint(k % 2 ? dark : dark * 1.3f, 2), 0.03f);
        b.box({0, 3.72f, 0}, {2.5f, 0.09f, 0.16f}, paint(red, 2.1f), 0.02f);
        banana(b, {0, 3.40f, 0.10f}, 0.42f, {1.0f, 0.82f, 0.25f}, 2.6f, 1.57f);
        for (int k = -3; k <= 3; ++k) b.quad({k * 0.45f - 0.07f, 2.45f, 0.13f}, {k * 0.45f + 0.07f, 2.45f, 0.13f}, {k * 0.45f + 0.07f, 2.92f, 0.13f}, {k * 0.45f - 0.07f, 2.92f, 0.13f}, paint({0.95f, 0.93f, 0.85f}, 2));   // paper charms
    }
    for (int i = 0; i < 9; ++i) { const float a = i * 0.698f + 0.2f, r = g.range(28, 48), k = g.range(3, 6); const vec3 p = mid + vec3(std::cos(a) * r, g.range(-9, -5), std::sin(a) * r); b.rock(p, {k, k * 1.6f, k}, 90 + i, paint({0.26f, 0.24f, 0.42f}, 1.8f)); for (int q = 0; q < 3; ++q) { const float w = k * (0.75f - 0.18f * q); b.box(p + Y * (k * 1.5f + q * 1.5f), {w, 0.55f, w}, paint({0.62f, 0.22f, 0.30f}, 1.8f), 0.05f); b.box(p + Y * (k * 1.5f + q * 1.5f + 0.65f), {w * 1.3f, 0.12f, w * 1.3f}, paint({0.14f, 0.10f, 0.20f}, 1.9f), 0.04f); } }
    m.mark("spawn", mid + Z * 4.5f, 3.14159f);
    lamps(m, 26, {0.7f, 0.72f, 1.0f}, 4);
    m.finish();
}
More* makeKnuckles() { return new Knuckles(); }

// ============================================================================================== SPIRIT APES
struct Spirit : More {
    static constexpr float kSize = 34;
    static constexpr int kIdols = 5, kGoal = 10;
    struct Kind { const char* name; const char* how; vec3 col; };
    static const Kind& kind(int k) {
        static const Kind q[4] = {{"THE DRUMMER", "Hold right trigger: a hundred fists. Left: shock wave", {1.0f, 0.75f, 0.2f}}, {"THE CLOCK", "Right: thrown gears. Left: TIME STOPS", {0.45f, 0.8f, 1.0f}},
                                  {"THE BOMB", "Right: fruit bombs. Left: everything near you goes up", {1.0f, 0.35f, 0.25f}}, {"THE MAGNET", "Right: pull them in and slap. Left: throw them all off", {0.8f, 0.4f, 1.0f}}};
        return q[k];
    }
    Brawl f;
    int mine = -1, deaths = 0;
    float special = 0, fireT = 0, dead = 0, lungeT = 0, clock = 0;
    vec3 lunge{0};
    struct Idol { vec3 pos{0}; float back = 0; } idol[kIdols];
    int tune() const override { return MUS_ARENA; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Spirit();
        id = keep;
        f.respawn = 3.5f;
        static const char* const names[5] = {"JOBO", "KIKA", "DIOBO", "ROLO", "PUCCA"};
        for (int i = 0; i < 5; ++i) {
            const float a = i * 1.05f - 2.1f;
            Foe& e = f.add(m, {kSize / 2 + std::sin(a) * 10, 0, kSize / 2 - std::cos(a) * 10}, 34, 1.0f);
            e.team = i + 1;
            e.name = names[i];
            e.col = kind(i % 4).col;
            e.dmg = 7;
            e.speed = 1.7f;
            e.ranged = i % 2 == 1;
            e.fur = i + 1;
            e.hat = i;
            e.stun = 3;
        }
        for (int i = 0; i < kIdols; ++i) idol[i].pos = m.marker("idol", i)->pos;
        c.banner("SPIRIT APES", "first to ten knock-outs", 4, {1.0f, 0.75f, 0.3f});
        c.tell("Slap the glowing mask in front of you to wake a spirit", 8);
    }
    void take(Ctx& c, int k) { mine = k; special = 0; c.banner(kind(k).name, "fights at your side", 2.6f, kind(k).col); c.tell(kind(k).how, 7); c.sound(SND_SWELL, 0.8f, 1.2f); c.sound(SND_BELL, 0.8f, 0.8f); }
    void strike(Ctx& c, const vec3& at) { lunge = at; lungeT = 0.25f; (void)c; }
    void update(Ctx& c, const Map& m) override {
        if (over(c, m)) { f.update(c, m); return; }
        clock += c.dt;
        special = std::max(0.0f, special - c.dt);
        fireT = std::max(0.0f, fireT - c.dt);
        lungeT = std::max(0.0f, lungeT - c.dt);
        for (Idol& q : idol) {
            if (q.back > 0) { q.back -= c.dt; continue; }
            if (slapped(c, q.pos, 0.33f) >= 0) { q.back = 12; f.sparks(c, q.pos, {1.0f, 0.85f, 0.4f}, 18, 3); c.soundAt(SND_CRACK, q.pos); int k = c.rng->i(4); if (k == mine) k = (k + 1) % 4; take(c, k); }
        }
        const bool left = click(c, 0);
        if (dead > 0) {
            if ((dead -= c.dt) <= 0) { f.hp = f.full; f.shield = 2; f.hurtT = 0; c.teleport(m.nav.nearest(flat(m.nav.random(*c.rng)))); }
        } else {
            f.slap(c, 9);
            if (mine >= 0 && c.hands[1].shooting() && fireT <= 0) {
                const vec3 col = kind(mine).col;
                const int a = f.aimed(c, 1, mine == 0 ? 3.6f : 14, mine == 0 ? 0.75f : 0.94f);
                if (mine == 0) { fireT = 0.11f; if (a >= 0) { Foe& e = f.foes[a]; f.hurt(c, e, 2.6f, c.head, -1, 0.8f); const vec3 u = c.rng->unit(); strike(c, e.mid() + u * 0.2f); f.sparks(c, e.mid() + u * 0.25f, col, 3); c.soundAt(SND_BONGO, e.mid(), 0.6f, 0.9f + 0.3f * std::sin(clock * 9)); } else strike(c, c.hands[1].pos + aimOf(c.hands[1]) * 1.2f); }
                else if (mine == 1) { fireT = 0.28f; f.shoot(c, 1, 15, 8, 0.06f, col); strike(c, c.hands[1].pos + aimOf(c.hands[1]) * 1.0f); c.sound(SND_CLICK, 0.7f, 0.8f); }
                else if (mine == 2) { fireT = 0.75f; f.shoot(c, 1, 9, 15, 0.10f, col, 1.7f); strike(c, c.hands[1].pos + aimOf(c.hands[1]) * 1.0f); c.sound(SND_ROPE, 0.6f, 0.7f); }
                else { fireT = 0.35f; if (a >= 0) { Foe& e = f.foes[a]; const vec3 d = flatDir(e.w.pos, c.head); if (xzDist(e.w.pos, c.head) > 1.0f) e.push += d * 5.0f; f.hurt(c, e, 4.5f, e.w.pos + d, -1, 0); e.stun = std::max(e.stun, 0.3f); strike(c, e.mid()); c.soundAt(SND_HUM, e.mid(), 0.5f, 1.6f); } }
            }
            if (left && mine >= 0 && special <= 0) {
                special = 9;
                const vec3 at = flat(c.head) + Y * 0.5f, col = kind(mine).col;
                c.buzz(-1, 1);
                if (mine == 1) { f.frozen = 3.2f; c.banner("TIME STOPS", "", 1.2f, col); c.sound(SND_BELL, 1, 0.5f); f.ring(at, col, 14); }
                else if (mine == 3) { for (Foe& e : f.foes) if (e.back <= 0 && xzDist(e.w.pos, c.head) < 6) { f.hurt(c, e, 14, c.head, -1, 9); e.stun = 1.2f; } f.ring(at, col, 6); c.sound(SND_BOING, 1, 0.6f); }
                else f.blast(c, at, mine == 2 ? 3.4f : 2.8f, mine == 2 ? 26 : 18, col);
            }
        }
        const float before = f.hp;
        f.update(c, m);
        if (before > 0 && f.hp <= 0) {
            ++deaths;
            dead = 3;
            for (Foe& e : f.foes) if (e.id == f.lastHit) { ++e.score; c.tell(e.name + " knocked you out", 3); }
        }
        if (f.kills >= kGoal) { win(c, "LAST APE STANDING", 200, std::max(1, 100 - deaths * 5)); return; }
        for (const Foe& e : f.foes) if (e.score >= kGoal) { lose(c, e.name + " WINS", "you had " + std::to_string(f.kills)); return; }
    }
    static void ghost(SceneFrame& s, Builder& b, const Map& m, float t, const vec3& at, float yaw, int k, const vec3* hit, float scale) {
        const vec3 col = kind(k).col, fw = dirOf(yaw), lf = glm::cross(Y, fw);
        ApeLook q;
        q.pos = at + Y * (0.22f + 0.05f * std::sin(t * 2 + k));
        q.yaw = yaw;
        q.scale = scale;
        q.fur = 4;
        q.tint = col * 6.0f;
        for (int h = 0; h < 2; ++h) { q.arm[h] = true; q.hand[h] = q.pos + lf * ((h ? -0.4f : 0.4f) * scale) + fw * (0.35f * scale) + Y * (0.75f * scale + 0.05f * std::sin(t * 3 + h)); }
        if (hit) q.hand[(int)(t * 9) % 2] = *hit;
        ape(s, b, m, t, q);
        const vec3 h = q.pos + Y * (1.32f * scale);
        for (int i = 0; i < 4; ++i) b.billboard(q.pos + Y * (0.3f + 0.3f * i) * scale, (s.eye[0] + s.eye[1]) * 0.5f, 0.9f * scale, D_SOFT, col, 0.22f, 2);
        if (k == 0) for (int e = -1; e <= 1; e += 2) b.cyl(q.pos + lf * (0.55f * e) * scale + Y * (0.5f * scale), q.pos + lf * (0.55f * e) * scale + Y * (0.75f * scale), 0.15f * scale, 0.17f * scale, 12, Glow(col, 2.2f));
        else if (k == 1) { b.torus(h, fw, 0.26f * scale, 0.02f, 24, 5, Glow(col, 4)); b.cyl(h, h + (Y * std::cos(t) + lf * std::sin(t)) * (0.22f * scale), 0.012f, 0.008f, 5, Glow(vec3(1), 4)); b.cyl(h, h + (Y * std::cos(t * 0.2f) + lf * std::sin(t * 0.2f)) * (0.15f * scale), 0.014f, 0.01f, 5, Glow(vec3(1), 4)); }
        else if (k == 2) { b.sphere(h, vec3(0.13f * scale), paint({0.12f, 0.08f, 0.12f}, 2), 8, 12); b.cyl(h + Y * (0.12f * scale), h + Y * (0.22f * scale) + lf * 0.05f, 0.012f, 0.012f, 5, paint({0.9f, 0.8f, 0.6f})); b.sphere(h + Y * (0.23f * scale) + lf * 0.05f, vec3(0.03f + 0.01f * std::sin(t * 30)), Glow({1.0f, 0.8f, 0.3f}, 6), 4, 6); }
        else { for (int e = -1; e <= 1; e += 2) { b.tube({h, h + lf * (0.16f * e * scale) + Y * (0.04f * scale), h + lf * (0.17f * e * scale) + Y * (0.22f * scale)}, 0.04f * scale, 7, Glow(e > 0 ? vec3(1, 0.3f, 0.3f) : vec3(0.3f, 0.5f, 1), 2.6f)); b.sphere(h + lf * (0.17f * e * scale) + Y * (0.23f * scale), vec3(0.045f * scale), paint(vec3(0.95f)), 5, 7); } }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time, v = std::min(1.0f, f.frozen);
        daylight(s, {kSize / 2, 0, kSize / 2}, {1.0f, 0.86f, 0.66f}, 6);
        sky(b, c.head, glm::mix(vec3(0.10f, 0.45f, 0.85f), vec3(0.35f, 0.40f, 0.60f), v), glm::mix(vec3(1.4f, 1.05f, 0.65f), vec3(0.8f, 0.85f, 1.1f), v), {0.7f, 0.45f, 0.3f}, 0);
        clouds(b, c.head, t, {1, 0.95f, 0.88f});
        b.sphere(c.head + glm::normalize(vec3(0.5f, 0.5f, -0.8f)) * 140.0f, vec3(8), Glow({1.0f, 0.9f, 0.6f}, 6), 9, 16);
        f.draw(c, m, s, b);
        int n = 0;
        for (const Foe& e : f.foes) if (e.back <= 0 && xzDist(e.w.pos, c.head) < 13 && n++ < 4) ghost(s, b, m, t, e.w.pos - dirOf(e.w.yaw) * 0.75f, e.w.yaw, (e.id - 1) % 4, nullptr, 0.9f);
        for (const Idol& q : idol) if (q.back <= 0) {
            const vec3 p = q.pos + Y * (0.04f * std::sin(t * 2 + q.pos.x)), to = glm::normalize(flat(c.head - p) + vec3(0, 0, 0.001f)), sd = glm::cross(Y, to);
            b.sphere(p, {0.18f, 0.24f, 0.18f}, paint({0.95f, 0.72f, 0.32f}, 2.5f), 9, 14);
            for (int e = -1; e <= 1; e += 2) { b.sphere(p + sd * (0.07f * e) + to * 0.15f + Y * 0.04f, vec3(0.040f), Glow({0.4f, 1.0f, 0.9f}, 5), 5, 8); b.gem(p + sd * (0.16f * e) + Y * 0.20f, 0.05f, 0.16f, 5, paint({0.9f, 0.3f, 0.25f})); }
            for (int e = -2; e <= 2; ++e) b.box(p + sd * (0.035f * e) + to * 0.165f - Y * 0.08f, {0.014f, 0.022f, 0.014f}, paint({1, 1, 0.92f}), 0);
            b.billboard(p, c.head, 1.1f, D_SOFT, {1.0f, 0.7f, 0.3f}, 0.35f, 3);
        }
        if (mine >= 0 && dead <= 0) {
            const vec3 fw = glm::normalize(flat(c.forward()) + vec3(0, 0, 0.001f)), side = glm::cross(fw, Y);
            const vec3 at = flat(c.head) + side * 0.85f + fw * (lungeT > 0 ? 1.0f : 0.55f);
            ghost(s, b, m, t, at, yawOf(fw), mine, lungeT > 0 ? &lunge : nullptr, 0.95f);
        }
        if (dead > 0) redEdge(b, c, 0.8f, {0.1f, 0.05f, 0.15f});
        meter(b, c, mine < 0 ? 0 : 1 - special / 9, mine < 0 ? vec3(0.5f) : kind(mine).col, f.hp / f.full);
    }
    void wrist(std::string& big, std::string& small) const override {
        int top = 0;
        for (const Foe& e : f.foes) top = std::max(top, e.score);
        big = std::to_string(f.kills) + " KO";
        small = "BEST RIVAL " + std::to_string(top) + "   " + (mine < 0 ? "NO SPIRIT" : kind(mine).name);
    }
    std::string objective() const override { return "Ten knock-outs"; }
    void bot(Ctx& c, const Map& m) override {
        f.bot(c, m, 3);
        if (mine < 0) { const vec3 d = idol[0].pos - c.head; if (glm::length(flat(d)) > 0.7f) c.head += flatDir(c.head, idol[0].pos) * (3 * c.dt); else { c.hands[1].pos = idol[0].pos; c.hands[1].vel = {0, 0, -2}; } return; }
        c.hands[1].trigger = 1;
        c.hands[0].trigger = std::fmod(clock, 1.0f) < 0.1f;
        const int k = f.aimed(c, 1, 30, -1);
        if (k >= 0) c.hands[1].rot = gripFor(f.foes[k].mid() - c.hands[1].pos);
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        head = {17, 0.7f, 25.5f};
        at = {17, 0.75f, 21};
        if (which) {
            mine = which == 9 ? 0 : 1;
            special = 0;
            for (int i = 0; i < 3; ++i) { Foe& e = f.foes[i]; e.w.pos = {15.8f + i * 1.2f, 0, 22.4f - 0.8f * (i % 2)}; e.w.yaw = 0.2f * (1 - i); e.stun = 0; e.wind = i == 1 ? 0.3f : 0; e.hp = e.full * (0.4f + 0.2f * i); }
            lungeT = 0.2f;
            lunge = f.foes[1].mid() + Z * 0.3f;
            f.sparks(c, lunge, kind(mine).col, 30, 1.5f);
            f.ring(lunge, kind(mine).col, 0.8f);
            c.hands[0].pos = head + vec3(-0.35f, -0.25f, -0.55f);
            c.hands[1].pos = head + vec3(0.25f, -0.15f, -0.6f);
            for (Idol& q : idol) q.back = which == 9 ? 1 : 0;
        }
        (void)m;
    }
};
void buildSpirit(Map& m) {
    const float n = Spirit::kSize;
    outdoors(m, "Spirit Apes", "spirit", n, 512);
    Builder& b = m.b;
    Rng& g = m.rng;
    slab(b, -70, -70, n + 70, n + 70, 0.006f, {0.88f, 0.62f, 0.38f}, 1.9f);
    for (int i = 0; i < 130; ++i) { const float x = g.range(1, n - 1), z = g.range(1, n - 1), w = g.range(0.4f, 1.6f), d = g.range(0.02f, 0.06f), a = g.range(-0.2f, 0.2f); auto q = b.at({x, 0.012f, z}, a); b.quad({-w, 0, d}, {w, 0, d}, {w, 0, -d}, {-w, 0, -d}, paint(g.chance(0.5f) ? vec3(0.96f, 0.73f, 0.47f) : vec3(0.76f, 0.50f, 0.30f), 1.9f)); }
    auto mesa = [&](const vec3& p, float w, float h, int layers) { for (int k = 0; k < layers; ++k) { const float q = w * (1 - 0.10f * k) * g.range(0.92f, 1.05f), y = h / layers; b.rock(p + Y * (y * (k + 0.5f)), {q, y * 0.75f, q * g.range(0.85f, 1.1f)}, 700 + (int)(p.x * 7) + k, paint(k % 2 ? vec3(0.93f, 0.52f, 0.30f) : vec3(0.78f, 0.36f, 0.24f), 1.9f)); } };
    for (int i = 0; i < 30; ++i) { const float a = i * 0.2094f, r = 25.0f + g.range(0, 9); const float w = g.range(3.5f, 6), h = g.range(7, 17); mesa({n / 2 + std::cos(a) * r, 0, n / 2 + std::sin(a) * r}, w, h, 5); }
    static const float cover[9][3] = {{8, 9, 1.3f}, {17, 13, 1.6f}, {26, 9, 1.3f}, {9, 20, 1.2f}, {25, 20, 1.3f}, {13, 27, 1.0f}, {23, 28, 1.0f}, {5, 28, 1.1f}, {29, 27, 1.0f}};
    for (const auto& q : cover) { mesa({q[0], -0.2f, q[1]}, q[2], q[2] * 1.5f, 3); b.cbox({q[0], q[2] * 0.75f, q[1]}, {q[2] * 0.8f, q[2] * 0.75f, q[2] * 0.8f}); }
    for (int i = 0; i < 16; ++i) {   // cacti
        const float a = g.range(0, 6.28f), r = g.range(12, 16.4f), h = g.range(0.9f, 2.0f);
        const vec3 p(n / 2 + std::cos(a) * r, 0, n / 2 + std::sin(a) * r);
        const Mat k = paint(vec3(0.30f, 0.62f, 0.32f) * g.range(0.85f, 1.1f), 2);
        b.cyl(p, p + Y * h, 0.15f, 0.13f, 9, k);
        b.sphere(p + Y * h, vec3(0.13f), k, 5, 9);
        for (int e = -1; e <= 1; e += 2) { const float y = h * g.range(0.35f, 0.6f); b.tube({p + Y * y, p + vec3(e * 0.36f, y + 0.02f, 0), p + vec3(e * 0.40f, y + 0.42f, 0)}, 0.07f, 7, k); }
        b.sphere(p + Y * (h + 0.13f), vec3(0.05f), paint({1.0f, 0.4f, 0.6f}), 4, 7);
        b.cbox(p + Y * (h / 2), {0.15f, h / 2, 0.15f});
    }
    for (int e = -1; e <= 1; e += 2) for (int i = 0; i < 3; ++i) { const vec3 p(17 + e * (4.2f + i * 1.0f), 0, 5 + i * 5.5f); b.lathe(p, {{0.45f, 0}, {0.45f, 0.2f}, {0.30f, 0.3f}, {0.27f, 2.0f - 0.5f * i}, {0.36f, 2.1f - 0.5f * i}}, 10, paint({0.95f, 0.82f, 0.60f}, 2)); b.cbox(p + Y, {0.35f, 1, 0.35f}); }   // what is left of a palace
    static const vec3 at[Spirit::kIdols] = {{17, 0, 22.4f}, {5, 0, 14}, {29, 0, 15}, {17, 0, 8}, {17, 0, 31.5f}};
    for (const vec3& p : at) { b.lathe(p, {{0.32f, 0}, {0.32f, 0.08f}, {0.18f, 0.14f}, {0.15f, 0.30f}, {0.22f, 0.36f}, {0.01f, 0.37f}}, 12, paint({0.95f, 0.82f, 0.60f}, 2)); b.cbox(p + Y * 0.17f, {0.16f, 0.17f, 0.16f}); m.mark("idol", p + Y * 0.66f); }
    m.mark("spawn", {17, 0, 24.5f}, 3.14159f);
    lamps(m, n, {1.0f, 0.9f, 0.75f}, 5);
    m.finish();
}
More* makeSpirit() { return new Spirit(); }

// ============================================================================================== SIX SHINY STONES
struct Stones : More {
    static constexpr float kSize = 40, kMid = 20, kFar = 14;
    struct Kind { const char* name; const char* how; vec3 col; };
    static const Kind& kind(int k) {
        static const Kind q[6] = {{"FIRE", "Right trigger: fire balls", {1.0f, 0.42f, 0.15f}}, {"ICE", "Right trigger: ice that slows them", {0.45f, 0.85f, 1.0f}}, {"WIND", "Right trigger: blows them away. Point down to fly", {0.45f, 1.0f, 0.55f}},
                                  {"THUNDER", "Right trigger: lightning that jumps from one to the next", {1.0f, 0.88f, 0.25f}}, {"TIME", "Right trigger: everybody stands still but you", {0.70f, 0.40f, 1.0f}}, {"GROWING", "Right trigger: a very big fist from the sky", {1.0f, 0.45f, 0.75f}}};
        return q[k];
    }
    static vec3 shrine(int k) { const float a = k * 1.0472f + 0.5236f; return {kMid + std::sin(a) * kFar, 0, kMid - std::cos(a) * kFar}; }
    Brawl f;
    bool have[6] = {};
    int guard[6] = {}, use = -1;
    float cool = 0, full = 1, snapT = 0, armyT = 0, bolt = 0, slamT = 0, clock = 0;
    int left = 0;
    bool army = false, armed = false;
    vec3 slamAt{0};
    std::vector<vec3> arc;
    int tune() const override { return army ? MUS_ARENA : 5; }
    int got() const { int n = 0; for (const bool h : have) n += h; return n; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Stones();
        id = keep;
        for (int i = 0; i < 6; ++i) {
            const vec3 in = glm::normalize(vec3(kMid, 0, kMid) - shrine(i));
            Foe& e = f.add(m, shrine(i) + in * 1.6f, 78.0f + 9 * i, 1.35f);
            e.kind = 2;
            e.fur = 5;
            e.tint = kind(i).col * 1.2f + 0.8f;
            e.col = kind(i).col;
            e.leash = 6;
            e.dmg = 10;
            e.speed = 1.35f;
            e.boss = true;
            e.w.yaw = yawOf(in);
            e.name = std::string("GUARD OF ") + kind(i).name;
            guard[i] = e.id;
        }
        c.banner("SIX SHINY STONES", "beat the guards, fill the glove", 4, {1.0f, 0.8f, 0.3f});
        c.tell("Each guard keeps to his stone until you come close. Slap him, and step back when his arm goes up!", 9);
    }
    void power(Ctx& c) {
        const vec3 col = kind(use).col, d = aimOf(c.hands[1]), at = c.hands[1].pos;
        auto wait = [&](float s) { cool = full = s; };
        const int a = f.aimed(c, 1, 14, 0.9f);
        if (use == 0) { f.shoot(c, 1, 11, 13, 0.09f, col, 1.3f); wait(0.7f); c.sound(SND_ROPE, 0.6f, 0.6f); }
        else if (use == 1) { for (int i = -1; i <= 1; ++i) { const vec3 q = glm::normalize(d + glm::cross(Y, d) * (0.10f * i)); f.bolts.push_back({at + q * 0.2f, q * 13.0f, 2, 5, 0.05f, -1, 0, col, 0}); } wait(0.6f); if (a >= 0) f.foes[a].slow = 4; c.sound(SND_GLASS, 0.5f, 1.7f); }
        else if (use == 2) {
            for (Foe& e : f.foes) { const vec3 q = e.mid() - at; const float l = glm::length(q); if (l < 6 && glm::dot(q / l, d) > 0.6f) { const bool big = e.boss; e.boss = false; f.hurt(c, e, 9, c.head, -1, 9); e.boss = big; e.stun = std::max(e.stun, 0.9f); } }
            if (d.y < -0.55f) dash(c, -d * 6.0f);
            for (int i = 0; i < 4; ++i) f.ring(at + d * (0.5f + i * 0.8f), col, 0.5f + 0.5f * i);
            wait(1.1f);
            c.sound(SND_SWELL, 0.5f, 2.2f);
        } else if (use == 3) {
            arc.clear();
            arc.push_back(at);
            if (a >= 0) {
                std::vector<int> hit{f.foes[a].id};
                vec3 p = f.foes[a].mid();
                f.hurt(c, f.foes[a], 14, at, -1, 0.5f);
                arc.push_back(p);
                for (int n = 0; n < 3; ++n) { Foe* to = nullptr; float best = 5; for (Foe& e : f.foes) if (e.hp > 0 && std::find(hit.begin(), hit.end(), e.id) == hit.end() && glm::length(e.mid() - p) < best) { best = glm::length(e.mid() - p); to = &e; } if (!to) break; hit.push_back(to->id); p = to->mid(); arc.push_back(p); f.hurt(c, *to, 10, at, -1, 0.5f); }
            } else arc.push_back(at + d * 6.0f);
            bolt = 0.22f;
            wait(0.8f);
            c.sound(SND_STUN, 0.8f, 1.2f);
        } else if (use == 4) { f.frozen = 3.5f; f.ring(flat(c.head) + Y * 0.5f, col, 12); wait(9); c.sound(SND_BELL, 1, 0.5f); }
        else { slamAt = a >= 0 ? f.foes[a].w.pos : flat(at + d * (d.y < -0.1f ? std::min(8.0f, at.y / -d.y) : 5.0f)); slamT = 0.5f; wait(3.5f); c.sound(SND_WHISTLE, 0.6f, 0.7f); }
        c.buzz(1, 0.7f);
    }
    void update(Ctx& c, const Map& m) override {
        bolt = std::max(0.0f, bolt - c.dt);
        if (over(c, m)) { f.update(c, m); return; }
        clock += c.dt;
        cool = std::max(0.0f, cool - c.dt);
        if (snapT > 0) {   // one at a time they come apart
            snapT -= c.dt;
            f.frozen = 1;
            const int stay = (int)(left * std::max(0.0f, snapT - 0.6f) / 2.4f);
            for (Foe& e : f.foes) if (f.alive(1) > stay && e.hp > 0) { f.sparks(c, e.mid(), {0.8f, 0.6f, 0.4f}, 16, 1.5f); f.hurt(c, e, 9999, c.head, -1, 0); }
            f.update(c, m);
            if (snapT <= 0) win(c, "PERFECTLY BALANCED BANANAS", 250, std::max(1, (int)clock), false);
            return;
        }
        if (slamT > 0 && (slamT -= c.dt) <= 0) { f.blast(c, slamAt + Y * 0.4f, 2.4f, 30, kind(5).col); c.buzz(-1, 0.8f); }
        const bool fire = click(c, 1), next = click(c, 0);
        f.slap(c, 7 + got());
        if (next && got() > 1) { do use = (use + 1) % 6; while (!have[use]); c.sound(SND_SELECT); c.tell(std::string(kind(use).name) + ": " + kind(use).how, 3); }
        const HandIn& g = c.hands[1];
        if (army) {   // squeeze the glove, then let go: snap
            const bool shut = g.active && g.squeeze > 0.7f && g.trigger > 0.7f;
            if (armed && g.active && g.squeeze < 0.4f && g.trigger < 0.4f) { armed = false; snapT = 3.2f; left = f.alive(1); c.sound(SND_CRACK, 1, 1.4f); c.sound(SND_SWELL, 1, 0.5f); c.buzz(-1, 1); c.banner("SNAP", "", 2, {1, 1, 1}); return; }
            if (shut && !armed) { armed = true; c.sound(SND_HUM, 0.8f, 1.2f); }
        }
        if (use >= 0 && fire && cool <= 0 && !armed) power(c);
        f.update(c, m);
        for (const Bolt& q : f.bolts) if (q.by < 0 && q.col == kind(1).col) for (Foe& e : f.foes) if (glm::length(e.mid() - q.pos) < 0.8f * e.scale) e.slow = 4;
        for (const int dead : f.fell) for (int i = 0; i < 6; ++i) if (guard[i] == dead && !have[i]) {
            have[i] = true;
            use = i;
            cool = 0;
            f.hp = std::min(f.full, f.hp + 40);
            c.coins(15);
            c.banner(std::string("THE STONE OF ") + kind(i).name, std::to_string(got()) + " of 6", 3, kind(i).col);
            c.tell(std::string(kind(i).how) + (got() == 2 ? ". Left trigger changes the stone" : ""), 6);
            c.sound(SND_LEVELUP);
            if (got() == 6) { armyT = 5; }
        }
        if (armyT > 0 && (armyT -= c.dt) <= 0) {
            army = true;
            f.hp = f.full;
            for (int i = 0; i < 16; ++i) { const float a = i * 0.3927f; Foe& e = f.add(m, {kMid + std::cos(a) * 11, 0, kMid + std::sin(a) * 11}, 60, i % 4 ? 0.9f : 1.5f); e.fur = 1; e.tint = {0.9f, 0.5f, 1.2f}; e.col = {0.8f, 0.3f, 1.0f}; e.dmg = 4; e.speed = 1.0f; e.stun = 1.5f; f.ring(e.w.pos + Y * 0.2f, e.col, 2); }
            c.banner("THE SHADE ARMY", "there are far too many of them...", 4, {0.8f, 0.4f, 1.0f});
            c.tell("Squeeze trigger AND grip of your right hand. Then open it.", 12);
            c.sound(SND_SIREN, 0.6f, 0.7f);
        }
        if (f.hp <= 0) lose(c, "OUT COLD", std::to_string(got()) + " of 6 stones. Try again!");
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time, dark = army ? 1.0f : 0.0f, white = snapT > 2.6f ? (snapT - 2.6f) / 0.6f : 0;
        daylight(s, {kMid, 0, kMid}, glm::mix(vec3(1.0f, 0.90f, 0.85f), vec3(0.8f, 0.6f, 1.0f), dark), 6);
        sky(b, c.head, glm::mix(vec3(0.20f, 0.35f, 0.85f), vec3(0.12f, 0.03f, 0.22f), dark) + white * 3, glm::mix(vec3(1.4f, 0.85f, 1.05f), vec3(0.8f, 0.25f, 0.9f), dark) + white * 3, {0.5f, 0.4f, 0.8f}, 0.5f);
        clouds(b, c.head, t, glm::mix(vec3(1.0f, 0.85f, 0.95f), vec3(0.4f, 0.2f, 0.5f), dark), 10, 5);
        for (int i = 0; i < 6; ++i) {
            const vec3 p = shrine(i) + Y * (1.75f + 0.08f * std::sin(t * 1.5f + i));
            if (!have[i]) { b.gem(p, 0.24f, 0.62f, 6, Glow(kind(i).col, 3.2f)); b.torus(p, glm::normalize(vec3(std::sin(t + i), 2, std::cos(t))), 0.42f, 0.014f, 30, 5, Glow(kind(i).col, 4)); b.billboard(p, c.head, 2.0f, D_SOFT, kind(i).col, 0.5f, 3); b.cyl(p + Y * 0.6f, p + Y * 26.0f, 0.05f, 0.05f, 6, Glow(kind(i).col, 1.6f), false); }
        }
        f.draw(c, m, s, b);
        if (bolt > 0) { Rng g((uint32_t)(t * 60)); for (size_t i = 1; i < arc.size(); ++i) { clawLight(b, arc[i - 1], arc[i], {1.0f, 0.95f, 0.6f}, g); clawLight(b, arc[i - 1], arc[i], {1.0f, 0.8f, 0.2f}, g, 0.006f); } }
        if (slamT > 0) {   // here it comes
            const vec3 p = slamAt + Y * (0.6f + slamT * 14);
            for (int i = 0; i < 4; ++i) b.sphere(p + X * (0.42f * (i - 1.5f)), {0.24f, 0.55f, 0.45f}, paint({0.45f, 0.30f, 0.25f}, 2.2f), 8, 10);
            b.sphere(p + Y * 0.6f, {0.95f, 0.7f, 0.6f}, paint({0.50f, 0.33f, 0.27f}, 2.2f), 9, 14);
            b.cyl(p + Y * 0.9f, p + Y * 9.0f, 0.5f, 0.6f, 14, paint({0.40f, 0.26f, 0.22f}, 2.1f));
            b.torus(slamAt + Y * 0.05f, Y, 2.4f * (1 - slamT), 0.05f, 40, 5, Glow(kind(5).col, 4));
        }
        const HandIn& h = c.hands[1];
        if (h.active) {   // the glove
            const vec3 fw = aimOf(h), up = h.up(), sd = glm::normalize(glm::cross(fw, up) + vec3(1e-4f, 0, 0)), o = h.pos;
            b.cyl(o - fw * 0.13f, o - fw * 0.03f, 0.060f, 0.052f, 14, paint({0.95f, 0.70f, 0.22f}, 2.3f));
            for (const float k : {-0.13f, -0.08f, -0.03f}) b.torus(o + fw * k, fw, 0.058f, 0.007f, 18, 5, paint({1.0f, 0.88f, 0.50f}, 2.4f));
            for (int i = 0; i < 6; ++i) { const vec3 p = i < 5 ? o + sd * (0.020f * (i - 2)) + up * 0.050f + fw * (0.030f - 0.004f * std::abs(i - 2)) : o - fw * 0.02f + up * 0.062f; b.gem(p, i < 5 ? 0.010f : 0.016f, i < 5 ? 0.020f : 0.024f, 6, have[i] ? Glow(kind(i).col, i == use ? 6.0f : 2.6f) : paint({0.25f, 0.2f, 0.2f}, 1.8f)); }
            if (armed) { Rng g((uint32_t)(t * 40)); for (int i = 0; i < 6; ++i) clawLight(b, o, o + g.unit() * 0.3f, kind(i).col, g, 0.003f); }
        }
        meter(b, c, full > 0 ? 1 - cool / full : 1, use < 0 ? vec3(0.5f) : kind(use).col, f.hp / f.full);
        if (white > 0) redEdge(b, c, white, {1, 1, 1});
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(got()) + " / 6"; small = army ? "SQUEEZE, THEN OPEN YOUR HAND" : use < 0 ? "NO STONE YET" : std::string("STONE OF ") + kind(use).name; }
    std::string objective() const override { return army ? "Snap your fingers" : "Collect the six stones"; }
    bool tense() const override { return army; }
    void bot(Ctx& c, const Map& m) override {
        f.bot(c, m, 3);
        if (army) { const float k = clock - std::floor(clock) < 0.5f ? 1.0f : 0.0f; c.hands[1].trigger = c.hands[1].squeeze = k; return; }
        c.hands[1].trigger = std::fmod(clock, 0.4f) < 0.2f && use != 4;
        if (use == 4) c.hands[0].trigger = std::fmod(clock, 0.4f) < 0.2f;
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        (void)m;
        const vec3 p = shrine(5), in = glm::normalize(vec3(kMid, 0, kMid) - p);
        head = p + in * (which == 9 ? 3.6f : 5.6f) + Y * 0.8f;
        at = p + Y * 1.1f;
        const vec3 side = glm::cross(Y, in);
        c.hands[1].pos = head - in * 0.45f + side * 0.16f - Y * 0.10f;
        c.hands[1].rot = gripFor(glm::normalize(-in + Y * 0.25f));
        c.hands[0].pos = head - in * 0.45f - side * 0.40f - Y * 0.25f;
        if (which) { for (int i = 0; i < 6; ++i) have[i] = i != 5; use = 3; arc = {c.hands[1].pos, f.foes[5].mid()}; bolt = 1; f.foes[5].hp *= 0.6f; f.sparks(c, f.foes[5].mid(), {1, 0.9f, 0.4f}, 24, 1.5f); }
        if (which == 2) { army = true; armed = true; for (int i = 0; i < 12; ++i) { Foe& e = f.add(m, p + in * (0.5f + 0.5f * (i / 4)) + side * (1.1f * (i % 4) - 1.6f), 40, 0.9f); e.w.yaw = yawOf(in); e.tint = {0.9f, 0.5f, 1.2f}; e.fur = 1; } }
    }
};
void buildStones(Map& m) {
    const float n = Stones::kSize;
    outdoors(m, "Six Shiny Stones", "stones", n, 613);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 mid(Stones::kMid, 0, Stones::kMid);
    b.cyl(mid - Y * 0.6f, mid + Y * 0.008f, 19.0f, 19.8f, 56, paint({0.42f, 0.72f, 0.42f}, 1.9f), true);
    for (int i = 0; i < 44; ++i) { const float a = i * 0.1428f; const float k = g.range(2, 4); b.rock(mid + vec3(std::cos(a) * 18.8f, -2.3f, std::sin(a) * 18.8f), {k, k * 0.9f, k}, 20 + i, paint(vec3(0.55f, 0.45f, 0.55f) * g.range(0.8f, 1.1f), 1.8f)); }
    b.cyl(mid + Y * 0.010f, mid + Y * 0.018f, 5.2f, 5.2f, 48, paint({0.92f, 0.86f, 0.78f}, 1.9f));
    b.torus(mid + Y * 0.02f, Y, 5.0f, 0.10f, 60, 5, paint({1.0f, 0.78f, 0.35f}, 2));
    for (int i = 0; i < 6; ++i) {
        const vec3 col = Stones::kind(i).col, p = Stones::shrine(i), d = glm::normalize(p - mid), sd = glm::cross(Y, d);
        for (int k = 0; k < 9; ++k) { const vec3 q = mid + d * (5.7f + k * 0.85f) + sd * (0.12f * ((k * 7) % 3 - 1)) + Y * 0.012f; b.cyl(q, q + Y * 0.010f, 0.36f, 0.36f, 9, paint(vec3(0.90f, 0.84f, 0.78f) * g.range(0.88f, 1.05f), 1.9f)); }
        b.cyl(p + Y * 0.012f, p + Y * 0.022f, 2.3f, 2.3f, 30, paint(glm::mix(col, vec3(0.8f), 0.45f), 1.9f));
        b.lathe(p, {{0.65f, 0}, {0.65f, 0.16f}, {0.42f, 0.24f}, {0.34f, 0.85f}, {0.52f, 1.02f}, {0.52f, 1.12f}, {0.01f, 1.14f}}, 14, paint({0.88f, 0.82f, 0.78f}, 2));
        b.cbox(p + Y * 0.55f, {0.42f, 0.56f, 0.42f});
        for (int e = -1; e <= 1; ++e) { const vec3 q = p + d * (e ? 0.9f : 1.7f) + sd * (1.7f * e); const float h = e ? 2.3f : 3.0f; b.cyl(q, q + Y * h, 0.24f, 0.20f, 10, paint({0.84f, 0.78f, 0.76f}, 1.9f)); b.box(q + Y * h, {0.30f, 0.09f, 0.30f}, paint({0.95f, 0.88f, 0.82f}, 2), 0.02f); b.gem(q + Y * (h + 0.28f), 0.10f, 0.32f, 6, Glow(col, 2.6f)); b.cbox(q + Y * (h / 2), {0.22f, h / 2, 0.22f}); }
        for (int k = 0; k < 5; ++k) { const float a = g.range(0, 6.28f), r = g.range(2.4f, 3.4f), h = g.range(0.2f, 0.6f); const vec3 q = p + vec3(std::cos(a) * r, 0, std::sin(a) * r); if (xzDist(q, mid) < 17.5f) b.gem(q + Y * (h * 0.4f), 0.10f, h, 5, paint(glm::mix(col, vec3(1), 0.2f), 2.2f)); }
        m.lampAt(p + Y * 2.8f, col, 4, 8);
    }
    for (int i = 0; i < 6; ++i) { const float a = i * 1.0472f; tree(b, mid + vec3(std::sin(a), 0, -std::cos(a)) * g.range(15, 17), g.range(3.5f, 5), i % 2 ? vec3(0.95f, 0.55f, 0.72f) : vec3(0.55f, 0.80f, 0.45f), 200 + i); }
    for (int i = 0; i < 220; ++i) { const float a = g.range(0, 6.28f), r = 18.4f * std::sqrt(g.f()), h = g.range(0.05f, 0.14f); const vec3 p = mid + vec3(std::cos(a) * r, 0.01f, std::sin(a) * r); if (r < 5.4f) continue; b.gem(p + Y * h * 0.5f, 0.018f, h, 3, paint(vec3(0.36f, 0.66f, 0.34f) * g.range(0.85f, 1.25f), 2)); }
    for (int i = 0; i < 14; ++i) { const float a = g.range(0, 6.28f), r = g.range(32, 60), k = g.range(2, 5); const vec3 p = mid + vec3(std::cos(a) * r, g.range(-8, 9), std::sin(a) * r); b.rock(p, {k, k * 0.8f, k}, 400 + i, paint({0.60f, 0.48f, 0.62f}, 1.8f)); b.cyl(p + Y * (k * 0.45f), p + Y * (k * 0.62f), k * 0.95f, k * 0.85f, 14, paint({0.48f, 0.75f, 0.48f}, 1.9f)); tree(b, p + Y * (k * 0.6f), k * 0.9f, {0.95f, 0.6f, 0.75f}, 500 + i); }
    m.mark("spawn", mid + Z * 2.0f, 3.14159f);
    lamps(m, n, {1.0f, 0.92f, 0.9f}, 4);
    m.finish();
}
More* makeStones() { return new Stones(); }

// ============================================================================================== FRUIT ISLES
struct Isles : More {
    static constexpr float kSize = 60;
    static vec3 isle(int i) { static const vec3 p[3] = {{14, 0, 45}, {46, 0, 42}, {29, 0, 13}}; return p[i]; }
    static float wide(int i) { return i == 2 ? 11.5f : 10.5f; }
    struct Fruit { const char* name; const char* how; vec3 col; };
    static const Fruit& fruit(int k) {
        static const Fruit f[4] = {{"FLAME FRUIT", "Right trigger: fire balls. Left: ring of fire", {1.0f, 0.45f, 0.12f}}, {"FROST FRUIT", "Right trigger: ice spikes. Left: freeze them all", {0.45f, 0.88f, 1.0f}},
                                   {"STORM FRUIT", "Hold right trigger: lightning. Left: thunder strike", {1.0f, 0.90f, 0.25f}}, {"SPRING FRUIT", "Right trigger: rubber fist. Left: great leap", {1.0f, 0.45f, 0.80f}}};
        return f[k];
    }
    static vec3 plate(int k) { return isle(0) + vec3(-2.1f + 1.4f * k, 0.85f, 1.2f); }
    Brawl f;
    int power = -1, xp = 0, level = 1, isleNow = 0, chief[3] = {}, beaten = 0, serpent = -1;
    float cool = 0, special = 0, bolt = 0, clock = 0, chest[3] = {}, fist = 0, spitT = 3, rise = 0;
    vec3 boltTo{0}, fistDir{0, 0, 1};
    int tune() const override { return serpent >= 0 ? MUS_ARENA : 5; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Isles();
        id = keep;
        static const char* const names[3] = {"CAPTAIN CRUMB", "LADY LIMPET", "ADMIRAL ANVIL"};
        for (int i = 0; i < 3; ++i) {
            for (int k = 0; k <= 4 + i; ++k) {
                const bool top = k == 4 + i;
                const float a = k * 6.283f / (4 + i) + i, r = top ? 0 : 4.8f;
                const vec3 out = i == 0 ? vec3(0, 0, -3.5f) : vec3(0);
                Foe& e = f.add(m, isle(i) + out + vec3(std::cos(a) * r, 0, std::sin(a) * r * (i ? 1.0f : 0.5f)), top ? 95.0f + 60 * i : 20.0f + 9 * i, top ? 1.5f : 0.95f);
                e.leash = top ? 4.0f : 5.5f;
                e.dmg = (top ? 9.0f : 5.0f) + 2 * i;
                e.speed = top ? 1.6f : 1.35f + 0.1f * i;
                e.ranged = !top && k % 3 == 2;
                e.hat = top ? 4 : 2;
                e.fur = top ? 1 + i : 2 + k % 3;
                e.col = i == 0 ? vec3(1.0f, 0.5f, 0.3f) : i == 1 ? vec3(0.7f, 0.5f, 1.0f) : vec3(1.0f, 0.3f, 0.35f);
                e.boss = top;
                if (top) { chief[i] = e.id; e.name = names[i]; }
                e.kind = 0;
            }
        }
        c.banner("FRUIT ISLES", "eat something strange", 4, {1.0f, 0.75f, 0.3f});
        c.tell("Four fruits on the table. Grab one with the grip: that is your power.", 9);
    }
    void grow(Ctx& c, int n) {
        xp += n;
        while (xp >= level * 5) { xp -= level * 5; ++level; f.full = 100 + 12.0f * (level - 1); f.hp = f.full; c.banner("LEVEL " + std::to_string(level), "stronger, and all better", 2, {0.5f, 1.0f, 0.6f}); c.sound(SND_LEVELUP, 0.8f); }
    }
    void update(Ctx& c, const Map& m) override {
        bolt = std::max(0.0f, bolt - c.dt);
        fist = std::max(0.0f, fist - c.dt);
        if (over(c, m, 10)) { f.update(c, m); return; }
        clock += c.dt;
        cool = std::max(0.0f, cool - c.dt);
        special = std::max(0.0f, special - c.dt);
        const float mul = 1 + 0.14f * (level - 1);
        const bool left = click(c, 0);
        for (int h = 0; h < 2; ++h) if (c.grab[h]) for (int k = 0; k < 4; ++k) if (k != power && glm::length(c.hands[h].pos - plate(k)) < 0.26f) { power = k; special = 0; f.sparks(c, plate(k), fruit(k).col, 20); c.sound(SND_CRUNCH, 1); c.banner(fruit(k).name, "it tastes horrible", 2.6f, fruit(k).col); c.tell(fruit(k).how, 7); break; }
        f.slap(c, 7 * mul);
        if (power >= 0) {
            const vec3 col = fruit(power).col, at = c.hands[1].pos, d = aimOf(c.hands[1]);
            if (c.hands[1].shooting() && cool <= 0) {
                if (power == 0) { cool = 0.5f; f.shoot(c, 1, 11, 9 * mul, 0.09f, col, 1.1f); c.sound(SND_ROPE, 0.5f, 0.7f); }
                else if (power == 1) { cool = 0.32f; f.shoot(c, 1, 15, 7.5f * mul, 0.055f, col); const int a = f.aimed(c, 1, 12, 0.95f); if (a >= 0) f.foes[a].slow = 3; c.sound(SND_GLASS, 0.4f, 1.8f); }
                else if (power == 2) { cool = 0.16f; bolt = 0.1f; const int a = f.aimed(c, 1, 7, 0.88f); boltTo = a >= 0 ? f.foes[a].mid() : at + d * 5.0f; if (a >= 0) f.hurt(c, f.foes[a], 3.2f * mul, at, -1, 0.7f); c.sound(SND_STUN, 0.35f, 1.5f); }
                else { cool = 0.55f; fist = 0.3f; fistDir = d; for (Foe& e : f.foes) { const vec3 q = e.mid() - at; const float l = glm::dot(q, d); if (l > 0 && l < 4.5f && glm::length(q - d * l) < 0.5f * e.scale + 0.2f) f.hurt(c, e, 12 * mul, at, -1, 7); } c.sound(SND_BOING, 0.7f, 1.2f); c.buzz(1, 0.6f); }
            }
            if (left && special <= 0) {
                special = 7;
                const vec3 o = flat(c.head) + Y * 0.4f;
                if (power == 0) f.blast(c, o, 3.4f, 18 * mul, col);
                else if (power == 1) { for (Foe& e : f.foes) if (xzDist(e.w.pos, c.head) < 7) { e.stun = 3; f.sparks(c, e.mid(), col, 8); } f.ring(o, col, 7); c.sound(SND_GLASS, 1, 0.7f); }
                else if (power == 2) { int n = 0; for (Foe& e : f.foes) if (xzDist(e.w.pos, c.head) < 9 && n++ < 5) { f.hurt(c, e, 16 * mul, c.head, -1, 1); f.ring(e.w.pos + Y * 0.2f, col, 1.6f); boltTo = e.mid(); bolt = 0.25f; } c.sound(SND_CRACK, 1, 0.6f); }
                else { vec3 q = flat(d); q = glm::length(q) > 0.1f ? glm::normalize(q) : flat(c.forward()); dash(c, q * 4.0f + Y * 6.0f); f.shield = 1; c.sound(SND_BOING, 1, 0.8f); }
            }
        }
        if (serpent >= 0) {   // three necks, one temper
            rise = std::min(1.0f, rise + c.dt * 0.5f);
            Foe* e = nullptr;
            for (Foe& q : f.foes) if (q.id == serpent) e = &q;
            if (e && (spitT -= c.dt) <= 0 && rise >= 1 && e->stun <= 0 && f.frozen <= 0 && f.hp > 0) {
                spitT = e->hp < e->full * 0.5f ? 1.1f : 1.7f;
                const int k = c.rng->i(3);
                const vec3 o = mouth(*e, k, c.time);
                static const vec3 col[3] = {{1.0f, 0.45f, 0.12f}, {0.45f, 0.88f, 1.0f}, {0.5f, 1.0f, 0.4f}};
                f.bolts.push_back({o, glm::normalize(c.head - Y * 0.1f - o) * 7.0f, 4, 11, 0.14f, e->id, 1, col[k], 0});
                c.soundAt(SND_GROWL, o, 0.7f, 0.9f + 0.2f * k);
            }
        }
        f.update(c, m);
        for (const int dead : f.fell) {
            grow(c, 1);
            for (int i = 0; i < 3; ++i) if (chief[i] == dead) { ++beaten; chest[i] = 0.01f; grow(c, 3); c.coins(25); c.banner("TREASURE!", "+25 COINS", 3, {1.0f, 0.85f, 0.3f}); c.sound(SND_COIN); }
            if (dead == serpent) { win(c, "KING OF THE ISLES!", 300, std::max(1, (int)clock), false); return; }
        }
        for (float& q : chest) if (q > 0) q = std::min(1.0f, q + c.dt * 1.2f);
        if (beaten == 3 && serpent < 0) {
            Foe& e = f.add(m, isle(2) - Z * 5.0f, 330, 2.6f);
            e.kind = 3; e.boss = true; e.name = "OLD TRIPLE"; e.speed = 0.001f; e.dmg = 16; e.col = {0.35f, 0.95f, 0.6f}; e.stun = 2; e.every = 2;
            serpent = e.id;
            c.banner("OLD TRIPLE", "it has been asleep under the last island", 4, {0.4f, 1.0f, 0.6f});
            c.sound(SND_ROAR, 1, 0.6f);
            c.sound(SND_RUMBLE);
        }
        if (f.hp <= 0) { lose(c, "WASHED ASHORE", "level " + std::to_string(level) + ". The sea brings you back."); }
    }
    static vec3 mouth(const Foe& e, int k, float t) { const vec3 fw = dirOf(e.w.yaw), lf = glm::cross(Y, fw); return e.w.pos + lf * ((k - 1) * -1.35f + 0.2f * std::sin(t * 1.3f + k * 2)) + fw * (1.1f + 0.25f * std::sin(t * 1.1f + k)) + Y * (2.3f + (k == 1 ? 0.7f : 0) + 0.2f * std::sin(t * 1.7f + k * 1.4f)); }
    void hydra(Builder& b, const Foe& e, float t, const vec3& viewer) const {
        const vec3 fw = dirOf(e.w.yaw), lf = glm::cross(Y, fw), sink = Y * (-3.2f * (1 - smooth01(rise)));
        const vec3 skin = e.hitT > 0 ? vec3(2.0f) : vec3(0.22f, 0.62f, 0.45f), belly(0.95f, 0.85f, 0.55f);
        b.sphere(e.w.pos + Y * 0.3f + sink, {1.5f, 0.9f, 1.3f}, paint(skin * 0.8f, 2), 10, 18);
        for (int k = 0; k < 3; ++k) {
            const vec3 h = mouth(e, k, t) + sink, r = e.w.pos + lf * ((k - 1) * -0.7f) + Y * 0.6f + sink;
            const vec3 a = glm::mix(r, h, 0.35f) - fw * 0.5f, g = glm::mix(r, h, 0.75f) - fw * 0.35f + Y * 0.35f, back = h - fw * 0.35f;
            b.tube({r, a, g, back}, 0.30f, 10, paint(skin, 2.1f));
            for (int i = 0; i < 7; ++i) { const float q = i / 7.0f; const vec3 p = q < 0.5f ? glm::mix(r, a, q * 2) : glm::mix(a, g, q * 2 - 1); b.gem(p - fw * 0.30f + Y * 0.08f, 0.09f, 0.30f, 4, paint({1.0f, 0.55f, 0.25f}, 2.2f)); }
            b.sphere(h, {0.40f, 0.32f, 0.44f}, paint(skin, 2.1f), 9, 14);
            b.sphere(h + fw * 0.34f - Y * 0.08f, {0.30f, 0.17f, 0.30f}, paint(belly, 2.1f), 7, 12);
            const bool open = spitT < 0.35f;
            b.sphere(h + fw * 0.42f - Y * (open ? 0.24f : 0.18f), {0.22f, open ? 0.13f : 0.03f, 0.20f}, paint({0.35f, 0.05f, 0.10f}, 2), 6, 10);
            for (int s = -1; s <= 1; s += 2) {
                const vec3 y = h + lf * (0.22f * s) + fw * 0.20f + Y * 0.20f;
                b.sphere(y, vec3(0.11f), paint({1, 1, 0.8f}, 2.6f), 6, 9);
                b.sphere(y + glm::normalize(viewer - y) * 0.075f, {0.035f, 0.07f, 0.035f}, paint({0.1f, 0.02f, 0.05f}, 2), 5, 7);
                b.box(y + Y * 0.10f + fw * 0.03f, {0.11f, 0.025f, 0.09f}, paint(skin * 0.6f, 2), 0.01f);
                b.sphere(h + lf * (0.42f * s) + Y * 0.02f, {0.10f, 0.15f, 0.08f}, paint(belly, 2), 5, 8);   // monkey ears, of all things
                b.gem(h + fw * 0.55f + lf * (0.12f * s) - Y * 0.20f, 0.03f, 0.14f, 4, paint({1, 1, 0.95f}, 2.5f));
            }
        }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        const vec3 near(std::clamp(c.head.x, 8.0f, 52.0f), 0, std::clamp(c.head.z, 8.0f, 52.0f));
        daylight(s, near, {1.0f, 0.94f, 0.82f}, 6);
        sky(b, c.head, {0.08f, 0.45f, 0.95f}, {1.1f, 1.3f, 1.4f}, {0.15f, 0.55f, 0.75f}, 0);
        clouds(b, c.head, t, {1, 1, 1});
        b.sphere(c.head + glm::normalize(vec3(-0.5f, 0.6f, 0.5f)) * 140.0f, vec3(8), Glow({1.0f, 0.95f, 0.7f}, 6), 9, 16);
        for (int i = 0; i < 26; ++i) { Rng g(77 + i); const float x = g.range(-10, 70), z = g.range(-10, 70), w = g.range(0.6f, 1.6f), k = 0.5f + 0.5f * std::sin(t * 1.2f + i); bool land = false; for (int q = 0; q < 3; ++q) land |= xzDist({x, 0, z}, isle(q)) < wide(q) + 0.5f; if (!land) b.quad({x - w * k, 0.05f, z + 0.05f}, {x + w * k, 0.05f, z + 0.05f}, {x + w * k, 0.05f, z - 0.05f}, {x - w * k, 0.05f, z - 0.05f}, paint({0.85f, 1.0f, 1.0f}, 2.3f)); }
        for (int k = 0; k < 4; ++k) {
            const vec3 p = plate(k) + Y * (0.03f * std::sin(t * 2 + k)), col = fruit(k).col;
            if (k != power) { b.sphere(p, vec3(0.11f), paint(col, 2.5f), 9, 14); for (int i = 0; i < 9; ++i) { const float a = i * 2.4f, y = 0.09f - i * 0.02f, r = std::sqrt(std::max(0.0f, 0.0121f - y * y)); b.torus(p + vec3(std::cos(a) * r, y, std::sin(a) * r), glm::normalize(vec3(std::cos(a) * r, y, std::sin(a) * r)), 0.018f, 0.005f, 10, 4, paint(glm::mix(col, vec3(1), 0.55f), 2.6f)); } b.tube({p + Y * 0.10f, p + Y * 0.16f + X * 0.02f, p + Y * 0.17f + X * 0.06f}, 0.010f, 5, paint({0.35f, 0.6f, 0.25f})); }
            if (glm::length(c.head - p) < 4) sign(b, c.head, p + Y * 0.30f, fruit(k).name, 0.05f, col, 1.5f);
        }
        for (int i = 0; i < 3; ++i) if (chest[i] > 0) { const vec3 p = isle(i) + vec3(2.6f, 0.5f, -2.5f); for (int k = 0; k < 9; ++k) banana(b, p + vec3(0.18f * (k % 3 - 1), 0.05f + 0.10f * (k / 3) * chest[i], 0.12f * ((k * 5) % 3 - 1)), 0.22f, {1.0f, 0.85f, 0.25f}, 3, k * 1.3f); b.billboard(p + Y * 0.3f, c.head, 1.6f, D_SOFT, {1.0f, 0.8f, 0.3f}, 0.5f * chest[i], 3); }
        f.draw(c, m, s, b);
        for (const Foe& e : f.foes) if (e.id == serpent) { hydra(b, e, t, c.head); sign(b, c.head, e.w.pos + Y * 4.4f, "OLD TRIPLE", 0.25f, e.col, 1.6f); }
        Rng g((uint32_t)(t * 60));
        if (bolt > 0) { clawLight(b, c.hands[1].pos, boltTo, {1.0f, 0.95f, 0.5f}, g, 0.010f); clawLight(b, c.hands[1].pos, boltTo, {1, 1, 1}, g, 0.005f); }
        if (fist > 0) { const float l = 4.5f * std::sin(fist / 0.3f * 3.14159f); const vec3 p = c.hands[1].pos, q = p + fistDir * l; b.cyl(p, q, 0.035f, 0.05f, 9, paint({0.55f, 0.36f, 0.30f}, 2.2f), false); b.sphere(q, vec3(0.16f), paint({0.55f, 0.36f, 0.30f}, 2.3f), 8, 12); }
        if (power >= 0) for (const HandIn& h : c.hands) if (h.active) { if (power == 0) flame(b, h.pos + Y * 0.03f, 0.16f, t, {1.0f, 0.8f, 0.3f}, fruit(0).col); else b.billboard(h.pos, c.head, 0.22f, D_SOFT, fruit(power).col, 0.45f, 3); }
        meter(b, c, 1 - special / 7, power < 0 ? vec3(0.5f) : fruit(power).col, f.hp / f.full);
    }
    void wrist(std::string& big, std::string& small) const override { big = "LEVEL " + std::to_string(level); small = std::to_string(beaten) + " OF 3 CAPTAINS   " + (power < 0 ? "NO FRUIT" : fruit(power).name); }
    std::string objective() const override { return power < 0 ? "Eat a fruit" : serpent >= 0 ? "Beat Old Triple" : "Beat the three captains"; }
    bool tense() const override { return serpent >= 0; }
    void bot(Ctx& c, const Map& m) override {
        if (power < 0) { for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); } const vec3 p = plate(0); if (xzDist(p, c.head) > 0.6f) c.head += flatDir(c.head, p) * (3 * c.dt); c.hands[1].pos = p; c.grab[1] = true; return; }
        f.bot(c, m, 3);
        const int k = f.aimed(c, 1, 9, -1);
        c.hands[1].trigger = k >= 0;
        if (k >= 0) c.hands[1].rot = gripFor(f.foes[k].mid() - c.hands[1].pos);
        c.hands[0].trigger = std::fmod(clock, 0.5f) < 0.1f;
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        if (!which) { head = isle(0) + vec3(0, 1.05f, 3.6f); at = isle(0) + vec3(0, 0.95f, -2); return; }
        power = which == 1 ? 0 : 2;
        beaten = 3;
        for (float& q : chest) q = 1;
        for (Foe& e : f.foes) e.hp = 0;
        f.foes.clear();
        Foe& e = f.add(m, isle(2) - Z * 2.0f, 330, 2.6f);
        e.kind = 3; e.boss = true; e.speed = 0.001f; e.col = {0.35f, 0.95f, 0.6f}; e.w.yaw = 0; e.hp = 200;
        serpent = e.id;
        rise = 1;
        head = isle(2) + vec3(0.4f, 1.0f, which == 9 ? 3.4f : 5.0f);
        at = isle(2) + vec3(0, 1.8f, -2);
        c.hands[1].pos = head + vec3(0.25f, -0.18f, -0.5f);
        c.hands[0].pos = head + vec3(-0.4f, -0.3f, -0.5f);
        bolt = 1;
        boltTo = mouth(e, 1, c.time);
        spitT = 0.2f;
        f.sparks(c, boltTo, {1, 0.9f, 0.4f}, 20, 1.5f);
    }
};
void buildIsles(Map& m) {
    const float n = Isles::kSize;
    outdoors(m, "Fruit Isles", "isles", n, 714);
    Builder& b = m.b;
    Rng& g = m.rng;
    slab(b, -110, -110, n + 110, n + 110, 0.004f, {0.10f, 0.52f, 0.78f}, 1.9f);
    for (int i = 0; i < 3; ++i) {
        const vec3 p = Isles::isle(i);
        const float r = Isles::wide(i);
        const vec3 leaf = i == 0 ? vec3(0.42f, 0.76f, 0.32f) : i == 1 ? vec3(0.62f, 0.52f, 0.82f) : vec3(0.40f, 0.36f, 0.40f), sand = i == 2 ? vec3(0.55f, 0.48f, 0.48f) : vec3(0.98f, 0.86f, 0.60f);
        b.cyl(p, p + Y * 0.012f, r + 2.2f, r + 2.2f, 48, paint({0.22f, 0.72f, 0.85f}, 2));
        b.cyl(p, p + Y * 0.020f, r + 0.7f, r + 0.7f, 48, paint({0.75f, 0.96f, 0.98f}, 2.1f));
        b.cyl(p, p + Y * 0.028f, r, r, 48, paint(sand, 2));
        b.cyl(p, p + Y * 0.036f, r * 0.80f, r * 0.80f, 40, paint(leaf, 1.9f));
        for (int k = 0; k < 90; ++k) { const float a = g.range(0, 6.28f), d = r * 0.78f * std::sqrt(g.f()), h = g.range(0.06f, 0.18f); const vec3 q = p + vec3(std::cos(a) * d, 0.036f, std::sin(a) * d); b.gem(q + Y * (h * 0.45f), 0.02f, h, 3, paint(leaf * g.range(0.8f, 1.3f), 2)); }
        for (int k = 0; k < 9; ++k) {
            const float a = k * 0.698f + 0.35f * i, d = r * g.range(0.84f, 0.94f), h = g.range(3, 5);
            const vec3 q = p + vec3(std::cos(a) * d, 0, std::sin(a) * d);
            const float lean = g.range(0.4f, 1.4f);
            if (i == 0) palm(b, q, h, lean, 800 + k);
            else if (i == 1) { b.cyl(q, q + Y * h * 0.7f, 0.16f, 0.11f, 8, paint({0.95f, 0.88f, 0.85f}, 2)); b.lathe(q + Y * (h * 0.6f), {{1.1f, 0}, {1.0f, 0.30f}, {0.6f, 0.62f}, {0.01f, 0.75f}}, 16, paint(k % 2 ? vec3(0.95f, 0.40f, 0.60f) : vec3(0.45f, 0.70f, 0.98f), 2)); for (int s = 0; s < 5; ++s) { const float u = s * 1.257f; b.sphere(q + vec3(std::cos(u) * 0.62f, h * 0.6f + 0.55f, std::sin(u) * 0.62f), vec3(0.11f), paint({1, 1, 1}), 4, 7); } }
            else { b.rock(q + Y * 0.6f, {0.8f, 1.2f, 0.7f}, 850 + k, paint({0.32f, 0.26f, 0.32f}, 1.9f)); b.gem(q + Y * 1.5f, 0.16f, 0.7f, 5, Glow({1.0f, 0.4f, 0.2f}, 2.4f)); }
            b.cbox(q + Y * 0.8f, {0.2f, 0.8f, 0.2f});
        }
        // a chest, a flag
        auto q = b.at(p + vec3(2.6f, 0, -2.5f), 0.3f);
        b.solid({0, 0.22f, 0}, {0.42f, 0.22f, 0.28f}, paint({0.60f, 0.36f, 0.20f}, 2));
        for (const float x : {-0.36f, 0.0f, 0.36f}) b.box({x, 0.23f, 0}, {0.035f, 0.235f, 0.295f}, paint({1.0f, 0.8f, 0.3f}, 2.1f), 0);
        b.cyl({-1.6f, 0, 0}, {-1.6f, 3.4f, 0}, 0.05f, 0.04f, 7, paint({0.8f, 0.7f, 0.5f}, 2));
        b.quad({-1.56f, 2.4f, 0}, {-0.4f, 2.5f, 0.1f}, {-0.4f, 3.2f, 0.1f}, {-1.56f, 3.3f, 0}, paint(i == 0 ? vec3(1.0f, 0.5f, 0.3f) : i == 1 ? vec3(0.7f, 0.5f, 1.0f) : vec3(0.9f, 0.25f, 0.3f), 2));
        b.quad({-0.4f, 2.5f, 0.09f}, {-1.56f, 2.4f, -0.01f}, {-1.56f, 3.3f, -0.01f}, {-0.4f, 3.2f, 0.09f}, paint(i == 0 ? vec3(0.9f, 0.45f, 0.28f) : i == 1 ? vec3(0.6f, 0.45f, 0.9f) : vec3(0.8f, 0.2f, 0.25f), 2));
    }
    for (int e = 0; e < 3; ++e) {   // plank ways over the shallows
        const vec3 a = Isles::isle(e), z = Isles::isle((e + 1) % 3), d = glm::normalize(z - a);
        const float from = Isles::wide(e) - 0.5f, to = glm::length(z - a) - Isles::wide((e + 1) % 3) + 0.5f;
        for (float s = from; s < to; s += 0.42f) { auto q = b.at(a + d * s + Y * 0.045f, yawOf(d), 0, g.range(-0.01f, 0.01f)); b.box({0, 0, 0}, {0.85f, 0.03f, 0.185f}, paint(vec3(0.72f, 0.50f, 0.32f) * g.range(0.82f, 1.1f), 1.9f), 0.01f); }
        const vec3 sd = glm::cross(Y, d);
        for (int k = -1; k <= 1; k += 2) { vec3 was(0); for (float s = from; s < to + 1; s += 2.4f) { const vec3 p = a + d * s + sd * (0.95f * k); b.cyl(p, p + Y * 0.75f, 0.06f, 0.05f, 6, paint({0.55f, 0.36f, 0.22f}, 2)); if (s > from) b.tube({was + Y * 0.68f, (was + p) * 0.5f + Y * 0.52f, p + Y * 0.68f}, 0.02f, 5, paint({0.92f, 0.82f, 0.6f}, 2)); was = p; } }
    }
    {   // the table with the fruit
        const vec3 p = Isles::isle(0) + vec3(0, 0, 1.2f);
        b.solid(p + Y * 0.62f, {2.6f, 0.05f, 0.30f}, paint({0.75f, 0.50f, 0.30f}, 2));
        for (int e = -1; e <= 1; e += 2) b.solid(p + vec3(e * 2.3f, 0.29f, 0), {0.08f, 0.29f, 0.22f}, paint({0.55f, 0.35f, 0.22f}, 2));
        for (int k = 0; k < 4; ++k) b.lathe(Isles::plate(k) - Y * 0.18f, {{0.07f, 0}, {0.05f, 0.02f}, {0.12f, 0.05f}, {0.17f, 0.07f}, {0.01f, 0.055f}}, 14, paint({0.98f, 0.95f, 0.9f}, 2.2f));
    }
    {   // the ship you came with
        auto q = b.at({3.5f, 0, 54}, 0.8f);
        for (int k = 0; k < 7; ++k) { const float y = 0.2f + 0.25f * k, w = 0.9f + 0.16f * k; b.box({0, y, 0}, {w, 0.13f, 3.0f + 0.10f * k}, paint(vec3(0.62f, 0.38f, 0.22f) * (0.8f + 0.05f * k), 1.9f), 0.05f); }
        b.box({0, 1.95f, 0}, {1.9f, 0.05f, 3.5f}, paint({0.8f, 0.58f, 0.36f}, 1.9f), 0.02f);
        b.cyl({0, 1.9f, 0}, {0, 8, 0}, 0.13f, 0.08f, 8, paint({0.5f, 0.33f, 0.2f}, 2));
        for (int k = 0; k < 5; ++k) { const float z0 = 0.05f + 0.55f * std::sin(k * 0.628f), z1 = 0.05f + 0.55f * std::sin((k + 1) * 0.628f), y0 = 3.2f + k * 0.8f; for (int w = 0; w < 2; ++w) { const float s = w ? -0.02f : 0; const vec3 p0(-2, y0, z0 + s), p1(2, y0, z0 + s), p2(2, y0 + 0.8f, z1 + s), p3(-2, y0 + 0.8f, z1 + s); const Mat k2 = paint(k % 2 ? vec3(1, 0.98f, 0.92f) : vec3(0.95f, 0.35f, 0.3f), 2.1f); if (w) b.quad(p1, p0, p3, p2, k2); else b.quad(p0, p1, p2, p3, k2); } }
        b.cbox({0, 1, 0}, {1.6f, 1, 3.4f});
    }
    for (int i = 0; i < 9; ++i) { const float a = i * 0.698f + 0.2f, r = g.range(70, 100), k = g.range(5, 12); b.rock(vec3(30, 0, 30) + vec3(std::cos(a) * r, 0, std::sin(a) * r), {k * 1.5f, k, k * 1.3f}, 900 + i, paint({0.35f, 0.62f, 0.55f}, 1.8f)); }
    m.mark("spawn", Isles::isle(0) + vec3(0, 0, 3.4f), 3.14159f);
    lamps(m, n, {1.0f, 0.95f, 0.85f}, 5);
    m.finish();
}
More* makeIsles() { return new Isles(); }
}  // namespace arcade
