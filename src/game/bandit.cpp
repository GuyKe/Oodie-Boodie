// BANANA BANDIT: one of the eight monkeys is splatting the others with a sticky banana. The ranger has a coconut sling. Who is it?
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Bandit::kSize / 2;
static const char* const kNames[Bandit::kMonkeys] = {"YOU", "COCO", "MANGO", "BONGO", "KIKI", "PEANUT", "ZUZU", "DEXTER"};
static vec3 homeSpot(int i) { const float a = i * 0.785398f; return {kC + std::cos(a) * 3.2f, 0, kC + std::sin(a) * 3.2f}; }

void Bandit::build(Map& m) {
    m.name = "Banana Bandit";
    m.lightFile = "bandit.olv";
    m.rng = Rng(4321);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.floor = Mat(M_SOIL, vec3(0.55f, 0.45f, 0.30f), 0, 3);
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("MONKEY VILLAGE", 0, 0, kSize, kSize, 6, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 7);
    ground(b, 0, 0, kSize, kSize, {0.74f, 0.60f, 0.42f}, M_SOIL, 4);
    for (int e = 0; e < 4; ++e)   // a fence of poles
        for (float k = 0.4f; k < kSize; k += 0.55f) {
            const vec3 p = e == 0 ? vec3(k, 0, 0.15f) : e == 1 ? vec3(k, 0, kSize - 0.15f) : e == 2 ? vec3(0.15f, 0, k) : vec3(kSize - 0.15f, 0, k);
            b.cyl(p, p + Y * g.range(1.8f, 2.3f), 0.2f, 0.16f, 6, Mat(M_WOOD, vec3(0.6f, 0.45f, 0.25f) * g.range(0.8f, 1.15f), 0, 1, 1.2f));
        }
    // six huts, each with a door gap, to hide in and behind
    static const vec3 hut[6] = {{6.5f, 0, 6.5f}, {kC, 0, 5.0f}, {kSize - 6.5f, 0, 6.5f}, {6.5f, 0, kSize - 6.5f}, {kC, 0, kSize - 5.0f}, {kSize - 6.5f, 0, kSize - 6.5f}};
    static const vec3 paint[6] = {{0.95f, 0.50f, 0.30f}, {0.40f, 0.75f, 0.90f}, {0.95f, 0.80f, 0.30f}, {0.60f, 0.85f, 0.40f}, {0.90f, 0.50f, 0.75f}, {0.70f, 0.60f, 0.95f}};
    for (int i = 0; i < 6; ++i) {
        const vec3 p = hut[i];
        const bool north = p.z > kC;   // the door looks into the village
        const float fz = north ? -1.6f : 1.6f;
        block(b, p + vec3(0, 1.0f, -fz), {1.8f, 1.0f, 0.12f}, paint[i], M_WOOD, 1.2f, true);
        for (int e = -1; e <= 1; e += 2) {
            block(b, p + vec3(e * 1.8f, 1.0f, 0), {0.12f, 1.0f, 1.6f}, paint[i], M_WOOD, 1.2f, true);
            block(b, p + vec3(e * 1.3f, 1.0f, fz), {0.5f, 1.0f, 0.12f}, paint[i], M_WOOD, 1.2f, true);
        }
        b.cyl(p + Y * 2.0f, p + Y * 3.5f, 2.75f, 0.05f, 12, Mat(M_FABRIC, vec3(0.80f, 0.62f, 0.25f), 0, 1, 1.25f));
    }
    static const vec3 crates[7] = {{kC - 5, 0, kC}, {kC + 5, 0, kC}, {kC, 0, kC}, {kC - 3, 0, kC + 5}, {kC + 3, 0, kC - 5}, {4, 0, kC}, {kSize - 4, 0, kC}};
    for (const vec3& p : crates) {
        block(b, p + vec3(0, 0.55f, 0), {0.6f, 0.55f, 0.6f}, {0.82f, 0.62f, 0.34f}, M_WOOD, 1, true);
        block(b, p + vec3(0.9f, 0.3f, 0.2f), {0.3f, 0.3f, 0.3f}, {0.72f, 0.52f, 0.28f}, M_WOOD, 1, true);
    }
    for (int i = 0; i < 22; ++i) {
        const float a = i * 0.2856f, r = g.range(17, 23);
        palm(b, {kC + std::cos(a) * r, 0, kC + std::sin(a) * r}, g.range(5, 10), g.range(0.3f, 1.5f), 500 + i);
    }
    m.mark("spawn", homeSpot(0), 3.14159f);
    for (const float x : {7.0f, kSize - 7}) for (const float z : {7.0f, kSize - 7}) m.lampAt({x, 4.6f, z}, {1.0f, 0.9f, 0.7f}, 3.0f, 16);
    m.finish();
}

void Bandit::deal(Ctx& c, const Map& m, int you) {
    state = READY;
    left = 6;
    coins = 0;
    cool = 0;
    slingDown = false;
    fumbled = -1;
    fumbleT = 0;
    shots.clear();
    for (int i = 0; i < kMonkeys; ++i) {
        One& o = who[i];
        o = One();
        o.body.place(homeSpot(i), yawOf(glm::normalize(vec3(kC, 0, kC) - homeSpot(i))), i % kFurs, i ? 1 + (i % 8) : 0);
        o.think = c.rng->range(0, 1);
    }
    // your chance of each: one in four
    const float roll = c.rng->f();
    const int mine = you >= 0 ? you : roll < 0.25f ? BANDIT : roll < 0.5f ? RANGER : VILLAGER;
    who[0].role = mine;
    int a = mine == BANDIT ? 0 : 1 + c.rng->i(kMonkeys - 1);
    who[a].role = BANDIT;
    int r = mine == RANGER ? 0 : a;
    while (r == a) r = 1 + c.rng->i(kMonkeys - 1);
    who[r].role = RANGER;
    who[r].sling = true;
    bandit = a;
    who[a].cool = 14;
    for (int i = 0; i < kCoins; ++i) { coin[i] = m.nav.random(*c.rng) + vec3(0, 0.45f, 0); coinBack[i] = 0; }
    static const char* const role[3] = {"YOU ARE A VILLAGER", "YOU ARE THE BANDIT", "YOU ARE THE RANGER"};
    static const char* const what[3] = {"stay un-splatted. 8 bananas earns you a sling", "splat everyone with the banana in your hand", "find the bandit. pull the trigger to sling"};
    c.banner(role[mine], what[mine], 5.5f, mine == BANDIT ? vec3(1.0f, 0.3f, 0.25f) : mine == RANGER ? vec3(0.35f, 0.75f, 1.0f) : vec3(0.5f, 1.0f, 0.55f));
    c.sound(SND_STINGER, 0.6f, 1.3f);
    c.teleport(homeSpot(0));
}
void Bandit::enter(Ctx& c, const Map& m) { deal(c, m); }
void Bandit::finish(Ctx& c, int w, const char* how) {
    state = OVER;
    winner = w;
    left = 8;
    const bool youBad = who[0].role == BANDIT, youWon = (w == BANDIT) == youBad;
    const int pay = youWon ? (youBad ? 150 : who[0].role == RANGER ? 120 : who[0].out ? 40 : 80) : 10;
    c.coins(pay);
    if (youWon) ++c.save->banditWins;
    c.banner(how, std::string("the bandit was ") + (bandit == 0 ? "YOU" : kNames[bandit]) + "   +" + std::to_string(pay) + " COINS", 7, youWon ? vec3(1.0f, 0.85f, 0.3f) : vec3(1.0f, 0.4f, 0.3f));
    c.sound(youWon ? SND_LEVELUP : SND_BUZZ, 1.0f, youWon ? 1.0f : 0.6f);
}
void Bandit::outOf(Ctx& c, int i, const char* how) {
    One& o = who[i];
    if (o.out) return;
    o.out = true;
    o.fell = i ? o.body.walk.pos : flat(c.head);
    c.soundAt(SND_SPLAT, o.fell + Y * 0.5f, 1.0f, 1.2f);
    if (o.sling && o.role != BANDIT) {
        o.sling = false;
        slingDown = true;
        slingAt = o.fell + Y * 0.3f;
        c.tell("The sling has been dropped!", 3);
    }
    if (i == 0) { c.tell(how, 4); c.sound(SND_HIT); c.buzz(-1, 1.0f); }
}
int Bandit::shoot(Ctx& c, const Map& m, int from, const vec3& origin, const vec3& dir) {
    int best = -1;
    float bestT = 25;
    CastHit h;
    if (m.bakeWorld.raycast(origin, dir, 25, h)) bestT = h.distance;
    for (int i = 0; i < kMonkeys; ++i) {
        if (i == from || who[i].out) continue;
        const vec3 p = i ? who[i].body.walk.pos + Y * 0.6f : c.head - Y * 0.2f;
        const float t = glm::dot(p - origin, dir);
        if (t > 0.2f && t < bestT && glm::length(p - origin - dir * t) < 0.45f) { bestT = t; best = i; }
    }
    shots.push_back({origin, origin + dir * bestT, 0.25f});
    c.soundAt(SND_SHOT, origin, 0.9f, 0.7f);
    if (best < 0) return -1;
    if (who[best].role == BANDIT) {
        outOf(c, best, "Knocked out by a coconut!");
        finish(c, VILLAGER, from == 0 ? "YOU CAUGHT THE BANDIT!" : "THE BANDIT IS CAUGHT");
    } else {   // the wrong monkey: both are out of it
        outOf(c, best, "A coconut got you by mistake!");
        c.tell(from == 0 ? "That was not the bandit! You drop the sling." : "The wrong monkey was hit!", 4);
        if (who[from].sling) { who[from].sling = false; fumbled = from; fumbleT = 12; slingDown = true; slingAt = (from ? who[from].body.walk.pos : flat(c.head)) + Y * 0.3f; }
        who[from].cool = 6;
        if (from == 0) cool = 6;
    }
    return best;
}
void Bandit::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    for (size_t i = 0; i < shots.size();) if ((shots[i].life -= dt) <= 0) shots.erase(shots.begin() + i); else ++i;
    cool = std::max(0.0f, cool - dt);
    if ((fumbleT -= dt) <= 0) fumbled = -1;
    if (state == OVER) {
        if ((left -= dt) <= 0) deal(c, m);
        return;
    }
    const HandIn& r = c.hands[1];
    const vec3 aim = glm::normalize(r.rot * vec3(0, -0.35f, -1));
    if (state == READY) {
        if ((left -= dt) <= 0) { state = PLAY; left = kRound; c.sound(SND_GO, 0.8f); }
    } else {
        if ((left -= dt) <= 0) return finish(c, VILLAGER, "TIME! THE VILLAGE SURVIVED");
    }
    const bool play = state == PLAY;
    One& you = who[0];
    // ---- you
    if (!you.out) {
        for (int i = 0; i < kCoins; ++i) {
            if (coinBack[i] > 0) continue;
            bool got = xzDist(c.head, coin[i]) < 0.4f;
            for (int h = 0; h < 2; ++h) got |= c.hands[h].active && glm::length(c.hands[h].pos - coin[i]) < 0.35f;
            if (!got) continue;
            coinBack[i] = 25;
            ++coins;
            c.coins(1);
            c.sound(SND_COIN, 0.6f, 1.2f);
            if (you.role == VILLAGER && !you.sling && coins >= kSlingCoins) { you.sling = true; coins = 0; c.tell("You made a sling! Trigger to fire. Be sure.", 4); c.sound(SND_LEVELUP, 0.8f); }
        }
        if (slingDown && you.role != BANDIT && fumbled != 0 && (glm::length(c.head - slingAt) < 0.7f || (r.active && glm::length(r.pos - slingAt) < 0.45f))) { slingDown = false; you.sling = true; c.tell("You picked up the sling", 3); c.sound(SND_PICKUP); }
        if (play && you.role == BANDIT && r.active && cool <= 0) for (int i = 1; i < kMonkeys; ++i) {
            if (who[i].out || glm::length(r.pos - (who[i].body.walk.pos + Y * 0.6f)) > 0.6f) continue;
            outOf(c, i, "");
            c.tell(std::string("SPLAT! ") + kNames[i] + " is out", 2);
            c.buzz(1, 0.9f);
            cool = 1.5f;
            for (int j = 1; j < kMonkeys; ++j) if (!who[j].out && who[j].role == RANGER && glm::length(who[j].body.eye - who[i].body.eye) < 8 && !m.bakeWorld.blocked(who[j].body.eye, who[i].body.eye)) { who[j].knows = true; who[j].cool = std::max(who[j].cool, 1.8f); }
            break;
        }
        if (play && you.sling && c.fire && cool <= 0) { cool = 2.5f; c.buzz(1, 0.7f); shoot(c, m, 0, r.pos + aim * 0.15f, aim); }
    }
    if (state == OVER) return;
    // ---- the others
    One& bad = who[bandit];
    for (int i = 1; i < kMonkeys; ++i) {
        One& o = who[i];
        if (o.out) continue;
        if (play) o.cool = std::max(0.0f, o.cool - dt);   // nobody does anything until the round is on
        o.think -= dt;
        float speed = 1.7f;
        const vec3 at = o.body.walk.pos;
        o.body.reach = false;
        if (o.role == BANDIT && play) {
            // the nearest one it can get to
            int prey = -1;
            float best = 1e9f;
            for (int j = 0; j < kMonkeys; ++j) {
                if (j == i || who[j].out || (j == 0 && c.head.y > 2.2f)) continue;   // up on a roof you are out of reach: go for someone else
                const float d = xzDist(at, j ? who[j].body.walk.pos : c.head);
                if (d < best) { best = d; prey = j; }
            }
            if (o.cool <= 0 && prey >= 0) {
                const vec3 p = prey ? who[prey].body.walk.pos : flat(c.head);
                if (o.think < 0 || o.body.walk.done()) { o.think = 0.5f; o.body.walk.route(m, p); }
                speed = 2.5f;
                if (best < 2.5f) { o.body.reach = true; o.body.reachAt = at + Y * 0.8f + dirOf(o.body.walk.yaw) * 0.6f; }
                // not with somebody looking, unless it has waited too long
                bool watched = false;
                for (int j = 1; j < kMonkeys && !watched && best < 0.95f; ++j)
                    watched = j != i && j != prey && !who[j].out && glm::length(who[j].body.walk.pos - at) < 5.0f && !m.bakeWorld.blocked(who[j].body.eye, o.body.eye);
                o.waited += dt;
                if (best < 0.95f && (!watched || o.waited > 12)) {
                    o.waited = 0;
                    outOf(c, prey, "SPLAT! The bandit got you.");
                    o.cool = 5 + c.rng->range(0, 4);
                    // whoever saw it knows
                    for (int j = 1; j < kMonkeys; ++j) if (j != i && !who[j].out && glm::length(who[j].body.eye - o.body.eye) < 8 && !m.bakeWorld.blocked(who[j].body.eye, o.body.eye)) { who[j].knows = true; who[j].cool = std::max(who[j].cool, 1.8f); }   // a moment to take it in
                    o.body.walk.path.clear();
                }
            } else if (o.body.walk.done() || o.think < 0) { o.think = 6; o.body.walk.route(m, m.nav.random(*c.rng)); }
        } else if (play && o.knows && !bad.out) {
            const float d = xzDist(at, bandit ? bad.body.walk.pos : c.head);
            const vec3 them = bandit ? bad.body.walk.pos + Y * 0.6f : c.head - Y * 0.2f;
            if (o.sling) {
                if (o.think < 0) { o.think = 0.6f; o.body.walk.route(m, flat(them)); }
                if (d < 4.5f) speed = 0.3f;
                o.body.reach = true;
                o.body.reachAt = at + Y * 0.8f + glm::normalize(flat(them - at)) * 0.55f;
                if (o.cool <= 0 && d < 9 && !m.bakeWorld.blocked(o.body.eye, them)) {
                    o.cool = 3.5f;
                    vec3 dir = glm::normalize(them - o.body.eye);
                    if (c.rng->chance(0.65f)) dir = glm::normalize(dir + c.rng->unit() * 0.12f);   // a poor shot, often
                    shoot(c, m, i, o.body.eye + dir * 0.3f, dir);
                    if (state == OVER) return;
                }
            } else if (d < 6) {   // run away from them
                speed = 2.4f;
                if (o.think < 0) { o.think = 1.2f; o.body.walk.route(m, m.nav.nearest(at + glm::normalize(flat(at - them) + vec3(0.01f, 0, 0)) * 6.0f)); }
            } else if (o.body.walk.done()) o.body.walk.route(m, m.nav.random(*c.rng));
        } else if (slingDown && o.role == VILLAGER && i % 3 == 1 && fumbled != i && play) {
            if (o.think < 0) { o.think = 1; o.body.walk.route(m, flat(slingAt)); }
        } else if (o.body.walk.done() && o.think < 0) {
            o.think = c.rng->range(0.5f, 3);
            o.body.walk.route(m, m.nav.random(*c.rng));
        }
        if (slingDown && o.role != BANDIT && fumbled != i && xzDist(at, slingAt) < 0.6f) { slingDown = false; o.sling = true; }
        o.body.update(dt, state == READY ? 0.0f : speed, c.ev);
    }
    for (int i = 0; i < kCoins; ++i) if (coinBack[i] > 0) coinBack[i] -= dt;
    if (state != PLAY) return;
    int standing = 0;
    for (int i = 0; i < kMonkeys; ++i) standing += !who[i].out && who[i].role != BANDIT;
    if (standing == 0) finish(c, BANDIT, who[0].role == BANDIT ? "NOBODY IS LEFT. YOU WIN!" : "THE BANDIT WINS");
}
void Bandit::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) {
    const float t = c.time;
    s.fog = glm::vec4(0);
    daylight(s, {kC, 0, kC}, {1.0f, 0.80f, 0.72f}, 5.0f);
    sky(b, c.head, {0.14f, 0.18f, 0.48f}, {0.95f, 0.55f, 0.50f}, {0.25f, 0.18f, 0.16f}, 0.25f);
    b.sphere(c.head + glm::normalize(vec3(0.6f, 0.3f, -0.5f)) * 140.0f, vec3(6), Glow({1.0f, 0.7f, 0.5f}, 3.5f), 8, 14);
    for (int i = 1; i < kMonkeys; ++i) {
        const One& o = who[i];
        if (!o.out) {
            o.body.draw(s, b, m, t, c.head);
            sign(b, c.head, o.body.walk.pos + Y * 1.55f, kNames[i], 0.07f, o.sling ? vec3(0.45f, 0.8f, 1.0f) : vec3(0.95f, 0.95f, 0.9f));
            const vec3 hand = o.body.walk.pos + Y * 0.8f + dirOf(o.body.walk.yaw) * 0.6f;
            if (o.body.reach && o.role == BANDIT) banana(b, hand, 0.28f, {0.75f, 1.0f, 0.15f}, 2.0f, o.body.walk.yaw);
            if (o.body.reach && o.sling) b.sphere(hand, vec3(0.09f), Mat(M_PLAIN, {0.45f, 0.28f, 0.1f}, 0, 1, 1.6f), 6, 8);
        }
    }
    for (int i = 0; i < kMonkeys; ++i) if (who[i].out) {   // a splat, and a peel
        const vec3 p = who[i].fell + Y * 0.02f;
        b.decal(p, Y, Z, 1.3f, 1.3f, D_SPRAY, {1.0f, 0.82f, 0.1f}, 0.9f, 2, 1);
        for (int k = 0; k < 3; ++k) banana(b, p + vec3(std::cos(k * 2.1f) * 0.22f, 0.03f, std::sin(k * 2.1f) * 0.22f), 0.26f, {0.95f, 0.78f, 0.1f}, 1.4f, k * 2.1f);
    }
    for (int i = 0; i < kCoins; ++i) if (coinBack[i] <= 0) banana(b, coin[i] + Y * (0.05f * std::sin(t * 3 + i)), 0.17f, {1.0f, 0.85f, 0.1f}, 2.0f, t * 2 + i);
    if (slingDown) {
        b.torus(slingAt, Y, 0.16f, 0.025f, 18, 6, Glow({0.35f, 0.75f, 1.0f}, 3));
        b.sphere(slingAt + Y * (0.15f + 0.05f * std::sin(t * 4)), vec3(0.09f), Mat(M_PLAIN, {0.5f, 0.32f, 0.12f}, 0, 1, 1.8f), 6, 8);
        sign(b, c.head, slingAt + Y * 0.6f, "THE SLING", 0.09f, {0.45f, 0.8f, 1.0f}, 2);
    }
    const HandIn& r = c.hands[1];
    if (r.active && !who[0].out) {
        const vec3 aim = glm::normalize(r.rot * vec3(0, -0.35f, -1));
        if (who[0].role == BANDIT) banana(b, r.pos + aim * 0.14f, 0.26f, cool > 0 ? vec3(0.4f, 0.45f, 0.3f) : vec3(0.75f, 1.0f, 0.15f), 1.8f, yawOf(aim));
        if (who[0].sling) {
            const vec3 p = r.pos + aim * 0.12f;
            b.cyl(p - Y * 0.08f, p + Y * 0.02f, 0.015f, 0.015f, 6, Mat(M_WOOD, {0.6f, 0.4f, 0.2f}, 0, 1, 1.4f));
            for (int e = -1; e <= 1; e += 2) b.cyl(p + Y * 0.02f, p + Y * 0.10f + glm::normalize(glm::cross(aim, Y)) * (0.05f * e), 0.012f, 0.012f, 6, Mat(M_WOOD, {0.6f, 0.4f, 0.2f}, 0, 1, 1.4f));
            if (cool <= 0) b.sphere(p + Y * 0.08f, vec3(0.035f), Mat(M_PLAIN, {0.5f, 0.32f, 0.12f}, 0, 1, 1.8f), 5, 7);
            for (int k = 1; k < 9; ++k) b.box(p + aim * (k * 0.45f), vec3(0.006f), Glow({0.4f, 0.8f, 1.0f}, 2.5f), 0);
        }
    }
    for (const Shot& q : shots) {
        const float k = 1 - q.life / 0.25f;
        b.sphere(glm::mix(q.a, q.b, k), vec3(0.09f), Mat(M_PLAIN, {0.55f, 0.35f, 0.14f}, 0, 1, 2.0f), 6, 8);
        b.cyl(glm::mix(q.a, q.b, std::max(0.0f, k - 0.3f)), glm::mix(q.a, q.b, k), 0.004f, 0.03f, 5, Glow({0.9f, 0.85f, 0.6f}, 2), false);
    }
    sign(b, c.head, {kC, 3.0f, kC}, state == PLAY ? std::to_string((int)std::ceil(left)) : state == READY ? "GET READY" : "NEXT ROUND SOON", 0.3f, {1.0f, 0.92f, 0.6f}, 2);
}
void Bandit::wrist(std::string& big, std::string& small) const {
    int up = 0;
    for (const One& o : who) up += !o.out;
    static const char* const role[3] = {"VILLAGER", "BANDIT", "RANGER"};
    big = role[who[0].role];
    small = who[0].out ? "SPLATTED - watching" : std::to_string(up) + " LEFT" + (who[0].role == VILLAGER && !who[0].sling ? "  " + std::to_string(coins) + "/" + std::to_string(kSlingCoins) : "");
}
std::string Bandit::objective() const { return who[0].role == BANDIT ? "Splat everyone" : "Find the bandit"; }
}  // namespace arcade
