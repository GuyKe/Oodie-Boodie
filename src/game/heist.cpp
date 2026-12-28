// BANANA HEIST: buy banana idols off the belt, stand them in your den to earn bananas, rob the neighbours and guard your own.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

namespace arcade {
static constexpr float kC = Heist::kSize / 2, kBeltY = 0.55f;
const Heist::Kind Heist::kind[Heist::kKinds] = {
    {"GREEN BUNCH", 50, 3, {0.35f, 0.95f, 0.25f}}, {"RIPE BUNCH", 200, 10, {1.0f, 0.85f, 0.1f}}, {"ICE BUNCH", 600, 26, {0.3f, 0.75f, 1.0f}},
    {"ROYAL BUNCH", 1500, 60, {0.75f, 0.35f, 1.0f}}, {"GOLDEN KING", 4000, 150, {1.0f, 0.55f, 0.05f}},
};
static const char* const kNames[3] = {"MOMO", "BIG TONY", "PICKLES"};
static const vec3 kBaseCol[4] = {{0.25f, 0.65f, 1.0f}, {1.0f, 0.3f, 0.25f}, {0.4f, 0.9f, 0.35f}, {0.8f, 0.4f, 1.0f}};

vec3 Heist::base(int b) {
    static const vec3 at[4] = {{kC, 0, kSize - 5}, {5, 0, kC}, {kC, 0, 5}, {kSize - 5, 0, kC}};
    return at[b];
}
vec3 Heist::pedestal(int b, int k) {
    const vec3 c = base(b), out = glm::normalize(c - vec3(kC, 0, kC)), side(-out.z, 0, out.x);
    return c + out * (k < 3 ? 1.9f : 0.5f) + side * ((k % 3 - 1) * 1.7f);
}
static vec3 shieldButton() { return Heist::base(0) + vec3(3.1f, 0.75f, 0); }

void Heist::build(Map& m) {
    m.name = "Banana Heist";
    m.lightFile = "heist.olv";
    m.rng = Rng(777);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.floor = Mat(M_SOIL, vec3(0.62f, 0.52f, 0.32f), 0, 4);
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("BANANA MARKET", 0, 0, kSize, kSize, 8, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 8);
    ground(b, 0, 0, kSize, kSize, {0.82f, 0.68f, 0.44f}, M_SOIL, 4);
    for (int i = 0; i < kBases; ++i) {
        const vec3 c = base(i), out = glm::normalize(c - vec3(kC, 0, kC)), side(-out.z, 0, out.x);
        const bool alongX = std::fabs(side.x) > 0.5f;
        block(b, c + out * 0.6f + vec3(0, 0.02f, 0), alongX ? vec3(3.0f, 0.015f, 2.3f) : vec3(2.3f, 0.015f, 3.0f), kBaseCol[i] * 0.55f, M_TILE, 1.5f, false);
        block(b, c + out * 3.2f + vec3(0, 0.9f, 0), alongX ? vec3(3.2f, 0.9f, 0.15f) : vec3(0.15f, 0.9f, 3.2f), kBaseCol[i], M_WOOD, 1.5f, true);
        for (int e = -1; e <= 1; e += 2) block(b, c + out * 2.2f + side * (e * 3.2f) + vec3(0, 0.55f, 0), alongX ? vec3(0.15f, 0.55f, 1.0f) : vec3(1.0f, 0.55f, 0.15f), kBaseCol[i], M_WOOD, 1.5f, true);
        for (int k = 0; k < kPedestals; ++k) {
            const vec3 p = pedestal(i, k);
            b.cyl(p, p + Y * 0.45f, 0.34f, 0.26f, 12, Mat(M_ROCK, {0.75f, 0.72f, 0.68f}, 0, 1, 1.3f));
            b.torus(p + Y * 0.46f, Y, 0.27f, 0.025f, 20, 5, Mat(M_PLAIN, kBaseCol[i], 0, 1, 1.8f));
            b.cbox(p + Y * 0.22f, {0.24f, 0.22f, 0.24f});
        }
    }
    // the belt across the middle, out of one hut and into another
    block(b, {kC, kBeltY / 2, kC}, {7.0f, kBeltY / 2, 0.45f}, {0.24f, 0.24f, 0.28f}, M_METAL, 1, true);
    for (int e = -1; e <= 1; e += 2) {
        const vec3 h(kC + e * 7.6f, 0, kC);
        block(b, h + vec3(0, 0.9f, 0), {0.7f, 0.9f, 0.9f}, {0.85f, 0.55f, 0.25f}, M_WOOD, 1.2f, true);
        b.cyl(h + vec3(0, 1.8f, 0), h + vec3(0, 2.8f, 0), 1.35f, 0.05f, 10, Mat(M_FABRIC, {0.85f, 0.25f, 0.2f}, 0, 1, 1.35f));
    }
    for (int i = 0; i < 4; ++i) {   // crates to dodge round
        const vec3 p(kC + (i % 2 ? 4.5f : -4.5f), 0, kC + (i / 2 ? 4.2f : -4.2f));
        block(b, p + vec3(0, 0.45f, 0), {0.55f, 0.45f, 0.55f}, {0.80f, 0.60f, 0.32f}, M_WOOD, 1, true);
        block(b, p + vec3(0.15f, 1.15f, -0.1f), {0.35f, 0.25f, 0.35f}, {0.70f, 0.50f, 0.28f}, M_WOOD, 1, true);
    }
    for (int i = 0; i < 24; ++i) {
        const float a = i * 0.2618f + g.range(-0.05f, 0.05f), r = g.range(17.5f, 24);
        palm(b, {kC + std::cos(a) * r, 0, kC + std::sin(a) * r}, g.range(4, 9), g.range(0.3f, 1.6f), 300 + i);
    }
    m.mark("spawn", base(0) + vec3(0, 0, -0.6f), 3.14159f);
    for (const float x : {7.0f, kSize - 7}) for (const float z : {7.0f, kSize - 7}) m.lampAt({x, 5, z}, {1.0f, 0.95f, 0.8f}, 3.5f, 18);
    m.finish();
}

int Heist::income(int b) const {
    int n = 2;   // every den gets a trickle
    for (const Idol& d : idols) if (d.alive && d.base == b && d.carrier < 0) n += kind[d.kind].rate;
    return n;
}
int Heist::freeSlot(int b) const {
    for (int k = 0; k < kPedestals; ++k) {
        bool used = false;
        for (const Idol& d : idols) used |= d.alive && d.base == b && d.slot == k;
        if (!used) return k;
    }
    return -1;
}
void Heist::settle(int i, int b) {
    Idol& d = idols[i];
    const int slot = freeSlot(b);
    d.carrier = -1;
    if (slot < 0) { d.alive = false; return; }
    d.base = b;
    d.slot = slot;
    d.pos = pedestal(b, slot) + Y * 0.72f;
}
void Heist::drop(Ctx&, int i) {
    Idol& d = idols[i];
    d.carrier = -1;
    if (d.base < 0) d.alive = false;   // bought and lost on the way: gone
    else d.pos = pedestal(d.base, d.slot) + Y * 0.72f;
}
void Heist::reset(Ctx& c) {
    idols.clear();
    bananas = 100;
    spawnT = shield = shieldWait = overT = 0;
    hand = held = winner = -1;
    for (int i = 0; i < kBases - 1; ++i) {
        rival[i] = Rival();
        rival[i].body.place(base(i + 1), yawOf(glm::normalize(vec3(kC, 0, kC) - base(i + 1))), i % kFurs, 2 + i);
        rival[i].bananas = 60 + 20.0f * i;
        rival[i].think = 3.0f + i * 2;
    }
    for (int i = 0; i < 5; ++i) idols.push_back({c.rng->i(3) == 0 ? 1 : 0, -1, -1, -1, {kC - 6.0f + i * 2.6f, kBeltY + 0.3f, kC}, true});
}
void Heist::enter(Ctx& c, const Map&) {
    reset(c);
    c.banner("BANANA HEIST", "FIRST TO " + std::to_string((int)kGoal) + " BANANAS", 5, {1.0f, 0.85f, 0.2f});
    c.tell("GRIP an idol on the belt to buy it, then carry it to your BLUE den. You can rob the others too.", 8);
}
bool Heist::tense() const {
    for (const Idol& d : idols) if (d.alive && d.base == 0 && d.carrier > 0) return true;
    return false;
}
void Heist::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    if (winner >= 0) {
        if ((overT += dt) > 10) { reset(c); c.teleport(base(0) + vec3(0, 0, -0.6f)); }
        for (Rival& r : rival) r.body.update(dt, 0);
        return;
    }
    shield = std::max(0.0f, shield - dt);
    shieldWait = std::max(0.0f, shieldWait - dt);
    bananas += income(0) * dt;
    for (int i = 0; i < kBases - 1; ++i) rival[i].bananas += income(i + 1) * dt * 0.8f;

    // the belt
    if ((spawnT -= dt) < 0) {
        spawnT = 2.3f;
        const float roll = c.rng->f();
        const int k = roll < 0.45f ? 0 : roll < 0.73f ? 1 : roll < 0.89f ? 2 : roll < 0.97f ? 3 : 4;
        idols.push_back({k, -1, -1, -1, {kC - 6.9f, kBeltY + 0.3f, kC}, true});
        if (k >= 3) { c.tell(std::string("A ") + kind[k].name + " is on the belt!", 2.5f); c.sound(SND_BELL, 0.8f); }
    }
    for (Idol& d : idols) if (d.alive && d.base < 0 && d.carrier < 0) { d.pos.x += 1.0f * dt; if (d.pos.x > kC + 6.9f) d.alive = false; }

    // your shield
    const vec3 sb = shieldButton();
    for (int h = 0; h < 2; ++h) if (c.hands[h].active && glm::length(c.hands[h].pos - sb) < 0.22f && shieldWait <= 0) {
        shield = 20;
        shieldWait = 45;
        c.sound(SND_BREAKER, 0.8f, 1.5f);
        c.buzz(h, 0.7f);
        c.tell("Your den is locked for 20 seconds", 2.5f);
    }
    // your hands
    if (held >= 0) {
        const HandIn& h = c.hands[hand];
        Idol& d = idols[held];
        d.pos = h.pos + vec3(0, 0.12f, 0);
        if (xzDist(c.head, base(0) + vec3(0, 0, 0.6f)) < 2.6f) {
            const bool stolen = d.base > 0;
            settle(held, 0);
            c.sound(SND_COIN, 1.0f, 1.0f);
            c.buzz(hand, 0.8f);
            c.tell(stolen ? "Heist complete!" : std::string(kind[d.kind].name) + " is yours", 2);
            if (stolen) c.coins(5);
            held = hand = -1;
        } else if (h.squeeze < 0.3f) {   // let go on the way
            drop(c, held);
            held = hand = -1;
            c.sound(SND_DROP, 0.7f);
        }
    } else for (int h = 0; h < 2 && held < 0; ++h) {
        if (!c.grab[h]) continue;
        for (int i = 0; i < (int)idols.size(); ++i) {
            Idol& d = idols[i];
            if (!d.alive || d.carrier >= 0 || d.base == 0 || glm::length(c.hands[h].pos - d.pos) > 0.45f) continue;
            if (freeSlot(0) < 0) { c.tell("Your den is full. Sell one first: grip it.", 3); c.sound(SND_BUZZ); break; }
            if (d.base < 0) {
                if (bananas < kind[d.kind].cost) { c.tell("You need " + std::to_string((int)std::ceil(kind[d.kind].cost - bananas)) + " more bananas", 2); c.sound(SND_BUZZ); break; }
                bananas -= kind[d.kind].cost;
            }
            d.carrier = 0;
            held = i;
            hand = h;
            c.sound(SND_PICKUP, 0.9f);
            c.buzz(h, 0.6f);
            break;
        }
    }
    // selling: grip one of your own while your den is full
    if (held < 0 && freeSlot(0) < 0) for (int h = 0; h < 2; ++h) if (c.grab[h]) for (Idol& d : idols)
        if (d.alive && d.base == 0 && d.carrier < 0 && glm::length(c.hands[h].pos - d.pos) < 0.45f) { d.alive = false; bananas += kind[d.kind].cost / 2; c.sound(SND_COIN, 1.0f, 0.8f); c.grab[h] = false; }

    // the neighbours
    for (int r = 0; r < kBases - 1; ++r) {
        Rival& v = rival[r];
        const int me = r + 1;
        int carrying = -1;
        for (int i = 0; i < (int)idols.size(); ++i) if (idols[i].alive && idols[i].carrier == me) carrying = i;
        v.stun = std::max(0.0f, v.stun - dt);
        // slapped: a fast hand on them
        for (int h = 0; h < 2; ++h) {
            const HandIn& g = c.hands[h];
            if (g.active && v.stun <= 0 && glm::length(g.vel) > 1.3f && glm::length(g.pos - (v.body.walk.pos + Y * 0.55f)) < 0.6f) {
                v.stun = 2.5f;
                c.soundAt(SND_SLAP, v.body.walk.pos, 1.0f, 0.8f);
                c.buzz(h, 1.0f);
                if (carrying >= 0) { drop(c, carrying); carrying = -1; c.tell(std::string(kNames[r]) + " dropped it!", 2); }
                v.job = 0;
                v.think = 3;
                v.body.walk.path.clear();
            }
        }
        // they slap back: getting close to the one you are robbing
        if (held >= 0 && idols[held].base == me && v.stun <= 0 && xzDist(v.body.walk.pos, c.head) < 0.75f) {
            drop(c, held);
            held = hand = -1;
            c.sound(SND_SLAP, 1.0f, 0.7f);
            c.buzz(-1, 1.0f);
            c.tell(std::string(kNames[r]) + " took it back!", 2.5f);
        }
        float speed = 2.3f + 0.15f * r;
        if (held >= 0 && idols[held].base == me && v.stun <= 0) {   // chasing you
            if ((v.think -= dt) < 0 || v.body.walk.done()) { v.think = 0.4f; v.body.walk.route(m, flat(c.head)); }
            speed = 2.7f;
            v.job = 0;
        } else if (carrying >= 0) {
            if (v.body.walk.done()) { v.body.walk.route(m, base(me)); }
            if (xzDist(v.body.walk.pos, base(me)) < 1.6f) {
                if (idols[carrying].base == 0) c.tell(std::string(kNames[r]) + " got away with your idol", 3);
                settle(carrying, me);
                v.job = 0;
                v.think = 2 + c.rng->range(0, 3);
            }
            speed = 2.0f;
        } else if (v.job == 0) {
            if ((v.think -= dt) < 0) {
                v.think = 1.5f + c.rng->range(0, 2);
                // rob you, or go shopping
                std::vector<int> mine, belt;
                for (int i = 0; i < (int)idols.size(); ++i) {
                    const Idol& d = idols[i];
                    if (!d.alive || d.carrier >= 0) continue;
                    if (d.base == 0 && shield <= 0) mine.push_back(i);
                    if (d.base < 0 && kind[d.kind].cost <= v.bananas && d.pos.x < kC + 3) belt.push_back(i);
                }
                if (freeSlot(me) >= 0 && !mine.empty() && c.rng->chance(0.22f)) { v.job = 2; v.target = mine[c.rng->i((int)mine.size())]; c.tell(std::string(kNames[r]) + " is coming for your idols!", 2.5f); }
                else if (freeSlot(me) >= 0 && !belt.empty()) {
                    int best = belt[0];
                    for (int i : belt) if (idols[i].kind > idols[best].kind) best = i;
                    v.job = 1;
                    v.target = best;
                } else if (v.body.walk.done()) v.body.walk.route(m, base(me) + vec3(c.rng->range(-2, 2), 0, c.rng->range(-2, 2)));
            }
        } else {
            if (v.target < 0 || v.target >= (int)idols.size() || !idols[v.target].alive || idols[v.target].carrier >= 0) v.job = 0;
            else {
                Idol& d = idols[v.target];
                const bool shop = v.job == 1;
                if ((shop && d.base >= 0) || (!shop && (d.base != 0 || shield > 0))) v.job = 0;
                else {
                    const vec3 want = flat(d.pos) + vec3(0, 0, shop ? 0.8f * (base(me).z > kC ? 1.0f : -1.0f) : 0.0f);
                    if (v.body.walk.done() || xzDist(v.body.walk.goal, want) > 0.6f) v.body.walk.route(m, want);
                    if (xzDist(v.body.walk.pos, d.pos) < 1.55f) {   // the belt is wide: an arm's length over it
                        if (shop) v.bananas -= kind[d.kind].cost;
                        d.carrier = me;
                        v.body.walk.path.clear();
                        v.job = 0;
                        c.soundAt(SND_PICKUP, d.pos, 0.7f);
                    }
                }
            }
        }
        v.body.reach = carrying >= 0;
        v.body.reachAt = v.body.walk.pos + Y * 0.9f + dirOf(v.body.walk.yaw) * 0.25f;
        v.body.update(dt, v.stun > 0 ? 0.0f : speed, c.ev);
        for (Idol& d : idols) if (d.alive && d.carrier == me) d.pos = v.body.walk.pos + Y * 1.05f + dirOf(v.body.walk.yaw) * 0.25f;
    }
    // forget the ones that are gone
    for (size_t i = 0; i < idols.size();) {
        if (idols[i].alive || (int)i == held) { ++i; continue; }
        idols.erase(idols.begin() + i);
        if (held > (int)i) --held;
        for (Rival& v : rival) if (v.target > (int)i) --v.target; else if (v.target == (int)i) { v.target = -1; v.job = 0; }
    }
    if (bananas >= kGoal) winner = 0;
    for (int r = 0; r < kBases - 1; ++r) if (winner < 0 && rival[r].bananas >= kGoal) winner = r + 1;
    if (winner >= 0) {
        if (winner == 0) { ++c.save->heistWins; c.coins(250); c.banner("YOU ARE THE BANANA BOSS!", "+250 COINS", 8, {1.0f, 0.85f, 0.2f}); c.sound(SND_LEVELUP); c.sound(SND_QUEST); }
        else { c.banner(std::string(kNames[winner - 1]) + " WINS", "a new market opens soon", 8, {1.0f, 0.4f, 0.3f}); c.sound(SND_BUZZ, 1.0f, 0.6f); }
        held = hand = -1;
    }
}
void Heist::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) {
    s.fog = glm::vec4(0);
    const float t = c.time;
    daylight(s, {kC, 0, kC}, {1.0f, 0.88f, 0.70f}, 5.0f);
    sky(b, c.head, {0.20f, 0.35f, 0.70f}, {1.0f, 0.72f, 0.45f}, {0.35f, 0.28f, 0.18f}, 0);
    b.sphere(c.head + glm::normalize(vec3(-0.6f, 0.28f, -0.5f)) * 140.0f, vec3(8), Glow({1.0f, 0.75f, 0.4f}, 4), 8, 14);
    for (int i = 0; i < 16; ++i) {   // the belt runs
        const float x = kC - 6.8f + std::fmod(i * 0.875f + t * 1.0f, 13.6f);
        b.box({x, kBeltY + 0.01f, kC}, {0.06f, 0.012f, 0.40f}, Mat(M_PLAIN, {0.55f, 0.55f, 0.6f}, 0, 1, 1.5f), 0);
    }
    static const char* const owner[4] = {"YOUR DEN", "MOMO", "BIG TONY", "PICKLES"};
    for (int i = 0; i < kBases; ++i) {
        const vec3 p = base(i) + glm::normalize(base(i) - vec3(kC, 0, kC)) * 2.9f + Y * 2.45f;
        sign(b, c.head, p, owner[i], 0.30f, kBaseCol[i] * 1.2f, 2);
        sign(b, c.head, p - Y * 0.36f, std::to_string((int)(i ? rival[i - 1].bananas : bananas)) + " bananas  +" + std::to_string(income(i)) + "/s", 0.17f, {1.0f, 0.92f, 0.6f});
    }
    for (const Idol& d : idols) {
        if (!d.alive) continue;
        const Kind& k = kind[d.kind];
        const vec3 p = d.pos + Y * (d.carrier < 0 ? 0.03f * std::sin(t * 3 + d.pos.x) : 0.0f);
        const float size = 0.26f + 0.045f * d.kind;
        for (int n = 0; n < 3; ++n) banana(b, p + vec3((n - 1) * size * 0.16f, 0, 0), size, k.col, 2.0f, t * 0.6f + (n - 1) * 0.5f);
        if (d.kind >= 3) b.torus(p + Y * 0.02f, Y, size * 0.7f, 0.012f, 24, 5, Glow(k.col, 3));
        if (d.kind == 4) b.cyl(p + Y * 0.26f, p + Y * 0.36f, 0.09f, 0.12f, 8, Glow({1.0f, 0.85f, 0.2f}, 2.8f), false);
        if (glm::length(p - c.head) < 5.0f) {
            sign(b, c.head, p + Y * 0.34f, d.base < 0 && d.carrier < 0 ? std::string(k.name) + "  " + std::to_string(k.cost) : k.name, 0.065f, k.col);
            sign(b, c.head, p + Y * 0.25f, "+" + std::to_string(k.rate) + " a second", 0.05f, {0.95f, 0.95f, 0.9f});
        }
    }
    const vec3 sb = shieldButton();
    b.cyl({sb.x, 0, sb.z}, {sb.x, sb.y - 0.06f, sb.z}, 0.09f, 0.07f, 10, Mat(M_METAL, {0.6f, 0.65f, 0.75f}, 0, 1, 1.3f));
    b.sphere(sb, {0.13f, 0.08f, 0.13f}, Glow(shield > 0 ? vec3(0.3f, 0.9f, 1.0f) : shieldWait > 0 ? vec3(0.35f) : vec3(0.3f, 1.0f, 0.45f), 2.4f), 6, 10);
    sign(b, c.head, sb + Y * 0.24f, shield > 0 ? "LOCKED " + std::to_string((int)shield) : shieldWait > 0 ? "wait " + std::to_string((int)shieldWait) : "LOCK DEN", 0.075f, {0.7f, 0.95f, 1.0f});
    if (shield > 0) for (int i = 0; i < 26; ++i) {   // bars of light round your den
        const float a = i / 26.0f * 6.2831853f;
        const vec3 p = base(0) + vec3(std::cos(a) * 3.0f, 0, 0.6f + std::sin(a) * 2.4f);
        b.cyl(p, p + Y * 1.3f, 0.018f, 0.018f, 5, Glow({0.3f, 0.8f, 1.0f}, 2.0f + std::sin(t * 6 + i)), false);
    }
    for (int r = 0; r < kBases - 1; ++r) {
        rival[r].body.draw(s, b, m, t, c.head);
        sign(b, c.head, rival[r].body.walk.pos + Y * 1.55f, rival[r].stun > 0 ? "@ @ @" : kNames[r], 0.085f, kBaseCol[r + 1] * 1.3f);
    }
}
void Heist::wrist(std::string& big, std::string& small) const {
    big = std::to_string((int)bananas);
    small = "BANANAS  +" + std::to_string(income(0)) + "/s";
}
std::string Heist::objective() const { return "First to " + std::to_string((int)kGoal) + " bananas"; }
}  // namespace arcade
