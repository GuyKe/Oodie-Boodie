// BANANA AIRWAYS: throw the passengers out, they paid for it.   GLITCH APE: a dressing room with a loose wire.
#include <algorithm>
#include <cmath>

#include "game/dress.h"
#include "game/party.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
// ============================================================================================== BANANA AIRWAYS
struct Airways : More {
    static constexpr float kW = 6, kL = 18, kH = 2.75f, kDoor = 9;     // the cabin, and where its door is (in the wall at x = kW)
    static constexpr int kPoints = 8, kFolk = 12;
    struct Link { int a, b; float l; };
    static const std::vector<Link>& links() {   // 0 head 1 neck 2 hip 3 4 hands 5 6 feet 7 belly
        static const std::vector<Link> l = {{0, 1, 0.20f}, {1, 7, 0.17f}, {7, 2, 0.15f}, {1, 2, 0.31f}, {1, 3, 0.40f}, {1, 4, 0.40f}, {2, 5, 0.36f}, {2, 6, 0.36f}, {0, 7, 0.36f}};
        return l;
    }
    struct Folk { vec3 p[kPoints], q[kPoints]; bool belted = true, out = false; int look = 0; float outT = 0, yell = 0; vec3 wind{0}; };
    struct Box3 { vec3 c, h; };
    std::vector<Folk> folk;
    std::vector<Box3> seat;
    int held[2] = {-1, -1}, part[2] = {}, thrown = 0;
    bool door = false, floaty = false, bumps = false;
    float doorK = 0, clock = 0, leverT[3] = {}, call = 14, left = 0, step = 0, shake = 0;
    static constexpr float kFlight = 170;
    int tune() const override { return MUS_GAMES; }
    static vec3 lever(int k) { return {1.6f + 1.4f * k, 1.05f, 0.42f}; }
    static vec3 seatAt(int i) { const int row = i / 4, col = i % 4; return {(col < 2 ? 0.85f : 3.95f) + 0.62f * (col & 1) + (col < 2 ? 0 : 0.0f), 0, 4.2f + row * 1.9f + (row > 1 ? 3.6f : 0)}; }
    void enter(Ctx& c, const Map&) override {
        const int keep = id;
        *this = Airways();
        id = keep;
        left = kFlight;
        for (int i = 0; i < kFolk; ++i) {
            const vec3 s = seatAt(i);
            seat.push_back({s + vec3(0, 0.22f, 0), {0.27f, 0.22f, 0.24f}});
            seat.push_back({s + vec3(0, 0.55f, 0.27f), {0.27f, 0.50f, 0.06f}});
            Folk f;
            f.look = i;
            const vec3 b = s + Y * 0.50f;
            const vec3 at[kPoints] = {b + vec3(0, 0.55f, 0.02f), b + vec3(0, 0.35f, 0.04f), b + vec3(0, 0.05f, 0.06f), b + vec3(-0.2f, 0.12f, -0.15f), b + vec3(0.2f, 0.12f, -0.15f), b + vec3(-0.10f, -0.25f, -0.28f), b + vec3(0.10f, -0.25f, -0.28f), b + vec3(0, 0.18f, 0.05f)};
            for (int k = 0; k < kPoints; ++k) f.p[k] = f.q[k] = at[k];
            folk.push_back(f);
        }
        c.banner("BANANA AIRWAYS", "all twelve get off before we land", 5, {1.0f, 0.85f, 0.25f});
        c.tell("Slap the DOOR lever in front of you. Then grab a passenger with the grip and throw!", 10);
        ++wallsNow;
    }
    void solve(const Ctx& c, float dt) {
        const float k = floaty ? 0.0f : 1.0f;
        vec3 g(0, -7.5f * k, 0);
        if (bumps) g += vec3(3.5f * std::sin(clock * 1.7f), 8 * k * std::max(0.0f, std::sin(clock * 5.3f)), 3.0f * std::sin(clock * 1.1f));
        const vec3 hole(kW + 0.5f, 1.0f, kDoor);
        for (int i = 0; i < (int)folk.size(); ++i) {
            Folk& f = folk[i];
            const bool mine = held[0] == i || held[1] == i;
            if (f.belted && (floaty || bumps || mine)) f.belted = false;
            for (int n = 0; n < kPoints; ++n) {
                vec3 v = (f.p[n] - f.q[n]) * (floaty ? 0.9995f : 0.992f);
                const float fast = glm::length(v), most = 11 * dt;
                if (fast > most) v *= most / fast;
                vec3 a = f.out ? vec3(1.5f, f.outT > 1.2f ? -0.4f : -3.0f, 5.0f) : g;
                if (!f.out && doorK > 0.8f) { const vec3 d = hole - f.p[n]; const float l = glm::length(d); if (l < 3.0f) a += d / l * (13.0f * (1 - l / 3.0f)); }   // the air wants out
                f.q[n] = f.p[n];
                f.p[n] += v + a * (dt * dt);
            }
            if (f.belted) { const vec3 at = seatAt(i) + vec3(0, 0.55f, 0.06f); f.p[2] = glm::mix(f.p[2], at, 0.5f); f.p[1] = glm::mix(f.p[1], at + Y * 0.31f, 0.2f); }
            for (int h = 0; h < 2; ++h) if (held[h] == i) f.p[part[h]] = c.hands[h].pos + aimOf(c.hands[h]) * 0.06f;
            for (int it = 0; it < 7; ++it) {
                for (const Link& l : links()) { const vec3 d = f.p[l.b] - f.p[l.a]; const float len = std::max(1e-4f, glm::length(d)); const vec3 m = d * (0.5f * (len - l.l) / len); f.p[l.a] += m; f.p[l.b] -= m; }
                if (f.out) continue;
                for (int n = 0; n < kPoints; ++n) {
                    vec3& p = f.p[n];
                    const float r = n == 0 ? 0.13f : 0.07f;
                    const bool gap = doorK > 0.8f && std::fabs(p.z - kDoor) < 0.85f && p.y < 2.2f;
                    if (p.y < r) { p.y = r; f.q[n] = glm::mix(f.q[n], p, 0.35f); }
                    p.y = std::min(p.y, kH - r);
                    p.x = std::max(p.x, 0.25f + r);
                    if (!gap && p.x > kW - 0.25f - r && p.x < kW + 0.4f) p.x = kW - 0.25f - r;
                    p.z = std::clamp(p.z, 0.3f + r, kL - 0.3f - r);
                    for (const Box3& s : seat) {
                        const vec3 d = p - s.c, e = s.h + r;
                        if (std::fabs(d.x) > e.x || std::fabs(d.y) > e.y || std::fabs(d.z) > e.z) continue;
                        const vec3 in = e - glm::abs(d);
                        if (in.y <= in.x && in.y <= in.z) p.y += d.y > 0 ? in.y : -in.y; else if (in.x < in.z) p.x += d.x > 0 ? in.x : -in.x; else p.z += d.z > 0 ? in.z : -in.z;
                    }
                }
            }
        }
    }
    void update(Ctx& c, const Map& m) override {
        for (float& k : leverT) k = std::max(0.0f, k - c.dt);
        doorK += std::clamp((door ? 1.0f : 0.0f) - doorK, -2 * c.dt, 2 * c.dt);
        const bool done = over(c, m);
        clock += c.dt;
        if (folk.empty()) return;
        if (!done) {
            left = std::max(0.0f, left - c.dt);
            for (int k = 0; k < 3; ++k) if (slapped(c, lever(k), 0.26f) >= 0) {
                leverT[k] = 0.4f;
                c.soundAt(SND_CLANG, lever(k), 0.7f, 1.3f);
                bool& v = k == 0 ? door : k == 1 ? floaty : bumps;
                v = !v;
                if (k == 0) { ++wallsNow; c.sound(SND_DOOR, 0.8f); if (v) c.sound(SND_SWELL, 0.6f, 0.6f); }
                if (k == 2 && v) c.sound(SND_RUMBLE, 0.7f);
                static const char* const say[3][2] = {{"DOOR SHUT", "DOOR OPEN! Mind the gap"}, {"GRAVITY: ON", "GRAVITY: OFF"}, {"SMOOTH FLYING", "TURBULENCE!"}};
                c.tell(say[k][v], 2);
            }
            for (int h = 0; h < 2; ++h) {
                const HandIn& g = c.hands[h];
                if (held[h] >= 0 && (g.squeeze < 0.35f || !g.active)) {   // let go: it keeps the speed of the hand
                    Folk& f = folk[held[h]];
                    for (int n = 0; n < kPoints; ++n) f.q[n] = f.p[n] - g.vel * ((n == part[h] ? 1.3f : 0.9f) / 90.0f);
                    held[h] = -1;
                }
                if (!c.grab[h] || held[h] >= 0) continue;
                float best = 0.32f;
                for (int i = 0; i < (int)folk.size(); ++i) if (!folk[i].out) for (int n = 0; n < kPoints; ++n) { const float d = glm::length(folk[i].p[n] - g.pos); if (d < best) { best = d; held[h] = i; part[h] = n; } }
                if (held[h] >= 0) { c.soundAt(SND_SQUEAK, g.pos, 0.8f, 0.8f + 0.05f * held[h]); c.buzz(h, 0.6f); }
            }
        }
        for (step += std::min(c.dt, 0.05f); step >= 1 / 90.0f; step -= 1 / 90.0f) solve(c, 1 / 90.0f);
        for (int i = 0; i < (int)folk.size(); ++i) {
            Folk& f = folk[i];
            if (f.out) { f.outT += c.dt; continue; }
            if (f.p[7].x < kW + 0.45f) continue;
            f.out = true;
            f.yell = 1;
            for (int& h : held) if (h == i) h = -1;
            if (done) continue;
            ++thrown;
            c.coins(4);
            c.soundAt(SND_WHISTLE, f.p[0], 0.9f, 0.7f);
            c.soundAt(SND_GIGGLE, f.p[0], 0.8f, 1.3f);
            static const char* const bye[8] = {"\"I wanted the aisle!\"", "\"Wheeeee!\"", "\"Is this the exit?\"", "\"My bananas are still in there!\"", "\"Best airline ever!\"", "\"One star!\"", "\"Tell my mum I flew!\"", "\"I was asleep!\""};
            c.tell(std::string(bye[i % 8]) + "  " + std::to_string(kFolk - thrown) + " to go", 2.5f);
        }
        if (done) return;
        if (clock > 1 && c.head.x > kW + 0.35f) { c.teleport(m.marker("spawn")->pos); c.sound(SND_WHISTLE, 0.8f, 0.6f); c.tell("You fell out. A passing seagull brought you back.", 3); left = std::max(1.0f, left - 8); }
        if ((call -= c.dt) < 0) { call = c.rng->range(16, 24); static const char* const say[6] = {"Captain: \"If you look left, you will see the wrong ocean.\"", "Captain: \"We are out of peanuts. And fuel.\"", "Captain: \"Is somebody flying this?\"", "Captain: \"Please return your passengers to the sky.\"", "Captain: \"That noise is normal. That one is not.\"", "Captain: \"I have never done this before.\""}; c.tell(say[c.rng->i(6)], 4); c.sound(SND_BELL, 0.5f, 1.3f); }
        if (thrown == kFolk) { win(c, "EVERYBODY OFF!", 120 + (int)left, (int)left); return; }
        if (left <= 0) { lose(c, "WE HAVE LANDED", std::to_string(kFolk - thrown) + " of them got off by the stairs"); }
    }
    void walls(Builder& b) const override { if (!door) b.cbox({kW, 1.1f, kDoor}, {0.12f, 1.1f, 0.85f}); }
    static void monkeyDoll(Builder& b, const Folk& f, float t) {
        static const vec3 fur[6] = {{0.55f, 0.36f, 0.24f}, {0.38f, 0.26f, 0.22f}, {0.78f, 0.55f, 0.32f}, {0.50f, 0.48f, 0.52f}, {0.70f, 0.34f, 0.20f}, {0.34f, 0.34f, 0.42f}};
        static const vec3 shirt[6] = {{1.0f, 0.42f, 0.38f}, {0.35f, 0.70f, 1.0f}, {1.0f, 0.80f, 0.25f}, {0.45f, 0.88f, 0.50f}, {0.85f, 0.50f, 1.0f}, {1.0f, 0.62f, 0.75f}};
        const vec3 h = fur[f.look % 6], s = shirt[(f.look * 5 + 1) % 6], skin(0.95f, 0.78f, 0.60f);
        const Mat fm = paint(h, 2.1f), sm = paint(s, 2.2f), km = paint(skin, 2.3f), ink = paint({0.05f, 0.03f, 0.05f}, 2);
        const vec3 up = glm::normalize(f.p[0] - f.p[1] + vec3(0, 1e-4f, 0)), side = glm::normalize(f.p[4] - f.p[3] + vec3(1e-3f, 0, 0)), n0 = glm::cross(side, up), n = glm::length(n0) > 0.05f ? glm::normalize(n0) : glm::vec3(0, 0, -1), sd = glm::normalize(glm::cross(up, n)) * -1.0f;
        b.tube({f.p[1], f.p[7], f.p[2]}, 0.10f, 9, sm);
        b.sphere(f.p[7], vec3(0.125f), sm, 7, 11);
        b.sphere(f.p[2], vec3(0.105f), paint(s * 0.45f, 2), 6, 10);
        for (int e = 0; e < 2; ++e) {
            const vec3 hand = f.p[3 + e], foot = f.p[5 + e], el = (f.p[1] + hand) * 0.5f - n * 0.05f, kn = (f.p[2] + foot) * 0.5f + n * 0.04f;
            b.tube({f.p[1], el, hand}, 0.040f, 7, fm);
            b.tube({f.p[2], kn, foot}, 0.045f, 7, fm);
            b.sphere(hand, vec3(0.055f), km, 5, 8);
            b.sphere(foot, vec3(0.060f), km, 5, 8);
        }
        const vec3 c = f.p[0];
        b.sphere(c, vec3(0.135f), fm, 11, 18);
        b.sphere(c + n * 0.055f - up * 0.02f, vec3(0.105f), km, 9, 14);
        const bool scared = !f.belted;
        for (int e = -1; e <= 1; e += 2) {
            b.sphere(c + sd * (0.135f * e), vec3(0.045f), km, 5, 7);
            const vec3 y = c + n * 0.140f + sd * (0.045f * e) + up * 0.03f;
            if (scared) { b.sphere(y, vec3(0.036f), paint({1, 1, 1}), 5, 8); b.sphere(y + n * 0.026f + sd * (0.008f * std::sin(t * 7 + f.look)), vec3(0.014f), ink, 4, 6); }
            else b.tube({y - sd * 0.025f, y - up * 0.012f, y + sd * 0.025f}, 0.005f, 4, ink);
        }
        b.sphere(c + n * 0.150f - up * 0.055f, {0.030f, scared ? 0.034f : 0.008f, 0.030f}, paint({0.35f, 0.05f, 0.08f}, 2), 5, 8);
        if (f.look % 3 == 0) { b.sphere(c + up * 0.11f, vec3(0.10f, 0.055f, 0.10f), paint(shirt[f.look % 6], 2), 6, 10); }
        else if (f.look % 3 == 1) for (int e = -1; e <= 1; e += 2) b.torus(c + n * 0.150f + sd * (0.047f * e) + up * 0.03f, n, 0.040f, 0.006f, 14, 4, ink);
        if (f.out && f.outT > 1.2f) {   // told you
            const float k = std::min(1.0f, (f.outT - 1.2f) * 2);
            const vec3 p = c + Y * 1.4f;
            for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; const vec3 r = p + vec3(std::cos(a), 0, std::sin(a)) * (0.75f * k); b.cyl(r, f.p[1], 0.006f, 0.006f, 4, paint({1, 1, 1}), false); }
            b.sphere(p + Y * 0.12f, vec3(0.85f, 0.50f, 0.85f) * k, paint(s, 2.3f), 8, 16);
            b.sphere(p + Y * 0.16f, vec3(0.45f, 0.50f, 0.86f) * k, paint({1, 1, 1}), 8, 16);
        }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        (void)m;
        const float t = c.time, down = 1 - left / kFlight;
        daylight(s, {3, -8, 9}, {1, 0.97f, 0.92f}, 5);
        s.lights[2].pos = {3, 2.4f, 9};
        s.lights[2].radius = 16;
        s.lights[2].intensity = 0.55f;
        sky(b, c.head, {0.12f, 0.42f, 0.95f}, {1.1f, 1.3f, 1.45f}, {0.35f, 0.65f, 0.95f}, 0);
        for (int i = 0; i < 26; ++i) {   // clouds going by, and the sea getting closer
            const float z = std::fmod(i * 17.0f + t * 22, 200.0f) - 90, x = 14.0f + (i * 37 % 60), y = -9.0f + 5 * std::sin(i * 2.1f) - (i % 3) * 5 + 6 * down;
            for (int k = 0; k < 3; ++k) b.sphere({x + 2.4f * (k - 1), y + 0.8f * (k == 1), z}, vec3(2.8f, 1.6f, 3.2f), paint({1, 1, 1}, 2.4f), 6, 9);
        }
        const float sea = -40 + 34 * down;
        b.quad({-10, sea, 200}, {190, sea, 200}, {190, sea, -190}, {-10, sea, -190}, paint({0.12f, 0.48f, 0.78f}, 1.9f));
        for (int i = 0; i < 5; ++i) { const float z = std::fmod(i * 43.0f + t * 8, 220.0f) - 110; b.sphere({60.0f + i * 14, sea, z}, vec3(9, 2.5f, 7), paint({0.45f, 0.75f, 0.35f}, 2), 7, 12); }
        // windows
        for (int e = 0; e < 2; ++e) for (int i = 0; i < 8; ++i) {
            const float z = 3.0f + i * 1.9f, x = e ? kW - 0.215f : 0.215f, d = e ? -1.0f : 1.0f;
            if (e && std::fabs(z - kDoor) < 1.3f) continue;
            b.sphere({x, 1.45f, z}, {0.03f, 0.26f, 0.19f}, Glow({0.55f, 0.85f, 1.25f}, 1.9f), 8, 14);
            const float k = std::fmod(t * 0.9f + i * 0.37f + e * 0.5f, 1.0f);
            b.sphere({x + d * 0.012f, 1.38f + 0.03f * std::sin(i * 3.0f), z - 0.12f + 0.24f * k}, {0.022f, 0.045f, 0.055f * std::sin(k * 3.14f) + 0.004f}, paint({1, 1, 1}, 2.6f), 5, 8);
            b.torus({x + d * 0.015f, 1.45f, z}, X, 0.235f, 0.030f, 22, 6, paint({0.95f, 0.95f, 0.98f}, 1.5f));
        }
        // the door slides up
        if (doorK < 0.99f) { b.box({kW, 1.1f + 2.15f * smooth01(doorK), kDoor}, {0.05f, 1.1f, 0.84f}, paint({1.0f, 0.80f, 0.25f}, 1.6f), 0.02f); b.box({kW - 0.06f, 1.15f + 2.15f * smooth01(doorK), kDoor}, {0.03f, 0.05f, 0.35f}, paint({0.85f, 0.2f, 0.18f}, 1.8f), 0.02f); }
        if (doorK > 0.5f) for (int i = 0; i < 14; ++i) { const float k = std::fmod(t * 1.8f + i * 0.0714f, 1.0f), a = i * 2.4f; const vec3 p = glm::mix(vec3(3.2f + std::sin(a), 1.1f + 0.8f * std::cos(a), kDoor + 1.8f * std::sin(a * 1.7f)), vec3(kW + 0.6f, 1.1f, kDoor), k * k); b.box(p, {0.10f * k + 0.02f, 0.004f, 0.004f}, Glow({0.8f, 0.95f, 1.0f}, 2.5f), 0); }
        for (int k = 0; k < 3; ++k) {
            const bool on = k == 0 ? door : k == 1 ? floaty : bumps;
            const vec3 p = lever(k) - Z * 0.12f, tip = lever(k) + vec3(0, on ? -0.13f : 0.13f, 0.02f);
            static const vec3 col[3] = {{1.0f, 0.35f, 0.3f}, {0.4f, 0.7f, 1.0f}, {1.0f, 0.75f, 0.2f}};
            static const char* const n[3] = {"DOOR", "GRAVITY", "BUMPS"};
            b.box(p, {0.17f, 0.24f, 0.05f}, paint({0.32f, 0.34f, 0.42f}, 1.7f), 0.02f);
            b.box(p + Z * 0.05f, {0.03f, 0.17f, 0.01f}, paint({0.08f, 0.08f, 0.1f}, 1.7f), 0.005f);
            b.cyl(p + Z * 0.04f, tip, 0.016f, 0.016f, 8, paint({0.8f, 0.82f, 0.88f}, 1.7f));
            b.sphere(tip, vec3(0.055f), Glow(col[k], leverT[k] > 0 ? 5.0f : 2.4f), 8, 12);
            b.text(n[k], p + vec3(0, 0.32f, 0.06f), X, Y, 0.09f, col[k], 1.6f);
        }
        for (const Folk& f : folk) if (!f.out || f.outT < 9) monkeyDoll(b, f, t);
        // the sign over the front
        const int sec = (int)left;
        b.text("LANDING IN " + std::to_string(sec / 60) + ":" + (sec % 60 < 10 ? "0" : "") + std::to_string(sec % 60), {3, 2.25f, 0.25f}, X, Y, 0.17f, left < 30 ? vec3(1.0f, 0.35f, 0.3f) : vec3(0.5f, 1.0f, 0.6f), 2.2f);
        b.text(std::to_string(kFolk - thrown) + " STILL ON BOARD", {3, 2.02f, 0.25f}, X, Y, 0.09f, {1, 0.9f, 0.6f}, 1.8f);
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(thrown) + " / 12"; small = "LANDING IN " + std::to_string((int)left) + "s"; }
    std::string objective() const override { return door ? "Throw them out" : "Open the door"; }
    bool tense() const override { return left < 35 && !phase; }
    int aim = -1;
    float botT = 0;
    void bot(Ctx& c, const Map&) override {
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.trigger = 0; h.pos = c.head - Y * 0.1f; }
        if (phase || folk.empty()) { c.hands[1].squeeze = 0; return; }
        if (!door) { c.head = {1.6f, 1.0f, 1.2f}; c.hands[1].squeeze = 0; if (doorK <= 0) { c.hands[1].pos = lever(0); c.hands[1].vel = {0, 0, -2}; } return; }
        botT += c.dt;
        if (held[1] < 0) { c.hands[1].squeeze = 0; for (int i = 0; i < kFolk; ++i) if (!folk[i].out) { c.head = folk[i].p[7] + vec3(0, 0.6f, 0.2f); c.hands[1].pos = folk[i].p[7]; if (botT > 0.8f) { c.hands[1].squeeze = 1; c.grab[1] = true; botT = 0; } break; } return; }
        c.hands[1].squeeze = 1;
        const float k = std::min(1.0f, botT / 1.2f);
        c.hands[1].pos = glm::mix(folk[held[1]].p[part[1]] - aimOf(c.hands[1]) * 0.06f, vec3(kW - 0.5f, c.hands[1].pos.y < 1.4f ? 2.2f : 1.7f, kDoor), 0.08f);
        c.head = c.hands[1].pos + vec3(-0.5f, 0.2f, 0);
        if (k >= 1 && std::fabs(c.hands[1].pos.z - kDoor) < 0.3f) { c.hands[1].vel = {5, 0.8f, 0}; c.hands[1].squeeze = 0; botT = 0; }
        if (botT > 5) { c.hands[1].squeeze = 0; botT = 0; }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        (void)m;
        head = {2.6f, 1.25f, 13.2f};
        at = {3.3f, 0.95f, 6};
        if (which) {
            door = floaty = true;
            doorK = 1;
            for (int i = 0; i < 260; ++i) { clock += 1 / 90.0f; if (i == 40) for (Folk& f : folk) for (int n = 0; n < kPoints; ++n) { const vec3 u = c.rng->unit(); f.q[n] -= u * 0.02f; } solve(c, 1 / 90.0f); }
            Folk& f = folk[5];
            const vec3 d = vec3(kW + 1.2f, 1.2f, kDoor) - f.p[7];
            for (int n = 0; n < kPoints; ++n) { f.p[n] += d; f.q[n] = f.p[n]; }
            Folk& g = folk[2];
            const vec3 e = vec3(4.4f, 1.3f, kDoor + 0.4f) - g.p[7];
            for (int n = 0; n < kPoints; ++n) { g.p[n] += e; g.q[n] = g.p[n]; }
            head = {1.9f, 1.35f, which == 9 ? 11.3f : 12.3f};
            at = {4.2f, 1.1f, 7.8f};
            left = 96;
            thrown = 4;
        }
        c.hands[0].pos = head + vec3(-0.3f, -0.35f, -0.5f);
        c.hands[1].pos = head + vec3(0.3f, -0.30f, -0.5f);
    }
};
void buildAirways(Map& m) {
    m.name = "Banana Airways";
    m.lightFile = "airways.olv";
    m.rng = Rng(1510);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.floor = Mat(M_FABRIC, {0.30f, 0.42f, 0.72f}, 0, 0.8f, 0.25f);
    s.wallLow = Mat(M_PLAIN, {0.95f, 0.62f, 0.16f}, 0.05f, 2, 0.45f);
    s.wallUp = Mat(M_PLAIN, {0.70f, 0.84f, 0.92f}, 0.05f, 2, 0.45f);
    s.ceil = Mat(M_PLAIN, {0.86f, 0.89f, 0.93f}, 0, 2, 0.35f);
    s.trim = Mat(M_PLAIN, {0.75f, 0.77f, 0.82f}, 0.1f, 1, 0.3f);
    s.stripe = {0.85f, 0.25f, 0.2f};
    s.lamp = LAMP_NONE;
    s.ribs = 0;
    s.dirt = 0;
    s.lowH = 0.9f;
    m.room("CABIN", 0, 0, 6, 18, Airways::kH, s, true);
    Style o = s;
    o.ceiling = CEIL_SKY;
    m.room("THE SKY", 6, 7, 10, 11, Airways::kH, o, true);
    m.door(6, 9, false, 1.7f, 2.2f);
    m.shell();
    Builder& b = m.b;
    for (int i = 0; i < Airways::kFolk; ++i) {   // seats
        const vec3 p = Airways::seatAt(i);
        const vec3 col = i % 2 ? vec3(0.95f, 0.45f, 0.35f) : vec3(0.35f, 0.55f, 0.95f);
        b.solid(p + Y * 0.36f, {0.27f, 0.08f, 0.24f}, paint(col, 1.6f), 0.04f);
        b.solid(p + vec3(0, 0.72f, 0.27f), {0.26f, 0.34f, 0.055f}, paint(col, 1.6f), 0.05f);
        b.box(p + vec3(0, 1.0f, 0.265f), {0.16f, 0.09f, 0.075f}, paint({1, 1, 1}, 1.5f), 0.04f);
        for (int e = -1; e <= 1; e += 2) { b.box(p + vec3(e * 0.27f, 0.52f, 0.02f), {0.03f, 0.03f, 0.22f}, paint({0.35f, 0.37f, 0.45f}, 1.6f), 0.012f); b.box(p + vec3(e * 0.18f, 0.14f, 0), {0.02f, 0.14f, 0.16f}, paint({0.5f, 0.52f, 0.6f}, 1.6f), 0.008f); }
    }
    for (int e = 0; e < 2; ++e) for (int i = 0; i < 9; ++i) { const float z = 2.0f + i * 1.75f; b.box({e ? 5.45f : 0.55f, 2.40f, z}, {0.34f, 0.20f, 0.85f}, Mat(M_PLAIN, i % 2 ? vec3(0.80f, 0.86f, 0.92f) : vec3(0.88f, 0.92f, 0.95f), 0.1f, 1, 0.35f), 0.08f); b.box({e ? 5.10f : 0.90f, 2.36f, z}, {0.012f, 0.03f, 0.12f}, paint({0.5f, 0.52f, 0.6f}, 1.6f), 0.005f); }
    for (int i = 0; i < 6; ++i) { b.box({3, 2.72f, 2.0f + i * 2.8f}, {0.45f, 0.03f, 0.85f}, Glow({1.0f, 0.95f, 0.82f}, 2.2f), 0.02f); m.lampAt({3, 2.4f, 2.0f + i * 2.8f}, {1.0f, 0.95f, 0.86f}, 0.75f, 6); }
    for (int i = 0; i < 16; ++i) b.box({2.55f + 0.9f * (i & 1), 0.012f, 2.0f + 2.0f * (i / 2)}, {0.02f, 0.006f, 0.35f}, Glow({1.0f, 0.85f, 0.4f}, 1.8f), 0);
    { auto q = b.at({3, 1.45f, 17.78f}, 3.14159f); b.text("BANANA AIRWAYS", {0, 0.45f, 0.02f}, X, Y, 0.34f, {0.95f, 0.35f, 0.25f}, 1.5f); banana(b, {0, 0, 0.12f}, 1.0f, {1.0f, 0.82f, 0.25f}, 2, 1.5708f); b.text("we get you out", {0, -0.52f, 0.02f}, X, Y, 0.15f, {0.3f, 0.35f, 0.5f}, 1.2f); }
    { auto q = b.at({1.1f, 0, 16.9f}, 3.14159f); prop::cart(b, m.rng); }
    b.box({6, 2.27f, 9}, {0.26f, 0.05f, 0.95f}, paint({0.9f, 0.25f, 0.2f}, 1.7f), 0.01f);
    { auto q = b.at({5.74f, 2.42f, 9}, -1.5708f); b.text("NO EXIT (exit)", {0, -0.03f, 0.03f}, X, Y, 0.12f, {1.0f, 0.4f, 0.3f}, 2); }
    m.mark("spawn", {3, 0, 2.3f}, 3.14159f);
    m.finish();
}
More* makeAirways() { return new Airways(); }

// ============================================================================================== GLITCH APE
struct Glitch : More {
    static constexpr float kMid = 9;
    static constexpr int kFx = 8, kRounds = 5;
    static const char* fxName(int k) { static const char* const n[kFx] = {"ROCKET HANDS", "MINI ME", "WINGS", "GLITCH", "RAINBOW", "BANANAS", "GHOSTS", "GIANT"}; return n[k]; }
    static vec3 fxCol(int k) { static const vec3 c[kFx] = {{1.0f, 0.45f, 0.2f}, {0.4f, 0.9f, 1.0f}, {1.0f, 1.0f, 0.95f}, {0.3f, 1.0f, 0.55f}, {1.0f, 0.4f, 0.8f}, {1.0f, 0.85f, 0.25f}, {0.7f, 0.6f, 1.0f}, {0.5f, 1.0f, 0.3f}}; return c[k]; }
    static const char* poseName(int k) { static const char* const n[5] = {"BOTH HANDS UP", "ARMS WIDE", "ONE HAND UP", "HANDS TOGETHER", "HANDS ON HEAD"}; return n[k]; }
    static vec3 pad(int k) { const float a = (k - 3.5f) * 0.27f; return {kMid + std::sin(a) * 0.72f, 0.42f + 0.02f * std::fabs(k - 3.5f), kMid + 0.2f - std::cos(a) * 0.72f}; }
    bool on[kFx] = {}, want[kFx] = {};
    int round = 0, pose = 0, marks[3] = {};
    float left = 0, hold = 0, showT = 0, total = 0, clock = 0, pressT[kFx] = {};
    vec3 trail[40][2]{};
    int at_ = 0;
    float trailT = 0;
    void ask(Ctx& c) {
        for (bool& w : want) w = false;
        const int n = round < 2 ? 1 : round < 4 ? 2 : 3;
        for (int i = 0; i < n;) { const int k = c.rng->i(kFx); if (!want[k]) { want[k] = true; ++i; } }
        pose = (pose + 1 + c.rng->i(4)) % 5;
        left = 24 - 2.0f * round;
        hold = 0;
        c.sound(SND_QUEST, 0.7f);
        c.tell(wish(), 6);
    }
    std::string wish() const { std::string s; for (int k = 0; k < kFx; ++k) if (want[k]) s += std::string(s.empty() ? "" : " + ") + fxName(k); return s + ", and " + poseName(pose); }
    void enter(Ctx& c, const Map&) override {
        const int keep = id;
        *this = Glitch();
        id = keep;
        showT = 5;
        round = -1;
        for (auto& q : trail) q[0] = q[1] = vec3(kMid, 0.4f, kMid);
        c.banner("GLITCH APE", "the double does what you do", 4, {0.4f, 1.0f, 0.7f});
        c.tell("Slap the pads to switch things on. Exactly what the judges ask for, then strike the pose!", 8);
    }
    static bool posed(const Ctx& c, int p) {
        const HandIn &l = c.hands[0], &r = c.hands[1];
        if (!l.active || !r.active) return false;
        const vec3 h = c.head, side = glm::normalize(glm::cross(Y, flat(c.forward()) + vec3(0, 0, 1e-3f))), a = l.pos - h, b = r.pos - h;
        const float gap = std::fabs(glm::dot(l.pos - r.pos, side));
        switch (p) {
        case 0: return a.y > 0.12f && b.y > 0.12f;
        case 1: return gap > 0.95f && std::fabs(a.y + 0.2f) < 0.32f && std::fabs(b.y + 0.2f) < 0.32f;
        case 2: return (a.y > 0.12f) != (b.y > 0.12f) && std::fabs(a.y - b.y) > 0.4f;
        case 3: return glm::length(l.pos - r.pos) < 0.18f && a.y < 0;
        default: return glm::length(a) < 0.27f && glm::length(b) < 0.27f && a.y > -0.1f && b.y > -0.1f;
        }
    }
    void update(Ctx& c, const Map& m) override {
        for (float& p : pressT) p = std::max(0.0f, p - 3 * c.dt);
        clock += c.dt;
        if ((trailT += c.dt) > 0.05f) { trailT = 0; at_ = (at_ + 1) % 40; for (int h = 0; h < 2; ++h) trail[at_][h] = c.hands[h].pos - c.head; }
        for (int k = 0; k < kFx; ++k) if (slapped(c, pad(k), 0.125f, 0.3f) >= 0) { on[k] = !on[k]; pressT[k] = 1; c.sound(on[k] ? SND_CONFIRM : SND_BACK, 0.7f, 0.8f + 0.07f * k); if (on[k]) c.sound(k == 0 ? SND_ROPE : k == 3 ? SND_BUZZ : k == 7 ? SND_THUD : SND_POP, 0.6f); }
        if (over(c, m)) return;
        if (showT > 0) {
            if ((showT -= c.dt) > 0) return;
            if (++round == kRounds) {
                const int t = (int)total;
                if (t >= 90) win(c, t >= 130 ? "A STAR IS BORN" : "THE JUDGES APPROVE", 60 + t, t);
                else lose(c, "NOT THIS SEASON", std::to_string(t) + " of 150 points (you need 90)");
                return;
            }
            for (bool& o : on) o = false;
            ask(c);
            return;
        }
        left -= c.dt;
        bool right = true;
        for (int k = 0; k < kFx; ++k) right &= on[k] == want[k];
        const bool p = posed(c, pose);
        hold = right && p ? hold + c.dt : std::max(0.0f, hold - 2 * c.dt);
        if (hold < 1.0f && left > 0) return;
        const float full = 24 - 2.0f * round;
        int sum = 0;
        for (int j = 0; j < 3; ++j) { marks[j] = left > 0 ? std::clamp((int)std::lround(5 + 6 * left / full) + c.rng->i(2) - (j == 2), 1, 10) : c.rng->i(3); sum += marks[j]; }
        total += sum;
        showT = 3.6f;
        c.coins(sum / 3);
        c.banner(left > 0 ? (sum >= 26 ? "MAGNIFICENT!" : "VERY NICE") : "TOO SLOW", std::to_string(marks[0]) + "  " + std::to_string(marks[1]) + "  " + std::to_string(marks[2]), 3, left > 0 ? vec3(0.5f, 1.0f, 0.7f) : vec3(1.0f, 0.5f, 0.4f));
        c.sound(left > 0 ? SND_LEVELUP : SND_BUZZ, 0.8f);
        if (left > 0) c.sound(SND_GIGGLE, 0.5f);
    }
    static vec3 hue(float h) { const vec3 k = glm::fract(vec3(h) + vec3(1.0f, 0.6667f, 0.3333f)) * 6.0f - 3.0f; return glm::clamp(glm::abs(k) - 1.0f, 0.0f, 1.0f); }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        daylight(s, {kMid, 0, kMid}, {0.95f, 0.9f, 1.0f}, 6);
        sky(b, c.head, {0.04f, 0.02f, 0.14f}, {0.35f, 0.10f, 0.55f}, {0.05f, 0.02f, 0.12f}, 0.6f);
        for (int i = 0; i < 40; ++i) { const float a = i * 2.4f, r = 13.0f + (i % 5) * 3, y = std::fmod(i * 1.7f + t * (0.3f + 0.1f * (i % 4)), 14.0f) - 2; b.box({kMid + std::cos(a) * r, y, kMid + std::sin(a) * r}, vec3(0.12f + 0.08f * (i % 3)), Glow(hue(i * 0.13f), 1.9f), 0); }
        // the double
        const vec3 at(kMid, 0.30f, kMid - 2.6f);
        const float k = on[7] ? 2.0f : 1.35f, jit = on[3] ? (std::sin(t * 23) > 0.6f ? 0.10f * std::sin(t * 91) : 0) : 0;
        auto look = [&](const vec3& p, float scale, const vec3& l, const vec3& r) {
            ApeLook q;
            q.pos = p;
            q.scale = scale;
            q.fur = 2;
            q.hat = on[5] ? 3 : 0;
            q.tint = on[4] ? hue(t * 0.25f) * 3.2f + 0.5f : vec3(2.4f);
            const vec3 f0 = glm::normalize(flat(c.forward()) + vec3(0, 0, 1e-3f)), s0 = glm::cross(Y, f0);
            for (int h = 0; h < 2; ++h) {   // as in a mirror
                const vec3& d = h ? r : l;
                const vec3 e(glm::dot(d, s0) * -1.0f, d.y, glm::dot(d, f0));
                q.arm[1 - h] = true;
                q.hand[1 - h] = p + (Y * 1.12f + vec3(e.x, e.y, e.z + 0.1f)) * scale;
                (void)0;
            }
            q.turn = std::clamp(std::remainder(yawOf(f0) - 3.14159f, 6.28319f), -0.7f, 0.7f) * -1.0f;
            return q;
        };
        const vec3 l = c.hands[0].pos - c.head, r = c.hands[1].pos - c.head;
        ApeLook me = look(at + X * jit, k, l, r);
        vec3 rocket[2] = {me.hand[0], me.hand[1]};
        const vec3 chest = at + Y * (0.85f * k);
        ape(s, b, m, t, me);
        if (on[0]) for (int h = 0; h < 2; ++h) {   // they fly off and come back
            const vec3 d = glm::normalize(me.hand[h] - chest + vec3(1e-3f, 0, 0)), p = me.hand[h] + d * (0.45f + 0.35f * std::sin(t * 4 + h * 1.6f)) * k;
            rocket[h] = p;
            b.sphere(p, vec3(0.13f * k), paint({0.35f, 0.24f, 0.2f}, 2.2f), 8, 11);
            b.cyl(p - d * 0.22f * k, p - d * 0.06f * k, 0.09f * k, 0.12f * k, 12, paint({0.9f, 0.9f, 0.95f}, 2.1f));
            for (int i = 0; i < 6; ++i) { const float q = std::fmod(t * 4 + i / 6.0f, 1.0f); b.sphere(p - d * ((0.25f + 0.5f * q) * k), vec3(0.09f * k * (1 - q)), Glow(glm::mix(vec3(1.0f, 0.9f, 0.4f), vec3(1.0f, 0.25f, 0.1f), q), 5), 5, 7); }
        }
        if (on[1]) for (int e = -1; e <= 1; e += 2) { ApeLook q = look(at + vec3(e * 0.95f * std::sqrt(k), 0.10f * std::fabs(std::sin(t * 5 + e)), 0.45f), 0.55f, l, r); q.fur = 3; ape(s, b, m, t, q); }
        if (on[2]) for (int e = -1; e <= 1; e += 2) {
            const float flap = 0.35f * std::sin(t * 3.2f);
            for (int i = 0; i < 7; ++i) { const float a = 0.95f - i * 0.27f + flap; const vec3 d(e * std::cos(a), std::sin(a), -0.15f), root = chest + vec3(e * 0.12f, 0.1f, -0.22f) * k; const float len = (1.15f - 0.09f * i) * k; b.tube({root, root + d * (len * 0.5f) + Y * 0.04f, root + d * len}, 0.085f * k * (1 - 0.05f * i), 8, paint(glm::mix(vec3(1), fxCol(4), 0.12f * i), 2.4f)); b.sphere(root + d * len, vec3(0.085f * k * (1 - 0.05f * i)), paint(glm::mix(vec3(1), fxCol(4), 0.12f * i), 2.4f), 4, 7); }
        }
        if (on[3]) { Rng g((uint32_t)(t * 14)); for (int i = 0; i < 26; ++i) { const vec3 u = g.unit(); const float w = g.range(0.05f, 0.35f), y = g.range(0.1f, 1.4f), z = g.range(-0.3f, 0.35f); static const vec3 col[3] = {{1.0f, 0.1f, 0.3f}, {0.1f, 1.0f, 0.8f}, {0.3f, 0.4f, 1.0f}}; b.box(at + vec3(u.x * 0.42f, y, z) * k, vec3(w, 0.018f, 0.018f) * k, Glow(col[i % 3], 3), 0); } }
        if (on[4]) for (int i = 0; i < 6; ++i) b.torus(at + vec3(0, 0.25f, -0.55f) * k, Z, (1.25f - 0.09f * i) * k, 0.045f * k, 40, 5, Glow(hue(i / 6.0f + 0.02f), 2.6f));
        if (on[5]) for (int i = 0; i < 9; ++i) { const float a = i * 0.698f + t * 1.6f; banana(b, at + vec3(std::cos(a) * 0.95f, 0.9f + 0.25f * std::sin(a * 2 + t), std::sin(a) * 0.95f) * k, 0.26f, {1.0f, 0.85f, 0.25f}, 2.8f, a + t * 3); }
        if (on[6]) for (int i = 1; i <= 3; ++i) { const auto& h = trail[(at_ - i * 6 + 40) % 40]; ApeLook q = look(at + vec3(0.42f * i * std::sin(t * 0.9f), 0.05f * i, -0.35f * i), k, h[0], h[1]); q.tint = fxCol(6) * (3.4f - 0.8f * i); q.fur = 4; q.hat = 0; ape(s, b, m, t, q); }
        // pads
        for (int i = 0; i < kFx; ++i) {
            const vec3 p = pad(i), n = glm::normalize(flat(vec3(kMid, 0, kMid + 0.2f) - p) + Y * 0.9f), sd = glm::normalize(glm::cross(Y, n)), up = glm::cross(n, sd);
            const vec3 col = fxCol(i);
            b.cyl(p - Y * 0.42f, p - n * 0.03f, 0.016f, 0.016f, 7, paint({0.45f, 0.45f, 0.6f}, 1.9f));
            b.cyl(p - n * 0.03f, p - n * (0.02f * pressT[i]), 0.10f, 0.095f, 22, on[i] ? Glow(col, 3.2f) : paint(col * 0.38f + 0.05f, 1.9f));
            b.torus(p, n, 0.10f, 0.009f, 24, 5, on[i] ? Glow(vec3(1), 4) : paint(col, 2.2f));
            const std::string s1 = fxName(i);
            const size_t sp = s1.find(' ');
            const vec3 ink = on[i] ? vec3(0.03f) : vec3(1);
            if (sp == std::string::npos) b.text(s1, p + n * 0.012f - up * 0.010f, sd, up, std::min(0.034f, 0.034f * 0.165f / Builder::textWidth(s1, 0.034f)), ink, on[i] ? 0.1f : 1.4f);
            else { b.text(s1.substr(0, sp), p + n * 0.012f + up * 0.010f, sd, up, 0.032f, ink, on[i] ? 0.1f : 1.4f); b.text(s1.substr(sp + 1), p + n * 0.012f - up * 0.034f, sd, up, 0.032f, ink, on[i] ? 0.1f : 1.4f); }
        }
        // the judges
        for (int j = 0; j < 3; ++j) {
            const vec3 p(kMid - 3.3f + 0.35f * j, 0.22f, kMid - 2.6f + 1.15f * j), to = glm::normalize(at - p), face = flatDir(p, {kMid - 1, 0, kMid - 1});
            ApeLook q;
            q.pos = p;
            q.yaw = yawOf(face);
            q.scale = 1.05f;
            q.fur = 3 + j;
            q.hat = 1 + j;
            q.tint = vec3(2.4f);
            const vec3 sd = glm::cross(Y, face);
            for (int h = 0; h < 2; ++h) { q.arm[h] = true; q.hand[h] = p + face * 0.45f + sd * (h ? -0.24f : 0.24f) + Y * (showT > 0 && round >= 0 ? 1.15f : 0.78f); }
            q.bob = 0.02f * std::sin(t * 3 + j);
            ape(s, b, m, t, q);
            (void)to;
            if (showT > 0 && round >= 0) { const vec3 o = p + face * 0.5f + Y * 1.35f; auto f = b.at(o, yawOf(face)); b.box({0, 0, 0}, {0.17f, 0.20f, 0.012f}, paint({1, 1, 1}, 2.2f), 0.006f); b.text(std::to_string(marks[j]), {0, -0.09f, 0.016f}, X, Y, 0.26f, marks[j] > 6 ? vec3(0.1f, 0.6f, 0.2f) : vec3(0.8f, 0.15f, 0.1f), 0.6f); }
        }
        // what they want, on the big screen
        const vec3 sc(kMid, 3.35f, kMid - 4.9f);
        if (round >= 0 && round < kRounds && showT <= 0 && !phase) {
            float y = 0.45f;
            b.text("ROUND " + std::to_string(round + 1) + " OF 5", sc + Y * 0.85f, X, Y, 0.22f, {0.5f, 0.9f, 1.0f}, 2);
            for (int i = 0; i < kFx; ++i) if (want[i]) { b.text((on[i] ? "* " : "") + std::string(fxName(i)), sc + Y * y, X, Y, 0.34f, on[i] ? vec3(0.4f, 1.0f, 0.5f) : fxCol(i), 2.6f); y -= 0.38f; }
            b.text(poseName(pose), sc + Y * y, X, Y, 0.34f, posed(c, pose) ? vec3(0.4f, 1.0f, 0.5f) : vec3(1, 1, 1), 2.6f);
            const float w = std::clamp(left / (24 - 2.0f * round), 0.0f, 1.0f);
            b.box(sc + vec3(0, -0.93f, 0), {2.2f * w, 0.05f, 0.01f}, Glow(w > 0.3f ? vec3(0.4f, 1.0f, 0.6f) : vec3(1.0f, 0.3f, 0.3f), 3), 0);
            if (hold > 0) b.torus(at + Y * 0.05f, Y, 0.9f, 0.05f * std::min(1.0f, hold) + 0.01f, 40, 5, Glow({0.4f, 1.0f, 0.6f}, 4));
        } else { b.text("GLITCH APE", sc + Y * 0.1f, X, Y, 0.62f, hue(t * 0.15f), 2.6f); b.text(std::to_string((int)total) + " POINTS", sc - Y * 0.45f, X, Y, 0.26f, {1, 1, 1}, 1.8f); }
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string((int)total) + " PTS"; small = "ROUND " + std::to_string(std::clamp(round + 1, 1, 5)) + " OF 5"; }
    std::string objective() const override { return round < 0 || showT > 0 ? "Get ready" : wish(); }
    void bot(Ctx& c, const Map&) override {
        c.head = {kMid, 0.65f, kMid + 0.2f};
        c.look = glm::angleAxis(3.14159f, Y);
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.pos = c.head - Y * 0.6f; }
        if (showT > 0 || phase) return;
        for (int k = 0; k < kFx; ++k) if (on[k] != want[k]) { if (std::fmod(clock, 0.6f) < 0.1f) { c.hands[1].pos = pad(k); c.hands[1].vel = {0, -1.5f, 0}; } return; }
        static const vec3 p[5][2] = {{{-0.3f, 0.4f, 0}, {0.3f, 0.4f, 0}}, {{-0.65f, -0.2f, 0}, {0.65f, -0.2f, 0}}, {{-0.3f, 0.45f, 0}, {0.3f, -0.4f, 0}}, {{-0.05f, -0.2f, -0.3f}, {0.05f, -0.2f, -0.3f}}, {{-0.18f, 0.05f, 0}, {0.18f, 0.05f, 0}}};
        for (int h = 0; h < 2; ++h) c.hands[h].pos = c.head + p[pose][h];
    }
    void shot(Ctx& c, const Map&, int which, vec3& head, vec3& at) override {
        head = {kMid + (which ? 0.35f : 0), 0.85f, kMid + 0.55f};
        at = {kMid - 0.35f, 1.35f, kMid - 2.6f};
        round = 2;
        showT = 0;
        left = 15;
        pose = 0;
        want[0] = want[2] = true;
        if (which == 1) on[0] = on[2] = on[5] = true;
        if (which == 2) on[1] = on[3] = on[4] = on[6] = true;
        if (which == 9) { on[0] = on[2] = on[4] = true; showT = 2; marks[0] = 10; marks[1] = 9; marks[2] = 10; total = 88; head = {kMid + 0.3f, 1.0f, kMid + 0.1f}; at = {kMid - 0.3f, 1.35f, kMid - 2.6f}; }
        const vec3 f0(0, 0, -1), s0(1, 0, 0);
        (void)f0;
        c.look = glm::angleAxis(3.14159f, Y);
        c.hands[0].pos = head - s0 * 0.45f + Y * 0.35f - Z * 0.1f;
        c.hands[1].pos = head + s0 * 0.45f + Y * 0.35f - Z * 0.1f;
        for (auto& q : trail) { q[0] = c.hands[0].pos - head - Y * 0.5f; q[1] = c.hands[1].pos - head - Y * 0.3f; }
    }
};
void buildGlitch(Map& m) {
    outdoors(m, "Glitch Ape", "glitch", 18, 1601);
    Builder& b = m.b;
    const vec3 mid(Glitch::kMid, 0, Glitch::kMid);
    b.cyl(mid - Y * 0.5f, mid + Y * 0.004f, 8.4f, 7.6f, 56, paint({0.13f, 0.10f, 0.26f}, 1.9f));
    for (int i = 0; i < 17; ++i) for (int j = 0; j < 17; ++j) { const float x = 1 + i, z = 1 + j; if (std::hypot(x - 9, z - 9) > 7.7f) continue; const bool k = (i + j) % 2; slab(b, x - 0.48f, z - 0.48f, x + 0.48f, z + 0.48f, 0.010f, k ? vec3(0.20f, 0.15f, 0.38f) : vec3(0.15f, 0.12f, 0.30f), 1.9f); }
    b.torus(mid + Y * 0.02f, Y, 8.1f, 0.07f, 80, 6, Glow({0.4f, 1.0f, 0.75f}, 3));
    b.torus(mid + Y * 0.02f, Y, 1.35f, 0.03f, 48, 5, Glow({1.0f, 0.4f, 0.85f}, 3));
    const vec3 pod = mid - Z * 2.6f;
    b.cyl(pod, pod + Y * 0.15f, 1.35f, 1.30f, 44, paint({0.30f, 0.22f, 0.55f}, 2));
    b.cyl(pod + Y * 0.15f, pod + Y * 0.30f, 1.05f, 1.00f, 44, paint({0.85f, 0.85f, 1.0f}, 2));
    b.torus(pod + Y * 0.15f, Y, 1.33f, 0.03f, 48, 5, Glow({0.4f, 1.0f, 0.75f}, 3.5f));
    b.cbox(pod + Y * 0.15f, {0.95f, 0.15f, 0.95f});
    {   // the screen
        const vec3 p = mid + vec3(0, 3.35f, -5.05f);
        b.box(p, {2.6f, 1.25f, 0.06f}, paint({0.05f, 0.03f, 0.10f}, 1.9f), 0.03f);
        for (int e = -1; e <= 1; e += 2) { b.box(p + X * (2.62f * e), {0.05f, 1.28f, 0.08f}, Glow({1.0f, 0.4f, 0.85f}, 3), 0.02f); b.box(p + Y * (1.27f * e), {2.66f, 0.05f, 0.08f}, Glow({0.4f, 1.0f, 0.75f}, 3), 0.02f); b.cyl({p.x + 2.0f * e, 0, p.z}, {p.x + 2.0f * e, 2.2f, p.z}, 0.07f, 0.07f, 8, paint({0.4f, 0.4f, 0.55f}, 1.9f)); }
    }
    {   // the judges' desk
        const vec3 p(Glitch::kMid - 2.65f, 0, Glitch::kMid - 1.55f);
        auto q = b.at(p, 1.87f);
        b.solid({0, 0.34f, 0}, {1.75f, 0.34f, 0.18f}, paint({0.55f, 0.25f, 0.70f}, 2), 0.04f);
        b.box({0, 0.71f, 0}, {1.85f, 0.03f, 0.25f}, paint({0.95f, 0.92f, 1.0f}, 2), 0.01f);
        for (int i = -6; i <= 6; ++i) b.sphere({i * 0.28f, 0.60f, 0.19f}, vec3(0.035f), Glow(i % 2 ? vec3(1.0f, 0.85f, 0.3f) : vec3(0.4f, 1.0f, 0.75f), 3.5f), 5, 7);
    }
    {   // racks of things to wear, on the other side
        auto q = b.at({Glitch::kMid + 3.6f, 0, Glitch::kMid - 1.2f}, -1.5f);
        b.cyl({-1.3f, 1.6f, 0}, {1.3f, 1.6f, 0}, 0.025f, 0.025f, 8, paint({0.9f, 0.9f, 1.0f}, 2));
        for (int e = -1; e <= 1; e += 2) b.solid({e * 1.3f, 0.8f, 0}, {0.03f, 0.8f, 0.03f}, paint({0.9f, 0.9f, 1.0f}, 2), 0.01f);
        for (int i = 0; i < 9; ++i) { const vec3 col = Glitch::hue(i / 9.0f); const float x = -1.1f + i * 0.275f; b.box({x, 1.18f, 0}, {0.07f, 0.34f, 0.20f}, paint(glm::mix(col, vec3(1), 0.15f), 2), 0.04f); b.torus({x, 1.57f, 0}, X, 0.05f, 0.008f, 12, 4, paint(vec3(0.8f), 2)); }
    }
    m.rng = Rng(9);
    for (int i = 0; i < 14; ++i) { const float a = i * 0.449f; const vec3 p = mid + vec3(std::cos(a) * 8.1f, 0, std::sin(a) * 8.1f); b.cyl(p, p + Y * 2.4f, 0.05f, 0.05f, 8, Glow(Glitch::hue(i / 14.0f), 2.4f)); b.sphere(p + Y * 2.45f, vec3(0.09f), paint({1, 1, 1}, 2), 6, 9); }
    m.mark("spawn", mid + Z * 0.2f, 3.14159f);
    lamps(m, 18, {0.85f, 0.75f, 1.0f}, 5);
    m.finish();
}
More* makeGlitch() { return new Glitch(); }
}  // namespace arcade
