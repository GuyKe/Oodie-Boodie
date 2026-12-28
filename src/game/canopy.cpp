// CANOPY DEFENSE: beetles march round the clearing to your bananas. Pick little monkeys up and stand them where they are needed.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Canopy::kSize / 2, kSmall = 0.42f, kStump = 0.13f;
const Canopy::Kind Canopy::kind[Canopy::kKinds] = {
    {"THROWER", "quick bananas", 100, 2.7f, 1.0f, 0.75f, {1.0f, 0.80f, 0.12f}},
    {"CANNON", "coconuts that burst", 220, 3.0f, 3.0f, 2.1f, {1.0f, 0.42f, 0.18f}},
    {"DRUMMER", "slows them down", 150, 2.0f, 0.6f, 1.0f, {0.35f, 0.75f, 1.0f}},
    {"BEEKEEPER", "a swarm for three", 300, 3.2f, 1.1f, 0.65f, {0.45f, 0.95f, 0.35f}},
};
const Canopy::BugKind Canopy::bugKind[Canopy::kBugs] = {
    {3, 0.95f, 9, 0.11f, 1, {0.90f, 0.25f, 0.18f}}, {8, 0.65f, 13, 0.16f, 1, {0.20f, 0.45f, 0.95f}}, {5, 1.45f, 13, 0.12f, 1, {1.0f, 0.75f, 0.10f}}, {32, 0.48f, 28, 0.23f, 3, {0.55f, 0.25f, 0.80f}}, {230, 0.36f, 160, 0.42f, 8, {0.15f, 0.65f, 0.30f}},
};
static const float kPower[4] = {0, 1, 2.4f, 5.4f};
static const vec3 kWay[6] = {{-0.4f, 0, 2.4f}, {11.6f, 0, 2.4f}, {11.6f, 0, 11.6f}, {2.4f, 0, 11.6f}, {2.4f, 0, 5.4f}, {4.5f, 0, 5.4f}};
static const vec3 kStash(5.1f, 0, 5.4f);
static Mat paint(const vec3& c, float k = 2.4f) { return Mat(M_PLAIN, c, 0, 1, k); }

float Canopy::trail() { float n = 0; for (int i = 0; i < 5; ++i) n += glm::length(kWay[i + 1] - kWay[i]); return n; }
vec3 Canopy::along(float d, vec3* dir) {
    d = std::max(0.0f, d);
    for (int i = 0; i < 5; ++i) {
        const vec3 q = kWay[i + 1] - kWay[i];
        const float l = glm::length(q);
        if (d <= l || i == 4) { if (dir) *dir = q / l; return kWay[i] + q / l * std::min(d, l); }
        d -= l;
    }
    return kWay[5];
}
float Canopy::offTrail(const vec3& p) {
    float best = 99;
    for (int i = 0; i < 5; ++i) {
        const vec3 q = kWay[i + 1] - kWay[i], r = flat(p) - kWay[i];
        best = std::min(best, glm::length(r - q * std::clamp(glm::dot(r, q) / glm::dot(q, q), 0.0f, 1.0f)));
    }
    return best;
}
vec3 Canopy::shelf(int k) { return {6.05f + k * 0.78f, 0, 7.0f}; }
vec3 Canopy::basket() { return {9.45f, 0, 7.9f}; }
vec3 Canopy::gong() { return {5.05f, 0.62f, 7.9f}; }

void Canopy::build(Map& m) {
    m.name = "Canopy Defense";
    m.lightFile = "canopy.olv";
    m.rng = Rng(3131);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("THE CANOPY", 0, 0, kSize, kSize, 7, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 7);
    b.quad({-30, 0.004f, kSize + 30}, {kSize + 30, 0.004f, kSize + 30}, {kSize + 30, 0.004f, -30}, {-30, 0.004f, -30}, paint({0.42f, 0.74f, 0.24f}, 1.9f));
    for (int i = 0; i < 60; ++i) {   // patches of other greens
        const vec3 p(g.range(-8, kSize + 8), 0.016f + 0.0002f * i, g.range(-8, kSize + 8));
        const float w = g.range(0.6f, 2.0f);
        b.cyl(p - Y * 0.001f, p, w, w, 14, paint(vec3(0.42f, 0.74f, 0.24f) * g.range(0.90f, 1.08f), 1.9f), true);
    }
    // the trail: a sandy road with a darker edge, rounded at the corners
    for (int layer = 0; layer < 2; ++layer) {
        const float w = layer ? 0.36f : 0.45f, y = layer ? 0.040f : 0.032f;
        const Mat q = paint(layer ? vec3(0.96f, 0.82f, 0.52f) : vec3(0.66f, 0.46f, 0.24f), 2.1f);
        for (int i = 0; i < 5; ++i) {
            const vec3 a = kWay[i] + Y * y, e = kWay[i + 1] + Y * y, d = glm::normalize(e - a), n = glm::cross(Y, d) * w;
            b.quad(a - n, e - n, e + n, a + n, q);
            b.cyl(e - Y * 0.002f, e, w, w, 24, q, true);
        }
    }
    for (int i = 0; i < 90; ++i) {   // pebbles along it
        const float d = g.range(0, trail()), side = g.chance(0.5f) ? 1.0f : -1.0f;
        vec3 dir;
        const vec3 p = along(d, &dir), n = glm::cross(Y, dir);
        const float k = g.range(0.03f, 0.08f), off = g.range(0.43f, 0.52f);
        b.sphere(p + n * (side * off) + Y * 0.03f, {k, k * 0.6f, k}, paint(vec3(0.72f, 0.70f, 0.68f) * g.range(0.7f, 1.2f), 2.0f), 4, 7);
    }
    // flowers, tufts and toadstools
    static const vec3 petal[5] = {{1.0f, 0.45f, 0.65f}, {1.0f, 0.85f, 0.25f}, {0.65f, 0.50f, 1.0f}, {1.0f, 1.0f, 0.95f}, {1.0f, 0.55f, 0.25f}};
    for (int i = 0; i < 620; ++i) {
        const vec3 p(g.range(-5, kSize + 5), 0, g.range(-5, kSize + 5));
        const float a = g.range(0, 6.28f), h = g.range(0.06f, 0.17f);
        if (offTrail(p) < 0.55f || (std::fabs(p.x - 7.3f) < 2.9f && std::fabs(p.z - 7.4f) < 1.4f) || xzDist(p, kStash) < 1) continue;
        if (i % 3) for (int k = 0; k < 3; ++k) {
            const vec3 side = vec3(std::cos(a + k * 2.1f), 0, std::sin(a + k * 2.1f)) * 0.022f, tip = p + side * 2.0f + Y * h;
            b.quad(p - side, p + side, tip, tip, paint({0.22f, 0.62f, 0.18f}, 2));
            b.quad(p + side, p - side, tip, tip, paint({0.18f, 0.52f, 0.16f}, 2));
        } else {
            b.cyl(p, p + Y * h, 0.007f, 0.007f, 4, paint({0.2f, 0.6f, 0.2f}, 2), false);
            for (int k = 0; k < 5; ++k) b.sphere(p + Y * h + vec3(std::cos(a + k * 1.2566f), 0.1f, std::sin(a + k * 1.2566f)) * 0.032f, {0.022f, 0.012f, 0.022f}, paint(petal[i % 5]), 3, 5);
            b.sphere(p + Y * (h + 0.008f), vec3(0.018f), paint({1.0f, 0.8f, 0.15f}), 3, 5);
        }
    }
    for (int i = 0; i < 16; ++i) {
        const float a = i * 0.3927f + 0.15f, r = g.range(8.6f, 11.5f), h = g.range(0.6f, 1.9f), w = h * g.range(0.55f, 0.8f);
        const vec3 p(kC + std::cos(a) * r, 0, kC + std::sin(a) * r), cap = petal[(i * 2) % 5] * vec3(0.95f, 0.45f, 0.45f);
        b.cyl(p, p + Y * h, w * 0.26f, w * 0.18f, 12, paint({0.95f, 0.90f, 0.78f}, 2.1f), false);
        b.lathe(p + Y * (h * 0.82f), {{w, 0}, {w * 0.95f, w * 0.18f}, {w * 0.70f, w * 0.45f}, {w * 0.35f, w * 0.60f}, {0.001f, w * 0.64f}}, 18, paint(cap, 2.0f));
        b.cyl(p + Y * (h * 0.82f - 0.01f), p + Y * (h * 0.82f), w * 0.98f, w, 18, paint({0.98f, 0.85f, 0.75f}, 1.7f), true);
        for (int k = 0; k < 6; ++k) { const float o = k * 1.047f + a; b.sphere(p + Y * (h * 0.82f + w * 0.36f) + vec3(std::cos(o), 0, std::sin(o)) * (w * 0.76f), vec3(w * 0.10f), paint({1, 1, 0.95f}, 2.2f), 4, 7); }
    }
    for (int i = 0; i < 30; ++i) {
        const float a = i * 0.2094f, r = g.range(12.5f, 20);
        palm(b, {kC + std::cos(a) * r, 0, kC + std::sin(a) * r}, g.range(5, 13), g.range(0.3f, 2.0f), 1300 + i);
    }
    // where they come from: a hole in a rotten log
    b.cyl({-1.6f, 0.45f, 2.4f}, {-0.2f, 0.45f, 2.4f}, 0.85f, 0.80f, 20, Mat(M_WOOD, {0.55f, 0.36f, 0.22f}, 0, 1, 1.9f), true);
    b.cyl({-0.2f, 0.40f, 2.4f}, {-0.18f, 0.40f, 2.4f}, 0.60f, 0.60f, 20, paint({0.05f, 0.03f, 0.05f}, 2), true);
    b.torus({-0.2f, 0.42f, 2.4f}, X, 0.68f, 0.11f, 24, 7, paint({0.70f, 0.48f, 0.28f}, 1.9f));
    // the shelf you pick them from
    for (int k = 0; k < kKinds; ++k) {
        const vec3 p = shelf(k);
        b.cyl(p, p + Y * 0.30f, 0.26f, 0.23f, 16, Mat(M_WOOD, {0.72f, 0.50f, 0.30f}, 0, 0.7f, 1.9f), true);
        b.torus(p + Y * 0.30f, Y, 0.225f, 0.025f, 24, 5, paint(kind[k].col, 2.6f));
        b.cbox(p + Y * 0.14f, {0.20f, 0.14f, 0.20f});
    }
    const vec3 q = basket();
    b.lathe(q, {{0.16f, 0.02f}, {0.27f, 0.22f}, {0.30f, 0.30f}, {0.26f, 0.29f}, {0.15f, 0.05f}, {0.001f, 0.05f}}, 18, Mat(M_FABRIC, {0.85f, 0.62f, 0.32f}, 0, 0.4f, 2.1f));
    const vec3 n = gong();
    for (int e = -1; e <= 1; e += 2) b.cyl({n.x + e * 0.30f, 0, n.z}, {n.x + e * 0.26f, 1.02f, n.z}, 0.035f, 0.03f, 8, Mat(M_WOOD, {0.65f, 0.42f, 0.24f}, 0, 0.5f, 1.9f), false);
    b.cyl({n.x - 0.34f, 1.0f, n.z}, {n.x + 0.34f, 1.0f, n.z}, 0.035f, 0.035f, 8, Mat(M_WOOD, {0.65f, 0.42f, 0.24f}, 0, 0.5f, 1.9f), true);
    m.mark("spawn", {7.25f, 0, 8.55f}, 3.14159f);
    for (int i = 0; i < 4; ++i) m.lampAt({i % 2 ? 10.5f : 3.5f, 5, i / 2 ? 10.5f : 3.5f}, {1.0f, 0.95f, 0.8f}, 3.5f, 14);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- the rules
void Canopy::reset() { *this = Canopy(); }
void Canopy::enter(Ctx& c, const Map&) {
    reset();
    c.banner("CANOPY DEFENSE", "10 waves. Save the bananas!", 5, {0.45f, 0.95f, 0.35f});
    c.tell("GRIP a little monkey on a stump, carry it to the trail and let go.", 9);
}
vec3 Canopy::spot(const Ctx& c, int h) const {
    const vec3 p = flat(c.hands[h].pos);
    return {std::clamp(p.x, 0.4f, kSize - 0.4f), 0, std::clamp(p.z, 0.4f, kSize - 0.4f)};
}
int Canopy::same(const Tower& t, const vec3& p) const {
    for (int i = 0; i < (int)towers.size(); ++i) if (towers[i].kind == t.kind && towers[i].level == t.level && t.level < kTopLevel && xzDist(towers[i].pos, p) < 0.50f) return i;
    return -1;
}
bool Canopy::fits(const vec3& p) const {
    if (offTrail(p) < 0.62f || xzDist(p, kStash) < 0.85f || xzDist(p, basket()) < 0.5f || xzDist(p, gong()) < 0.45f) return false;
    for (int k = 0; k < kKinds; ++k) if (xzDist(p, shelf(k)) < 0.48f) return false;
    for (const Tower& t : towers) if (xzDist(p, t.pos) < 0.50f) return false;
    return true;
}
void Canopy::startWave(Ctx& c) {
    ++wave;
    state = WAVE;
    spawnT = 0.6f;
    queue.clear();
    static const int table[kWaves][kBugs] = {{8, 0, 0, 0, 0}, {10, 3, 0, 0, 0}, {8, 8, 0, 0, 0}, {4, 6, 9, 0, 0}, {12, 4, 0, 0, 1}, {8, 14, 6, 0, 0}, {14, 4, 4, 5, 0}, {6, 12, 16, 2, 0}, {8, 12, 8, 8, 0}, {10, 8, 12, 7, 2}};
    int left[kBugs];
    for (int k = 0; k < kBugs; ++k) left[k] = table[wave - 1][k];
    for (bool any = true; any;) {   // a few of each in turn; the kings come last
        any = false;
        for (int k = 0; k < 4; ++k) for (int n = 0; n < 3 && left[k] > 0; ++n) { queue.push_back(k); --left[k]; any = true; }
    }
    for (int n = 0; n < left[4]; ++n) queue.push_back(4);
    const bool boss = left[4] > 0;
    c.banner("WAVE " + std::to_string(wave), boss ? "THE BEETLE KING IS COMING" : std::to_string(queue.size()) + " bugs", 3, boss ? vec3(1.0f, 0.4f, 0.3f) : vec3(1.0f, 0.85f, 0.3f));
    c.sound(SND_BELL, 0.9f, 0.8f);
    if (boss) c.sound(SND_ROAR, 0.7f, 1.3f);
}
void Canopy::hurt(Ctx& c, Bug& b, float damage) {
    if (b.hp <= 0) return;
    b.hp -= damage;
    b.hitT = 0.12f;
    if (b.hp > 0) return;
    const vec3 p = along(b.d) + Y * 0.12f;
    money += bugKind[b.kind].pay;
    puffs.push_back({p, 0.5f, 0.5f + bugKind[b.kind].size * 2, bugKind[b.kind].col});
    c.soundAt(b.kind == 4 ? SND_SPLAT : SND_POP, p, b.kind == 4 ? 1.0f : 0.5f, b.kind == 4 ? 0.7f : 0.9f + 0.25f * c.rng->f());
}
void Canopy::update(Ctx& c, const Map&) {
    const float dt = c.dt;
    bite = std::max(0.0f, bite - dt);
    for (size_t i = 0; i < puffs.size();) if ((puffs[i].life -= dt) <= 0) { puffs[i] = puffs.back(); puffs.pop_back(); } else ++i;
    if (state >= WON) {
        if ((overT += dt) > 10) enter(c, Map());
        return;
    }
    // ---- your hands
    for (int h = 0; h < 2; ++h) {
        const HandIn& g = c.hands[h];
        Held& o = held[h];
        slap[h] = std::max(0.0f, slap[h] - dt);
        if (!o.on && c.grab[h]) {
            for (int k = 0; k < kKinds && !o.on; ++k) if (glm::length(g.pos - (shelf(k) + Y * 0.55f)) < 0.36f) {
                if (money < kind[k].cost) { c.tell("You need " + std::to_string(kind[k].cost - money) + " more", 2); c.sound(SND_BUZZ, 0.7f); break; }
                o = {true, true, {k, 1, shelf(k), 0, 0, 0}};
            }
            for (int i = 0; i < (int)towers.size() && !o.on; ++i) if (glm::length(g.pos - (towers[i].pos + Y * 0.32f)) < 0.36f) {
                o = {true, false, towers[i]};
                towers.erase(towers.begin() + i);
            }
            if (o.on) { c.sound(SND_SQUEAK, 0.7f, 1.4f); c.buzz(h, 0.5f); }
        } else if (o.on && (g.squeeze < 0.3f || !g.active)) {   // put it down
            const vec3 p = spot(c, h);
            const int twin = same(o.was, p);
            const bool room = (int)towers.size() + (held[1 - h].on && !held[1 - h].fresh ? 1 : 0) < kMaxTowers;
            o.on = false;
            if (o.fresh && money < kind[o.was.kind].cost) { c.sound(SND_BUZZ, 0.6f); }
            else if (twin >= 0) {
                if (o.fresh) money -= kind[o.was.kind].cost;
                ++towers[twin].level;
                puffs.push_back({towers[twin].pos + Y * 0.3f, 0.6f, 1.1f, kind[o.was.kind].col});
                c.sound(SND_LEVELUP, 0.6f, 1.3f);
                c.tell(std::string(kind[o.was.kind].name) + " LEVEL " + std::to_string(towers[twin].level), 2);
            } else if (!o.fresh && xzDist(p, basket()) < 0.45f) {
                const int back = kind[o.was.kind].cost * (1 << (o.was.level - 1)) * 6 / 10;
                money += back;
                c.sound(SND_COIN);
                c.tell("Sold for " + std::to_string(back), 2);
            } else if (fits(p) && (room || !o.fresh)) {
                if (o.fresh) money -= kind[o.was.kind].cost;
                o.was.pos = p;
                towers.push_back(o.was);
                c.soundAt(SND_DROP, p, 0.9f, 1.2f);
            } else if (!o.fresh) { towers.push_back(o.was); c.sound(SND_BUZZ, 0.5f); }   // back where it stood
            else { c.sound(SND_BUZZ, 0.6f); c.tell(room ? "Not there: beside the trail, please" : "That is enough monkeys. Join two of a kind!", 2.5f); }
        }
        const float fast = glm::length(g.vel);
        if (g.active && !o.on && slap[h] <= 0 && fast > 1.1f) for (Bug& q : bugs) {   // or do it yourself
            const float r = bugKind[q.kind].size;
            if (q.hp <= 0 || glm::length(g.pos - (along(q.d) + Y * r)) > r + 0.17f) continue;
            slap[h] = 0.35f;
            hurt(c, q, 2.0f + wave * 0.2f);
            if (q.kind != 4) q.d = std::max(0.0f, q.d - 0.35f);
            c.buzz(h, 0.8f);
            c.soundAt(SND_SLAP, g.pos, 0.9f, 1.2f);
            break;
        }
        if (state == BUILD && g.active && fast > 0.5f && glm::length(g.pos - gong()) < 0.27f) {   // the gong
            const int early = (int)wait;
            c.buzz(h, 1);
            if (wave > 0 && early > 0) { money += early; c.tell("Early! +" + std::to_string(early), 2); }
            startWave(c);
        }
    }
    if (state == BUILD) { if ((wait -= dt) <= 0) startWave(c); }
    // ---- the bugs
    if (state == WAVE && !queue.empty() && (spawnT -= dt) <= 0) {
        const int k = queue.front();
        queue.erase(queue.begin());
        spawnT = (k == 4 ? 4.0f : k == 3 ? 1.3f : 0.75f) * (1.0f - 0.03f * wave);
        const float hp = bugKind[k].hp * (1 + 0.26f * (wave - 1)) * (k == 4 && wave == 5 ? 0.45f : 1.0f);
        bugs.push_back({k, hp, hp, 0, 0, 0, nextId++});
    }
    const float end = trail();
    for (Bug& q : bugs) {
        q.hitT = std::max(0.0f, q.hitT - dt);
        q.slow = std::max(0.0f, q.slow - dt);
        if (q.hp <= 0) continue;
        q.d += bugKind[q.kind].speed * (q.slow > 0 ? (q.kind == 4 ? 0.7f : 0.5f) : 1.0f) * dt;
        if (q.d >= end) {
            q.hp = 0;
            lives -= bugKind[q.kind].cost;
            bite = 0.6f;
            c.soundAt(SND_BITE, kStash, 1, 1.2f);
            c.buzz(-1, 0.5f);
        }
    }
    // ---- the monkeys
    for (Tower& q : towers) {
        const Kind& k = kind[q.kind];
        q.cool -= dt;
        q.throwT = std::max(0.0f, q.throwT - dt * 4);
        const float reach = k.range + 0.35f * (q.level - 1);
        Bug* first = nullptr;
        for (Bug& g : bugs) if (g.hp > 0 && xzDist(along(g.d), q.pos) < reach && (!first || g.d > first->d)) first = &g;
        if (!first) continue;
        const vec3 at = along(first->d);
        const float want = yawOf(glm::normalize(at - q.pos)), turn = std::remainder(want - q.yaw, 6.2831853f);
        q.yaw += turn * std::min(1.0f, 10 * dt);
        if (q.cool > 0) continue;
        q.cool = k.every;
        q.throwT = 1;
        const float power = k.damage * kPower[q.level];
        const vec3 from = q.pos + Y * (kStump + 0.36f) + dirOf(q.yaw) * 0.15f;
        if (q.kind == DRUMMER) {
            for (Bug& g : bugs) if (g.hp > 0 && xzDist(along(g.d), q.pos) < reach) { g.slow = k.every + 0.15f; hurt(c, g, power); }
            c.soundAt(SND_BONGO, q.pos, 0.30f, 0.5f + 0.12f * q.level);
            continue;
        }
        shots.push_back({q.kind, first->id, from, at, 0, std::max(0.12f, glm::length(at - from) / (q.kind == CANNON ? 5.0f : 8.0f)), power});
        c.soundAt(q.kind == CANNON ? SND_THUD : q.kind == BEES ? SND_FLIES : SND_ROPE, q.pos, q.kind == CANNON ? 0.5f : 0.16f, q.kind == CANNON ? 1.4f : 2.0f);
    }
    for (size_t i = 0; i < shots.size();) {
        Shot& q = shots[i];
        Bug* g = nullptr;
        for (Bug& o : bugs) if (o.id == q.target && o.hp > 0) g = &o;
        if (g) q.at = along(g->d);
        if ((q.t += dt) < q.dur) { ++i; continue; }
        const Shot done = q;
        q = shots.back();
        shots.pop_back();
        if (done.kind == THROWER) { if (g) hurt(c, *g, done.damage); }
        else if (done.kind == CANNON) {
            for (Bug& o : bugs) if (o.hp > 0 && xzDist(along(o.d), done.at) < 0.95f) hurt(c, o, done.damage);
            puffs.push_back({done.at + Y * 0.1f, 0.45f, 1.6f, {1.0f, 0.75f, 0.35f}});
            c.soundAt(SND_THUD, done.at, 0.55f, 1.8f);
        } else {
            int n = 0;
            for (Bug& o : bugs) if (n < 3 && o.hp > 0 && xzDist(along(o.d), done.at) < 1.1f) { hurt(c, o, done.damage); ++n; }
        }
    }
    bugs.erase(std::remove_if(bugs.begin(), bugs.end(), [](const Bug& q) { return q.hp <= 0; }), bugs.end());
    if (lives <= 0) {
        lives = 0;
        state = LOST;
        overT = 0;
        c.save->canopyBest = std::max(c.save->canopyBest, wave - 1);
        c.saveWanted = true;
        c.banner("THE BANANAS ARE GONE", "you held " + std::to_string(wave - 1) + " waves", 8, {1.0f, 0.35f, 0.3f});
        c.sound(SND_BUZZ, 1, 0.6f);
    } else if (state == WAVE && queue.empty() && bugs.empty()) {
        c.save->canopyBest = std::max(c.save->canopyBest, wave);
        const int pay = 10 + 4 * wave;
        c.coins(pay);
        money += 50 + 12 * wave;
        if (wave >= kWaves) {
            state = WON;
            overT = 0;
            ++c.save->canopyWins;
            c.coins(300);
            c.banner("THE CANOPY IS SAFE!", "+" + std::to_string(300 + pay) + " COINS", 9, {1.0f, 0.85f, 0.25f});
            c.sound(SND_LEVELUP);
            c.sound(SND_QUEST);
        } else {
            state = BUILD;
            wait = 25;
            c.banner("WAVE " + std::to_string(wave) + " CLEARED", "+" + std::to_string(pay) + " COINS", 2.5f, {0.5f, 1.0f, 0.55f});
            c.sound(SND_LEVELUP, 0.5f, 1.3f);
        }
    }
}

// ---------------------------------------------------------------------------------------------- the picture
static void beetle(Builder& b, const vec3& p, const vec3& dir, int kind, float t, bool hit, bool slow) {
    const Canopy::BugKind& k = Canopy::bugKind[kind];
    const float r = k.size, step = t * k.speed * (slow ? 9.0f : 18.0f);
    const bool flying = kind == 2;
    auto f = b.at(p + Y * (flying ? 0.28f + 0.04f * std::sin(t * 7) : 0.0f), yawOf(dir));
    const vec3 col = hit ? vec3(1) : slow ? glm::mix(k.col, vec3(0.45f, 0.8f, 1.0f), 0.28f) : k.col, dark(0.08f, 0.06f, 0.10f);
    const float glow = hit ? 4.0f : 2.4f;
    const int la = kind == 4 ? 9 : 5, lo = kind == 4 ? 16 : 9;
    b.sphere({0, r * 0.80f, -r * 0.15f}, {r * 0.92f, r * 0.72f, r * 1.12f}, paint(col, glow), la, lo);
    b.sphere({0, r * 0.62f, r * 0.95f}, vec3(r * 0.50f), paint(dark), 5, 8);
    std::vector<vec3> seam;   // down the middle of its back
    for (int i = 0; i < 6; ++i) { const float z = -0.98f + 0.36f * i; seam.push_back({0, r * (0.80f + 0.72f * std::sqrt(std::max(0.0f, 1 - z * z))), r * (1.12f * z - 0.15f)}); }
    b.tube(seam, r * 0.045f, 4, paint(dark), false);
    for (int e = -1; e <= 1; e += 2) {
        b.sphere({e * r * 0.25f, r * 0.82f, r * 1.28f}, vec3(r * 0.19f), paint({1, 1, 1}), 4, 7);
        b.sphere({e * r * 0.25f, r * 0.82f, r * 1.42f}, vec3(r * 0.09f), paint({0.02f, 0.02f, 0.02f}), 3, 5);
        b.sphere({e * r * 0.52f, r * 1.12f, -r * 0.05f}, vec3(r * 0.20f), paint(kind == 1 || kind == 3 ? vec3(1.0f, 0.9f, 0.5f) : dark), 3, 6);
        b.sphere({e * r * 0.50f, r * 1.02f, -r * 0.70f}, vec3(r * 0.17f), paint(kind == 1 || kind == 3 ? vec3(1.0f, 0.9f, 0.5f) : dark), 3, 6);
        if (flying) b.quad({e * r * 0.2f, r * 1.4f, r * 0.2f}, {e * r * 0.2f, r * 1.4f, -r * 0.6f}, {e * r * 1.9f, r * (1.5f + 0.8f * std::sin(t * 60)), -r * 0.8f}, {e * r * 1.9f, r * (1.5f + 0.8f * std::sin(t * 60)), r * 0.1f}, paint({0.9f, 0.97f, 1.0f}));
        if (flying) b.quad({e * r * 1.9f, r * (1.5f + 0.8f * std::sin(t * 60)), r * 0.1f}, {e * r * 1.9f, r * (1.5f + 0.8f * std::sin(t * 60)), -r * 0.8f}, {e * r * 0.2f, r * 1.4f, -r * 0.6f}, {e * r * 0.2f, r * 1.4f, r * 0.2f}, paint({0.9f, 0.97f, 1.0f}));
        if (kind == 3 || kind == 4) b.tube({{e * r * 0.2f, r * 0.75f, r * 1.35f}, {e * r * 0.62f, r * 1.0f, r * 1.85f}, {e * r * 0.25f, r * 1.25f, r * 2.2f}}, r * 0.09f, 5, paint({0.95f, 0.85f, 0.6f}));
        for (int i = -1; i <= 1; ++i) {
            const float s = std::sin(step + i * 2.1f + (e > 0 ? 3.14f : 0));
            b.tube({{e * r * 0.7f, r * 0.55f, i * r * 0.55f}, {e * r * 1.25f, r * 0.72f, i * r * 0.65f + s * r * 0.12f}, {e * r * 1.45f, flying ? r * 0.1f : std::max(0.0f, s) * r * 0.22f, i * r * 0.75f + s * r * 0.30f}}, r * 0.075f, 4, paint(dark), false);
        }
    }
    if (kind == 4) {   // a king needs a crown
        b.cyl({0, r * 1.05f, r * 0.95f}, {0, r * 1.28f, r * 0.95f}, r * 0.34f, r * 0.40f, 12, paint({1.0f, 0.80f, 0.15f}, 3), false);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; const vec3 q(std::cos(a) * r * 0.38f, r * 1.26f, r * 0.95f + std::sin(a) * r * 0.38f); b.cyl(q, q + Y * (r * 0.24f), r * 0.08f, 0, 4, paint({1.0f, 0.80f, 0.15f}, 3), false); b.sphere(q + Y * (r * 0.26f), vec3(r * 0.06f), paint({1.0f, 0.2f, 0.3f}, 3.5f), 3, 5); }
    }
}
static void defender(SceneFrame& s, Builder& b, const Map& m, float t, const Canopy::Tower& q, const vec3& at, const vec3& viewer, bool stump) {
    static const vec3 fur[4] = {{3.4f, 2.4f, 1.1f}, {3.3f, 1.6f, 1.2f}, {1.4f, 2.4f, 3.6f}, {1.7f, 3.0f, 1.5f}};
    static const int hat[4] = {1, 2, 4, 7};
    const float k = kSmall * (1 + 0.09f * (q.level - 1));
    const vec3 fw = dirOf(q.yaw), lf = glm::cross(Y, fw), col = Canopy::kind[q.kind].col;
    vec3 p = at;
    if (stump) {
        b.cyl(p, p + Y * kStump, 0.20f, 0.17f, 12, Mat(M_WOOD, {0.68f, 0.45f, 0.26f}, 0, 0.5f, 1.9f), false);
        b.cyl(p + Y * (kStump - 0.002f), p + Y * kStump, 0.172f, 0.17f, 12, paint({0.95f, 0.78f, 0.52f}, 2), true);
        b.torus(p + Y * (kStump * 0.55f), Y, 0.188f, 0.012f, 18, 4, paint(col, 2.6f));
        p.y += kStump;
    }
    ApeLook a;
    a.pos = p;
    a.yaw = q.yaw;
    a.scale = k;
    a.tint = fur[q.kind];
    a.fur = q.kind % kFurs;
    a.hat = hat[q.kind];
    a.bob = 0.008f * std::sin(t * 4 + at.x * 5);
    const float up = q.throwT;
    if (q.kind == Canopy::THROWER) {
        a.arm[1] = true;
        a.hand[1] = p - lf * (0.34f * k) + Y * (k * (1.12f - 0.45f * up)) + fw * (k * (-0.10f + 0.75f * up));
        if (up < 0.4f) banana(b, a.hand[1] + Y * 0.03f, 0.13f, {1.0f, 0.85f, 0.1f}, 2.8f, q.yaw);
    } else if (q.kind == Canopy::CANNON) {
        const vec3 o = p + fw * (0.42f * k) + Y * (0.30f * k), d = glm::normalize(fw + Y * 0.45f);
        b.cyl(o - d * (0.30f * k) - d * (0.12f * up * k), o + d * (0.62f * k) - d * (0.12f * up * k), 0.17f * k, 0.20f * k, 12, Mat(M_WOOD, {0.60f, 0.36f, 0.20f}, 0, 0.4f, 1.9f), true);
        b.torus(o + d * (0.60f * k) - d * (0.12f * up * k), d, 0.19f * k, 0.035f * k, 16, 5, paint(col, 2.6f));
        b.cyl(o + d * (0.615f * k) - d * (0.12f * up * k), o + d * (0.625f * k) - d * (0.12f * up * k), 0.15f * k, 0.15f * k, 12, paint({0.05f, 0.04f, 0.04f}), true);
        if (up > 0.6f) b.billboard(o + d * (0.85f * k), viewer, 0.35f, D_SOFT, {1.0f, 0.7f, 0.3f}, 0.8f, 3);
        for (int h = 0; h < 2; ++h) { a.arm[h] = true; a.hand[h] = o + lf * ((h ? -0.22f : 0.22f) * k) + Y * (0.06f * k); }
    } else if (q.kind == Canopy::DRUMMER) {
        const vec3 o = p + fw * (0.42f * k);
        b.cyl(o, o + Y * (0.40f * k), 0.22f * k, 0.27f * k, 14, Mat(M_WOOD, {0.66f, 0.34f, 0.24f}, 0, 0.4f, 1.9f), false);
        b.cyl(o + Y * (0.40f * k), o + Y * (0.42f * k), 0.27f * k, 0.25f * k, 14, paint({0.98f, 0.94f, 0.82f}), true);
        b.torus(o + Y * (0.40f * k), Y, 0.27f * k, 0.03f * k, 18, 5, paint(col, 2.6f));
        for (int h = 0; h < 2; ++h) { a.arm[h] = true; a.hand[h] = o + lf * ((h ? -0.15f : 0.15f) * k) + Y * (k * (0.47f + 0.36f * std::fabs(std::sin(t * 7 + h * 1.57f)))); }
        if (up > 0) b.torus(at + Y * 0.05f, Y, (1 - up) * (Canopy::kind[q.kind].range + 0.35f * (q.level - 1)), 0.018f * up + 0.002f, 36, 4, Glow(col, 3));
    } else {
        const vec3 o = p - lf * (0.42f * k) + fw * (0.12f * k);
        b.cyl(o, o + Y * (0.75f * k), 0.03f * k, 0.03f * k, 6, paint({0.5f, 0.35f, 0.2f}, 2), false);
        for (int i = 0; i < 4; ++i) b.sphere(o + Y * (k * (0.72f + 0.13f * i)), {k * (i == 1 || i == 2 ? 0.20f : 0.14f), k * 0.09f, k * (i == 1 || i == 2 ? 0.20f : 0.14f)}, paint({1.0f, 0.72f, 0.18f}, 2.2f), 5, 9);
        for (int i = 0; i < 4; ++i) { const float w = t * (3 + 0.4f * i) + i * 1.6f; b.sphere(o + vec3(std::cos(w) * 0.30f, 0.9f + 0.2f * std::sin(w * 1.7f), std::sin(w) * 0.30f) * k, vec3(0.012f), paint({1.0f, 0.85f, 0.1f}, 3), 3, 5); }
        a.arm[0] = true;
        a.hand[0] = p + lf * (0.30f * k) + fw * (k * (0.25f + 0.4f * up)) + Y * (k * (0.7f + 0.3f * up));
    }
    ape(s, b, m, t, a);
    for (int i = 0; i < q.level && q.level > 1; ++i) banana(b, p + lf * ((i - (q.level - 1) / 2.0f) * 0.09f) + Y * (k * 1.45f + 0.08f), 0.10f, {1.0f, 0.85f, 0.15f}, 3.2f, t * 2);
}
void Canopy::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) {
    s.fog = glm::vec4(0);
    const float t = c.time;
    daylight(s, {kC, 0, kC}, {1.0f, 0.95f, 0.80f}, 5.5f);
    sky(b, c.head, {0.20f, 0.52f, 0.95f}, {1.35f, 1.5f, 1.5f}, {0.35f, 0.55f, 0.25f}, 0);
    b.sphere(c.head + glm::normalize(vec3(0.5f, 0.6f, -0.45f)) * 140.0f, vec3(7), Glow({1.0f, 0.95f, 0.7f}, 4), 8, 14);
    for (int i = 0; i < 7; ++i) for (int k = 0; k < 4; ++k) {   // fat clouds
        const float a = i * 0.9f + t * 0.003f;
        b.sphere(c.head + vec3(std::sin(a) * 120 + (k - 1.5f) * 7, 42 + 8 * (i % 3) + 2.5f * (k % 2), std::cos(a) * 120), {8, 5, 7}, paint(vec3(1.0f, 1.0f, 1.0f)), 6, 10);
    }
    // ---- the stash
    const vec3 q = kStash + vec3(bite > 0 ? 0.03f * std::sin(t * 60) : 0, 0, 0);
    block(b, q + Y * 0.16f, {0.40f, 0.16f, 0.32f}, {0.88f, 0.58f, 0.28f}, M_WOOD, 0.8f, false);
    for (int e = -1; e <= 1; e += 2) block(b, q + vec3(e * 0.28f, 0.17f, 0), {0.03f, 0.17f, 0.335f}, {1.0f, 0.80f, 0.20f}, M_PLAIN, 1, false);
    for (int i = 0; i < lives; ++i) { const float a = i * 2.4f, r = 0.26f * std::sqrt((i % 10) / 10.0f); banana(b, q + vec3(std::cos(a) * r, 0.33f + 0.075f * (i / 7), std::sin(a) * r * 0.75f), 0.24f, {1.0f, 0.84f, 0.12f}, 2.6f, a); }
    sign(b, c.head, q + Y * 0.95f, std::to_string(lives), 0.20f, lives < 7 ? vec3(1.0f, 0.35f, 0.3f) : vec3(1.0f, 0.85f, 0.2f), 1.5f);
    // ---- the shelf, the basket and the gong
    for (int k = 0; k < kKinds; ++k) {
        const vec3 p = shelf(k);
        const bool rich = money >= kind[k].cost;
        defender(s, b, m, t, {k, 1, p, 0, 0.0f, 0}, p + Y * 0.30f, c.head, false);
        sign(b, c.head, p + Y * 1.17f, kind[k].name, 0.075f, kind[k].col, 1.4f);
        sign(b, c.head, p + Y * 1.09f, kind[k].what, 0.040f, {0.12f, 0.16f, 0.10f}, 0.2f);
        sign(b, c.head, p + Y * 1.00f, std::to_string(kind[k].cost), 0.085f, rich ? vec3(1.0f, 0.92f, 0.3f) : vec3(0.75f, 0.25f, 0.2f), rich ? 1.6f : 0.6f);
    }
    sign(b, c.head, {7.22f, 1.62f, 6.7f}, std::to_string(money) + " BANANA BUCKS", 0.15f, {1.0f, 0.88f, 0.2f}, 1.6f);
    sign(b, c.head, {7.22f, 1.42f, 6.7f}, state == BUILD ? "wave " + std::to_string(wave + 1) + " in " + std::to_string((int)std::ceil(wait)) + "   slap the gong to start" : "WAVE " + std::to_string(wave) + " OF " + std::to_string(kWaves) + "   " + std::to_string(queue.size() + bugs.size()) + " bugs left", 0.085f, {1, 1, 1}, 1.2f);
    sign(b, c.head, basket() + Y * 0.52f, "SELL", 0.09f, {0.2f, 0.55f, 0.25f}, 0.8f);
    const vec3 g = gong(), sway(0, 0, state == WAVE && spawnT > 0 && bugs.empty() ? 0.06f * std::sin(t * 20) : 0);
    b.cyl(g + sway - Z * 0.02f, g + sway + Z * 0.02f, 0.21f, 0.21f, 26, Mat(M_PLAIN, state == BUILD ? vec3(1.0f, 0.72f, 0.15f) : vec3(0.55f, 0.42f, 0.2f), 0, 1, 2.4f + (state == BUILD ? 0.8f * std::sin(t * 5) : 0)), true);
    b.sphere(g + sway + Z * 0.02f, {0.07f, 0.07f, 0.03f}, paint({1.0f, 0.88f, 0.4f}, 2.8f), 5, 10);
    for (int e = -1; e <= 1; e += 2) b.cyl(g + sway + vec3(e * 0.12f, 0.17f, 0), vec3(g.x + e * 0.12f, 1.0f, g.z), 0.006f, 0.006f, 4, paint({0.4f, 0.28f, 0.16f}, 2), false);
    if (state == BUILD) sign(b, c.head, g + Y * 0.55f, "START", 0.09f, {1.0f, 0.85f, 0.2f}, 1.5f);
    // ---- everybody on the ground
    for (const Tower& w : towers) defender(s, b, m, t, w, w.pos, c.head, true);
    for (int h = 0; h < 2; ++h) if (held[h].on) {
        const Held& o = held[h];
        const vec3 p = spot(c, h);
        const bool twin = same(o.was, p) >= 0, sell = !o.fresh && xzDist(p, basket()) < 0.45f, ok = twin || sell || fits(p);
        const vec3 col = twin ? vec3(1.0f, 0.85f, 0.2f) : ok ? vec3(0.35f, 1.0f, 0.45f) : vec3(1.0f, 0.25f, 0.2f);
        Tower look = o.was;
        look.yaw = yawOf(glm::normalize(flat(c.forward()) + vec3(0, 0, 0.001f)));
        defender(s, b, m, t, look, c.hands[h].pos - Y * (0.42f * kSmall / 0.42f), c.head, false);
        b.torus(p + Y * 0.05f, Y, kind[o.was.kind].range + 0.35f * (o.was.level - 1), 0.016f, 56, 4, Glow(col, 2.6f));
        b.cyl(p + Y * 0.045f, p + Y * 0.05f, 0.22f, 0.22f, 20, Glow(col, 2.2f), true);
        b.cyl(p + Y * 0.05f, c.hands[h].pos - Y * 0.35f, 0.006f, 0.006f, 4, Glow(col, 2.2f), false);
        if (twin) sign(b, c.head, p + Y * 0.9f, "JOIN!", 0.12f, col, 1.6f);
    }
    for (const Bug& w : bugs) {
        vec3 dir;
        const vec3 p = along(w.d, &dir) + Y * 0.04f;
        beetle(b, p, dir, w.kind, t + w.id * 0.37f, w.hitT > 0, w.slow > 0);
        if (w.hp < w.full) {
            const float r = bugKind[w.kind].size, wide = std::max(0.16f, r * 1.3f), k = std::max(0.0f, w.hp / w.full);
            const vec3 to = glm::normalize(flat(c.head - p) + vec3(0, 0, 0.001f)), side = glm::cross(Y, to), o = p + Y * (r * 2.1f + (w.kind == 2 ? 0.28f : 0.06f));
            const vec3 v = Y * 0.016f;
            b.quad(o - side * wide * 0.5f - v, o + side * wide * 0.5f - v, o + side * wide * 0.5f + v, o - side * wide * 0.5f + v, paint({0.10f, 0.05f, 0.05f}));
            const vec3 l = o - side * wide * 0.5f + to * 0.004f;
            b.quad(l - v * 0.7f, l + side * wide * k - v * 0.7f, l + side * wide * k + v * 0.7f, l + v * 0.7f, paint(k > 0.5f ? vec3(0.3f, 0.95f, 0.35f) : vec3(1.0f, 0.4f, 0.2f), 2.8f));
        }
    }
    for (const Shot& w : shots) {
        const float k = std::min(1.0f, w.t / w.dur);
        const vec3 p = glm::mix(w.from, w.at + Y * 0.12f, k) + Y * ((w.kind == CANNON ? 1.1f : 0.3f) * k * (1 - k) * 2);
        if (w.kind == THROWER) banana(b, p, 0.13f, {1.0f, 0.85f, 0.1f}, 3, t * 25);
        else if (w.kind == CANNON) b.sphere(p, vec3(0.065f), paint({0.50f, 0.30f, 0.14f}, 2.4f), 6, 9);
        else for (int i = 0; i < 6; ++i) b.sphere(p + vec3(std::sin(t * 31 + i * 2), std::sin(t * 37 + i), std::cos(t * 29 + i * 3)) * 0.07f, vec3(0.013f), paint({1.0f, 0.82f, 0.1f}, 3), 3, 5);
    }
    for (const Puff& w : puffs) {
        const float k = 1 - w.life / 0.6f;
        b.billboard(w.pos + Y * (0.2f * k), c.head, w.size * (0.4f + 0.8f * k), D_SOFT, w.col, std::max(0.0f, 1 - k), 2);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; b.sphere(w.pos + vec3(std::cos(a), 0.4f, std::sin(a)) * (w.size * 0.35f * k), vec3(0.025f * (1 - k) + 0.003f), paint(w.col, 3), 3, 5); }
    }
}
void Canopy::wrist(std::string& big, std::string& small) const {
    big = std::to_string(money);
    small = "WAVE " + std::to_string(wave) + "/" + std::to_string(kWaves) + "   BANANAS " + std::to_string(lives);
}
std::string Canopy::objective() const { return "Save the bananas"; }
}  // namespace arcade
