// PORTAL PEEL: jellies on a moon, a blaster and two holes in the world.   SPLAT SQUAD: four against four with paint.
#include <algorithm>
#include <cmath>

#include "game/party.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0);

namespace arcade {
// ============================================================================================== PORTAL PEEL
struct Portal : More {
    static constexpr float kSize = 36, kMid = 18, kPit = 2.4f;
    static constexpr int kWaves = 8;
    static vec3 pit() { return {kMid + 9, 0, kMid - 3}; }
    static vec3 rift(int i) { static const vec3 p[4] = {{6, 0, 5}, {30, 0, 5}, {4, 0, 25}, {31, 0, 29}}; return p[i % 4]; }
    struct Hole { bool on = false; vec3 pos{0}, n{0, 1, 0}; float born = 0; } hole[2];
    Brawl f;
    int wave = 0, toCome = 0, core = 0, next = 0, sent = 0, dunked = 0;
    float gapT = 0, waitT = 0, fireT = 0, kick = 0, jumpT = 0, heat = 0, clock = 0;
    bool over_ = false;
    struct Falling { vec3 pos; float vel, scale; vec3 col; };
    std::vector<Falling> falling;
    int tune() const override { return MUS_ARENA; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Portal();
        id = keep;
        Foe& e = f.add(m, {kMid, 0, kMid}, 300, 1.2f);
        e.team = 0;
        e.kind = 3;
        e.stun = 1e9f;
        e.w.pos = {kMid, 0, kMid};
        core = e.id;
        waitT = 3;
        c.banner("PORTAL PEEL", "do not let them eat the banana core", 4, {0.8f, 0.5f, 1.0f});
        c.tell("Right trigger: blaster. Left trigger: portals, one orange, one blue. Put one over the black hole!", 10);
    }
    const Foe* heart() const { for (const Foe& e : f.foes) if (e.id == core) return &e; return nullptr; }
    static bool overPit(const vec3& p) { return xzDist(p, pit()) < kPit; }
    void place(Ctx& c, const Map& m) {
        const HandIn& h = c.hands[0];
        const vec3 d = aimOf(h);
        CastHit q;
        if (!m.bakeWorld.raycast(h.pos, d, 26, q)) { c.sound(SND_BUZZ, 0.4f); return; }
        Hole& o = hole[next];
        o.on = true;
        o.born = 0;
        o.pos = q.point + q.normal * 0.03f;
        o.n = q.normal;
        next ^= 1;
        c.soundAt(SND_SWELL, o.pos, 0.6f, 2.0f + 0.3f * next);
        c.buzz(0, 0.6f);
        f.ring(o.pos, next ? vec3(1.0f, 0.55f, 0.1f) : vec3(0.2f, 0.6f, 1.0f), 1.6f);
    }
    void update(Ctx& c, const Map& m) override {
        kick = std::max(0.0f, kick - 7 * c.dt);
        for (Hole& o : hole) o.born = std::min(1.0f, o.born + c.dt * 4);
        for (size_t i = 0; i < falling.size();) { Falling& q = falling[i]; q.vel += 5 * c.dt; q.pos.y -= q.vel * c.dt; q.scale *= std::exp(-1.8f * c.dt); if (q.pos.y < -2.5f) { q = falling.back(); falling.pop_back(); } else ++i; }
        if (over(c, m)) { f.update(c, m); return; }
        clock += c.dt;
        fireT = std::max(0.0f, fireT - c.dt);
        jumpT = std::max(0.0f, jumpT - c.dt);
        heat = std::max(0.0f, heat - 0.55f * c.dt);
        if (click(c, 0)) place(c, m);
        f.slap(c, 9);
        if (c.hands[1].shooting() && fireT <= 0 && heat < 1) { fireT = 0.17f; heat += 0.12f; kick = 1; f.shoot(c, 1, 17, 6, 0.045f, {0.55f, 1.0f, 0.35f}); c.sound(SND_SHOT, 0.3f, 2.0f); if (heat >= 1) { heat = 1.5f; c.tell("Too hot! Let it cool", 1.2f); c.sound(SND_EMPTY); } }
        if (hole[0].on && hole[1].on) {
            for (Foe& e : f.foes) {
                if (e.team == 0) continue;
                e.back = std::max(e.back, 0.0f);
                for (int k = 0; k < 2; ++k) {
                    if (xzDist(e.w.pos, hole[k].pos) > 0.62f || hole[k].pos.y > 1.4f || (e.score && clock < e.score * 0.01f)) continue;
                    const Hole& o = hole[1 - k];
                    c.soundAt(SND_BOING, e.mid(), 0.7f, 1.5f);
                    f.sparks(c, e.mid(), k ? vec3(0.2f, 0.6f, 1.0f) : vec3(1.0f, 0.55f, 0.1f), 10);
                    if (overPit(o.pos)) {
                        falling.push_back({pit() + Y * 0.9f, 0, e.scale, e.col});
                        c.soundAt(SND_SQUEAK, pit(), 1, 0.7f);
                        ++dunked;
                        c.coins(1);
                        f.hurt(c, e, 9999, e.w.pos, -1, 0);
                    } else { e.w.pos = flat(m.nav.nearest(flat(o.pos + o.n * 0.7f))); e.w.path.clear(); e.score = (int)((clock + 2) * 100); e.stun = 0.6f; }
                    break;
                }
            }
            for (int k = 0; k < 2; ++k) if (jumpT <= 0 && glm::length(c.head - hole[k].pos) < 0.75f) {   // you, too
                const Hole& o = hole[1 - k];
                jumpT = 1.5f;
                c.sound(SND_SWELL, 0.7f, 1.6f);
                if (overPit(o.pos)) { c.teleport({kMid, 0, kMid + 3}); f.hurtMe(c, 15); c.tell("The black hole spat you out", 2.5f); }
                else c.teleport(m.nav.nearest(flat(o.pos + o.n * 0.8f)));
                break;
            }
        }
        f.update(c, m);
        for (Foe& e : f.foes) if (e.id == core) { e.stun = 1e9f; e.push = vec3(0); e.w.pos = {kMid, 0, kMid}; }
        if (!heart()) { lose(c, "THE CORE IS EATEN", "wave " + std::to_string(wave) + " of 8"); return; }
        if (f.hp <= 0) { lose(c, "JELLIED", "wave " + std::to_string(wave) + " of 8"); return; }
        if (toCome > 0 && (gapT -= c.dt) <= 0) {
            gapT = std::max(0.55f, 1.9f - 0.15f * wave);
            --toCome;
            const bool big = wave % 4 == 0 && toCome == 0;
            const vec3 r = rift(sent++ * 3 + wave);
            Foe& e = f.add(m, r, big ? 120.0f + 12 * wave : 13.0f + 4.0f * wave, big ? 2.2f : 0.8f + 0.06f * (sent % 5));
            static const vec3 cols[5] = {{0.40f, 0.95f, 0.55f}, {1.0f, 0.45f, 0.75f}, {0.35f, 0.75f, 1.0f}, {1.0f, 0.75f, 0.25f}, {0.75f, 0.45f, 1.0f}};
            e.kind = 1;
            e.col = cols[sent % 5];
            e.speed = big ? 0.75f : 0.95f + 0.06f * wave;
            e.dmg = big ? 18 : 6;
            e.ranged = !big && wave > 2 && sent % 4 == 0;
            e.boss = big;
            if (big) { e.name = "GRAND JELLY"; c.sound(SND_ROAR, 0.8f, 0.8f); }
            f.ring(r + Y * 0.3f, e.col, 2);
            c.soundAt(SND_SQUELCH, r, 0.7f);
        }
        if (toCome > 0 || f.alive(1) > 0) return;
        if (wave == kWaves) { win(c, "THE MOON IS SAVED!", 220, dunked); return; }
        if (waitT <= 0) { waitT = 5; c.coins(10); f.hp = std::min(f.full, f.hp + 25); for (Foe& e : f.foes) if (e.id == core) e.hp = std::min(e.full, e.hp + 30); c.banner("WAVE " + std::to_string(wave) + " CLEARED", "+10 COINS", 2, {0.6f, 1.0f, 0.5f}); }
        else if ((waitT -= c.dt) <= 0) { waitT = 0; ++wave; toCome = 5 + wave * 2; gapT = 0.5f; c.banner("WAVE " + std::to_string(wave) + " OF 8", wave == 4 || wave == 8 ? "something huge is coming" : "", 2.2f, {1.0f, 0.6f, 0.9f}); c.sound(SND_ALARM, 0.4f); }
    }
    static void ringHole(Builder& b, const Hole& o, const vec3& col, float t, bool pair, const vec3& eye) {
        const float r = 0.72f * smooth01(o.born);
        const vec3 u = glm::normalize(glm::cross(std::fabs(o.n.y) > 0.8f ? X : Y, o.n)), v = glm::cross(o.n, u);
        b.cyl(o.pos, o.pos + o.n * 0.01f, r, r, 30, pair ? Glow(col * 0.35f, 1.9f) : paint({0.05f, 0.04f, 0.10f}, 2));
        for (int i = 0; i < 3; ++i) b.torus(o.pos + o.n * 0.02f, o.n, r * (1.0f - 0.24f * i), 0.035f - 0.009f * i, 36, 5, Glow(glm::mix(col, vec3(1), 0.2f * i), 4.0f - i));
        for (int i = 0; i < 12; ++i) { const float a = t * 3 + i * 0.5236f, k = r * (0.95f - 0.8f * std::fmod(t * 0.7f + i * 0.31f, 1.0f)); b.sphere(o.pos + o.n * 0.04f + (u * std::cos(a) + v * std::sin(a)) * k, vec3(0.028f), Glow(glm::mix(col, vec3(1), 0.5f), 4), 4, 6); }
        b.billboard(o.pos + o.n * 0.2f, eye, r * 3, D_SOFT, col, 0.4f, 3);
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        daylight(s, {kMid, 0, kMid}, {1.0f, 0.82f, 0.95f}, 6);
        sky(b, c.head, {0.06f, 0.03f, 0.22f}, {0.85f, 0.35f, 0.85f}, {0.3f, 0.15f, 0.4f}, 1);
        const vec3 pl = c.head + glm::normalize(vec3(-0.45f, 0.42f, -1)) * 140.0f;
        b.sphere(pl, vec3(21), Glow({0.95f, 0.68f, 0.35f}, 2.1f), 14, 24);
        for (int i = 0; i < 4; ++i) b.torus(pl, glm::normalize(vec3(0.4f, 1, 0.3f)), 27.0f + 3.0f * i, 1.1f, 60, 4, Glow(vec3(1.0f, 0.82f, 0.6f) * (1 - 0.15f * i), 2.2f));
        b.sphere(c.head + glm::normalize(vec3(0.8f, 0.35f, -0.4f)) * 140.0f, vec3(5), Glow({0.6f, 0.95f, 1.0f}, 2.3f), 9, 14);
        for (int i = 0; i < 4; ++i) {   // rifts: tears in the air
            const vec3 p = rift(i) + Y * 1.2f, sd = glm::normalize(glm::cross(Y, flat(c.head - p) + vec3(0, 0, 0.01f)));
            for (int k = 0; k < 9; ++k) { const float y = -1.05f + k * 0.26f, w = 0.42f * (1 - std::fabs(k - 4) / 4.6f) * (0.85f + 0.15f * std::sin(t * 5 + k * 1.7f + i)); b.box(p + Y * y, {w * std::fabs(sd.x) + 0.02f, 0.13f, w * std::fabs(sd.z) + 0.02f}, Glow({0.25f, 1.0f, 0.65f}, 2.2f), 0); }
            b.billboard(p, c.head, 3.6f, D_SOFT, {0.2f, 1.0f, 0.6f}, 0.5f, 3);
        }
        if (const Foe* e = heart()) {   // the core: one banana, very well looked after
            const vec3 p(kMid, 1.55f + 0.06f * std::sin(t * 1.5f), kMid);
            const vec3 col = e->hitT > 0 ? vec3(1.0f, 0.3f, 0.3f) : vec3(1.0f, 0.85f, 0.25f);
            banana(b, p, 0.75f, col, 3.5f, t * 0.8f);
            for (int i = 0; i < 2; ++i) b.torus(p, glm::normalize(vec3(std::sin(t + i * 2), 1.2f, std::cos(t * 0.8f + i * 2))), 0.68f + 0.12f * i, 0.018f, 36, 5, Glow({0.5f, 0.9f, 1.0f}, 4));
            b.billboard(p, c.head, 2.6f, D_SOFT, col, 0.6f, 3);
            bar(b, c.head, p + Y * 0.95f, 1.4f, 0.09f, e->hp / e->full, e->hp > 100 ? vec3(0.4f, 1.0f, 0.5f) : vec3(1.0f, 0.35f, 0.25f));
        }
        const vec3 q = pit() + Y * 0.32f;
        for (int i = 0; i < 26; ++i) { const float k = std::fmod(i / 26.0f + t * 0.22f, 1.0f), a = i * 2.4f + k * 7; const float r = kPit * 0.92f * (1 - k); b.sphere(q + vec3(std::cos(a) * r, 0.02f + 0.03f * k, std::sin(a) * r), vec3(0.03f + 0.03f * (1 - k)), Glow({0.7f, 0.4f, 1.0f}, 3), 4, 6); }
        for (const Falling& o : falling) { b.sphere(o.pos + Y * 0.4f, vec3(0.42f * o.scale), paint(o.col, 2.3f), 8, 12); for (int e = -1; e <= 1; ++e) b.sphere(o.pos + Y * (0.4f + 0.5f * o.scale) + X * (0.2f * e * o.scale), vec3(0.1f * o.scale), paint({1, 1, 1}), 5, 8); }
        f.draw(c, m, s, b);
        for (int k = 0; k < 2; ++k) if (hole[k].on) ringHole(b, hole[k], k ? vec3(0.2f, 0.6f, 1.0f) : vec3(1.0f, 0.55f, 0.1f), t, hole[0].on && hole[1].on, c.head);
        blaster(b, c.hands[1], heat >= 1 ? vec3(1.0f, 0.35f, 0.2f) : vec3(0.35f, 0.75f, 0.35f), kick);
        blaster(b, c.hands[0], next ? vec3(0.25f, 0.55f, 1.0f) : vec3(1.0f, 0.55f, 0.15f), 0);
        if (c.hands[0].active) { CastHit h; const vec3 d = aimOf(c.hands[0]), o = c.hands[0].pos + d * 0.25f; if (m.bakeWorld.raycast(o, d, 26, h)) b.torus(h.point + h.normal * 0.02f, h.normal, 0.20f, 0.012f, 24, 4, Glow(next ? vec3(0.3f, 0.65f, 1.0f) : vec3(1.0f, 0.6f, 0.2f), 3.5f)); }
        if (c.hands[1].active) bar(b, c.head, c.hands[1].pos + Y * 0.12f, 0.12f, 0.012f, 1 - std::min(1.0f, heat), {0.5f, 1.0f, 0.4f});
        if (c.hands[0].active) bar(b, c.head, c.hands[0].pos + Y * 0.12f, 0.12f, 0.012f, f.hp / f.full, {1.0f, 0.4f, 0.4f});
    }
    void wrist(std::string& big, std::string& small) const override { big = "WAVE " + std::to_string(std::max(1, wave)) + "/8"; const Foe* e = heart(); small = "CORE " + std::to_string(e ? (int)e->hp : 0) + "   DUNKED " + std::to_string(dunked); }
    std::string objective() const override { return "Guard the core"; }
    bool tense() const override { return wave >= 7; }
    void bot(Ctx& c, const Map& m) override {
        f.bot(c, m, 2.8f);
        HandIn& l = c.hands[0];
        l.trigger = 0;
        if (!hole[0].on || !hole[1].on) { const vec3 to = hole[0].on ? pit() + Y * 0.3f : vec3(kMid, 0, kMid - 2.0f); l.pos = c.head + Y * 0.6f; l.rot = gripFor(to - l.pos); l.trigger = std::fmod(clock, 0.4f) < 0.2f; }
        const int k = f.aimed(c, 1, 14, -1);
        c.hands[1].trigger = k >= 0 && heat < 0.85f;
        if (k >= 0) c.hands[1].rot = gripFor(f.foes[k].mid() - c.hands[1].pos);
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        head = {kMid + 1.2f, 0.95f, kMid + 5.2f};
        at = {kMid, 1.0f, kMid};
        hole[0] = {true, {kMid - 1.4f, 0.03f, kMid + 1.3f}, Y, 1};
        hole[1] = {true, pit() + Y * 0.32f, Y, 1};
        if (which == 1) { head = pit() + vec3(-4.2f, 1.1f, 3.4f); at = pit() + Y * 0.4f; falling.push_back({pit() + Y * 0.9f, 0, 1, {1.0f, 0.45f, 0.75f}}); }
        if (which) for (int i = 0; i < 7; ++i) {
            const vec3 p = which == 1 ? vec3(kMid - 2 + i * 1.2f, 0, kMid - 3.0f + (i % 3)) : vec3(kMid - 2.0f + i * 0.75f, 0, kMid + 2.0f - 1.1f * (i % 3));
            static const vec3 cols[5] = {{0.40f, 0.95f, 0.55f}, {1.0f, 0.45f, 0.75f}, {0.35f, 0.75f, 1.0f}, {1.0f, 0.75f, 0.25f}, {0.75f, 0.45f, 1.0f}};
            Foe& e = f.add(m, p, 20, 0.85f + 0.12f * (i % 3));
            e.kind = 1; e.col = cols[i % 5]; e.w.yaw = 0.2f - 0.1f * i; e.phase = i; e.wind = i % 3 == 0;
        }
        c.hands[0].pos = head + vec3(-0.28f, -0.20f, -0.5f);
        c.hands[1].pos = head + vec3(0.26f, -0.18f, -0.5f);
        c.hands[0].rot = gripFor(at - c.hands[0].pos);
        c.hands[1].rot = gripFor(at - c.hands[1].pos);
        if (which) { kick = 1; f.bolts.push_back({c.hands[1].pos + aimOf(c.hands[1]) * 1.2f, aimOf(c.hands[1]) * 17.0f, 1, 1, 0.045f, -1, 0, {0.55f, 1.0f, 0.35f}, 0}); }
        wave = 3;
    }
};
void buildPortal(Map& m) {
    const float n = Portal::kSize;
    outdoors(m, "Portal Peel", "portal", n, 815);
    Builder& b = m.b;
    Rng& g = m.rng;
    slab(b, -90, -90, n + 90, n + 90, 0.004f, {0.80f, 0.42f, 0.68f}, 1.8f);
    for (int i = 0; i < 46; ++i) {   // craters
        const float x = g.range(-24, n + 24), z = g.range(-24, n + 24), r = g.range(0.4f, 2.4f);
        const vec3 p(x, 0.010f, z);
        if (xzDist(p, {18, 0, 18}) < 4.5f || xzDist(p, Portal::pit()) < 5) continue;
        b.cyl(p, p + Y * 0.006f, r, r, 22, paint({0.62f, 0.30f, 0.56f}, 1.8f));
        b.torus(p, Y, r, 0.10f * std::sqrt(r), 26, 5, paint({0.94f, 0.58f, 0.80f}, 1.9f));
    }
    for (int i = 0; i < 30; ++i) { const float a = i * 0.2094f, r = 25.0f + g.range(0, 12), k = g.range(3, 7); b.rock({18 + std::cos(a) * r, 0.2f, 18 + std::sin(a) * r}, {k, k * 1.3f, k}, 30 + i, paint(vec3(0.58f, 0.30f, 0.62f) * g.range(0.8f, 1.15f), 1.8f)); }
    static const float cover[7][3] = {{10, 12, 1.0f}, {24, 25, 1.1f}, {9, 24, 1.0f}, {17, 8, 1.2f}, {26, 7, 0.9f}, {14, 30, 1.0f}, {30, 21, 0.8f}};
    for (int i = 0; i < 7; ++i) { const auto& q = cover[i]; b.rock({q[0], 0.6f, q[1]}, {q[2], q[2] * 1.3f, q[2]}, 300 + i, paint({0.55f, 0.32f, 0.66f}, 1.9f)); b.cbox({q[0], 0.9f, q[1]}, {q[2] * 0.75f, 0.9f, q[2] * 0.75f}); for (int k = 0; k < 4; ++k) { const float a = k * 1.57f + i, h = g.range(0.6f, 1.4f); b.gem({q[0] + std::cos(a) * q[2] * 1.1f, h * 0.4f, q[1] + std::sin(a) * q[2] * 1.1f}, 0.13f, h, 5, Glow(k % 2 ? vec3(0.35f, 0.95f, 0.95f) : vec3(0.95f, 0.65f, 1.0f), 2.3f)); } }
    // the core's stand
    const vec3 mid(18, 0, 18);
    for (int i = 0; i < 3; ++i) b.cyl(mid + Y * (0.012f + 0.09f * i), mid + Y * (0.10f + 0.09f * i), 1.9f - 0.45f * i, 1.85f - 0.45f * i, 32, paint(i % 2 ? vec3(0.35f, 0.38f, 0.50f) : vec3(0.88f, 0.88f, 0.95f), 2));
    b.lathe(mid + Y * 0.28f, {{0.5f, 0}, {0.34f, 0.10f}, {0.28f, 0.45f}, {0.55f, 0.62f}, {0.60f, 0.70f}, {0.01f, 0.66f}}, 18, paint({0.75f, 0.76f, 0.85f}, 2));
    b.cbox(mid + Y * 0.45f, {0.40f, 0.45f, 0.40f});
    for (int i = 0; i < 4; ++i) { const float a = i * 1.5708f + 0.785f; const vec3 p = mid + vec3(std::cos(a), 0, std::sin(a)) * 1.55f; b.cyl(p, p + Y * 0.95f, 0.07f, 0.05f, 8, paint({0.35f, 0.38f, 0.50f}, 2)); b.sphere(p + Y * 1.0f, vec3(0.09f), Glow({0.4f, 0.9f, 1.0f}, 3), 6, 9); }
    // the black hole in its bath
    const vec3 p = Portal::pit();
    b.lathe(p, {{Portal::kPit + 0.45f, 0}, {Portal::kPit + 0.40f, 0.34f}, {Portal::kPit + 0.12f, 0.42f}, {Portal::kPit, 0.31f}}, 40, paint({0.42f, 0.42f, 0.55f}, 2));
    for (int i = 0; i < 6; ++i) { const float r = Portal::kPit * (1 - i / 6.0f); b.cyl(p + Y * (0.30f + 0.002f * i), p + Y * (0.302f + 0.002f * i), r, r, 40, paint(glm::mix(vec3(0.42f, 0.18f, 0.72f), vec3(0.01f, 0, 0.03f), i / 3.0f > 1 ? 1.0f : i / 3.0f), 1.9f)); }
    b.cbox(p + Y * 0.15f, {Portal::kPit, 0.15f, Portal::kPit});
    for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f; b.box(p + vec3(std::cos(a) * (Portal::kPit + 0.42f), 0.22f, std::sin(a) * (Portal::kPit + 0.42f)), {0.09f, 0.09f, 0.09f}, Glow(i % 2 ? vec3(1.0f, 0.75f, 0.2f) : vec3(0.15f), 2.2f), 0.02f); }
    // the base: a dome, a dish, a rocket
    b.lathe({7, 0, 15}, {{2.2f, 0}, {2.2f, 0.4f}, {2.0f, 1.2f}, {1.4f, 1.9f}, {0.5f, 2.25f}, {0.01f, 2.3f}}, 24, paint({0.90f, 0.90f, 0.96f}, 2));
    for (int i = 0; i < 5; ++i) b.sphere(vec3(7, 0.95f, 15) + dirOf(i * 0.62f + 0.35f) * 1.98f, {0.28f, 0.28f, 0.28f}, Glow({0.45f, 0.9f, 1.0f}, 2.4f), 7, 11);
    b.cbox({7, 1, 15}, {1.7f, 1, 1.7f});
    b.lathe({28, 0.6f, 13.5f}, {{0.45f, 0}, {0.70f, 0.3f}, {0.72f, 2.4f}, {0.45f, 3.4f}, {0.01f, 4.1f}}, 18, paint({0.95f, 0.95f, 1.0f}, 2));
    b.torus({28, 2.5f, 13.5f}, Y, 0.72f, 0.07f, 26, 6, paint({1.0f, 0.4f, 0.35f}, 2));
    for (int i = 0; i < 4; ++i) { const float a = i * 1.5708f; b.box({28 + std::cos(a) * 0.8f, 0.6f, 13.5f + std::sin(a) * 0.8f}, {0.06f + 0.22f * std::fabs(std::cos(a)), 0.6f, 0.06f + 0.22f * std::fabs(std::sin(a))}, paint({1.0f, 0.4f, 0.35f}, 2), 0.02f); }
    b.cbox({28, 1.5f, 13.5f}, {0.7f, 1.5f, 0.7f});
    m.mark("spawn", {18, 0, 22}, 3.14159f);
    lamps(m, n, {1.0f, 0.85f, 1.0f}, 4);
    m.finish();
}
More* makePortal() { return new Portal(); }

// ============================================================================================== SPLAT SQUAD
struct Splat : More {
    static constexpr float kX = 34;
    static constexpr int kGoal = 25;
    Brawl f;
    int score[2] = {}, tier = 0;
    float dead = 0, fireT = 0, kick = 0, clock = 0;
    struct Blot { vec3 pos, n; float size; vec3 col; };
    std::vector<Blot> blots;
    static vec3 team(int k) { return k ? vec3(1.0f, 0.28f, 0.25f) : vec3(0.22f, 0.60f, 1.0f); }
    static vec3 home(int t, int i) { return {8.5f + i * 5.6f, 0, t ? 4.0f : 30.0f}; }
    int tune() const override { return MUS_ARENA; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Splat();
        id = keep;
        f.respawn = 3;
        f.heal = 14;
        for (int t = 0; t < 2; ++t) for (int i = 0; i < 3 + t; ++i) {
            Foe& e = f.add(m, home(t, i), 24, 1.0f);
            e.team = t;
            e.ranged = true;
            e.col = team(t);
            e.tint = t ? vec3(4.0f, 1.3f, 1.2f) : vec3(1.2f, 2.0f, 4.2f);
            e.fur = 4;
            e.hat = 1 + i;
            e.dmg = 7;
            e.every = 1.05f;
            e.speed = 1.9f;
            e.stun = 2.5f;
            e.w.yaw = t ? 0 : 3.14159f;
        }
        c.banner("SPLAT SQUAD", "you are BLUE. First to 25!", 4, team(0));
        c.tell("Hold the right trigger to shoot. Duck behind the blocks.", 7);
    }
    void blot(const vec3& p, const vec3& n, float size, const vec3& col) { if (blots.size() >= 110) blots.erase(blots.begin()); blots.push_back({p, n, size, col}); }
    void update(Ctx& c, const Map& m) override {
        kick = std::max(0.0f, kick - 7 * c.dt);
        if (over(c, m)) { f.update(c, m); return; }
        clock += c.dt;
        fireT = std::max(0.0f, fireT - c.dt);
        if (dead > 0) { if ((dead -= c.dt) <= 0) { f.hp = f.full; f.shield = 2.5f; f.hurtT = 0; c.teleport({17, 0, 30}); } }
        else {
            f.slap(c, 12);
            if (c.hands[1].shooting() && fireT <= 0) {
                static const float wait[4] = {0.30f, 0.19f, 0.32f, 0.42f};
                fireT = wait[tier];
                kick = 1;
                const vec3 d = aimOf(c.hands[1]), sd = glm::normalize(glm::cross(Y, d) + vec3(1e-4f, 0, 0));
                for (int i = tier >= 2 ? -1 : 0; i <= (tier >= 2 ? 1 : 0); ++i) f.bolts.push_back({c.hands[1].pos + d * 0.22f, glm::normalize(d + sd * (0.06f * i)) * 15.0f, 2.5f, tier == 3 ? 10.0f : 8.0f, 0.055f, -1, 0, team(0), tier == 3 ? 0.9f : 0.0f});
                c.sound(SND_SQUELCH, 0.4f, 2.0f);
                c.buzz(1, 0.4f);
            }
        }
        for (const Bolt& q : f.bolts) {   // where they are about to land
            CastHit h;
            const float l = glm::length(q.vel);
            if (l > 0.1f && m.bakeWorld.raycast(q.pos, q.vel / l, l * c.dt + q.size, h)) { const float s = c.rng->range(0.35f, 0.7f); blot(h.point + h.normal * (0.012f + 0.0001f * (blots.size() % 60)), h.normal, s, q.col); }
        }
        const float before = f.hp;
        const int was = f.kills;
        f.update(c, m);
        for (const int id2 : f.fell) for (const Foe& e : f.foes) if (e.id == id2) { ++score[1 - e.team]; const float s = c.rng->range(1.0f, 1.6f); blot(e.w.pos + Y * (0.013f + 0.0001f * (blots.size() % 60)), Y, s, team(1 - e.team)); c.soundAt(SND_SPLAT, e.mid(), 0.7f, 1.2f); }
        if (f.kills / 3 != was / 3 && tier < 3) { ++tier; static const char* const n[4] = {"", "QUICK BLASTER", "TRIPLE BLASTER", "BIG SPLASH BLASTER"}; c.banner(n[tier], "three more splats, a better blaster", 2, {0.6f, 1.0f, 0.6f}); c.sound(SND_LEVELUP, 0.7f); }
        if (before > 0 && f.hp <= 0) { ++score[1]; dead = 3; c.tell("Splatted! Back in 3...", 2.8f); c.sound(SND_SPLAT); }
        if (score[0] >= kGoal) win(c, "BLUE WINS!", 150 + 3 * f.kills, f.kills);
        else if (score[1] >= kGoal) lose(c, "RED WINS", std::to_string(score[0]) + " to " + std::to_string(score[1]));
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        daylight(s, {17, 0, 17}, {1, 0.97f, 0.9f}, 6);
        sky(b, c.head, {0.20f, 0.60f, 1.0f}, {1.3f, 1.35f, 1.4f}, {0.6f, 0.75f, 0.9f}, 0);
        clouds(b, c.head, t, {1, 1, 1});
        for (const Blot& q : blots) { const vec3 u = glm::normalize(glm::cross(q.n, std::fabs(q.n.y) > 0.8f ? X : Y)); const vec3 v = glm::cross(q.n, u); const float r = q.size * 0.5f, z = q.pos.x * 37 + q.pos.z * 11;
            auto disc = [&](const vec3& p, float w) { b.cyl(p - q.n * 0.004f, p, w, w, 9, paint(q.col, 2.2f)); };
            disc(q.pos, r * 0.62f);
            for (int i = 0; i < 5; ++i) { const float a = z + i * 1.257f + 0.4f * std::sin(z * 3 + i * 5), k = 0.55f + 0.45f * std::fabs(std::sin(z + i * 7)); disc(q.pos + (u * std::cos(a) + v * std::sin(a)) * (r * k), r * (0.34f - 0.16f * k)); } }
        f.draw(c, m, s, b);
        for (const Foe& e : f.foes) if (e.back <= 0) {   // everybody has a blaster
            HandIn h;
            const vec3 fw = dirOf(e.w.yaw);
            h.active = true;
            h.pos = e.w.pos + fw * 0.52f + Y * 0.62f - glm::cross(Y, fw) * 0.16f;
            h.rot = gripFor(fw);
            blaster(b, h, team(e.team), e.cool > e.every * 0.8f ? 1.0f : 0.0f);
        }
        if (dead <= 0) blaster(b, c.hands[1], team(0), kick);
        else redEdge(b, c, 0.95f, team(1) * 0.8f);
        if (c.hands[0].active) bar(b, c.head, c.hands[0].pos + Y * 0.13f, 0.16f, 0.018f, f.hp / f.full, {0.4f, 1.0f, 0.5f});
        for (int e = 0; e < 2; ++e) {   // the score on both ends
            const vec3 p(17, 4.4f, e ? 0.5f : 33.5f), r = e ? X : -X;
            b.text(std::to_string(score[0]), p - r * 1.6f, r, Y, 1.2f, team(0), 2.2f);
            b.text(std::to_string(score[1]), p + r * 1.6f, r, Y, 1.2f, team(1), 2.2f);
            b.text("-", p, r, Y, 1.2f, {0.2f, 0.2f, 0.3f}, 1.8f);
        }
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(score[0]) + " - " + std::to_string(score[1]); small = "YOU: " + std::to_string(f.kills) + " SPLATS"; }
    std::string objective() const override { return "First to 25 splats"; }
    bool tense() const override { return std::max(score[0], score[1]) >= 20; }
    void bot(Ctx& c, const Map& m) override {
        f.bot(c, m, 2.2f);
        const int k = f.aimed(c, 1, 16, -1);
        c.hands[1].trigger = k >= 0;
        if (k >= 0) { const Foe& e = f.foes[k]; if (xzDist(e.w.pos, c.head) < 5) c.head -= flatDir(c.head, e.w.pos) * (2.6f * c.dt); if (!m.nav.walkable(c.head)) c.head = flat(m.nav.nearest(flat(c.head))) + Y * 0.6f; c.hands[1].pos = c.head - Y * 0.1f; c.hands[1].rot = gripFor(e.mid() - c.hands[1].pos); }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        (void)m;
        head = {17.3f, 0.85f, which ? 21.5f : 29.0f};
        at = {17, 0.8f, 14};
        c.hands[0].pos = head + vec3(-0.35f, -0.25f, -0.5f);
        c.hands[1].pos = head + vec3(0.25f, -0.17f, -0.5f);
        c.hands[1].rot = gripFor(vec3(-0.12f, 0.02f, -1));
        if (!which) return;
        Rng g(5);
        for (int i = 0; i < 46; ++i) { const float x = g.range(12, 22), z = g.range(11, 21), k = g.range(0.4f, 1.3f); blot({x, 0.013f + 0.0002f * i, z}, Y, k, team(g.i(2))); }
        int red = 0, blue = 0;
        for (Foe& e : f.foes) { e.stun = 0; if (e.team) { e.w.pos = {15.2f + 1.5f * red, 0, 17.8f - 1.0f * (red % 2)}; e.w.yaw = 0.15f - 0.1f * red; e.cool = red % 2 ? 1.0f : 0.2f; ++red; } else { e.w.pos = {14.3f + 5.6f * blue, 0, 20.3f - blue}; e.w.yaw = 3.1f; ++blue; } }
        for (int i = 0; i < 5; ++i) { const vec3 p(16 + i * 0.6f, 0.8f + 0.1f * i, 19 - 0.4f * i); f.bolts.push_back({p, vec3(0.1f * i, 0, i % 2 ? 7 : -9), 1, 1, 0.06f, i % 2 ? 9 : -1, i % 2, team(i % 2), 0}); }
        kick = 1;
        score[0] = 14;
        score[1] = 12;
    }
};
void buildSplat(Map& m) {
    const float n = Splat::kX;
    outdoors(m, "Splat Squad", "splat", n, 916);
    Builder& b = m.b;
    Rng& g = m.rng;
    slab(b, -90, -90, n + 90, n + 90, 0.002f, {0.62f, 0.80f, 0.52f}, 1.9f);
    for (int i = 0; i < 17; ++i) for (int j = 0; j < 17; ++j) { const float x = i * 2.0f, z = j * 2.0f; const vec3 col = j < 4 ? vec3(1.0f, 0.82f, 0.80f) : j > 12 ? vec3(0.80f, 0.90f, 1.0f) : vec3(0.94f, 0.94f, 0.92f); slab(b, x + 0.02f, z + 0.02f, x + 1.98f, z + 1.98f, 0.010f, col * ((i + j) % 2 ? 1.0f : 0.93f), 1.95f); }
    static const vec3 toy[5] = {{1.0f, 0.78f, 0.22f}, {0.45f, 0.85f, 0.55f}, {0.95f, 0.55f, 0.85f}, {0.55f, 0.60f, 1.0f}, {1.0f, 0.60f, 0.30f}};
    static const float box[][5] = {{17, 17, 2.0f, 1.0f, 0.5f}, {8, 12, 0.6f, 0.9f, 1.8f}, {26, 22, 0.6f, 0.9f, 1.8f}, {26, 12, 1.4f, 0.55f, 0.6f}, {8, 22, 1.4f, 0.55f, 0.6f}, {13, 8, 1.2f, 0.8f, 0.5f}, {21, 26, 1.2f, 0.8f, 0.5f},
                                   {21, 8.5f, 0.6f, 1.1f, 0.6f}, {13, 25.5f, 0.6f, 1.1f, 0.6f}, {3, 17, 1.0f, 1.2f, 1.0f}, {31, 17, 1.0f, 1.2f, 1.0f}, {12, 17, 0.5f, 0.5f, 0.5f}, {22, 17, 0.5f, 0.5f, 0.5f}, {30, 7, 0.8f, 0.6f, 0.8f}, {4, 27, 0.8f, 0.6f, 0.8f}};
    int k = 0;
    for (const auto& q : box) {
        const vec3 h(q[2], q[3], q[4]), c(q[0], q[3], q[1]), col = toy[k++ % 5];
        inkedBox(b, c, h, col, 0.03f);
        for (int e = -1; e <= 1; e += 2) b.cyl(c + vec3(0, 0, e * (h.z + 0.002f)), c + vec3(0, 0, e * (h.z + 0.008f)), std::min(h.x, h.y) * 0.5f, std::min(h.x, h.y) * 0.5f, 18, paint({1, 1, 1}));   // a white dot
        if (h.y > 1) { const float r = 0.35f; b.cyl(c + Y * h.y, c + Y * (h.y + 0.5f), r, r, 14, paint(toy[(k + 2) % 5], 2)); b.torus(c + Y * (h.y + 0.5f), Y, r, 0.05f, 18, 5, paint({0.06f, 0.05f, 0.09f}, 2)); }
    }
    for (int e = 0; e < 4; ++e) for (int i = 0; i < 17; ++i) {   // a picket wall in both colours
        const float a = i * 2.0f + 1;
        const vec3 p = e == 0 ? vec3(a, 0, -0.35f) : e == 1 ? vec3(a, 0, n + 0.35f) : e == 2 ? vec3(-0.35f, 0, a) : vec3(n + 0.35f, 0, a);
        const float mix = std::clamp((p.z / n - 0.35f) / 0.3f, 0.0f, 1.0f);
        const float h = 1.1f + 0.25f * (i % 2);
        inkedBox(b, p + Y * h, e < 2 ? vec3(0.96f, h, 0.14f) : vec3(0.14f, h, 0.96f), glm::mix(vec3(1.0f, 0.42f, 0.38f), vec3(0.35f, 0.65f, 1.0f), mix), 0.03f, false);
    }
    for (int i = 0; i < 40; ++i) { const float a = g.range(0, 6.28f), r = g.range(28, 60); const float x = 17 + std::cos(a) * r, z = 17 + std::sin(a) * r, h = g.range(4, 8); if (x > -4 && x < n + 4 && z > -4 && z < n + 4) continue; tree(b, {x, 0, z}, h, {0.45f, 0.75f, 0.40f}, 100 + i); }
    for (int i = 0; i < 4; ++i) { const vec3 p(i % 2 ? n + 3.0f : -3.0f, 0, i / 2 ? n + 3.0f : -3.0f); b.cyl(p, p + Y * 5.0f, 0.25f, 0.2f, 10, paint({0.95f, 0.95f, 1.0f}, 2)); b.sphere(p + Y * 6.2f, vec3(1.5f, 1.7f, 1.5f), paint(i / 2 ? vec3(0.35f, 0.65f, 1.0f) : vec3(1.0f, 0.42f, 0.38f), 2), 12, 18); }   // balloons
    m.mark("spawn", {17, 0, 30}, 3.14159f);
    lamps(m, n, {1, 0.98f, 0.94f}, 5);
    m.finish();
}
More* makeSplat() { return new Splat(); }
}  // namespace arcade
