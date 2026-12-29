// LAST BATTERY: you run on batteries. So does the lighthouse.
#include <algorithm>
#include <cmath>

#include "game/party.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
struct Battery : More {
    static constexpr float kSize = 48, kMid = 24, kGoal = 200;
    static constexpr int kCells = 20;
    struct Land { const char* name; vec3 ground, sky, low; };
    static const Land& land(int k) {
        static const Land l[4] = {{"THE DRY DUNES", {0.95f, 0.74f, 0.42f}, {1.5f, 1.05f, 0.6f}, {0.95f, 0.7f, 0.45f}}, {"THE WHITE HILLS", {0.92f, 0.96f, 1.0f}, {1.2f, 1.3f, 1.45f}, {0.8f, 0.9f, 1.0f}},
                                  {"THE GLOWCAP WOOD", {0.36f, 0.26f, 0.50f}, {0.9f, 0.45f, 1.0f}, {0.4f, 0.2f, 0.55f}}, {"THE OLD FOREST", {0.40f, 0.62f, 0.30f}, {0.9f, 1.25f, 0.9f}, {0.4f, 0.6f, 0.4f}}};
        return l[k];
    }
    static int landAt(const vec3& p) { return p.x < kMid ? (p.z < kMid ? 0 : 3) : (p.z < kMid ? 1 : 2); }
    struct Cell { vec3 pos{0}, home{0}; int size = 0, hand = -1; float back = 0, fall = 0; } cell[kCells];
    static float worth(int s) { return s == 0 ? 8.0f : s == 1 ? 16.0f : 30.0f; }
    Brawl f;                                 // its hp is your charge
    float lamp = 0, clock = 0, beam = 0, feedT = 0, warn = 0;
    int stage = 0, inLand = -1;
    static vec3 slot() { return {kMid, 0.95f, kMid + 1.75f}; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Battery();
        id = keep;
        f.heal = 0;
        f.hp = f.full = 100;
        for (int i = 0; i < kCells; ++i) {
            const float a = i * 2.39996f + 0.6f, r = 6.0f + 15.5f * std::sqrt(i / (float)kCells);
            Cell& q = cell[i];
            q.home = m.nav.nearest({kMid + std::cos(a) * r, 0, kMid + std::sin(a) * r});
            q.pos = q.home;
            q.size = r < 11 ? 0 : r < 17 ? 1 : 2;
        }
        for (int i = 0; i < 6; ++i) moth(m, i * 1.05f + 0.4f);
        c.banner("LAST BATTERY", "the light is going out", 5, {1.0f, 0.8f, 0.35f});
        c.tell("Grip a battery. Hold it to the lighthouse, or to your chest to charge yourself. The best ones are far away.", 10);
    }
    void moth(const Map& m, float a) {
        Foe& e = f.add(m, {kMid + std::cos(a) * 17, 0, kMid + std::sin(a) * 17}, 12, 0.62f);
        e.kind = 3;
        e.leash = 6.0f;
        e.speed = 1.7f;
        e.dmg = 9;
        e.y = 0.35f;
        e.col = {0.55f, 0.95f, 1.0f};
    }
    void update(Ctx& c, const Map& m) override {
        feedT = std::max(0.0f, feedT - c.dt);
        if (phase == 1) beam += c.dt;
        if (over(c, m, 10)) return;
        clock += c.dt;
        if (stage < 0 || f.hp <= 0) return;
        f.hp = std::max(0.0f, f.hp - 1.05f * c.dt);
        f.calm = 0;
        if (f.hp < 25 && (warn -= c.dt) < 0) { warn = 1.4f; c.sound(SND_BEEP, 0.6f, 0.8f); if (f.hp > 22) c.tell("Your battery is nearly flat! Hold one to your chest", 3); }
        const int l = landAt(c.head);
        if (l != inLand && xzDist(c.head, {kMid, 0, kMid}) > 7) { inLand = l; c.tell(land(l).name, 2.5f); }
        for (int h = 0; h < 2; ++h) if (c.grab[h]) {
            bool busy = false;
            for (const Cell& q : cell) busy |= q.back <= 0 && q.hand == h;
            if (busy) continue;
            int best = -1;
            float d = 0.42f;
            for (int i = 0; i < kCells; ++i) if (cell[i].back <= 0 && cell[i].hand < 0 && glm::length(cell[i].pos + Y * 0.2f - c.hands[h].pos) < d) { d = glm::length(cell[i].pos + Y * 0.2f - c.hands[h].pos); best = i; }
            if (best >= 0) { cell[best].hand = h; c.sound(SND_PICKUP, 0.7f, 1.2f - 0.2f * cell[best].size); c.buzz(h, 0.6f); }
        }
        for (Cell& q : cell) {
            if (q.back > 0) { if ((q.back -= c.dt) <= 0) { q.back = 0; q.pos = q.home; q.hand = -1; } continue; }
            if (q.hand < 0) { q.fall = q.pos.y > 0.01f ? q.fall + 8 * c.dt : 0; q.pos.y = std::max(0.0f, q.pos.y - q.fall * c.dt); continue; }
            const HandIn& g = c.hands[q.hand];
            q.pos = g.pos + aimOf(g) * 0.10f - Y * 0.10f;
            if (g.squeeze < 0.35f || !g.active) { q.hand = -1; q.fall = 0; continue; }
            if (feedT > 0) continue;
            if (glm::length(g.pos - slot()) < 0.55f) {
                q.back = 22;
                q.hand = -1;
                feedT = 0.4f;
                lamp = std::min(kGoal, lamp + worth(q.size));
                c.soundAt(SND_GEN, slot(), 0.6f, 1.4f);
                c.sound(SND_CONFIRM, 0.8f);
                c.coins(2 + 2 * q.size);
                f.sparks(c, slot(), {1.0f, 0.9f, 0.4f}, 16);
                const int s = (int)(lamp / 50);
                if (s > stage && s < 4) { stage = s; f.full += 20; f.hp = std::min(f.full, f.hp + 30); c.banner("THE LIGHT GROWS", "your own battery holds more now", 2.6f, {1.0f, 0.85f, 0.4f}); c.sound(SND_LEVELUP, 0.7f); for (int i = 0; i < 2; ++i) moth(m, c.rng->range(0, 6.28f)); }
                if (lamp >= kGoal) { win(c, "THE LIGHT IS BACK!", 220, std::max(1, (int)clock), false); f.foes.clear(); return; }
            } else if (glm::length(g.pos - (c.head - Y * 0.22f)) < 0.20f) {
                q.back = 22;
                q.hand = -1;
                feedT = 0.4f;
                f.hp = std::min(f.full, f.hp + 1.5f * worth(q.size) + 6);
                c.sound(SND_SWELL, 0.5f, 1.8f);
                c.sound(SND_CONFIRM, 0.7f, 1.4f);
                c.buzz(-1, 0.8f);
            }
        }
        f.slap(c, 8);
        f.update(c, m);
        for (size_t i = 0; i < f.fell.size(); ++i) { f.hp = std::min(f.full, f.hp + 4); c.coins(1); }
        if (f.hp <= 0) lose(c, "BATTERY FLAT", "the light got to " + std::to_string((int)(lamp / kGoal * 100)) + "%");
    }
    static void battery(Builder& b, const vec3& p, int s, float t) {
        const float r = 0.036f + 0.012f * s, h = 0.13f + 0.045f * s;
        const vec3 col = s == 0 ? vec3(0.45f, 1.0f, 0.45f) : s == 1 ? vec3(0.35f, 0.75f, 1.0f) : vec3(1.0f, 0.55f, 0.95f);
        b.cyl(p + Y * 0.01f, p + Y * (h * 0.72f), r, r, 14, paint(col, 2.3f));
        b.cyl(p + Y * (h * 0.72f), p + Y * h, r, r, 14, paint({0.95f, 0.75f, 0.30f}, 2.3f));
        b.cyl(p + Y * h, p + Y * (h + 0.022f), r * 0.45f, r * 0.45f, 10, paint({0.85f, 0.87f, 0.92f}, 2.2f));
        b.torus(p + Y * (h * 0.36f), Y, r * 1.02f, 0.007f, 18, 5, Glow(vec3(1), 2.5f + 1.5f * std::sin(t * 4)));
        for (int k = 0; k <= s; ++k) b.box(p + vec3(0, h * 0.18f + 0.032f * k, r), {0.014f, 0.005f, 0.003f}, paint({1, 1, 1}), 0);
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time, k = lamp / kGoal, far = smooth01((xzDist(c.head, {kMid, 0, kMid}) - 4) / 8);
        const Land& l = land(landAt(c.head));
        daylight(s, {kMid, 0, kMid}, glm::mix(vec3(1.0f, 0.9f, 0.75f), l.sky * 0.75f, far * 0.6f), 5.5f);
        sky(b, c.head, glm::mix(vec3(0.16f, 0.18f, 0.42f), l.sky * vec3(0.25f, 0.4f, 0.65f), far), glm::mix(vec3(1.3f, 0.7f, 0.5f), l.sky, far), glm::mix(vec3(0.5f, 0.35f, 0.4f), l.low, far), 0.3f);
        clouds(b, c.head, t, glm::mix(vec3(1.0f, 0.7f, 0.6f), l.sky, far), 6);
        // the lamp of the lighthouse
        const vec3 top(kMid, 7.6f, kMid);
        const vec3 lc = glm::mix(vec3(0.9f, 0.35f, 0.15f), vec3(1.0f, 0.95f, 0.6f), k);
        b.sphere(top, vec3(0.45f + 0.2f * k), Glow(lc, 2 + 4 * k), 10, 16);
        b.billboard(top, c.head, 3 + 6 * k, D_SOFT, lc, 0.4f + 0.5f * k, 3);
        if (k > 0.1f) for (int e = 0; e < 2; ++e) { const float a = t * 0.5f + e * 3.14159f; const vec3 d(std::cos(a), -0.05f, std::sin(a)); for (int i = 1; i <= 11; ++i) b.billboard(top + d * (i * 1.5f * (0.6f + k)), c.head, 1.4f + 0.45f * i, D_SOFT, lc, 0.32f * std::sqrt(k) * (1 - i / 13.0f), 3); }
        const vec3 q = slot();
        b.torus(q, Z, 0.20f, 0.03f, 26, 6, Glow({1.0f, 0.8f, 0.3f}, 2.5f + 1.5f * std::sin(t * 3)));
        for (int i = 0; i < 10; ++i) b.box({kMid - 0.63f + 0.14f * i, 1.62f, kMid + 1.72f}, {0.055f, 0.11f, 0.03f}, k * 10 > i ? Glow({0.5f, 1.0f, 0.45f}, 3) : paint({0.15f, 0.15f, 0.2f}, 2), 0.01f);
        if (xzDist(c.head, q) < 9) sign(b, c.head, {kMid, 1.95f, kMid + 1.85f}, std::to_string((int)(k * 100)) + "%", 0.22f, {1.0f, 0.9f, 0.5f}, 1.8f);
        for (const Cell& e : cell) if (e.back <= 0) { battery(b, e.pos + Y * (e.hand < 0 ? 0.03f : 0), e.size, t + e.home.x); if (e.hand < 0) { const vec3 col = e.size == 0 ? vec3(0.4f, 1.0f, 0.4f) : e.size == 1 ? vec3(0.35f, 0.7f, 1.0f) : vec3(1.0f, 0.5f, 0.95f); b.cyl(e.pos, e.pos + Y * (2.0f + e.size), 0.02f, 0.02f, 5, Glow(col, 1.7f), false); b.billboard(e.pos + Y * 0.15f, c.head, 0.9f, D_SOFT, col, 0.4f, 3); } }
        for (const Foe& e : f.foes) {   // spark moths: they eat what you live on
            const vec3 p = e.mid() + Y * (0.08f * std::sin(t * 5 + e.id)), fw = dirOf(e.w.yaw), sd = glm::cross(Y, fw), col = e.hitT > 0 ? vec3(2) : e.col;
            b.sphere(p, {0.10f, 0.10f, 0.10f}, paint(col * 0.5f, 2.3f), 7, 10);
            for (int i = 1; i < 4; ++i) b.sphere(p - fw * (0.09f * i) - Y * (0.03f * i), vec3(0.085f - 0.015f * i), Glow(i % 2 ? vec3(1.0f, 0.85f, 0.3f) : col, 2.2f), 5, 8);
            const float w = std::sin(t * 22 + e.id);
            for (int g = -1; g <= 1; g += 2) {
                const vec3 r = p + sd * (0.06f * g), a = r + sd * (0.40f * g) + Y * (0.22f * w + 0.12f) + fw * 0.10f, z = r + sd * (0.34f * g) + Y * (0.16f * w) - fw * 0.24f;
                b.quad(r, a, z, r - fw * 0.10f, Glow(col, 1.9f)); b.quad(r - fw * 0.10f, z, a, r, Glow(col, 1.9f));
                b.sphere(p + fw * 0.08f + sd * (0.05f * g) + Y * 0.03f, vec3(0.035f), Glow({1.0f, 0.4f, 0.25f}, 3), 5, 7);
                b.tube({p + fw * 0.06f + Y * 0.07f, p + fw * 0.13f + sd * (0.06f * g) + Y * 0.17f, p + fw * 0.20f + sd * (0.10f * g) + Y * 0.16f}, 0.008f, 4, paint(col * 0.6f, 2));
            }
            if (e.wind > 0) b.billboard(p, c.head, 0.9f, D_SOFT, {1.0f, 0.5f, 0.3f}, 0.9f, 3);
        }
        f.draw(c, m, s, b, false);
        const HandIn& g = c.hands[0];   // your own charge, as four fat bars
        if (g.active) { const vec3 p = g.pos + Y * 0.14f, to = glm::normalize(c.head - p), sd = glm::normalize(glm::cross(Y, to)); const float q2 = f.hp / f.full; bar(b, c.head, p, 0.17f, 0.036f, q2, q2 > 0.5f ? vec3(0.4f, 1.0f, 0.45f) : q2 > 0.25f ? vec3(1.0f, 0.8f, 0.25f) : vec3(1.0f, 0.3f, 0.25f)); b.box(p + sd * 0.10f, vec3(0.010f, 0.012f, 0.010f), paint({0.9f, 0.9f, 0.95f}), 0); }
        if (phase == 1) for (int i = 0; i < 24; ++i) { const float a = i * 0.2618f, r = std::fmod(beam * 9 + (i % 3) * 5, 26.0f); b.billboard({kMid + std::cos(a) * r, 1.5f + 5 * std::sin(r * 0.12f), kMid + std::sin(a) * r}, c.head, 1.2f, D_SOFT, {1.0f, 0.9f, 0.5f}, 0.7f, 3); }
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string((int)f.hp) + "% YOU"; small = "LIGHTHOUSE " + std::to_string((int)(lamp / kGoal * 100)) + "%"; }
    std::string objective() const override { return f.hp < 30 ? "Charge yourself!" : "Feed the lighthouse"; }
    bool tense() const override { return f.hp < 25 && !phase; }
    void bot(Ctx& c, const Map& m) override {
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.trigger = 0; h.pos = c.head + vec3(0.3f, -0.4f, 0); }
        c.head.y = 0.7f;
        HandIn& g = c.hands[1];
        int mine = -1;
        for (int i = 0; i < kCells; ++i) if (cell[i].back <= 0 && cell[i].hand == 1) mine = i;
        vec3 to = slot();
        if (mine < 0) { float best = -1e9f; for (const Cell& q : cell) if (q.back <= 0) { const float v = worth(q.size) - 1.1f * xzDist(q.pos, c.head) - 0.3f * xzDist(q.pos, slot()); if (v > best) { best = v; to = q.pos; } } }
        g.squeeze = mine >= 0 ? 1.0f : 0.0f;
        if (mine >= 0 && f.hp < 45) { g.pos = c.head - Y * 0.22f; return; }
        for (const Foe& e : f.foes) if (xzDist(e.w.pos, c.head) < 1.0f && std::fmod(clock, 0.4f) < 0.1f) { c.hands[0].pos = e.mid(); c.hands[0].vel = {0, 0, 3}; }
        const std::vector<vec3> p = m.nav.path(m.nav.nearest(flat(c.head)), m.nav.nearest(flat(to)));
        vec3 q = to;
        for (const vec3& w : p) if (xzDist(w, c.head) > 0.3f) { q = w; break; }
        const float d = xzDist(to, c.head);
        if (d > 0.45f) c.head += flatDir(c.head, q) * (2.6f * c.dt);
        if (d < 0.9f) { g.pos = to + (mine < 0 ? Y * 0.2f : vec3(0)); if (mine < 0) { g.squeeze = 1; c.grab[1] = true; } }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        (void)m;
        head = {kMid + 1.6f, 1.1f, kMid + 9.0f};
        at = {kMid, 3.4f, kMid};
        lamp = which ? 150 : 40;
        if (which == 1) { head = {kMid + 9, 1.0f, kMid + 6}; at = {kMid + 16, 1.2f, kMid + 15}; }
        if (which == 2) { head = {kMid + 7, 1.0f, kMid - 8}; at = {kMid + 16, 1.2f, kMid - 15}; }
        const vec3 fw = glm::normalize(at - head), sd = glm::normalize(glm::cross(fw, Y));
        for (int i = 0; i < 2; ++i) { Foe& e = f.foes[i]; e.w.pos = flat(head + fw * (3.0f + i) + sd * (1.2f - 2.2f * i)); e.w.yaw = yawOf(-flat(fw)); }
        for (int i = 0; i < 4; ++i) { cell[i].pos = flat(head + fw * (2.0f + 0.9f * i) + sd * (0.9f - 0.65f * i)); cell[i].size = i % 3; }
        c.hands[0].pos = head + fw * 0.5f - sd * 0.32f - Y * 0.22f;
        c.hands[1].pos = head + fw * 0.5f + sd * 0.30f - Y * 0.22f;
        cell[5].hand = 1; c.hands[1].squeeze = 1; cell[5].size = 2; cell[5].pos = c.hands[1].pos + fw * 0.08f - Y * 0.05f;
    }
};
void buildBattery(Map& m) {
    const float n = Battery::kSize, k = Battery::kMid;
    outdoors(m, "Last Battery", "battery", n, 1702);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 mid(k, 0, k);
    auto edge = [&](const vec3& p) { return std::min(std::fabs(p.x - k), std::fabs(p.z - k)); };
    for (int i = 0; i < 4; ++i) { const bool e = i == 1 || i == 2, s = i >= 2; slab(b, e ? k : -70, s ? k : -70, e ? n + 70 : k, s ? n + 70 : k, 0.004f, Battery::land(i).ground, 1.9f); }
    for (int i = 0; i < 90; ++i) {   // the lands run into each other
        const float s = g.range(-20, n + 20), j = g.range(-1.2f, 1.2f), r = g.range(0.5f, 1.5f);
        const vec3 p = i % 2 ? vec3(s, 0, k + j) : vec3(k + j, 0, s), q = i % 2 ? p - Z * (j * 2) : p - X * (j * 2);
        const float y = 0.006f + 0.0004f * (i % 10);
        b.cyl(p, p + Y * y, r, r, 14, paint(Battery::land(Battery::landAt(q)).ground, 1.9f));
    }
    for (int i = 0; i < 260; ++i) {
        const float x = g.range(0.8f, n - 0.8f), z = g.range(0.8f, n - 0.8f), sh = g.range(0.85f, 1.15f), h = g.range(0.06f, 0.2f), r = g.range(0.3f, 1.2f);
        const vec3 p(x, 0.006f, z);
        const int l = Battery::landAt(p);
        if (xzDist(p, mid) < 5.5f) continue;
        if (l == 0 || l == 1) { b.quad(p + vec3(-r, 0, 0.04f), p + vec3(r, 0, 0.04f), p + vec3(r, 0, -0.04f), p + vec3(-r, 0, -0.04f), paint(Battery::land(l).ground * (sh > 1 ? 1.12f : 0.86f), 1.9f)); }
        else b.gem(p + Y * h * 0.5f, 0.02f, h, 3, paint(l == 2 ? vec3(0.55f, 0.95f, 0.90f) * sh : vec3(0.30f, 0.56f, 0.24f) * sh, l == 2 ? 2.2f : 1.9f));
    }
    for (int i = 0; i < 130; ++i) {
        const bool in = i < 56;
        const float x = in ? g.range(1.5f, n - 1.5f) : g.range(-28, n + 28), z = in ? g.range(1.5f, n - 1.5f) : g.range(-28, n + 28), h = g.range(2.4f, 5.0f) * (in ? 1.0f : 1.8f), sh = g.range(0.85f, 1.12f);
        const vec3 p(x, 0, z);
        if (!in && x > -2 && z > -2 && x < n + 2 && z < n + 2) continue;
        if (in && (xzDist(p, mid) < 6.5f || edge(p) < 1.2f)) continue;
        const int l = Battery::landAt(p);
        if (l == 0) { if (i % 3) b.rock(p + Y * (h * 0.15f), {h * 0.30f, h * 0.32f, h * 0.27f}, 40 + i, paint(vec3(0.85f, 0.50f, 0.30f) * sh, 1.9f)); else { b.cyl(p, p + Y * (h * 0.5f), 0.15f, 0.13f, 8, paint({0.35f, 0.62f, 0.35f}, 2)); b.sphere(p + Y * (h * 0.5f), vec3(0.13f), paint({0.35f, 0.62f, 0.35f}, 2), 5, 8); b.tube({p + Y * (h * 0.22f), p + vec3(0.33f, h * 0.23f, 0), p + vec3(0.36f, h * 0.4f, 0)}, 0.07f, 6, paint({0.35f, 0.62f, 0.35f}, 2)); } }
        else if (l == 1) { b.cyl(p, p + Y * (h * 0.3f), 0.13f, 0.11f, 7, paint({0.42f, 0.30f, 0.26f}, 1.9f)); for (int q = 0; q < 3; ++q) { const float w = h * (0.30f - 0.07f * q), y = h * (0.22f + 0.22f * q); b.lathe(p + Y * y, {{w, 0}, {0.02f, h * 0.34f}}, 10, paint(vec3(0.25f, 0.46f, 0.42f) * sh, 1.9f)); b.lathe(p + Y * (y + h * 0.12f), {{w * 0.70f, 0}, {0.02f, h * 0.235f}}, 10, paint({0.97f, 0.99f, 1.0f}, 2)); } }
        else if (l == 2) { const vec3 col = i % 3 == 0 ? vec3(0.30f, 0.90f, 0.95f) : i % 3 == 1 ? vec3(1.0f, 0.45f, 0.85f) : vec3(0.65f, 0.50f, 1.0f); b.tube({p, p + vec3(0.08f, h * 0.35f, 0), p + vec3(0, h * 0.62f, 0.05f)}, h * 0.045f, 9, paint({0.92f, 0.85f, 0.95f}, 2)); b.lathe(p + Y * (h * 0.56f), {{h * 0.28f, 0}, {h * 0.25f, h * 0.09f}, {h * 0.13f, h * 0.17f}, {0.01f, h * 0.20f}}, 16, Glow(col, 2.1f)); for (int q = 0; q < 5; ++q) { const float a = q * 1.257f + i; b.sphere(p + vec3(std::cos(a) * h * 0.17f, h * 0.70f, std::sin(a) * h * 0.17f), vec3(h * 0.028f), paint({1, 1, 1}), 4, 6); } }
        else tree(b, p, h * 1.15f, vec3(0.34f, 0.60f, 0.28f) * sh, 900 + i);
        if (in) b.cbox(p + Y * 0.8f, vec3(l == 0 && i % 3 ? h * 0.2f : 0.2f, 0.8f, l == 0 && i % 3 ? h * 0.2f : 0.2f));
    }
    // the lighthouse
    b.cyl(mid + Y * 0.008f, mid + Y * 0.02f, 4.6f, 4.6f, 44, paint({0.78f, 0.74f, 0.72f}, 1.9f));
    b.torus(mid + Y * 0.02f, Y, 4.5f, 0.09f, 56, 5, paint({1.0f, 0.75f, 0.35f}, 2));
    for (int i = 0; i < 7; ++i) { const float r0 = 1.65f - 0.13f * i, y = i * 0.92f; b.cyl(mid + Y * y, mid + Y * (y + 0.93f), r0, r0 - 0.13f, 28, paint(i % 2 ? vec3(0.95f, 0.38f, 0.32f) : vec3(0.98f, 0.96f, 0.92f), 1.95f)); }
    b.cyl(mid + Y * 6.5f, mid + Y * 6.65f, 1.25f, 1.25f, 28, paint({0.35f, 0.35f, 0.45f}, 1.9f));
    for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f; const vec3 d(std::cos(a), 0, std::sin(a)); b.cyl(mid + d * 1.18f + Y * 6.65f, mid + d * 1.18f + Y * 7.0f, 0.02f, 0.02f, 5, paint({0.3f, 0.3f, 0.4f}, 1.9f)); if (i % 2) b.cyl(mid + d * 0.85f + Y * 6.65f, mid + d * 0.85f + Y * 8.5f, 0.03f, 0.03f, 5, paint({0.3f, 0.3f, 0.4f}, 1.9f)); }
    b.torus(mid + Y * 7.0f, Y, 1.18f, 0.025f, 36, 5, paint({0.3f, 0.3f, 0.4f}, 1.9f));
    b.lathe(mid + Y * 8.45f, {{1.1f, 0}, {0.85f, 0.35f}, {0.15f, 0.9f}, {0.01f, 1.0f}}, 24, paint({0.95f, 0.38f, 0.32f}, 1.95f));
    b.cbox(mid + Y * 2.0f, {1.35f, 2.0f, 1.35f});
    b.box({k, 1.0f, k + 1.60f}, {0.62f, 0.85f, 0.16f}, paint({0.32f, 0.35f, 0.48f}, 1.9f), 0.05f);
    b.cyl({k, 0.95f, k + 1.72f}, {k, 0.95f, k + 1.765f}, 0.17f, 0.17f, 22, paint({0.06f, 0.05f, 0.08f}, 1.9f));
    for (int e = -1; e <= 1; e += 2) b.tube({{k + 0.7f * e, 0.2f, k + 1.7f}, {k + 1.2f * e, 0.06f, k + 2.2f}, {k + 2.0f * e, 0.04f, k + 1.9f}, {k + 2.8f * e, 0.04f, k + 2.6f}}, 0.04f, 7, paint({0.15f, 0.15f, 0.2f}, 1.9f));
    m.mark("spawn", {k, 0, k + 4.2f}, 3.14159f);
    lamps(m, n, {1.0f, 0.92f, 0.85f}, 4);
    m.finish();
}
More* makeBattery() { return new Battery(); }
}  // namespace arcade
