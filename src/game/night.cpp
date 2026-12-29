// HUSH: he is blind, and he hears your hands.   GRANDPA GRUMBLE: four locks and a rolling pin.   PORCH LIGHT: a night in a cabin, and what you do with it.
#include <algorithm>
#include <cmath>

#include "game/dress.h"
#include "game/party.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static void light(SceneFrame& s, int i, const vec3& at, const vec3& col, float power, float radius, const vec3& dir = {0, -1, 0}, float cosHalf = -1) { DynLight& l = s.lights[i]; l.pos = at; l.color = col; l.intensity = power; l.radius = radius; l.dir = dir; l.cosHalf = cosHalf; }
static void candle(SceneFrame& s, Builder& b, const Ctx& c, float power) {   // a small light in the left hand, so nobody is ever quite blind
    const float f = 0.9f + 0.07f * std::sin(c.time * 11) + 0.05f * std::sin(c.time * 23);
    const HandIn& h = c.hands[0];
    const vec3 p = h.active ? h.pos + Y * 0.12f : c.head + c.forward() * 0.3f;
    light(s, 1, p + Y * 0.12f, {1.0f, 0.72f, 0.40f}, power * f, 7);
    if (!h.active) return;
    b.cyl(p - Y * 0.05f, p + Y * 0.035f, 0.018f, 0.017f, 10, paint({0.95f, 0.90f, 0.75f}, 1.6f));
    b.cyl(p - Y * 0.055f, p - Y * 0.045f, 0.045f, 0.05f, 14, Mat(M_GOLD, {0.9f, 0.7f, 0.3f}, 0.8f, 0.4f));
    b.sphere(p + Y * (0.062f + 0.004f * std::sin(c.time * 17)), {0.008f, 0.022f, 0.008f}, Glow({1.0f, 0.75f, 0.3f}, 7), 6, 8);
    b.billboard(p + Y * 0.06f, c.head, 0.35f, D_SOFT, {1.0f, 0.55f, 0.2f}, 0.35f * f, 2);
}
// a wardrobe you can stand in: open at the front, with curtains
struct Closet { vec3 pos; float yaw; };
static void closet(Map& m, const vec3& p, float yaw, const vec3& col) {
    Builder& b = m.b;
    auto s = b.at(p, yaw);
    const Mat w(M_WOOD, col, 0, 1, 0);
    b.solid({0, 1.05f, -0.50f}, {0.62f, 1.05f, 0.03f}, w, 0.01f);
    for (int e = -1; e <= 1; e += 2) b.solid({e * 0.62f, 1.05f, 0}, {0.03f, 1.05f, 0.50f}, w, 0.01f);
    b.solid({0, 2.12f, 0}, {0.70f, 0.05f, 0.56f}, w, 0.015f);
    b.box({0, 0.03f, 0}, {0.60f, 0.03f, 0.48f}, w, 0.01f);
    for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 4; ++k) b.box({e * (0.56f - 0.055f * k), 1.05f, 0.44f + 0.012f * (k % 2)}, {0.030f, 1.0f, 0.012f}, Mat(M_FABRIC, {0.45f, 0.14f, 0.18f}, 0, 0.6f), 0.01f);
    for (int k = 0; k < 4; ++k) b.box({-0.3f + 0.2f * k, 1.72f, -0.30f}, {0.06f, 0.26f, 0.05f}, Mat(M_FABRIC, k % 2 ? vec3(0.35f, 0.45f, 0.6f) : vec3(0.6f, 0.5f, 0.35f), 0, 0.5f), 0.02f);
    m.mark("closet", p, yaw);
}
static bool insideCloset(const Map& m, const vec3& head) { for (int k = 0; k < m.markerCount("closet"); ++k) if (xzDist(m.marker("closet", k)->pos, head) < 0.52f && head.y < 2) return true; return false; }
static Style house(const vec3& paper, const vec3& wood, const vec3& lamp, float power) {
    Style s = safeStyle();
    s.floor = Mat(M_WOOD, wood, 0, 1.6f);
    s.wallUp = Mat(M_WALLPAPER, paper, 0, 2.2f);
    s.wallLow = Mat(M_WOOD, wood * 0.75f, 0, 1.4f);
    s.ceil = Mat(M_PLAIN, vec3(0.42f, 0.40f, 0.38f), 0, 2);
    s.trim = Mat(M_WOOD, wood * 0.55f, 0, 1);
    s.stripe = wood * 0.5f;
    s.lamp = LAMP_NONE;
    s.ribs = 0;
    s.dirt = 0.25f;
    s.lampCol = lamp;
    s.lampPower = power;
    return s;
}
static void window(Builder& b, float w, float h, const vec3& sky) {   // a night behind glass; the origin is its middle, on a wall
    b.box({0, 0, 0}, {w, h, 0.02f}, Glow(sky, 1.0f), 0);
    for (int i = -1; i <= 1; ++i) b.box({i * w, 0, 0.03f}, {0.03f, h + 0.03f, 0.03f}, Mat(M_WOOD, {0.5f, 0.42f, 0.35f}, 0, 1), 0.006f);
    for (int i = -1; i <= 1; ++i) b.box({0, i * h, 0.03f}, {w + 0.03f, 0.03f, 0.03f}, Mat(M_WOOD, {0.5f, 0.42f, 0.35f}, 0, 1), 0.006f);
    for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 4; ++k) b.box({e * (w + 0.02f + 0.06f * k), -0.05f, 0.07f + 0.012f * (k % 2)}, {0.033f, h + 0.16f, 0.012f}, Mat(M_FABRIC, {0.40f, 0.22f, 0.26f}, 0, 0.6f), 0.01f);
}
static void moonIn(Map& m, const vec3& at, const vec3& dir) { m.spotAt(at, dir, 0.6f, {0.45f, 0.60f, 1.0f}, 4.5f, 9); }
static void picture(Builder& b, float s, uint32_t seed) {   // somebody's family, all of them apes
    Rng g(seed);
    b.box({0, 0, 0}, {s * 0.8f, s, 0.02f}, Mat(M_GOLD, {0.7f, 0.55f, 0.3f}, 0.6f, 0.5f), 0.01f);
    const vec3 back(g.range(0.10f, 0.25f), g.range(0.10f, 0.25f), g.range(0.12f, 0.28f));
    b.box({0, 0, 0.012f}, {s * 0.66f, s * 0.86f, 0.014f}, Mat(M_FABRIC, back, 0, 1), 0);
    const vec3 fur(g.range(0.25f, 0.5f), g.range(0.18f, 0.3f), 0.15f);
    b.sphere({0, -s * 0.75f, 0.02f}, {s * 0.48f, s * 0.42f, 0.02f}, Mat(M_FABRIC, fur * 0.7f, 0, 0.5f), 6, 12);
    b.sphere({0, 0, 0.02f}, {s * 0.34f, s * 0.40f, 0.03f}, Mat(M_FABRIC, fur, 0, 0.5f), 7, 12);
    b.sphere({0, -s * 0.10f, 0.035f}, {s * 0.24f, s * 0.24f, 0.025f}, Mat(M_PLAIN, fur * 1.6f), 6, 11);
    for (int e = -1; e <= 1; e += 2) b.sphere({e * s * 0.11f, s * 0.05f, 0.06f}, vec3(s * 0.035f), Mat(M_PLAIN, vec3(0.03f), 0.5f), 4, 6);
}
// things to carry about
struct Loot { vec3 pos{0}; int hand = -1; int kind = 0; bool gone = false; float vy = 0; };
static int pick(Ctx& c, std::vector<Loot>& v) {   // -1, or what was picked up just now
    for (int h = 0; h < 2; ++h) if (c.grab[h]) {
        bool busy = false;
        for (const Loot& q : v) busy |= !q.gone && q.hand == h;
        if (busy) continue;
        int best = -1;
        float d = 0.32f;
        for (int i = 0; i < (int)v.size(); ++i) if (!v[i].gone && v[i].hand < 0 && glm::length(v[i].pos - c.hands[h].pos) < d) { d = glm::length(v[i].pos - c.hands[h].pos); best = i; }
        if (best >= 0) { v[best].hand = h; c.sound(SND_PICKUP, 0.5f); c.buzz(h, 0.5f); return best; }
    }
    return -1;
}
static void keyShape(Builder& b, const vec3& p, const vec3& col, float t, float s = 1) {
    const vec3 r(std::cos(t), 0, std::sin(t));
    const Mat m(M_GOLD, col, 0.7f, 0.5f, 0.5f);
    b.torus(p + Y * (0.05f * s), glm::cross(Y, r), 0.030f * s, 0.009f * s, 14, 6, m);
    b.cyl(p + Y * (0.02f * s), p - Y * (0.075f * s), 0.008f * s, 0.008f * s, 6, m);
    for (int i = 0; i < 2; ++i) b.box(p - Y * ((0.045f + 0.024f * i) * s) + r * (0.016f * s), {0.013f * s, 0.006f * s, 0.013f * s}, m, 0);
}
static void beatDown(Ctx& c, float& heart, float near, float from) {   // his nearness in your chest
    if (near > from) { heart = 0.4f; return; }
    if ((heart -= c.dt) < 0) { heart = 0.45f + 0.7f * near / from; c.sound(SND_HEARTBEAT, 0.9f - 0.7f * near / from); c.buzz(-1, 0.25f * (1 - near / from)); }
}

// ============================================================================================== HUSH
struct Hush : More {
    static constexpr int kKeys = 5;
    Seeker h;
    std::vector<Loot> key, tin;
    std::vector<vec3> tinVel;
    int lives = 3, found = 0;
    float cool = 0, heart = 0, loud = 0, wind = 0, asleep = 0, scareT = 0, clock = 0, hint = 0;
    bool wound = false;
    int tune() const override { return h.hunting ? MUS_HUNT : MUS_BACKROOMS; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Hush();
        id = keep;
        const int n = m.markerCount("key");
        std::vector<int> at(n);
        for (int i = 0; i < n; ++i) at[i] = i;
        for (int i = n - 1; i > 0; --i) std::swap(at[i], at[c.rng->i(i + 1)]);
        for (int i = 0; i < kKeys; ++i) { Loot q; q.pos = m.marker("key", at[i])->pos; key.push_back(q); }
        for (int i = 0; i < m.markerCount("tin"); ++i) { Loot q; q.pos = m.marker("tin", i)->pos; q.kind = i; tin.push_back(q); tinVel.push_back(vec3(0)); }
        h.w.pos = m.marker("hush")->pos;
        h.eyes = 0.95f;
        h.speed = 0.85f;
        h.run = 2.1f;
        h.wait = 4;
        c.banner("HUSH", "he cannot see. He can hear.", 5, {0.7f, 0.8f, 1.0f});
        c.tell("Five keys. Move slowly, and put your hands down softly.", 9);
    }
    void noise(Ctx& c, const Map& m, const vec3& at, float r) { if (r <= 0) return; loud = std::max(loud, std::min(1.0f, r / 12)); if (asleep <= 0) h.hear(c, m, at, r); }
    void update(Ctx& c, const Map& m) override {
        loud = std::max(0.0f, loud - 0.8f * c.dt);
        if (scareT > 0) {
            if ((scareT -= c.dt) > 0) return;
            const vec3 far = m.marker("hush")->pos;
            h = Seeker();
            h.w.pos = far; h.eyes = 0.95f; h.speed = 0.85f; h.run = 2.1f; h.wait = 5;
            c.teleport(m.marker("spawn")->pos);
            if (lives <= 0) { lose(c, "SHHHH.", std::to_string(found) + " of 5 keys. He tucks you in."); return; }
            c.tell(lives == 1 ? "Last chance. Quietly now." : "He put you back in the hall. Two more chances.", 4);
            return;
        }
        if (over(c, m)) return;
        clock += c.dt;
        hint += c.dt;
        noise(c, m, flat(c.head), handNoise(c, cool));
        const int k = pick(c, key);
        if (k >= 0) { key[k].gone = true; ++found; c.sound(SND_BELL, 0.35f, 2.0f); c.banner(std::to_string(found) + " OF 5 KEYS", found == kKeys ? "wind the music box in the hall" : "", 2.2f, {1.0f, 0.85f, 0.4f}); c.coins(5); }
        pick(c, tin);
        for (size_t i = 0; i < tin.size(); ++i) {
            Loot& q = tin[i];
            if (q.hand >= 0) { const HandIn& g = c.hands[q.hand]; q.pos = g.pos + aimOf(g) * 0.08f; tinVel[i] = g.vel; if (g.squeeze < 0.35f || !g.active) { q.hand = -1; q.vy = 1; } continue; }
            if (q.vy == 0) continue;
            tinVel[i].y -= 9 * c.dt;
            const vec3 s = tinVel[i] * c.dt;
            CastHit hit;
            const float l = glm::length(s);
            if (l > 1e-5f && m.bakeWorld.raycast(q.pos, s / l, l + 0.05f, hit)) {
                q.pos = hit.point + hit.normal * 0.055f;
                const float v = glm::length(tinVel[i]);
                tinVel[i] = (tinVel[i] - hit.normal * (1.4f * glm::dot(tinVel[i], hit.normal))) * 0.45f;
                if (v > 0.8f) { c.soundAt(SND_CLANG, q.pos, std::min(1.0f, v / 4), 1.6f); noise(c, m, q.pos, 4 + 2.5f * v); }
                if (v < 0.5f && hit.normal.y > 0.7f) q.vy = 0;
            } else q.pos += s;
            if (q.pos.y < 0.04f) { q.pos.y = 0.055f; q.vy = 0; }
        }
        if (asleep > 0) {
            if ((asleep -= c.dt) <= 0) { c.tell("The music has stopped.", 3); h.w.route(m, flat(c.head)); }
            if (xzDist(c.head, m.marker("exit")->pos) < 0.95f) { win(c, "OUT! SOFTLY.", 200 + 40 * lives, std::max(1, (int)clock), false); return; }
        } else {
            const bool hid = insideCloset(m, c.head);
            if (h.update(c, m, hid)) { --lives; scareT = 2.6f; c.sound(SND_STINGER); c.sound(SND_SHRIEK, 0.8f, 0.8f); c.buzz(-1, 1); return; }
            beatDown(c, heart, h.near, 6);
        }
        const vec3 box = m.marker("box")->pos;
        if (found == kKeys && asleep <= 0) {
            bool on = false;
            for (const HandIn& g : c.hands) on |= g.active && g.gripping() && glm::length(g.pos - box) < 0.4f;
            if (on) {
                const float old = wind;
                wind += c.dt / 3;
                if ((int)(wind * 9) != (int)(old * 9)) { c.soundAt(SND_CLICK, box, 0.6f, 1 + wind); c.buzz(-1, 0.3f); }
                if (wind >= 1) { wind = 0; asleep = 24; wound = true; h.hunting = h.sees = false; h.w.path.clear(); c.banner("HE IS DANCING", "the front door is open. GO!", 4, {1.0f, 0.8f, 0.5f}); c.sound(SND_BELL, 1, 1.3f); c.soundAt(SND_DOOR, m.marker("exit")->pos); }
            } else wind = std::max(0.0f, wind - 0.2f * c.dt);
        }
        if (asleep > 0 && std::floor(clock / 0.42f) != std::floor((clock - c.dt) / 0.42f)) { static const int tune2[16] = {0, 4, 7, 12, 11, 7, 4, 7, 2, 5, 9, 14, 12, 9, 5, 7}; c.soundAt(SND_BELL, box, 0.6f, 1.2f * std::pow(2.0f, tune2[(int)(clock / 0.42f) % 16] / 12.0f)); }
    }
    static void rag(SceneFrame& s, Builder& b, const Map& m, const vec3& at, float yaw, float phase, float walk, float t, const vec3* reach, float dance) {   // sewn together from what was left over
        ApeLook q;
        q.pos = at;
        q.yaw = yaw;
        q.scale = 1.55f;
        q.fur = 1;
        q.tint = {0.80f, 0.62f, 0.50f};
        stroll(q, phase, walk);
        const vec3 fw = dirOf(yaw), lf = glm::cross(Y, fw);
        if (reach) for (int e = 0; e < 2; ++e) q.hand[e] = *reach + lf * (e ? -0.25f : 0.25f);
        if (dance > 0) for (int e = 0; e < 2; ++e) { q.arm[e] = true; q.hand[e] = at + lf * (e ? -0.7f : 0.7f) + Y * (1.5f + 0.25f * std::sin(t * 7 + e * 3.1f)); }
        q.turn = 0.35f * std::sin(t * 0.9f);
        const vec3 h = ape(s, b, m, t, q) - Y * (0.15f * q.scale), f2 = dirOf(yaw + q.turn), l2 = glm::cross(Y, f2);
        for (int e = -1; e <= 1; e += 2) {   // buttons for eyes, and ears far too large
            const vec3 y = h + f2 * 0.21f + l2 * (0.085f * e) + Y * 0.07f;
            b.cyl(y, y + f2 * 0.02f, 0.052f, 0.052f, 14, Mat(M_PLAIN, e > 0 ? vec3(0.02f) : vec3(0.35f, 0.05f, 0.05f), 0.7f));
            for (int k = -1; k <= 1; k += 2) b.box(y + f2 * 0.022f + (l2 + Y * (float)k) * 0.008f, vec3(0.005f), Glow({0.9f, 0.85f, 0.7f}, 0.5f), 0);
            const vec3 r = h + l2 * (0.36f * e) + Y * (0.13f + 0.02f * std::sin(t * 6 + e));
            b.sphere(r, {0.08f + 0.16f * std::fabs(l2.x), 0.27f, 0.08f + 0.16f * std::fabs(l2.z)}, Mat(M_FABRIC, {0.45f, 0.40f, 0.38f}, 0, 0.4f), 8, 14);
            b.sphere(r + f2 * 0.035f, {0.05f + 0.11f * std::fabs(l2.x), 0.19f, 0.05f + 0.11f * std::fabs(l2.z)}, Mat(M_FABRIC, {0.55f, 0.25f, 0.25f}, 0, 0.4f), 7, 12);
        }
        for (int k = -4; k <= 4; ++k) { const vec3 p = h + f2 * (0.25f - 0.0045f * k * k) + l2 * (0.034f * k) - Y * (0.075f - 0.0035f * k * k); b.box(p, {0.004f, 0.022f, 0.004f}, Glow({0.05f, 0.02f, 0.02f}, 1), 0); if (k < 4) b.box(p + l2 * 0.017f, {0.018f, 0.004f, 0.018f}, Mat(M_PLAIN, {0.15f, 0.02f, 0.02f}), 0); }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        s.mood = {0.75f, 0.12f, 0.45f, c.save->comfort ? 0.0f : 0.015f};
        candle(s, b, c, 1.6f);
        for (const Loot& q : key) if (!q.gone) { keyShape(b, q.pos + Y * (0.10f + 0.01f * std::sin(t * 2)), {1.0f, 0.75f, 0.25f}, t, 1.2f); b.billboard(q.pos + Y * 0.08f, c.head, 0.5f, D_SOFT, {1.0f, 0.7f, 0.3f}, 0.30f + 0.12f * std::sin(t * 3), 2); }
        for (const Loot& q : tin) { b.cyl(q.pos - Y * 0.05f, q.pos + Y * 0.05f, 0.035f, 0.035f, 12, Mat(M_METAL, vec3(0.8f), 0.7f, 0.5f)); b.cyl(q.pos - Y * 0.03f, q.pos + Y * 0.03f, 0.036f, 0.036f, 12, Mat(M_PLAIN, q.kind % 2 ? vec3(0.8f, 0.2f, 0.15f) : vec3(0.2f, 0.45f, 0.7f), 0.2f)); }
        // the music box: a little ballerina ape
        const vec3 box = m.marker("box")->pos;
        auto body = [&] { auto f = b.at(box, 0); b.box({0, 0, 0}, {0.17f, 0.08f, 0.13f}, Mat(M_WOOD, {0.55f, 0.25f, 0.2f}, 0.3f, 0.6f), 0.012f); b.box({0, 0.17f, -0.13f}, {0.17f, 0.10f, 0.012f}, Mat(M_FABRIC, {0.7f, 0.2f, 0.3f}, 0, 0.4f), 0.01f); for (int e = -1; e <= 1; e += 2) b.box({e * 0.165f, 0, 0.125f}, {0.014f, 0.082f, 0.014f}, Mat(M_GOLD, vec3(1), 0.8f, 0.5f), 0); };
        body();
        const float spin = asleep > 0 ? t * 3 : wind * 12;
        b.cyl(box + Y * 0.08f, box + Y * 0.12f, 0.012f, 0.012f, 6, Mat(M_GOLD, vec3(1), 0.8f, 0.5f));
        b.lathe(box + Y * 0.12f, {{0.055f, 0}, {0.02f, 0.03f}, {0.02f, 0.07f}, {0.01f, 0.08f}}, 12, Mat(M_FABRIC, {1.0f, 0.7f, 0.8f}, 0, 0.4f));
        b.sphere(box + Y * 0.22f, vec3(0.025f), Mat(M_PLAIN, {0.45f, 0.3f, 0.2f}), 6, 9);
        for (int e = -1; e <= 1; e += 2) b.tube({box + Y * 0.185f, box + Y * 0.22f + vec3(std::cos(spin), 0, std::sin(spin)) * (0.04f * e), box + Y * 0.26f}, 0.006f, 5, Mat(M_PLAIN, {0.45f, 0.3f, 0.2f}));
        for (int k = 0; k < kKeys; ++k) b.sphere(box + vec3(-0.12f + 0.06f * k, 0, 0.133f), vec3(0.012f), k < found ? Glow({1.0f, 0.8f, 0.3f}, 3) : Mat(M_PLAIN, vec3(0.05f)), 5, 7);
        if (found == kKeys && asleep <= 0) { b.billboard(box + Y * 0.1f, c.head, 1.0f, D_SOFT, {1.0f, 0.6f, 0.4f}, 0.5f, 2); sign(b, c.head, box + Y * 0.42f, wind > 0 ? "KEEP WINDING" : "HOLD THE GRIP TO WIND", 0.045f, {1.0f, 0.8f, 0.5f}); if (wind > 0) bar(b, c.head, box + Y * 0.36f, 0.3f, 0.025f, wind, {1.0f, 0.8f, 0.3f}); }
        if (asleep > 0) light(s, 2, box + Y * 0.6f, {1.0f, 0.6f, 0.7f}, 1.5f, 6);
        // the front door
        const vec3 e = m.marker("exit")->pos;
        { auto f = b.at(e - Z * 0.55f); const float a = asleep > 0 ? 1.4f : 0; if (a > 0) { b.box({0, 1.05f, -0.10f}, {0.50f, 1.05f, 0.02f}, Glow({0.35f, 0.5f, 0.9f}, 1.6f), 0); light(s, 2, e + Y * 1.2f, {0.6f, 0.75f, 1.0f}, 2, 6); } auto g = b.at({-0.50f, 0, 0}, -a); b.box({0.50f, 1.05f, 0}, {0.50f, 1.05f, 0.035f}, Mat(M_WOOD, {0.35f, 0.18f, 0.14f}, 0.1f, 1), 0.012f); b.sphere({0.90f, 1.0f, 0.06f}, vec3(0.035f), Mat(M_GOLD, vec3(1), 0.8f, 0.5f), 7, 10); }
        if (scareT > 0) { const vec3 at = flat(c.head) + glm::normalize(flat(c.forward()) + vec3(0, 0, 1e-3f)) * (0.75f + 0.5f * std::max(0.0f, scareT - 2.3f)) - Y * (1.60f - c.head.y); const vec3 hold = c.head + c.forward() * 0.3f - Y * 0.15f; rag(s, b, m, at, yawOf(flatDir(at, c.head)), 0, 0, t * 3, &hold, 0); light(s, 2, c.head + Y * 0.1f, {1.0f, 0.8f, 0.7f}, 1.4f, 4); redEdge(b, c, 0.8f, {0.05f, 0, 0}); sign(b, c.head, c.head + c.forward() * 0.6f - Y * 0.17f, "SHHHH", 0.05f, {1, 0.9f, 0.85f}); }
        else rag(s, b, m, h.w.pos, h.w.yaw, h.phase, h.w.done() || asleep > 0 ? 0.15f : 1, t, nullptr, asleep);
        // how loud you are
        const HandIn& g = c.hands[1];
        if (g.active) { const vec3 p = g.pos + Y * 0.13f; for (int i = 0; i < 7; ++i) { const bool on = loud * 7 > i; const vec3 q = p + Y * (0.014f * i); b.billboard(q, c.head, 0.026f + 0.006f * i, D_SOFT, on ? glm::mix(vec3(0.4f, 1.0f, 0.5f), vec3(1.0f, 0.2f, 0.1f), i / 6.0f) : vec3(0.2f), on ? 1.0f : 0.25f, 3); } }
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(found) + " / 5 KEYS"; small = asleep > 0 ? "RUN!" : h.hunting ? "HE HEARD YOU" : std::to_string(lives) + (lives == 1 ? " CHANCE LEFT" : " CHANCES LEFT"); }
    std::string objective() const override { return asleep > 0 ? "Out of the front door" : found == kKeys ? "Wind the music box" : "Find five keys, quietly"; }
    bool tense() const override { return h.hunting; }
    void go(Ctx& c, const Map& m, const vec3& to, float speed) {   // for the player the tests use
        const std::vector<vec3> p = m.nav.path(m.nav.nearest(flat(c.head)), m.nav.nearest(flat(to)));
        vec3 q = to;
        for (const vec3& w : p) if (xzDist(w, c.head) > 0.3f) { q = w; break; }
        if (xzDist(to, c.head) < 0.5f) q = to;
        const float d = xzDist(q, c.head);
        if (d > 0.05f) c.head += flatDir(c.head, q) * std::min(d, speed * c.dt);
    }
    void bot(Ctx& c, const Map& m) override {
        for (HandIn& g : c.hands) { g.active = true; g.vel = vec3(0); g.squeeze = g.trigger = 0; g.pos = c.head - Y * 0.2f; }
        c.head.y = 0.6f;
        if (scareT > 0 || phase) return;
        vec3 to = m.marker(asleep > 0 ? "exit" : "box")->pos;
        if (found < kKeys) { float d = 1e9f; for (const Loot& q : key) if (!q.gone && xzDist(q.pos, c.head) < d) { d = xzDist(q.pos, c.head); to = q.pos; } }
        if (asleep <= 0 && h.near < 3.0f && !insideCloset(m, c.head)) { const vec3 away = m.nav.nearest(flat(c.head) + flatDir(h.w.pos, c.head) * 2.0f); go(c, m, xzDist(away, h.w.pos) > xzDist(c.head, h.w.pos) ? away : to, 2.0f); }
        else go(c, m, to, 1.6f);
        if (xzDist(to, c.head) < 0.9f && asleep <= 0) { c.hands[1].pos = to; c.hands[1].squeeze = 1; c.grab[1] = found < kKeys; }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        head = m.marker("box")->pos + vec3(0.3f, 0.35f, 2.6f);
        at = m.marker("box")->pos + Y * 0.3f;
        if (which) { h.w.pos = m.marker("box")->pos * vec3(1, 0, 1) + vec3(which == 9 ? 0.15f : 0.8f, 0, 1.0f); h.w.yaw = 0.05f; h.hunting = true; head = h.w.pos + vec3(-0.25f, 1.15f, which == 9 ? 1.55f : 2.6f); at = h.w.pos + Y * 1.45f; loud = 0.9f; }
        c.hands[0].pos = head + vec3(-0.30f, -0.22f, -0.45f);
        c.hands[1].pos = head + vec3(0.32f, -0.30f, -0.45f);
    }
};
static void homely(Map& m, Dresser& d, Rng& g, int kind) {   // furniture by the kind of room
    Builder& b = m.b;
    const float w = d.r.w(), h = d.r.d();
    const vec3 mid = d.r.mid();
    auto rug = [&](const vec3& a, const vec3& c2) { auto s = b.at(mid); prop::rug(b, w * 0.55f, h * 0.55f, a, c2); };
    if (kind == 0) {   // parlour
        rug({0.45f, 0.14f, 0.16f}, {0.55f, 0.42f, 0.28f});
        d.wall(W_, h * 0.5f, 1.0f, 0.55f, [&] { prop::sofa(b, 1.9f, {0.30f, 0.38f, 0.32f}); });
        d.wall(N_, w * 0.28f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 2.1f, g, 0); });
        d.wall(N_, w * 0.72f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 1.7f, g, 2); });
        d.at(mid.x, mid.z, 0.6f, 0.2f, [&] { prop::table(b, 1.1f, 0.7f, Mat(M_WOOD, {0.6f, 0.38f, 0.25f}, 0.1f, 1)); });
    } else if (kind == 1) {   // kitchen
        d.wall(N_, w * 0.22f, 0.45f, 0.35f, [&] { prop::fridge(b); });
        d.wall(N_, w * 0.45f, 0.45f, 0.35f, [&] { prop::stove(b); });
        d.wall(N_, w * 0.70f, 0.6f, 0.35f, [&] { prop::counter(b, 1.2f, Mat(M_WOOD, {0.75f, 0.68f, 0.55f}, 0, 1)); });
        d.wall(W_, h * 0.30f, 0.45f, 0.35f, [&] { prop::sink(b); });
        d.at(mid.x, mid.z + 0.6f, 0.9f, 0, [&] { prop::table(b, 1.5f, 0.9f, Mat(M_WOOD, {0.7f, 0.5f, 0.32f}, 0.1f, 1)); });
        d.at(mid.x - 1.1f, mid.z + 0.7f, 0.3f, 1.57f, [&] { prop::chair(b, {0.55f, 0.35f, 0.22f}); });
        d.at(mid.x + 1.1f, mid.z + 0.5f, 0.3f, -1.4f, [&] { prop::chair(b, {0.55f, 0.35f, 0.22f}); });
    } else if (kind == 2) {   // nursery
        rug({0.30f, 0.42f, 0.60f}, {0.75f, 0.65f, 0.42f});
        d.wall(N_, w * 0.30f, 0.55f, 1.05f, [&] { prop::bed(b, false); });
        d.wall(N_, w * 0.66f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 1.6f, g, 2); });
        for (int i = 0; i < 4; ++i) { const vec3 col(g.range(0.4f, 0.9f), g.range(0.3f, 0.7f), g.range(0.3f, 0.7f)); const float x = mid.x + g.range(-1.6f, 1.6f), z = mid.z + g.range(-1.2f, 1.2f), a = g.range(0, 6.28f); d.at(x, z, 0.25f, a, [&] { prop::plushie(b, col, 0.35f, g); }); }
    } else if (kind == 3) {   // study
        rug({0.20f, 0.28f, 0.22f}, {0.42f, 0.32f, 0.18f});
        d.wall(S_, w * 0.30f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 2.2f, g, 0); });
        d.wall(S_, w * 0.62f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 2.2f, g, 1); });
        d.wall(E_, h * 0.55f, 0.8f, 0.45f, [&] { prop::desk(b, g); });
    } else {   // hall
        auto s = b.at(mid); prop::rug(b, std::min(w, 2.0f) * 0.8f, h * 0.75f, {0.40f, 0.12f, 0.14f}, {0.50f, 0.36f, 0.22f});
    }
    for (int k = 0; k < 5; ++k) { const int side = g.i(4); const float at = g.range(0.8f, std::max(0.9f, d.len(side) - 0.8f)), size = g.range(0.20f, 0.32f); d.wall(side, at, size, 0.03f, [&] { picture(b, size, g.next()); }, 1.75f); }
    d.webs(2);
}
static const float kHush[5][4] = {{0, 0, 9, 8}, {0, 8, 9, 17}, {13, 0, 22, 8}, {13, 8, 22, 17}, {9, 0, 13, 17}};
static void theHouse(Map& m, const char* const names[5], const vec3 paper[5], const vec3& wood, const vec3& lampCol, float power, uint32_t seed) {
    m.rng = Rng(seed);
    for (int i = 0; i < 5; ++i) m.room(names[i], kHush[i][0], kHush[i][1], kHush[i][2], kHush[i][3], 3.1f, house(paper[i], wood * (i == 1 ? 1.15f : 1.0f), lampCol, power), true);
    m.door(9, 4, false, 1.6f, 2.3f);
    m.door(9, 12, false, 1.6f, 2.3f);
    m.door(4, 8, true, 1.6f, 2.3f);
    m.door(13, 4, false, 1.6f, 2.3f);
    m.door(13, 12, false, 1.6f, 2.3f);
    m.door(18, 8, true, 1.6f, 2.3f);
    m.shell();
}
static void surface(Map& m, const char* mark, float x, float z, float yaw, float h, const vec3& col) {   // a small stand with something on it
    Builder& b = m.b;
    { auto s = b.at({x, 0, z}, yaw); b.solid({0, h - 0.02f, 0}, {0.26f, 0.02f, 0.20f}, Mat(M_WOOD, col, 0.1f, 1), 0.008f); for (int i = 0; i < 4; ++i) b.box({(i & 1 ? 0.21f : -0.21f), h / 2, (i & 2 ? 0.15f : -0.15f)}, {0.018f, h / 2, 0.018f}, Mat(M_WOOD, col * 0.8f, 0, 1), 0.004f); b.cbox({0, h / 2, 0}, {0.24f, h / 2, 0.18f}); }
    m.mark(mark, {x, h + 0.02f, z}, yaw);
}
void buildHush(Map& m) {
    m.name = "Hush";
    m.lightFile = "hush.olv";
    m.fog = {0.012f, 0.014f, 0.022f, 0.03f};
    m.exposure = 1.35f;
    static const char* const names[5] = {"PARLOUR", "KITCHEN", "NURSERY", "STUDY", "HALLWAY"};
    static const vec3 paper[5] = {{0.55f, 0.62f, 0.55f}, {0.70f, 0.66f, 0.55f}, {0.60f, 0.66f, 0.80f}, {0.58f, 0.45f, 0.45f}, {0.62f, 0.56f, 0.60f}};
    theHouse(m, names, paper, {0.52f, 0.36f, 0.26f}, {1.0f, 0.75f, 0.5f}, 1, 1017);
    Builder& b = m.b;
    Rng& g = m.rng;
    static const vec3 brown(0.48f, 0.30f, 0.20f);
    for (int i = 0; i < 5; ++i) { Dresser d(m, i); d.taken = {{20.8f, 1.2f, 0.9f, 0}, {1.0f, 15.9f, 0.9f, 0}, {12.0f, 8.5f, 0.6f, 0}, {14.0f, 16.0f, 0.9f, 0}}; homely(m, d, g, i); }
    closet(m, {21.1f, 0, 0.85f}, 0, brown);
    closet(m, {0.95f, 0, 16.2f}, 3.14159f, brown);
    closet(m, {14.1f, 0, 16.2f}, 3.14159f, brown);
    static const float keys[10][3] = {{1.0f, 7.2f, 0.5f}, {7.8f, 0.8f, 0.45f}, {7.9f, 7.1f, 0.5f}, {7.9f, 16.2f, 0.6f}, {0.8f, 9.0f, 0.5f}, {21.2f, 7.2f, 0.4f}, {14.0f, 7.1f, 0.45f}, {21.2f, 16.2f, 0.55f}, {21.2f, 9.0f, 0.5f}, {17.8f, 12.6f, 0.4f}};
    for (const auto& k : keys) surface(m, "key", k[0], k[1], g.range(-0.3f, 0.3f), k[2], brown);
    static const float tins[5][2] = {{10.0f, 14.6f}, {5.8f, 9.2f}, {8.2f, 5.6f}, {13.9f, 5.8f}, {17.0f, 9.0f}};
    for (const auto& k : tins) m.mark("tin", {k[0], 0.06f, k[1]});
    { auto s = b.at({11, 0, 0.75f}); b.solid({0, 0.62f, 0}, {0.42f, 0.03f, 0.25f}, Mat(M_WOOD, brown, 0.1f, 1), 0.01f); b.lathe({0, 0, 0}, {{0.22f, 0}, {0.20f, 0.05f}, {0.05f, 0.12f}, {0.05f, 0.5f}, {0.12f, 0.6f}}, 12, Mat(M_WOOD, brown, 0.1f, 1)); b.cbox({0, 0.3f, 0}, {0.3f, 0.3f, 0.2f}); }
    m.mark("box", {11, 0.74f, 0.75f});
    m.mark("exit", {11, 0, 16.2f}, 3.14159f);
    m.mark("hush", {4.5f, 0, 6.6f});
    m.mark("spawn", {11, 0, 13.6f}, 3.14159f);
    { auto s = b.at({12.75f, 0, 8.6f}, -1.5708f); b.solid({0, 1.05f, 0.12f}, {0.27f, 1.05f, 0.16f}, Mat(M_WOOD, brown * 0.8f, 0.1f, 1), 0.015f); b.cyl({0, 1.75f, 0.28f}, {0, 1.75f, 0.29f}, 0.17f, 0.17f, 20, Glow({0.85f, 0.80f, 0.65f}, 0.5f)); b.cyl({0, 1.75f, 0.295f}, {0.05f, 1.84f, 0.295f}, 0.008f, 0.006f, 5, Mat(M_PLAIN, vec3(0.02f))); b.cyl({0, 1.75f, 0.295f}, {-0.02f, 1.63f, 0.295f}, 0.006f, 0.005f, 5, Mat(M_PLAIN, vec3(0.02f))); b.cyl({0, 0.65f, 0.29f}, {0, 0.65f, 0.31f}, 0.07f, 0.07f, 14, Mat(M_GOLD, vec3(1), 0.8f, 0.5f)); }   // a clock that has stopped
    struct W { float x, z, yaw; };
    for (const W& w : {W{4.5f, 0.21f, 0}, W{17.5f, 0.21f, 0}, W{0.21f, 11.8f, 1.5708f}, W{21.79f, 13.0f, -1.5708f}, W{21.79f, 4.0f, -1.5708f}}) { auto s = b.at({w.x, 1.65f, w.z}, w.yaw); window(b, 0.5f, 0.62f, {0.16f, 0.24f, 0.45f}); const vec3 in = dirOf(w.yaw); moonIn(m, vec3(w.x, 2.0f, w.z) + in * 0.25f, in - Y * 0.8f); }
    for (const vec3& p : {vec3(11, 2.2f, 2.2f), vec3(11, 2.3f, 15.2f), vec3(4.5f, 2.3f, 12.5f), vec3(17.5f, 2.2f, 12.5f), vec3(17.5f, 2.2f, 4.2f), vec3(4.5f, 2.2f, 4.2f)}) m.lampAt(p, {1.0f, 0.62f, 0.36f}, 0.75f, 6);
    m.finish();
}
More* makeHush() { return new Hush(); }

// ============================================================================================== GRANDPA GRUMBLE
struct Grumble : More {
    enum Kind { RED, HAMMER, BLUE, NOTE, CUTTERS, BRASS, kKinds };
    static const char* nameOf(int k) { static const char* const n[kKinds] = {"RED KEY", "HAMMER", "BLUE KEY", "NOTE", "CUTTERS", "BRASS KEY"}; return n[k]; }
    static vec3 colOf(int k) { static const vec3 c[kKinds] = {{1.0f, 0.22f, 0.2f}, {0.7f, 0.72f, 0.78f}, {0.25f, 0.5f, 1.0f}, {0.95f, 0.92f, 0.8f}, {1.0f, 0.55f, 0.2f}, {1.0f, 0.75f, 0.25f}}; return c[k]; }
    Seeker g;
    std::vector<Loot> it;
    bool chest[2] = {}, lock[4] = {};
    float lid[2] = {}, heart = 0, scareT = 0, clock = 0, mutter = 6, cool = 0;
    int lives = 3, last = -1;
    int tune() const override { return MUS_BACKROOMS; }
    int locks() const { int n = 0; for (const bool l : lock) n += !l; return n; }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Grumble();
        id = keep;
        const int n = m.markerCount("key");
        std::vector<int> at(n);
        for (int i = 0; i < n; ++i) at[i] = i;
        for (int i = n - 1; i > 0; --i) std::swap(at[i], at[c.rng->i(i + 1)]);
        for (int k = 0; k < kKinds; ++k) { Loot q; q.kind = k; if (k < 4) q.pos = m.marker("key", at[k])->pos; else { q.gone = true; q.pos = m.marker("chest", k - 4)->pos + Y * 0.42f; } it.push_back(q); }
        g.w.pos = m.marker("grumble")->pos;
        g.wait = 6;
        g.speed = 1.05f;
        g.run = 1.95f;
        g.eyes = 8;
        g.ears = 0.8f;
        c.banner("GRANDPA GRUMBLE", "nobody leaves before supper", 5, {1.0f, 0.75f, 0.5f});
        c.tell("Four locks on the front door behind you. Find what opens them. Hide in a wardrobe if he sees you.", 10);
    }
    void restart() { g = Seeker(); g.speed = 1.05f; g.run = 1.95f; g.eyes = 8; g.ears = 0.8f; g.wait = 5; }
    static vec3 lockAt(const Map& m, int k) { return m.marker("exit")->pos + vec3(k == 0 ? 0.0f : k == 1 ? 0.35f : k == 2 ? -0.30f : 0.86f, k == 0 ? 1.45f : k == 1 ? 0.95f : k == 2 ? 0.70f : 1.15f, 0.40f); }
    void update(Ctx& c, const Map& m) override {
        for (int k = 0; k < 2; ++k) if (chest[k]) lid[k] = std::min(1.0f, lid[k] + 2 * c.dt);
        if (scareT > 0) {
            if ((scareT -= c.dt) > 0) return;
            restart();
            g.w.pos = m.marker("grumble")->pos;
            c.teleport(m.marker("spawn")->pos);
            if (lives <= 0) { lose(c, "STAY FOR SUPPER", std::to_string(4 - locks()) + " of 4 locks open. It is turnips."); return; }
            c.tell(lives == 1 ? "Grumble: \"ONE more time and it is TURNIPS.\"" : "Grumble: \"Back to your chair, you!\"", 4);
            return;
        }
        if (over(c, m)) return;
        clock += c.dt;
        const float n = handNoise(c, cool);
        if (n > 0) g.hear(c, m, flat(c.head), n);
        const int k = pick(c, it);
        if (k >= 0) { last = it[k].kind; static const char* const what[kKinds] = {"The RED KEY. There is a red chest somewhere.", "A HAMMER. Those planks on the front door...", "The BLUE KEY. For the blue chest.", "A NOTE: 'keypad 4-1-7-2, you old fool'", "CUTTERS. They would do for that chain.", "The BRASS KEY. It fits the padlock."}; c.tell(what[last], 4); }
        for (Loot& q : it) if (!q.gone) {
            if (q.hand >= 0) { const HandIn& h = c.hands[q.hand]; q.pos = h.pos + aimOf(h) * 0.09f; if (h.squeeze < 0.35f || !h.active) q.hand = -1; }
            else { CastHit hit; if (m.bakeWorld.raycast(q.pos, -Y, 4, hit)) { if (hit.distance > 0.05f) q.pos.y -= std::min(hit.distance - 0.04f, 3 * c.dt); } }   // lies where it was let go
            for (int e = 0; e < 2; ++e) if (!chest[e] && q.kind == (e ? BLUE : RED) && glm::length(flat(q.pos - m.marker("chest", e)->pos)) < 0.5f && q.pos.y < 1.1f) { chest[e] = q.gone = true; it[CUTTERS + e].gone = false; c.soundAt(SND_DOOR, q.pos, 0.6f, 1.5f); c.soundAt(SND_QUEST, q.pos, 0.6f); c.banner(std::string(nameOf(CUTTERS + e)), "in the chest", 2, colOf(CUTTERS + e)); g.hear(c, m, q.pos, 5); break; }
            static const int needs[4] = {HAMMER, BRASS, CUTTERS, NOTE};
            for (int e = 0; e < 4; ++e) if (!q.gone && !lock[e] && q.kind == needs[e] && glm::length(q.pos - lockAt(m, e)) < 0.42f) {
                lock[e] = q.gone = true;
                static const int noise[4] = {SND_CRACK, SND_CLANG, SND_GRAPPLE, SND_BEEP};
                static const float loud[4] = {14, 7, 7, 4};
                c.soundAt(noise[e], q.pos);
                c.buzz(-1, 0.8f);
                c.coins(10);
                c.banner(locks() ? std::to_string(locks()) + (locks() == 1 ? " LOCK LEFT" : " LOCKS LEFT") : "THE DOOR IS OPEN!", locks() ? "" : "RUN!", 2.5f, {0.6f, 1.0f, 0.6f});
                g.hear(c, m, q.pos, loud[e]);
                if (!locks()) ++wallsNow;
            }
        }
        if (!locks() && c.head.z < m.marker("exit")->pos.z + 0.55f && std::fabs(c.head.x - m.marker("exit")->pos.x) < 0.8f) { win(c, "NO TURNIPS TODAY!", 200 + 40 * lives, std::max(1, (int)clock), false); return; }
        if (g.update(c, m, insideCloset(m, c.head))) { --lives; scareT = 2.4f; for (Loot& q : it) q.hand = -1; c.sound(SND_STINGER, 0.9f); c.sound(SND_ROAR, 0.8f, 1.3f); c.buzz(-1, 1); return; }
        beatDown(c, heart, g.near, 5.5f);
        if ((mutter -= c.dt) < 0) { mutter = c.rng->range(7, 13); static const char* const say[6] = {"\"Who moved my slippers?\"", "\"In MY day apes sat still.\"", "\"I can smell youth.\"", "\"Turnips are nearly done...\"", "\"My hip! My poor hip.\"", "\"Come out, dearie. Supper.\""}; if (g.near < 11) { c.tell(std::string("Grumble: ") + say[c.rng->i(6)], 3); c.soundAt(SND_GROWL, g.w.pos + Y, 0.7f, 1.4f); } }
    }
    static void thing(Builder& b, int k, const vec3& p, float t) {
        const Mat steel(M_METAL, vec3(0.75f), 0.7f, 0.5f), wood(M_WOOD, {0.65f, 0.42f, 0.25f}, 0.1f, 0.6f);
        if (k == RED || k == BLUE || k == BRASS) keyShape(b, p + Y * 0.08f, colOf(k), t, 1.35f);
        else if (k == HAMMER) { b.cyl(p - Y * 0.10f, p + Y * 0.12f, 0.014f, 0.016f, 8, wood); b.box(p + Y * 0.13f, {0.065f, 0.022f, 0.022f}, steel, 0.006f); }
        else if (k == NOTE) { b.box(p + Y * 0.02f, {0.07f, 0.09f, 0.003f}, Mat(M_PLAIN, {0.95f, 0.92f, 0.78f}, 0, 1, 0.4f), 0); for (int i = 0; i < 4; ++i) b.box(p + vec3(0, 0.07f - 0.03f * i, 0.004f), {0.05f, 0.003f, 0.001f}, Mat(M_PLAIN, vec3(0.1f)), 0); }
        else for (int e = -1; e <= 1; e += 2) { b.cyl(p, p + vec3(e * 0.05f, -0.13f, 0), 0.010f, 0.012f, 7, Mat(M_RUBBER, {0.9f, 0.4f, 0.1f}, 0, 0.4f)); b.box(p + vec3(e * 0.012f, 0.03f, 0), {0.012f, 0.035f, 0.008f}, steel, 0.003f); }
    }
    void grandpa(SceneFrame& s, Builder& b, const Map& m, const vec3& at, float yaw, float phase, float walk, float t, bool up) const {
        ApeLook q;
        q.pos = at; q.yaw = yaw; q.scale = 1.45f; q.fur = 1; q.tint = {1.05f, 1.0f, 0.98f};
        stroll(q, phase, walk);
        const vec3 fw = dirOf(yaw), lf = glm::cross(Y, fw);
        q.arm[1] = true;
        q.hand[1] = at - lf * 0.45f + fw * (up ? 0.25f : 0.45f) + Y * (up ? 1.95f + 0.05f * std::sin(t * 30) : 0.75f + 0.1f * std::sin(phase));
        const vec3 h = ape(s, b, m, t, q) - Y * (0.15f * q.scale), pin = glm::normalize(up ? lf * 0.6f + Y : fw * 0.3f + Y);
        const Mat wood(M_WOOD, {0.82f, 0.62f, 0.40f}, 0.1f, 0.6f), wool(M_FABRIC, {0.88f, 0.87f, 0.84f}, 0, 0.4f), gold(M_GOLD, vec3(1), 0.8f, 0.4f);
        b.cyl(q.hand[1] - pin * 0.05f, q.hand[1] + pin * 0.10f, 0.022f, 0.022f, 8, wood); b.cyl(q.hand[1] + pin * 0.10f, q.hand[1] + pin * 0.55f, 0.065f, 0.065f, 14, wood); b.cyl(q.hand[1] + pin * 0.55f, q.hand[1] + pin * 0.68f, 0.022f, 0.022f, 8, wood);
        for (int e = -1; e <= 1; e += 2) {
            b.torus(h + fw * 0.23f + lf * (0.075f * e) + Y * 0.06f, fw, 0.055f, 0.007f, 18, 5, gold);   // reading glasses
            b.sphere(h + fw * 0.215f + lf * (0.075f * e) + Y * 0.06f, vec3(0.018f), Glow(g.hunting ? vec3(1.0f, 0.25f, 0.15f) : vec3(1.0f, 0.85f, 0.5f), 3), 5, 7);
            b.sphere(h + fw * 0.21f + lf * (0.085f * e) + Y * 0.14f, {0.055f, 0.022f, 0.05f}, wool, 5, 8);
            for (int k = 0; k < 3; ++k) b.sphere(h + fw * (0.22f - 0.02f * k) + lf * ((0.03f + 0.045f * k) * e) - Y * (0.07f + 0.02f * k), vec3(0.042f - 0.006f * k), wool, 5, 8);
        }
        b.sphere(h - fw * 0.03f + Y * 0.20f, {0.21f, 0.11f, 0.21f}, Mat(M_FABRIC, {0.50f, 0.30f, 0.26f}, 0, 0.3f), 8, 14);   // flat cap
        b.sphere(h + fw * 0.15f + Y * 0.17f, {0.15f, 0.025f, 0.13f}, Mat(M_FABRIC, {0.42f, 0.25f, 0.22f}, 0, 0.3f), 5, 12);
        for (int k = 0; k < 6; ++k) b.box(at + Y * (0.55f * q.scale) + fw * 0.33f + lf * (0.05f * (k % 2 ? 1 : -1)) + Y * (0.08f * (k / 2)), {0.05f, 0.04f, 0.05f}, Mat(M_FABRIC, (k / 2 + k) % 2 ? vec3(0.55f, 0.2f, 0.18f) : vec3(0.75f, 0.65f, 0.4f), 0, 0.4f), 0.01f);   // the waistcoat
    }
    void walls(Builder& b) const override { if (locks()) b.cbox({11, 1.2f, 0.32f}, {0.62f, 1.2f, 0.10f}); }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        s.mood = {0.45f, 0.06f, 0.45f, c.save->comfort ? 0.0f : 0.010f};
        candle(s, b, c, 1.1f);
        for (const Loot& q : it) if (!q.gone) { thing(b, q.kind, q.pos, q.hand < 0 ? t : 0.5f); if (q.hand < 0) b.billboard(q.pos + Y * 0.06f, c.head, 0.55f, D_SOFT, colOf(q.kind), 0.28f + 0.10f * std::sin(t * 3 + q.kind), 2); }
        for (int k = 0; k < 2; ++k) {   // chests
            const Marker* p = m.marker("chest", k);
            auto f = b.at(p->pos, p->yaw);
            const Mat w(M_WOOD, k ? vec3(0.25f, 0.38f, 0.75f) : vec3(0.72f, 0.20f, 0.18f), 0.1f, 1), gold(M_GOLD, vec3(0.9f), 0.8f, 0.5f);
            b.box({0, 0.18f, 0}, {0.36f, 0.18f, 0.23f}, w, 0.015f);
            for (int e = -1; e <= 1; e += 2) b.box({e * 0.30f, 0.18f, 0}, {0.03f, 0.185f, 0.236f}, gold, 0.004f);
            auto r = b.at({0, 0.36f, -0.23f}, 0, -1.7f * smooth01(lid[k]));
            b.box({0, 0.05f, 0.23f}, {0.37f, 0.05f, 0.24f}, w, 0.02f);
            b.box({0, 0.03f, 0.475f}, {0.05f, 0.06f, 0.012f}, gold, 0.004f);
        }
        {   // the front door and what holds it
            auto f = b.at(m.marker("exit")->pos + Z * 0.27f);
            const bool open = !locks();
            if (open) { b.box({0, 1.1f, -0.06f}, {0.55f, 1.1f, 0.01f}, Glow({1.0f, 0.95f, 0.75f}, 2.5f), 0); light(s, 2, m.marker("exit")->pos + vec3(0, 1.4f, 0.8f), {1, 0.95f, 0.8f}, 2.4f, 7); }
            { auto h = b.at({-0.55f, 0, 0}, open ? -1.5f : 0); b.box({0.55f, 1.1f, 0}, {0.55f, 1.1f, 0.035f}, Mat(M_WOOD, {0.42f, 0.24f, 0.16f}, 0.1f, 1), 0.012f); for (int e = 0; e < 4; ++e) b.box({0.30f + 0.5f * (e % 2), 0.55f + 1.0f * (e / 2), 0.036f}, {0.19f, 0.36f, 0.012f}, Mat(M_WOOD, {0.36f, 0.20f, 0.13f}, 0.1f, 1), 0.015f); }
            const Mat steel(M_METAL, vec3(0.6f), 0.7f, 0.5f);
            if (!lock[0]) for (int e = 0; e < 3; ++e) { auto h = b.at({0, 1.25f + 0.28f * e, 0.08f + 0.012f * e}, 0, 0, 0.13f * (e - 1)); b.box({0, 0, 0}, {0.68f, 0.075f, 0.022f}, Mat(M_WOOD, {0.72f, 0.55f, 0.36f}, 0, 0.8f), 0.006f); for (int k = -1; k <= 1; k += 2) b.sphere({k * 0.6f, 0, 0.024f}, vec3(0.014f), steel, 4, 7); }
            if (!lock[1]) { b.box({0.35f, 0.92f, 0.09f}, {0.06f, 0.055f, 0.03f}, Mat(M_GOLD, vec3(0.95f), 0.8f, 0.5f), 0.01f); b.torus({0.35f, 0.985f, 0.09f}, Z, 0.04f, 0.010f, 16, 6, steel); }
            if (!lock[2]) for (int k = 0; k < 13; ++k) b.torus({-0.60f + 0.1f * k, 0.70f - 0.06f * std::sin(k * 0.2618f), 0.09f}, k % 2 ? Z : Y, 0.045f, 0.012f, 10, 5, steel);
            b.box({0.86f, 1.15f, 0.0f}, {0.10f, 0.15f, 0.03f}, Mat(M_PLAIN, vec3(0.15f), 0.4f), 0.01f);
            for (int k = 0; k < 9; ++k) b.box({0.80f + 0.06f * (k % 3), 1.18f - 0.055f * (k / 3), 0.034f}, {0.020f, 0.018f, 0.006f}, Glow(vec3(0.6f, 0.65f, 0.7f), 0.8f), 0.003f);
            b.box({0.86f, 1.255f, 0.034f}, {0.07f, 0.022f, 0.004f}, Glow(lock[3] ? vec3(0.2f, 1.0f, 0.3f) : vec3(1.0f, 0.2f, 0.15f), 2.5f), 0);
        }
        if (scareT > 0) { const vec3 fwd = glm::normalize(flat(c.forward()) + vec3(0, 0, 1e-3f)), at = flat(c.head) + fwd * 0.85f - Y * (1.55f - c.head.y); grandpa(s, b, m, at, yawOf(-fwd), 0, 0, t, scareT > 1.0f); light(s, 2, c.head + Y * 0.15f, {1.0f, 0.85f, 0.7f}, 1.5f, 4); redEdge(b, c, 0.8f, {0.25f, 0, 0}); }
        else grandpa(s, b, m, g.w.pos, g.w.yaw, g.phase, g.w.done() ? 0.15f : 1, t, g.hunting && g.near < 2.5f);
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(4 - locks()) + " / 4 LOCKS"; small = g.hunting ? "HE SEES YOU: HIDE!" : std::to_string(lives) + (lives == 1 ? " CHANCE LEFT" : " CHANCES LEFT"); }
    std::string objective() const override { return locks() ? "Open the four locks" : "Out of the front door!"; }
    bool tense() const override { return g.hunting; }
    void bot(Ctx& c, const Map& m) override {
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.trigger = 0; h.pos = c.head - Y * 0.2f; }
        c.head.y = 0.6f;
        if (scareT > 0 || phase) { c.hands[1].squeeze = 0; return; }
        int mine = -1;
        for (int i = 0; i < (int)it.size(); ++i) if (!it[i].gone && it[i].hand == 1) mine = i;
        vec3 to = m.marker("exit")->pos + Z * 0.2f, touch = to;
        if (mine >= 0) { const int k = it[mine].kind; touch = k == RED ? m.marker("chest", 0)->pos + Y * 0.5f : k == BLUE ? m.marker("chest", 1)->pos + Y * 0.5f : lockAt(m, k == HAMMER ? 0 : k == BRASS ? 1 : k == CUTTERS ? 2 : 3); to = touch; }
        else { float d = 1e9f; for (const Loot& q : it) if (!q.gone && xzDist(q.pos, c.head) < d) { d = xzDist(q.pos, c.head); to = touch = q.pos; } }
        c.hands[1].squeeze = mine >= 0 ? 1.0f : 0.0f;
        const bool run = g.near < 4.0f && g.sees;
        vec3 goal = to;
        if (run) { float best = -1e9f; for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f; const vec3 p = m.nav.nearest(flat(c.head) + vec3(std::cos(a), 0, std::sin(a)) * 3.0f); const float v = xzDist(p, g.w.pos) - 0.2f * xzDist(p, to); if (v > best) { best = v; goal = p; } } }
        const std::vector<vec3> p = m.nav.path(m.nav.nearest(flat(c.head)), m.nav.nearest(flat(goal)));
        vec3 q = goal;
        for (const vec3& w : p) if (xzDist(w, c.head) > 0.3f) { q = w; break; }
        if (xzDist(goal, c.head) < 0.6f) q = goal;
        const float d = xzDist(q, c.head);
        if (d > 0.05f) c.head += flatDir(c.head, q) * std::min(d, 2.3f * c.dt);
        if (!run && xzDist(touch, c.head) < 1.0f && locks()) { c.hands[1].pos = mine >= 0 ? touch - aimOf(c.hands[1]) * 0.09f : touch; if (mine < 0) { c.hands[1].squeeze = 1; c.grab[1] = true; } }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        const vec3 e = m.marker("exit")->pos;
        if (!which) { head = e + vec3(0.4f, 1.0f, 3.3f); at = e + Y * 1.1f; g.w.pos = {4, 0, 12}; }
        else { g.w.pos = {11, 0, 6.6f}; g.w.yaw = 0.1f; g.hunting = true; g.near = 2; head = g.w.pos + vec3(0.25f, 1.1f, which == 9 ? 1.75f : 2.7f); at = g.w.pos + Y * 1.4f; it[HAMMER].gone = false; it[HAMMER].hand = 1; it[HAMMER].pos = head + vec3(0.28f, -0.22f, -0.55f); }
        c.hands[0].pos = head + vec3(-0.30f, -0.22f, -0.45f);
        c.hands[1].pos = head + vec3(0.28f, -0.30f, -0.45f);
    }
};
void buildGrumble(Map& m) {
    m.name = "Grandpa Grumble";
    m.lightFile = "grumble.olv";
    m.fog = {0.016f, 0.012f, 0.010f, 0.02f};
    m.exposure = 1.3f;
    static const char* const names[5] = {"LIVING ROOM", "KITCHEN", "BEDROOM", "WORKSHOP", "HALLWAY"};
    static const vec3 paper[5] = {{0.85f, 0.66f, 0.42f}, {0.80f, 0.82f, 0.62f}, {0.72f, 0.62f, 0.78f}, {0.62f, 0.68f, 0.62f}, {0.85f, 0.72f, 0.55f}};
    theHouse(m, names, paper, {0.62f, 0.42f, 0.28f}, {1.0f, 0.72f, 0.42f}, 1.4f, 1123);
    Builder& b = m.b;
    Rng& g = m.rng;
    static const vec3 brown(0.55f, 0.34f, 0.20f);
    for (int i = 0; i < 5; ++i) { Dresser d(m, i); d.taken = {{1.0f, 1.0f, 0.9f, 0}, {21.0f, 16.0f, 0.9f, 0}, {1.0f, 15.9f, 0.9f, 0}, {20.9f, 1.0f, 0.9f, 0}, {7.6f, 15.8f, 0.7f, 0}, {14.4f, 6.8f, 0.7f, 0}}; homely(m, d, g, i == 2 ? 2 : i); }
    closet(m, {1.0f, 0, 0.85f}, 0, brown);
    closet(m, {21.0f, 0, 16.2f}, 3.14159f, brown);
    closet(m, {0.95f, 0, 16.2f}, 3.14159f, brown);
    closet(m, {21.1f, 0, 0.85f}, 0, brown);
    m.mark("chest", {7.7f, 0, 16.2f}, 3.14159f);
    m.mark("chest", {14.3f, 0, 7.1f}, 3.14159f);
    b.cbox({7.7f, 0.2f, 16.2f}, {0.36f, 0.2f, 0.23f});
    b.cbox({14.3f, 0.2f, 7.1f}, {0.36f, 0.2f, 0.23f});
    static const float keys[8][3] = {{1.0f, 7.2f, 0.5f}, {7.9f, 0.8f, 0.5f}, {7.9f, 9.0f, 0.55f}, {21.2f, 7.1f, 0.45f}, {14.0f, 16.2f, 0.55f}, {21.2f, 9.0f, 0.5f}, {17.8f, 12.6f, 0.4f}, {0.8f, 9.0f, 0.5f}};
    for (const auto& k : keys) surface(m, "key", k[0], k[1], g.range(-0.3f, 0.3f), k[2], brown);
    m.mark("exit", {11, 0, 0});
    m.mark("grumble", {4.5f, 0, 14.6f});
    m.mark("spawn", {11, 0, 4.2f}, 3.14159f);
    struct W { float x, z, yaw; };
    for (const W& w : {W{4.5f, 0.21f, 0}, W{0.21f, 11.8f, 1.5708f}, W{21.79f, 13.0f, -1.5708f}, W{21.79f, 4.0f, -1.5708f}}) { auto s = b.at({w.x, 1.65f, w.z}, w.yaw); window(b, 0.5f, 0.62f, {0.75f, 0.35f, 0.22f}); const vec3 in = dirOf(w.yaw); m.spotAt(vec3(w.x, 2.0f, w.z) + in * 0.25f, in - Y * 0.8f, 0.6f, {1.0f, 0.5f, 0.3f}, 3.5f, 8); }
    for (const vec3& p : {vec3(11, 0, 3.0f), vec3(11, 0, 9.0f), vec3(11, 0, 14.6f), vec3(4.5f, 0, 12.5f), vec3(17.5f, 0, 12.5f), vec3(17.5f, 0, 4.2f), vec3(4.5f, 0, 4.2f)}) { b.cyl(p + Y * 2.55f, p + Y * 3.1f, 0.01f, 0.01f, 5, Mat(M_PLAIN, vec3(0.1f))); b.lathe(p + Y * 2.32f, {{0.24f, 0}, {0.20f, 0.10f}, {0.07f, 0.22f}, {0.02f, 0.25f}}, 16, Mat(M_FABRIC, {0.85f, 0.55f, 0.30f}, 0, 0.4f, 0.5f)); b.sphere(p + Y * 2.36f, vec3(0.05f), Glow({1.0f, 0.8f, 0.5f}, 5), 6, 9); m.lampAt(p + Y * 2.2f, {1.0f, 0.70f, 0.42f}, 1.7f, 8); }
    m.finish();
}
More* makeGrumble() { return new Grumble(); }

// ============================================================================================== PORCH LIGHT
struct Porch : More {
    enum Beat { PHONE1, FIRE, LAMP, KNOCK1, PIZZA, BED, DARK, KNOCK2, PHONE2, HIDE, INSIDE, DAWN, END };
    int beat = PHONE1, ending = 0, waves = 0;
    float t0 = 0, bedT = 0, knockT = 0, door = 0, scareT = 0, cool = 0, heart = 0, handle = 0, breath = 0;
    bool lamp = false, power = true, open = false, kind = false, fire = false, pizzaHere = false, seen = false;
    std::vector<Loot> log;                       // 0..2 logs, 3 the pizza
    Walker it;
    float step = 0;
    int tune() const override { return beat >= HIDE && beat < DAWN ? MUS_HUNT : MUS_BACKROOMS; }
    void next(Ctx& c, int b, const std::string& say, float s = 6) { beat = b; t0 = 0; if (!say.empty()) c.tell(say, s); }
    void enter(Ctx& c, const Map& m) override {
        const int keep = id;
        *this = Porch();
        id = keep;
        for (int i = 0; i < 3; ++i) { Loot q; q.pos = m.marker("log", i)->pos; q.kind = i; log.push_back(q); }
        Loot p; p.kind = 9; p.gone = true; log.push_back(p);
        c.banner("PORCH LIGHT", "11:40 pm. A cabin. Nobody for miles.", 5, {1.0f, 0.8f, 0.5f});
        c.tell("The phone is ringing. Pick it up.", 8);
        ++wallsNow;
    }
    void knock(Ctx& c, const Map& m) { if ((knockT -= c.dt) < 0) { knockT = 3.6f; for (int i = 0; i < 1; ++i) c.soundAt(SND_THUD, m.marker("door")->pos + Y * 1.2f, 1, 1.5f); hits = 3; } if (hits > 0 && knockT < 3.6f - 0.22f * (4 - hits)) { --hits; c.soundAt(SND_THUD, m.marker("door")->pos + Y * 1.2f, 1, 1.5f); c.buzz(-1, 0.2f); } }
    int hits = 0;
    bool grabbed(const Ctx& c, const vec3& at, float r = 0.35f) const { for (int h = 0; h < 2; ++h) if (c.grab[h] && glm::length(c.hands[h].pos - at) < r) return true; return false; }
    void openDoor(Ctx& c, const Map& m, bool o) { open = o; ++wallsNow; c.soundAt(SND_DOOR, m.marker("door")->pos + Y, 0.9f, o ? 0.9f : 1.2f); }
    void ended(Ctx& c, int e) {
        ending = e;
        beat = END;
        if (e == 1) win(c, "ENDING 1: MORNING", 150, 1);
        else if (e == 2) win(c, "ENDING 2: GOOD NEIGHBOURS", 300, 2);
        else lose(c, "ENDING 3: YOU OPENED THE DOOR", "it said thank you");
    }
    void update(Ctx& c, const Map& m) override {
        door += std::clamp((open ? 1.0f : 0.0f) - door, -2.5f * c.dt, 2.5f * c.dt);
        if (scareT > 0) {
            if ((scareT -= c.dt) > 0) return;
            if (beat == KNOCK2) { ended(c, 3); return; }
            beat = PHONE2; t0 = 0; it = Walker(); c.teleport(m.marker("spawn")->pos); c.tell("You wake up on the floor. The phone is ringing. Again.", 5);   // the same few minutes once more
            return;
        }
        if (over(c, m, 11)) return;
        t0 += c.dt;
        const vec3 phone = m.marker("phone")->pos, dr = m.marker("door")->pos, pull = dr + vec3(0.36f, 1.0f, -0.12f);
        for (Loot& q : log) if (!q.gone) {
            if (q.hand >= 0) { const HandIn& h = c.hands[q.hand]; q.pos = h.pos + aimOf(h) * 0.12f; if (h.squeeze < 0.35f || !h.active) q.hand = -1; }
            else { CastHit hit; if (m.bakeWorld.raycast(q.pos, -Y, 4, hit) && hit.distance > 0.09f) q.pos.y -= std::min(hit.distance - 0.08f, 3 * c.dt); }
        }
        pick(c, log);
        const bool pullDoor = grabbed(c, pull);
        const auto ring = [&] { if (std::floor(t0 / 2.2f) != std::floor((t0 - c.dt) / 2.2f)) { c.soundAt(SND_ALARM, phone, 0.6f, 1.8f); c.buzz(-1, 0.15f); } };
        switch (beat) {
        case PHONE1: ring(); if (grabbed(c, phone)) { c.sound(SND_CLICK); next(c, FIRE, "Granny: \"Keep warm, pet. Put a LOG on the fire, and turn the PORCH LIGHT on. It does not like the light.\"", 9); } break;
        case FIRE: for (Loot& q : log) if (q.kind < 9 && !q.gone && glm::length(q.pos - m.marker("fire")->pos) < 0.75f) { q.gone = true; fire = true; c.sound(SND_CRUNCH, 0.7f, 0.7f); next(c, LAMP, "Better. Now the porch light: the switch is by the front door.", 6); break; } break;
        case LAMP: if (slapped(c, m.marker("switch")->pos, 0.22f, 0.15f) >= 0 || grabbed(c, m.marker("switch")->pos)) { lamp = true; c.sound(SND_BREAKER, 0.5f, 1.6f); next(c, KNOCK1, "The light hums. There is something moving on the road...", 5); knockT = 6; } break;
        case KNOCK1:
            knock(c, m);
            if (t0 > 7 && t0 - c.dt <= 7) c.tell("\"PIZZA! Extra banana!\"  Did you order a pizza? Look through the window, then open the door. Or do not.", 9);
            if (t0 > 6 && pullDoor) { openDoor(c, m, true); kind = true; pizzaHere = true; log[3].gone = false; log[3].pos = dr + vec3(-0.1f, 0.85f, 0.55f); next(c, PIZZA, "\"Evening! Cold one, eh? Lock up well. Something is wearing my spare cap.\"", 8); }
            else if (t0 > 42) next(c, BED, "He gave up. The box is on the step, the van drives off. It is late: go to BED.", 7);
            break;
        case PIZZA: if (t0 > 9 && open) { openDoor(c, m, false); pizzaHere = false; c.tell("He waves and drives off. It is late: go to BED.", 6); } if (t0 > 10) next(c, BED, "", 0); break;
        case BED: {
            const bool in = xzDist(c.head, m.marker("bed")->pos) < 1.0f;
            bedT = in ? bedT + c.dt : 0;
            if (t0 > 20 && std::fmod(t0, 14.0f) < c.dt) c.tell("Go to BED, in the back room.", 4);
            if (bedT > 3) { power = false; lamp = false; c.banner("3:07 AM", "", 3, {0.6f, 0.7f, 1.0f}); c.sound(SND_BREAKER); next(c, DARK, "The lights are out. The porch light, too. The FUSE BOX is in this room.", 7); }
            break; }
        case DARK: if (t0 > 3 && std::fmod(t0, 9.0f) < c.dt) c.soundAt(SND_SKITTER, m.marker("pane")->pos, 0.9f, 0.7f); if (slapped(c, m.marker("fuse")->pos, 0.28f, 0.15f) >= 0 || grabbed(c, m.marker("fuse")->pos)) { power = lamp = true; c.sound(SND_BREAKER, 1, 1.3f); c.sound(SND_GEN, 0.4f); next(c, KNOCK2, "", 0); knockT = 3; } break;
        case KNOCK2:
            knock(c, m);
            if (t0 > 4 && t0 - c.dt <= 4) c.tell("\"Piz-za. Ex-tra. Ba-na-na.\"   It is three in the morning.", 7);
            if (t0 > 12 && t0 - c.dt <= 12) { c.tell("It has the right cap. Look through the window. Look at how TALL it is.", 6); c.sound(SND_WHISPER, 0.8f); }
            if (t0 > 3 && pullDoor) { openDoor(c, m, true); scareT = 3.2f; c.sound(SND_STINGER); c.sound(SND_SCREAM_A, 0.7f, 0.7f); c.buzz(-1, 1); return; }
            handle = t0 > 18 ? 0.3f * std::sin(t0 * 26) * (std::fmod(t0, 2.0f) < 0.9f) : 0;
            if (t0 > 18 && std::fmod(t0, 2.0f) < c.dt) c.soundAt(SND_CLICK, pull, 1, 0.7f);
            if (t0 > 26) { handle = 0; next(c, PHONE2, "It has stopped. The phone is ringing.", 5); }
            break;
        case PHONE2: ring(); if (grabbed(c, phone)) { c.sound(SND_CLICK); next(c, HIDE, "Granny: \"Pet. It is not on the porch any more. HIDE. The WARDROBE. NOW.\"", 9); c.sound(SND_GLASS, 0.9f, 0.7f); } break;
        case HIDE:
            if (std::fmod(t0, 1.3f) < c.dt) c.soundAt(SND_THUD, m.marker("pane")->pos, 0.5f, 0.7f);
            if (t0 > 16) { it.pos = m.nav.nearest(m.marker("pane")->pos); it.route(m, m.marker("bed")->pos); waves = 0; next(c, INSIDE, insideCloset(m, c.head) ? "Do not move." : "", 4); openDoor(c, m, true); c.soundAt(SND_DOOR, dr, 1, 0.5f); }
            break;
        case INSIDE: {
            const bool hid = insideCloset(m, c.head);
            const float n = handNoise(c, cool);
            it.step(c.dt, 0.75f, 4);
            if ((step += c.dt) > 0.75f && !it.done()) { step = 0; c.soundAt(SND_THUD, it.pos, 0.7f, 0.65f); }
            if ((breath -= c.dt) < 0) { breath = 2.4f; c.soundAt(SND_BREATH, it.pos + Y * 1.8f, 0.9f, 0.6f); }
            const vec3 eye = it.pos + Y * 1.9f;
            const float d = glm::length(c.head - eye);
            beatDown(c, heart, d, 7);
            if ((!hid && !m.bakeWorld.blocked(eye, c.head)) || n > 5.5f) { scareT = 2.6f; openDoor(c, m, false); c.sound(SND_STINGER); c.sound(SND_SCREAM_B, 0.7f, 0.7f); c.buzz(-1, 1); return; }
            if (it.done()) {
                static const char* const spots[4] = {"closet", "phone", "bed", "door"};
                if (waves == 4) { openDoor(c, m, false); it = Walker(); next(c, DAWN, "Footsteps on the porch. On the gravel. Gone.", 6); }
                else { const vec3 p = m.marker(spots[waves])->pos; it.route(m, m.nav.nearest(flat(p) + (waves == 0 ? dirOf(m.marker("closet")->yaw) * 1.1f : vec3(0)))); if (waves == 0) c.tell("...", 3); ++waves; }
            }
            break; }
        case DAWN:
            if (t0 > 6 && t0 - c.dt <= 6) c.tell(kind ? "Birds. A van on the gravel. \"Hello? You were kind, so I came back with the ranger!\"  Open the door." : "Birds. Light behind the curtains. Open the door.", 9);
            if (t0 > 6 && pullDoor) { openDoor(c, m, true); ended(c, kind ? 2 : 1); }
            break;
        default: break;
        }
    }
    void walls(Builder& b) const override { if (!open) b.cbox({5, 1.1f, 8}, {0.55f, 1.1f, 0.12f}); }
    static void stranger(SceneFrame& s, Builder& b, const Map& m, const vec3& at, float yaw, float t, float walk, const vec3* reach) {   // far too long in every direction, with a pizza cap
        ApeLook q;
        q.pos = at; q.yaw = yaw; q.scale = 1.85f; q.fur = 1; q.tint = vec3(0.10f, 0.10f, 0.12f);
        stroll(q, t * 3, walk);
        const vec3 fw = dirOf(yaw), lf = glm::cross(Y, fw);
        for (int e = 0; e < 2; ++e) if (reach) { q.arm[e] = true; q.hand[e] = *reach + lf * (e ? -0.22f : 0.22f); } else if (walk < 0.1f) { q.arm[e] = true; q.hand[e] = at + lf * (e ? -0.42f : 0.42f) + fw * 0.12f + Y * 0.25f; }
        const vec3 h = ape(s, b, m, t, q) - Y * (0.15f * q.scale);
        b.sphere(h + fw * 0.16f, {0.19f, 0.26f, 0.10f}, Mat(M_PLAIN, {0.88f, 0.84f, 0.76f}, 0.2f, 1, 0.12f), 9, 14);   // a mask, very white
        for (int e = -1; e <= 1; e += 2) { b.sphere(h + fw * 0.245f + lf * (0.075f * e) + Y * 0.06f, {0.042f, 0.055f, 0.03f}, Mat(M_PLAIN, vec3(0.005f)), 6, 9); b.sphere(h + fw * 0.262f + lf * (0.075f * e) + Y * 0.06f, vec3(0.007f), Glow(vec3(1), 6), 4, 6); }
        for (int k = -5; k <= 5; ++k) b.box(h + fw * (0.262f - 0.0025f * k * k) + lf * (0.022f * k) - Y * (0.10f - 0.0024f * k * k), {0.011f, 0.013f, 0.011f}, Mat(M_PLAIN, vec3(0.01f)), 0);   // and it smiles
        b.sphere(h + Y * 0.23f, {0.22f, 0.12f, 0.22f}, Mat(M_FABRIC, {0.75f, 0.12f, 0.10f}, 0, 0.3f), 8, 14);
        b.box(h + Y * 0.20f + fw * 0.24f, {0.13f, 0.012f, 0.13f}, Mat(M_FABRIC, {0.60f, 0.09f, 0.08f}, 0, 0.3f), 0.008f);
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        const bool day = beat == DAWN || (beat == END && ending != 3);
        s.mood = {day ? 0.1f : 0.6f, 0.08f, 0.45f, c.save->comfort || day ? 0.0f : 0.012f};
        const vec3 dr = m.marker("door")->pos;
        sky(b, c.head, day ? vec3(0.45f, 0.65f, 1.0f) : vec3(0.012f, 0.02f, 0.05f), day ? vec3(1.6f, 1.1f, 0.75f) : vec3(0.05f, 0.08f, 0.16f), day ? vec3(0.5f, 0.5f, 0.45f) : vec3(0.02f, 0.03f, 0.05f), day ? 0.0f : 1.0f);
        if (power && !day) { light(s, 2, {5, 2.25f, 4}, {1.0f, 0.72f, 0.45f}, 1.6f, 9); b.sphere({5, 2.42f, 4}, vec3(0.06f), Glow({1.0f, 0.8f, 0.5f}, 5), 7, 10); }
        else if (day) light(s, 2, {5, 2.0f, 9.2f}, {1.0f, 0.88f, 0.7f}, 5, 16);
        const vec3 hearth = m.marker("fire")->pos;
        candle(s, b, c, power ? 0.8f : 1.5f);
        if (lamp && (beat == KNOCK1 || beat == PIZZA || beat == KNOCK2) && c.head.z > 5.2f) light(s, 2, {5, 2.35f, 9.0f}, {1.0f, 0.85f, 0.5f}, 2.6f, 9);
        b.sphere({6.1f, 2.15f, 8.35f}, vec3(0.08f), lamp ? Glow({1.0f, 0.85f, 0.5f}, 6) : Mat(M_PLAIN, vec3(0.2f), 0.3f), 7, 10);
        if (lamp) b.billboard({6.1f, 2.15f, 8.45f}, c.head, 1.6f, D_SOFT, {1.0f, 0.75f, 0.4f}, 0.5f, 2);
        const float f2 = fire ? 1.0f : 0.35f;
        for (int i = 0; i < 9; ++i) { const float k = std::fmod(t * 1.1f + i * 0.111f, 1.0f); b.sphere(hearth + vec3(0.16f * std::sin(i * 2.3f + t * 2), 0.05f + k * 0.5f * f2, 0.06f * std::cos(i * 1.7f)), vec3(0.10f * (1 - k) * (0.5f + 0.5f * f2)), Glow(glm::mix(vec3(1.0f, 0.75f, 0.25f), vec3(1.0f, 0.2f, 0.05f), k), 3.5f), 5, 7); }
        b.billboard(hearth + Y * 0.2f, c.head, 1.8f * f2, D_SOFT, {1.0f, 0.45f, 0.15f}, 0.5f, 2);
        // the door
        { auto h = b.at(dr + vec3(-0.52f, 0, 0), 1.75f * smooth01(door)); b.box({0.52f, 1.08f, 0}, {0.52f, 1.08f, 0.04f}, Mat(M_WOOD, {0.40f, 0.24f, 0.16f}, 0.1f, 1), 0.012f); for (int e = 0; e < 5; ++e) b.box({0.10f + 0.21f * e, 1.08f, 0}, {0.004f, 1.06f, 0.042f}, Mat(M_PLAIN, vec3(0.08f)), 0); for (int z = -1; z <= 1; z += 2) { auto g = b.at({0.90f, 1.0f, z * 0.07f}, 0, 0, handle); b.box({-0.05f, 0, 0}, {0.07f, 0.014f, 0.014f}, Mat(M_GOLD, vec3(0.8f), 0.8f, 0.5f), 0.005f); } }
        if (beat == KNOCK1 || (beat == DAWN && t0 > 6) || beat == KNOCK2) sign(b, c.head, dr + vec3(0.36f, 1.28f, -0.2f), "GRIP: OPEN", 0.045f, beat == KNOCK2 ? vec3(1.0f, 0.3f, 0.2f) : vec3(0.9f, 0.85f, 0.7f));
        {   // phone
            const vec3 p = m.marker("phone")->pos;
            const bool rings = beat == PHONE1 || beat == PHONE2;
            const float j = rings && std::fmod(t0, 2.2f) < 0.9f ? 0.012f * std::sin(t * 70) : 0;
            b.box(p - Y * 0.05f, {0.10f, 0.045f, 0.08f}, Mat(M_PLAIN, {0.55f, 0.08f, 0.08f}, 0.5f), 0.02f);
            b.cyl(p + vec3(0, -0.02f, 0.06f), p + vec3(0, -0.012f, 0.075f), 0.04f, 0.04f, 14, Mat(M_PLAIN, vec3(0.85f), 0.3f));
            b.tube({p + vec3(-0.11f, 0.02f + j, 0), p + vec3(-0.07f, 0.045f + j, 0), p + vec3(0.07f, 0.045f + j, 0), p + vec3(0.11f, 0.02f + j, 0)}, 0.018f, 8, Mat(M_PLAIN, {0.45f, 0.06f, 0.06f}, 0.5f));
            if (rings) { b.billboard(p, c.head, 0.9f, D_SOFT, {1.0f, 0.4f, 0.3f}, 0.4f + 0.2f * std::sin(t * 8), 2); sign(b, c.head, p + Y * 0.24f, "GRIP: PICK UP", 0.045f, {1.0f, 0.8f, 0.6f}); }
        }
        const vec3 sw = m.marker("switch")->pos, fu = m.marker("fuse")->pos;
        b.box(sw, {0.05f, 0.075f, 0.012f}, Mat(M_PLAIN, vec3(0.85f), 0.3f, 1, 0.2f), 0.005f);
        b.box(sw + vec3(0, lamp ? 0.018f : -0.018f, -0.018f), {0.014f, 0.022f, 0.010f}, Mat(M_PLAIN, vec3(0.6f), 0.3f), 0.003f);
        if (beat == LAMP) { b.billboard(sw - Z * 0.03f, c.head, 0.6f, D_SOFT, {1.0f, 0.8f, 0.3f}, 0.5f + 0.2f * std::sin(t * 5), 3); sign(b, c.head, sw + Y * 0.18f, "PORCH LIGHT", 0.045f, {1.0f, 0.85f, 0.5f}); }
        b.sphere(fu + vec3(0, 0.12f, 0.05f), vec3(0.018f), Glow(power ? vec3(0.2f, 1.0f, 0.3f) : vec3(1.0f, 0.2f, 0.1f), power ? 1.0f : 4.0f), 5, 7);
        if (beat == DARK) { b.billboard(fu + Z * 0.06f, c.head, 0.7f, D_SOFT, {1.0f, 0.3f, 0.2f}, 0.5f + 0.2f * std::sin(t * 5), 3); sign(b, c.head, fu + vec3(0, 0.36f, 0.1f), "FUSE", 0.06f, {1.0f, 0.6f, 0.4f}); }
        for (const Loot& q : log) if (!q.gone) {
            if (q.kind < 9) { b.cyl(q.pos - X * 0.16f, q.pos + X * 0.16f, 0.055f, 0.055f, 9, Mat(M_WOOD, {0.5f, 0.33f, 0.2f}, 0, 0.6f)); if (beat == FIRE) b.billboard(q.pos, c.head, 0.5f, D_SOFT, {1.0f, 0.7f, 0.3f}, 0.25f + 0.1f * std::sin(t * 4), 2); }
            else { b.box(q.pos, {0.17f, 0.022f, 0.17f}, Mat(M_CARDBOARD, {0.95f, 0.85f, 0.7f}, 0, 0.5f), 0.005f); b.text("PIZZA", q.pos + Y * 0.024f, X, -Z, 0.07f, {0.85f, 0.15f, 0.1f}, 0.2f); }
        }
        if (beat == BED) { const vec3 p = m.marker("bed")->pos + Y * 0.9f; sign(b, c.head, p, bedT > 0 ? "zzz..." : "BED", 0.10f, {0.7f, 0.8f, 1.0f}); if (bedT > 1) redEdge(b, c, std::min(1.0f, (bedT - 1) / 2), vec3(0)); }
        if (beat == HIDE) { const vec3 p = m.marker("closet")->pos + Y * 1.2f; sign(b, c.head, p + dirOf(m.marker("closet")->yaw) * 0.6f, "HIDE", 0.12f, {1.0f, 0.5f, 0.3f}); }
        // who is out there
        if ((beat == KNOCK1 && t0 > 5) || pizzaHere || (beat == DAWN && t0 > 6 && kind) || (beat == END && ending == 2)) {
            ApeLook q;
            q.pos = dr + Z * 1.15f; q.yaw = 3.14159f; q.fur = 2; q.tint = {1.5f, 1.3f, 1.1f}; q.bob = 0.02f * std::sin(t * 4);
            q.arm[1] = q.arm[0] = true;
            q.hand[1] = q.pos + vec3(0.22f, 0.75f, -0.35f);
            q.hand[0] = q.pos + vec3(-0.35f, 1.1f + 0.1f * std::sin(t * 6), -0.2f);
            const vec3 h = ape(s, b, m, t, q) - Y * 0.02f;
            b.sphere(h, {0.14f, 0.07f, 0.14f}, Mat(M_FABRIC, {0.85f, 0.15f, 0.12f}, 0, 0.3f), 7, 12);
            b.box(h - Y * 0.02f - Z * 0.15f, {0.08f, 0.008f, 0.08f}, Mat(M_FABRIC, {0.70f, 0.10f, 0.08f}, 0, 0.3f), 0.004f);
        }
        const bool stands = beat == KNOCK2 && scareT <= 0;
        if (stands) stranger(s, b, m, dr + Z * 1.3f, 3.14159f, t, 0, nullptr);
        if (beat == PHONE2 && t0 < 40) stranger(s, b, m, flat(m.marker("pane")->pos) - X * 0.9f, 1.5708f, t, 0, nullptr);   // now at the window
        if (beat == INSIDE && scareT <= 0) stranger(s, b, m, it.pos, it.yaw, t, it.done() ? 0.0f : 0.5f, nullptr);
        if (scareT > 0) { const vec3 fwd = glm::normalize(flat(c.forward()) + vec3(0, 0, 1e-3f)), at = flat(c.head) + fwd * 0.85f - Y * (1.95f - c.head.y); const vec3 hold = c.head + c.forward() * 0.35f - Y * 0.2f; stranger(s, b, m, at, yawOf(-fwd), t * 4, 0, &hold); light(s, 1, c.head + Y * 0.12f, {1.0f, 0.92f, 0.85f}, 1.6f, 4); redEdge(b, c, 0.9f, vec3(0.02f)); }
    }
    void wrist(std::string& big, std::string& small) const override {
        big = beat < DARK ? "11:52 PM" : beat < DAWN ? "3:" + std::string(beat == DARK ? "07" : beat == KNOCK2 ? "11" : "19") + " AM" : "6:40 AM";
        small = objective();
    }
    std::string objective() const override { static const char* const o[] = {"Answer the phone", "Put a log on the fire", "Turn the porch light on", "Somebody is at the door", "Pizza", "Go to bed", "Find the fuse box", "Do not open the door", "Answer the phone", "Hide in the wardrobe", "Stay quiet", "Open the door", "The end"}; return o[beat]; }
    bool tense() const override { return beat == INSIDE; }
    void bot(Ctx& c, const Map& m) override {
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.trigger = h.squeeze = 0; h.pos = c.head - Y * 0.1f; }
        c.head.y = 0.7f;
        if (phase || scareT > 0) return;
        const vec3 pull = m.marker("door")->pos + vec3(0.36f, 1.0f, -0.12f);
        vec3 to = pull;
        bool grab = true, held = false;
        for (const Loot& q : log) held |= !q.gone && q.hand >= 0;
        switch (beat) {
        case PHONE1: case PHONE2: to = m.marker("phone")->pos; break;
        case FIRE: to = held ? m.marker("fire")->pos + Y * 0.2f : log[0].pos; break;
        case LAMP: to = m.marker("switch")->pos; break;
        case BED: to = m.marker("bed")->pos; grab = false; break;
        case DARK: to = m.marker("fuse")->pos; break;
        case HIDE: case INSIDE: to = m.marker("closet")->pos; grab = false; break;
        case KNOCK1: case DAWN: grab = t0 > 7.5f; break;
        default: grab = false; to = {5, 0, 4}; break;
        }
        const std::vector<vec3> p = m.nav.path(m.nav.nearest(flat(c.head)), m.nav.nearest(flat(to)));
        vec3 q = to;
        for (const vec3& w : p) if (xzDist(w, c.head) > 0.3f) { q = w; break; }
        if (xzDist(to, c.head) < 1.3f) q = to;
        const float d = xzDist(q, c.head), stop = grab ? 0.45f : 0.05f;
        if (d > stop || xzDist(to, c.head) > 1.3f) c.head += flatDir(c.head, q) * std::min(d, 2.0f * c.dt);
        if (held) c.hands[1].squeeze = 1;
        if (grab && xzDist(to, c.head) < 1.0f) { c.hands[1].pos = to; c.hands[1].squeeze = 1; c.grab[1] = !held; }
    }
    void shot(Ctx& c, const Map& m, int which, vec3& head, vec3& at) override {
        const vec3 dr = m.marker("door")->pos;
        fire = true;
        head = {7.6f, 1.0f, 2.2f};
        at = {3.4f, 1.0f, 6.4f};
        if (which) { beat = KNOCK2; t0 = 5; lamp = power = true; open = true; door = 0.8f; head = dr + vec3(0.12f, 1.25f, -1.35f); at = dr + vec3(0, 1.75f, 1.3f); }
        if (which == 2) { beat = END; ending = 2; phase = 1; kind = true; open = true; door = 1; }
        c.hands[0].pos = head + vec3(-0.32f, -0.35f, 0.45f);
        c.hands[1].pos = head + vec3(0.34f, -0.35f, 0.45f);
    }
};
void buildPorch(Map& m) {
    m.name = "Porch Light";
    m.lightFile = "porch.olv";
    m.rng = Rng(1409);
    m.fog = {0.010f, 0.013f, 0.022f, 0.02f};
    m.exposure = 1.35f;
    Style s = house({0.72f, 0.52f, 0.36f}, {0.55f, 0.38f, 0.26f}, {1, 0.7f, 0.4f}, 1);
    s.wallUp = Mat(M_WOOD, {0.62f, 0.44f, 0.30f}, 0, 1.6f);
    m.room("CABIN", 0, 0, 10, 8, 2.8f, s, true);
    m.room("BEDROOM", 10, 0, 16, 8, 2.8f, s, true);
    Style out = s;
    out.ceiling = CEIL_SKY;
    out.floor = Mat(M_WOOD, {0.42f, 0.34f, 0.28f}, 0, 1.8f);
    m.room("PORCH", 0, 8, 16, 12, 2.8f, out, true);
    m.door(10, 4, false, 1.4f, 2.2f);
    m.door(5, 8, true, 1.1f, 2.2f);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 brown(0.50f, 0.32f, 0.20f);
    { Dresser d(m, 0); d.taken = {{0.9f, 3.5f, 1.0f, 0}, {5, 6.8f, 1.0f, 0}, {8.8f, 6.8f, 0.6f, 0}};
      d.wall(N_, 6.4f, 0.45f, 0.35f, [&] { prop::stove(b); }); d.wall(N_, 7.6f, 0.6f, 0.35f, [&] { prop::counter(b, 1.2f, Mat(M_WOOD, brown, 0, 1)); }); d.wall(N_, 8.9f, 0.45f, 0.35f, [&] { prop::fridge(b); });
      d.wall(N_, 2.4f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 2.0f, g, 0); });
      d.at(3.9f, 3.9f, 0.6f, -1.5708f, [&] { prop::sofa(b, 1.9f, {0.42f, 0.22f, 0.18f}); });
      d.at(7.6f, 4.3f, 0.7f, 0.1f, [&] { prop::table(b, 1.2f, 0.8f, Mat(M_WOOD, brown, 0.1f, 1)); });
      d.at(7.6f, 5.1f, 0.3f, 3.1f, [&] { prop::chair(b, brown); });
      { auto q = b.at({2.4f, 0, 3.6f}); prop::rug(b, 1.8f, 2.4f, {0.45f, 0.16f, 0.12f}, {0.62f, 0.50f, 0.32f}); }
      for (int k = 0; k < 3; ++k) d.wall(k == 1 ? S_ : N_, 1.2f + 3.3f * k, 0.26f, 0.03f, [&] { picture(b, 0.26f, g.next()); }, 1.8f); }
    { Dresser d(m, 1); d.taken = {{15, 6.9f, 0.9f, 0}};
      d.wall(E_, 2.4f, 0.55f, 1.05f, [&] { prop::bed(b, false); });
      d.wall(N_, 1.6f, 0.7f, 0.25f, [&] { prop::shelf(b, 1.4f, 1.4f, g, 0); });
      { auto q = b.at({13, 0, 3.9f}); prop::rug(b, 2.2f, 1.8f, {0.20f, 0.30f, 0.38f}, {0.60f, 0.55f, 0.42f}); }
      d.wall(N_, 4.6f, 0.26f, 0.03f, [&] { picture(b, 0.26f, g.next()); }, 1.8f); }
    m.mark("bed", {14.0f, 0, 2.4f});
    closet(m, {14.9f, 0, 7.15f}, 3.14159f, brown);
    {   // fireplace on the west wall
        auto q = b.at({0.25f, 0, 3.6f}, 1.5708f);
        const Mat br(M_BRICK, {0.62f, 0.40f, 0.34f}, 0, 1);
        for (int e = -1; e <= 1; e += 2) b.solid({e * 0.62f, 0.55f, 0.20f}, {0.16f, 0.55f, 0.24f}, br, 0.01f);
        b.solid({0, 1.95f, 0.16f}, {0.78f, 0.85f, 0.20f}, br, 0.01f);
        b.solid({0, 1.12f, 0.24f}, {0.88f, 0.05f, 0.30f}, Mat(M_WOOD, brown, 0, 1), 0.012f);
        b.box({0, 0.5f, 0.0f}, {0.48f, 0.5f, 0.02f}, Mat(M_BRICK, vec3(0.12f), 0, 1), 0);
        b.solid({0, 0.03f, 0.40f}, {0.80f, 0.03f, 0.42f}, br, 0.01f);
        for (int k = 0; k < 3; ++k) b.cyl({-0.25f + 0.05f * k, 0.10f + 0.06f * (k == 1), 0.16f + 0.08f * k}, {0.25f, 0.10f + 0.06f * (k == 1), 0.20f + 0.05f * k}, 0.05f, 0.05f, 8, Mat(M_WOOD, vec3(0.22f, 0.13f, 0.09f), 0, 1));
        for (int k = 0; k < 3; ++k) b.lathe({-0.5f + 0.5f * k, 1.17f, 0.24f}, {{0.05f, 0}, {0.06f, 0.08f}, {0.03f, 0.14f}, {0.04f, 0.18f}}, 10, Mat(M_PLAIN, {0.4f + 0.2f * k, 0.35f, 0.3f}, 0.4f));
    }
    m.mark("fire", {0.50f, 0.14f, 3.6f});
    for (int i = 0; i < 3; ++i) m.mark("log", {0.75f + 0.05f * i, 0.09f + 0.10f * (i == 1), 5.3f + 0.13f * i});
    b.solid({9.4f, 0.6f, 6.6f}, {0.24f, 0.02f, 0.30f}, Mat(M_WOOD, brown, 0.1f, 1), 0.01f);
    b.cbox({9.4f, 0.3f, 6.6f}, {0.2f, 0.3f, 0.26f});
    for (int i = 0; i < 4; ++i) b.box({9.4f + (i & 1 ? 0.19f : -0.19f), 0.3f, 6.6f + (i & 2 ? 0.24f : -0.24f)}, {0.018f, 0.3f, 0.018f}, Mat(M_WOOD, brown, 0, 1), 0.004f);
    m.mark("phone", {9.4f, 0.72f, 6.6f});
    m.mark("door", {5, 0, 8});
    m.mark("switch", {6.0f, 1.0f, 7.77f});
    { auto q = b.at({11.4f, 1.1f, 7.79f}, 3.14159f); b.box({0, 0, 0.05f}, {0.20f, 0.28f, 0.06f}, Mat(M_METAL, vec3(0.45f, 0.48f, 0.45f), 0.4f, 0.8f), 0.01f); for (int k = 0; k < 4; ++k) b.box({-0.09f + 0.06f * k, -0.02f, 0.115f}, {0.016f, 0.07f, 0.012f}, Mat(M_PLAIN, vec3(0.08f), 0.3f), 0.003f); }
    m.mark("fuse", {11.4f, 1.1f, 7.62f});
    // windows: the front ones look out on the porch and are only holes in the wood drawn as glass; this one is where it will stand
    { auto q = b.at({0.21f, 1.55f, 6.6f}, 1.5708f); window(b, 0.45f, 0.55f, {0.05f, 0.08f, 0.16f}); }
    m.mark("pane", {0.9f, 0, 6.6f});
    { auto q = b.at({15.79f, 1.55f, 4.6f}, -1.5708f); window(b, 0.45f, 0.55f, {0.05f, 0.08f, 0.16f}); }
    { auto q = b.at({7.9f, 1.5f, 7.79f}, 3.14159f); window(b, 0.55f, 0.55f, {0.08f, 0.09f, 0.14f}); }
    // outside: a rail, steps, the wood behind
    slab(b, -60, 11.8f, 76, 76, -0.02f, {0.018f, 0.026f, 0.024f}, 1.9f);
    for (int i = 0; i <= 10; ++i) { const float x = 0.4f + 1.52f * i; if (std::fabs(x - 5) < 1) continue; b.solid({x, 0.5f, 11.6f}, {0.05f, 0.5f, 0.05f}, Mat(M_WOOD, brown, 0, 1), 0.01f); }
    b.box({2.2f, 1.0f, 11.6f}, {2.0f, 0.04f, 0.06f}, Mat(M_WOOD, brown, 0, 1), 0.01f);
    b.box({10.8f, 1.0f, 11.6f}, {5.0f, 0.04f, 0.06f}, Mat(M_WOOD, brown, 0, 1), 0.01f);
    for (int i = 0; i < 60; ++i) { const float x = g.range(-26, 42), z = g.range(15, 44), h = g.range(7, 13); if (std::fabs(x - 5) < 2.5f) continue; const vec3 p(x, 0, z); b.cyl(p, p + Y * h, 0.22f, 0.06f, 6, paint({0.020f, 0.020f, 0.024f}, 1.9f), false); for (int k = 0; k < 4; ++k) b.lathe(p + Y * (h * (0.25f + 0.19f * k)), {{1.7f - 0.36f * k, 0}, {0.05f, h * 0.27f}}, 8, paint(vec3(0.012f, 0.026f, 0.026f) * g.range(0.7f, 1.4f), 1.9f)); }
    m.lampAt({5, 2.2f, 4}, {1.0f, 0.68f, 0.40f}, 0.9f, 7);
    m.lampAt({0.9f, 0.6f, 3.6f}, {1.0f, 0.45f, 0.18f}, 2.4f, 6);
    m.lampAt({13, 2.2f, 4}, {0.55f, 0.65f, 1.0f}, 0.8f, 7);
    m.lampAt({6.1f, 2.0f, 9.2f}, {1.0f, 0.8f, 0.5f}, 1.0f, 7);
    m.lampAt({12, 2.4f, 10}, {0.4f, 0.55f, 1.0f}, 0.8f, 8);
    m.mark("spawn", {7.0f, 0, 6.4f}, 3.14159f);
    m.finish();
}
More* makePorch() { return new Porch(); }
}  // namespace arcade
