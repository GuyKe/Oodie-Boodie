// JUNGLE NIGHTS: keep the campfire fed, find the lost babies, and last five nights with something walking round in the dark.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Jungle::kSize / 2, kBeastScale = 1.15f;

vec3 Jungle::fire() { return {kC, 0, kC}; }
vec3 Jungle::tree(int i) {
    const float a = i * 2.39996f, r = 7.5f + 12.5f * std::sqrt((i + 0.5f) / kTrees);
    return {std::clamp(kC + std::cos(a) * r, 1.5f, kSize - 1.5f), 0, std::clamp(kC + std::sin(a) * r, 1.5f, kSize - 1.5f)};
}
static vec3 logSpot(int i) {
    const float a = i * 1.7f + 0.4f, r = 4.5f + (i % 5) * 2.6f;
    return {kC + std::cos(a) * r, 0.12f, kC + std::sin(a) * r};
}
static vec3 fruitSpot(int i) {
    const float a = i * 1.047f + 0.9f, r = 8.0f + (i % 2) * 6;
    return {kC + std::cos(a) * r, 0.55f, kC + std::sin(a) * r};
}
static vec3 babySpot(int i) { return i ? vec3(Jungle::kSize - 4.5f, 0, 5.5f) : vec3(5.0f, 0, Jungle::kSize - 4.0f); }

void Jungle::build(Map& m) {
    m.name = "Jungle Nights";
    m.lightFile = "jungle.olv";
    m.rng = Rng(9009);
    m.fog = {0.006f, 0.012f, 0.024f, 0.030f};
    m.exposure = 1.45f;
    Style s = safeStyle();
    s.floor = Mat(M_SOIL, vec3(0.80f, 1.0f, 0.58f), 0, 2.5f);
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("THE CLEARING", 0, 0, kSize, kSize, 10, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 10);
    b.worldUv = true;
    b.quad({0, 0, kSize}, {kSize, 0, kSize}, {kSize, 0, 0}, {0, 0, 0}, s.floor);   // lit, so the fire shows on it
    b.worldUv = false;
    for (int i = 0; i < kTrees; ++i) {
        const vec3 p = tree(i);
        const float h = g.range(4.5f, 8), r = g.range(0.22f, 0.4f);
        b.cyl(p, p + Y * h, r, r * 0.6f, 9, Mat(M_WOOD, vec3(0.34f, 0.24f, 0.16f), 0, 1.5f));
        b.cbox(p + Y * 1.5f, {r * 0.75f, 1.5f, r * 0.75f});
        for (int k = 0; k < 4; ++k) b.sphere(p + vec3(g.range(-1, 1), h + g.range(-0.8f, 0.8f), g.range(-1, 1)), {g.range(1.0f, 1.9f), g.range(0.7f, 1.2f), g.range(1.0f, 1.9f)}, Mat(M_PLAIN, vec3(0.05f, 0.20f, 0.11f) * g.range(0.7f, 1.3f), 0, 1), 5, 8);
    }
    for (int i = 0; i < 160; ++i) {
        const vec3 p(g.range(1, kSize - 1), 0.02f, g.range(1, kSize - 1));
        if (xzDist(p, fire()) < 2.5f) continue;
        b.sphere(p, {g.range(0.12f, 0.45f), g.range(0.08f, 0.3f), g.range(0.12f, 0.45f)}, Mat(M_PLAIN, vec3(0.08f, 0.26f, 0.12f) * g.range(0.6f, 1.4f), 0, 1), 3, 6);
    }
    for (int i = 0; i < 10; ++i) {   // the fire ring
        const float a = i * 0.628f;
        b.rock(fire() + vec3(std::cos(a) * 0.62f, 0.08f, std::sin(a) * 0.62f), {0.16f, 0.12f, 0.16f}, 40 + i, Mat(M_ROCK, vec3(0.6f), 0, 0.5f));
    }
    for (int i = 0; i < 2; ++i) {   // two little shelters by the fire
        const vec3 p = fire() + vec3(i ? 3.6f : -3.6f, 0, -2.6f);
        b.box(p + vec3(0, 1.45f, 0), {1.1f, 0.06f, 0.9f}, Mat(M_WOOD, vec3(0.55f, 0.42f, 0.25f), 0, 1), 0.02f);
        for (int e = -1; e <= 1; e += 2) for (int f = -1; f <= 1; f += 2) b.cyl(p + vec3(e, 0, f * 0.8f), p + vec3(e, 1.45f, f * 0.8f), 0.05f, 0.05f, 6, Mat(M_WOOD, vec3(0.4f, 0.3f, 0.18f), 0, 1));
    }
    for (int i = 0; i < 1500; ++i) {   // tufts of grass
        const vec3 p(g.range(0.4f, kSize - 0.4f), 0, g.range(0.4f, kSize - 0.4f));
        if (xzDist(p, fire()) < 1.3f) continue;
        const float a = g.range(0, 6.28f), h = g.range(0.07f, 0.24f);
        const Mat blade(M_PLAIN, vec3(0.16f, 0.42f, 0.14f) * g.range(0.7f, 1.5f), 0, 1);
        for (int k = 0; k < 3; ++k) {
            const vec3 side = vec3(std::cos(a + k * 2.1f), 0, std::sin(a + k * 2.1f)) * 0.035f, tip = p + side * 2.2f + Y * h;
            b.quad(p - side, p + side, tip, tip, blade);
            b.quad(p + side, p - side, tip, tip, blade);
        }
    }
    for (int i = 0; i < 90; ++i) {   // bare patches and stones
        const vec3 p(g.range(1, kSize - 1), 0.012f + 0.0001f * i, g.range(1, kSize - 1));
        b.decal(p, Y, Z, g.range(0.6f, 2.2f), g.range(0.6f, 2.2f), D_GRIME, vec3(0.05f, 0.04f, 0.02f), 0.7f);
        if (i % 3 == 0) b.rock(p + vec3(g.range(-0.5f, 0.5f), 0.05f, g.range(-0.5f, 0.5f)), {0.14f, 0.09f, 0.12f}, 700 + i, Mat(M_ROCK, vec3(0.55f), 0, 0.5f));
    }
    m.mark("spawn", fire() + vec3(0, 0, 1.8f), 3.14159f);
    for (const float x : {9.0f, kSize - 9}) for (const float z : {9.0f, kSize - 9}) m.lampAt({x, 9, z}, {0.45f, 0.6f, 1.0f}, 2.6f, 24);   // moonlight
    m.lampAt(fire() + Y * 6.0f, {0.5f, 0.65f, 1.0f}, 1.6f, 14);
    m.finish();
}

void Jungle::reset(Ctx&, const Map&) {
    night = 1;
    hearts = kHearts;
    state = 0;
    left = kDay;
    fuel = 60;
    hurtT = overT = growlT = away = 0;
    hunting = false;
    for (int i = 0; i < kLogs; ++i) logs[i] = {logSpot(i), 0, -1};
    for (int i = 0; i < kFruit; ++i) fruit[i] = {fruitSpot(i), 0, -1};
    for (int i = 0; i < kBabies; ++i) { babies[i] = {babySpot(i), false, -1}; lost[i].place(babySpot(i), 0, i + 1, 0); }
    beast = Walker();
    beast.pos = vec3(4, 0, 4);
    beastGait = Gait();
}
void Jungle::enter(Ctx& c, const Map& m) {
    reset(c, m);
    c.banner("JUNGLE NIGHTS", "SURVIVE 5 NIGHTS", 5, {1.0f, 0.55f, 0.2f});
    c.tell("GRIP logs and drop them on the fire. At night, stay in its light.", 8);
}
void Jungle::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    if (state >= 2) {
        if ((overT += dt) > 10) { reset(c, m); c.teleport(fire() + vec3(0, 0, 1.8f)); }
        return;
    }
    hurtT = std::max(0.0f, hurtT - dt);
    int saved = 0;
    for (const Baby& q : babies) saved += q.saved;
    fuel = std::max(0.0f, fuel - dt * (state == 1 ? 1.25f : 0.4f) * (1.0f - 0.2f * saved));
    if ((left -= dt) <= 0) {
        if (state == 0) {
            state = 1;
            left = kNight;
            beast.pos = m.nav.nearest(fire() + dirOf(c.rng->range(0, 6.28f)) * 17.0f);
            beast.path.clear();
            beastGait = Gait();
            away = 3;
            c.banner("NIGHT " + std::to_string(night), "something is awake", 4, {0.55f, 0.65f, 1.0f});
            c.sound(SND_ROAR, 0.8f, 0.55f);
        } else {
            c.coins(30 + 10 * night);
            if (night >= kNights) {
                state = 2;
                c.save->jungleBest = kNights;
                ++c.save->jungleWins;
                c.coins(300);
                c.banner("YOU SURVIVED THE JUNGLE!", "+300 COINS", 9, {1.0f, 0.85f, 0.3f});
                c.sound(SND_LEVELUP);
                c.sound(SND_QUEST);
                return;
            }
            c.save->jungleBest = std::max(c.save->jungleBest, night);
            c.saveWanted = true;
            ++night;
            state = 0;
            left = kDay;
            hunting = false;
            c.banner("DAY " + std::to_string(night), "gather wood while it is light", 4, {1.0f, 0.85f, 0.45f});
            c.sound(SND_LEVELUP, 0.6f, 1.2f);
        }
    }

    // wood, fruit and babies in your hands
    auto holding = [&](int h) {
        for (const Thing& t : logs) if (t.hand == h) return true;
        for (const Thing& t : fruit) if (t.hand == h) return true;
        for (const Baby& t : babies) if (t.hand == h) return true;
        return false;
    };
    for (int h = 0; h < 2; ++h) {
        const HandIn& g = c.hands[h];
        if (!c.grab[h] || holding(h)) continue;
        bool got = false;
        for (Thing& t : logs) if (!got && t.back <= 0 && t.hand < 0 && glm::length(g.pos - t.pos) < 0.55f) { t.hand = h; got = true; }
        for (Thing& t : fruit) if (!got && t.back <= 0 && t.hand < 0 && glm::length(g.pos - t.pos) < 0.45f) { t.hand = h; got = true; }
        for (Baby& t : babies) if (!got && !t.saved && t.hand < 0 && glm::length(g.pos - (t.pos + Y * 0.45f)) < 0.8f) { t.hand = h; got = true; c.sound(SND_SQUEAK, 0.9f, 1.3f); c.tell("Got you, little one. Back to the fire!", 3); }
        if (got) { c.sound(SND_PICKUP, 0.8f); c.buzz(h, 0.5f); }
    }
    for (int i = 0; i < kLogs; ++i) {
        Thing& t = logs[i];
        if (t.back > 0) { if ((t.back -= dt) <= 0) { t.pos = logSpot(i); t.hand = -1; } continue; }
        if (t.hand >= 0) t.pos = c.hands[t.hand].pos;
        const bool onFire = xzDist(t.pos, fire()) < 0.8f && t.pos.y < 1.4f;
        if (t.hand >= 0 && c.hands[t.hand].squeeze < 0.3f) { t.hand = -1; if (!onFire) t.pos.y = 0.12f; }
        if (onFire) {
            fuel = std::min(100.0f, fuel + 22);
            t.back = 35;
            t.hand = -1;
            c.sound(SND_BREAKER, 0.5f, 1.8f);
            c.tell("The fire grows", 1.5f);
        }
    }
    for (int i = 0; i < kFruit; ++i) {
        Thing& t = fruit[i];
        if (t.back > 0) { if ((t.back -= dt) <= 0) { t.pos = fruitSpot(i); t.hand = -1; } continue; }
        if (t.hand < 0) continue;
        t.pos = c.hands[t.hand].pos;
        if (glm::length(t.pos - (c.head - Y * 0.08f)) < 0.24f) {
            if (hearts < kHearts) { ++hearts; c.tell("Yum. +1 heart", 1.5f); } else c.tell("Yum", 1);
            c.sound(SND_BITE, 0.9f, 1.2f);
            t.back = 45;
            t.hand = -1;
        } else if (c.hands[t.hand].squeeze < 0.3f) { t.hand = -1; t.pos.y = std::max(0.12f, std::min(t.pos.y, 0.55f)); }
    }
    for (int i = 0; i < kBabies; ++i) {
        Baby& q = babies[i];
        if (q.saved) continue;
        if (q.hand >= 0) {
            q.pos = c.hands[q.hand].pos - Y * 0.45f;
            if (c.hands[q.hand].squeeze < 0.3f) { q.hand = -1; q.pos = vec3(q.pos.x, 0, q.pos.z); lost[i].place(q.pos, c.rng->range(0, 6), i + 1, 0); }
        }
        if (xzDist(q.pos, fire()) < 3.0f) {
            q.saved = true;
            q.hand = -1;
            q.pos = fire() + vec3(i ? 1.6f : -1.6f, 0, -0.9f);
            lost[i].place(q.pos, yawOf(glm::normalize(fire() - q.pos)), i + 1, 0);
            c.coins(80);
            c.banner("BABY SAVED", "+80 COINS  -  the fire burns slower", 3, {0.5f, 1.0f, 0.6f});
            c.sound(SND_LEVELUP, 0.9f, 1.3f);
        }
    }

    // the thing in the dark
    hunting = false;
    if (state != 1) return;
    if (away > 0) { away -= dt; return; }
    const float fromFire = xzDist(c.head, fire()), safe = light();
    const float dist = xzDist(beast.pos, c.head);
    hunting = fromFire > safe && dist < 13.0f + night;
    if (hunting) {
        if ((growlT -= dt) < 0) { growlT = 1.6f + 0.1f * dist; c.soundAt(SND_GROWL, beast.pos + Y, 1.0f, 0.8f); }
        if (beast.done() || xzDist(beast.goal, c.head) > 1.0f) beast.route(m, flat(c.head));
        if (dist < 1.1f) {
            --hearts;
            hurtT = 1.5f;
            away = 8;
            c.sound(SND_ROAR, 1.0f, 0.8f);
            c.sound(SND_HIT, 1.0f);
            c.buzz(-1, 1.0f);
            if (hearts <= 0) {
                state = 3;
                c.banner("THE JUNGLE GOT YOU", "you lasted " + std::to_string(night - 1) + " nights", 8, {1.0f, 0.3f, 0.25f});
            } else c.tell("It got you! " + std::to_string(hearts) + (hearts == 1 ? " heart left" : " hearts left") + ". Eat fruit to heal.", 4);
            c.teleport(fire() + vec3(0, 0, 1.8f));
            // whatever you were carrying stays where you were caught
            for (Thing& t : logs) if (t.hand >= 0) { t.hand = -1; t.pos.y = 0.12f; }
            for (Thing& t : fruit) if (t.hand >= 0) { t.hand = -1; t.pos.y = 0.55f; }
            for (int i = 0; i < kBabies; ++i) if (babies[i].hand >= 0) { babies[i].hand = -1; babies[i].pos.y = 0; lost[i].place(babies[i].pos, 0, i + 1, 0); }
            beast.pos = m.nav.nearest(fire() + dirOf(c.rng->range(0, 6.28f)) * 17.0f);
            beast.path.clear();
        }
    } else if (beast.done()) {   // prowling at the edge of the light
        const float a = yawOf(glm::normalize(beast.pos - fire() + vec3(0.01f, 0, 0))) + c.rng->range(0.4f, 1.3f);
        beast.route(m, m.nav.nearest(fire() + dirOf(a) * (safe + 2.5f + c.rng->range(0, 4))));
        if ((growlT -= dt * 60) < 0) { growlT = 3; c.soundAt(SND_MOAN, beast.pos + Y, 0.6f, 0.6f); }
    }
    beast.step(dt, hunting ? 1.9f + 0.25f * night : 1.2f, 5);
    if (xzDist(beast.pos, fire()) < safe) {   // it will not step into the light
        const vec3 out = beast.pos - fire();
        const float len = std::max(0.01f, glm::length(flat(out)));
        beast.pos = fire() + flat(out) / len * safe;
        beast.path.clear();
    }
    const Rig& rig = Rig::get(MODEL_NEEDLE);
    beastGait.update(std::max(dt, 1e-4f), beast.pos, beast.yaw, kBeastScale, [](const vec3&) { return 0.0f; });
    if (beastGait.stepped) c.soundAt(SND_THUD, beastGait.stepPos, 0.35f, 0.8f);
    RigInput in;
    beastGait.apply(in, beast.pos, beast.yaw, beast.look + vec3(0, -0.08f, 0), rig.eyeHeight(), kBeastScale);
    in.handBasis[1] = basisFT(dirOf(beast.yaw) - Y * 0.9f, Y, 1);
    in.jaw = hunting ? 0.8f : 0.2f;
    rig.pose(in, beastPose);
}
void Jungle::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) {
    const float t = c.time;
    const float dawn = state == 1 ? smooth01(std::max((left - (kNight - 5)) / 5.0f, (5 - left) / 5.0f)) : state == 0 ? 1 - smooth01((5 - left) / 5.0f) : 1.0f;   // 1 = day
    s.fog = glm::vec4(glm::mix(vec3(0.006f, 0.012f, 0.03f), vec3(0.09f, 0.12f, 0.10f), dawn), glm::mix(0.024f, 0.006f, dawn));
    s.exposure *= 1.35f - 0.35f * dawn;
    if (dawn > 0.01f) {   // the sun is one great warm lamp: the baked light is the moon's
        DynLight& l = s.lights[2];
        l.pos = {kC - 6, 16, kC + 4};
        l.dir = -Y;
        l.cosHalf = -1;
        l.radius = 60;
        l.color = {1.0f, 0.86f, 0.55f};
        l.intensity = 3.0f * dawn;
    }
    sky(b, c.head, glm::mix(vec3(0.004f, 0.007f, 0.025f), vec3(0.20f, 0.40f, 0.70f), dawn), glm::mix(vec3(0.02f, 0.035f, 0.075f), vec3(0.90f, 0.66f, 0.42f), dawn), {0.008f, 0.014f, 0.012f}, 1 - dawn);
    b.sphere(c.head + glm::normalize(vec3(-0.3f, 0.6f, -0.5f)) * 140.0f, vec3(dawn > 0.5f ? 6.0f : 4.5f), Glow(dawn > 0.5f ? vec3(1.0f, 0.85f, 0.55f) : vec3(0.75f, 0.82f, 1.0f), 3.0f), 9, 16);
    // the fire
    const vec3 f = fire();
    const float k = fuel / 100.0f;
    for (int i = 0; i < 5; ++i) { const float a = i * 1.256f; b.cyl(f + vec3(std::cos(a) * 0.35f, 0.06f, std::sin(a) * 0.35f), f + vec3(0, 0.30f, 0), 0.06f, 0.05f, 6, Mat(M_WOOD, vec3(0.4f, 0.25f, 0.14f), 0, 1)); }
    if (fuel > 0) for (int i = 0; i < 16; ++i) {
        const float life = std::fmod(t * (1.2f + 0.13f * (i % 5)) + i * 0.173f, 1.0f), a = i * 2.4f;
        const vec3 p = f + vec3(std::cos(a) * 0.16f * (1 - life), 0.2f + life * (0.5f + 0.9f * k), std::sin(a) * 0.16f * (1 - life));
        b.billboard(p, c.head, (0.5f + 0.35f * k) * (1 - life * 0.7f), D_SOFT, glm::mix(vec3(1.0f, 0.75f, 0.2f), vec3(1.0f, 0.2f, 0.02f), life), (1 - life) * 0.95f, 3);
    }
    if (fuel > 0) {
        b.decal(f + Y * 0.02f, Y, Z, light() * 2, light() * 2, D_SOFT, {1.0f, 0.55f, 0.15f}, 0.16f, 3, 1);
        for (int i = 0; i < 40; ++i) {   // the edge of safety
            const float a = i / 40.0f * 6.2831853f + t * 0.05f;
            b.box(f + vec3(std::cos(a) * light(), 0.03f, std::sin(a) * light()), vec3(0.025f), Glow({1.0f, 0.55f, 0.15f}, 2.0f), 0);
        }
        DynLight& l = s.lights[1];
        l.pos = f + Y * 1.3f;
        l.dir = -Y;
        l.cosHalf = -1;
        l.radius = light() * 2.2f;
        l.color = {1.0f, 0.55f, 0.22f};
        l.intensity = (2.2f + 2.4f * k) * (0.92f + 0.08f * std::sin(t * 13) * std::sin(t * 7.3f));
    }
    sign(b, c.head, f + Y * 1.9f, "FIRE " + std::to_string((int)std::ceil(fuel)) + "%", 0.12f, fuel < 25 ? vec3(1.0f, 0.3f, 0.2f) : vec3(1.0f, 0.75f, 0.35f));
    for (const Thing& q : logs) if (q.back <= 0) {
        b.cyl(q.pos - vec3(0.24f, 0, 0), q.pos + vec3(0.24f, 0, 0), 0.085f, 0.085f, 9, Mat(M_WOOD, vec3(0.62f, 0.45f, 0.26f), 0, 0.5f));
        if (q.hand < 0 && glm::length(q.pos - c.head) < 9) b.box(q.pos + Y * (0.3f + 0.04f * std::sin(t * 3 + q.pos.x)), vec3(0.022f), Glow({1.0f, 0.75f, 0.35f}, 2.5f), 0);
    }
    for (const Thing& q : fruit) if (q.back <= 0) {
        banana(b, q.pos, 0.22f, {1.0f, 0.85f, 0.1f}, 1.4f, q.pos.x);
        banana(b, q.pos + vec3(0.04f, 0, 0), 0.2f, {0.95f, 0.75f, 0.08f}, 1.4f, q.pos.x + 0.6f);
    }
    // at night a lantern lies by each lost baby, so it can be found
    if (dawn < 0.7f) {
        int near = -1;
        for (int i = 0; i < kBabies; ++i) if (!babies[i].saved && (near < 0 || xzDist(c.head, babies[i].pos) < xzDist(c.head, babies[near].pos))) near = i;
        for (int i = 0; i < kBabies; ++i) {
            if (babies[i].saved) continue;
            const vec3 p = babies[i].pos + vec3(0.45f, 0.16f, 0.1f);
            b.sphere(p, {0.07f, 0.10f, 0.07f}, Glow({1.0f, 0.8f, 0.35f}, 3.0f), 6, 8);
            b.billboard(p, c.head, 1.1f, D_SOFT, {1.0f, 0.7f, 0.3f}, 0.35f * (1 - dawn), 3);
        }
        if (near >= 0) {
            DynLight& l = s.lights[2];
            l.pos = babies[near].pos + vec3(0.3f, 1.1f, 0.3f);
            l.dir = -Y;
            l.cosHalf = -1;
            l.radius = 5;
            l.color = {1.0f, 0.75f, 0.4f};
            l.intensity = 2.2f * (1 - dawn);
        }
    }
    for (int i = 0; i < kBabies; ++i) {
        const Baby& q = babies[i];
        CharDraw d;
        const Rig& rig = Rig::get(MODEL_PLAYER);
        RigInput in;
        in.scale = 0.55f;
        in.yaw = lost[i].walk.yaw;
        const vec3 fw = dirOf(in.yaw), lf = glm::cross(Y, fw);
        const float bob = q.saved ? 0.03f * std::sin(t * 4 + i) : 0.01f * std::sin(t * 9 + i);
        in.eye = q.pos + Y * (rig.eyeHeight() * in.scale * 0.8f + bob) + fw * 0.1f;
        in.headRot = lookRot(fw);
        for (int h = 0; h < 2; ++h) { in.hand[h] = q.pos + lf * (h ? -0.17f : 0.17f) + fw * 0.2f + Y * 0.06f; in.handBasis[h] = basisFT(fw, lf * (h ? 1.0f : -1.0f), h); }
        RigPose p;
        rig.pose(in, p);
        rig.skin(p, d, PART_ALL);
        d.skin = i + 1;
        d.glow = 1.3f;
        d.room = m.roomAt({q.pos.x, 0.5f, q.pos.z});
        s.chars.push_back(d);
        if (!q.saved && q.hand < 0) sign(b, c.head, q.pos + Y * 1.3f, "help!", 0.13f * (0.9f + 0.1f * std::sin(t * 5)), {0.6f, 1.0f, 0.7f}, 2);
    }
    if (state == 1 && away <= 0) {
        CharDraw d;
        const Rig& rig = Rig::get(MODEL_NEEDLE);
        rig.skin(beastPose, d, PART_ALL);
        d.skin = 0;
        d.glow = 1.0f;
        d.room = m.roomAt({beast.pos.x, 0.5f, beast.pos.z});
        d.radius = 2.8f;
        s.chars.push_back(d);
        const vec3 eye = beast.pos + Y * (rig.eyeHeight() * kBeastScale) + dirOf(beast.yaw) * 0.25f, side(std::cos(beast.yaw), 0, -std::sin(beast.yaw));
        const vec3 to = glm::normalize(c.head - eye);
        for (int i = -1; i <= 1; i += 2) b.decal(eye + side * (0.09f * i) + to * 0.1f, to, Y, 0.09f, 0.09f, D_SOFT, {1.0f, 0.35f, 0.15f}, 1.0f, 3, 3);
    }
    if (dawn < 0.7f) for (int i = 0; i < 60; ++i) {   // fireflies
        const float a = i * 2.39996f, r = 3.0f + std::fmod(i * 1.73f, 17.0f), blink = std::max(0.0f, std::sin(t * (0.9f + 0.07f * (i % 7)) + i * 3));
        const vec3 p = fire() + vec3(std::cos(a) * r + 0.6f * std::sin(t * 0.4f + i), 0.4f + std::fmod(i * 0.37f, 1.6f) + 0.2f * std::sin(t * 0.8f + i * 2), std::sin(a) * r + 0.6f * std::cos(t * 0.33f + i));
        if (blink > 0.05f && xzDist(p, c.head) < 18) b.billboard(p, c.head, 0.07f, D_SOFT, {0.7f, 1.0f, 0.35f}, blink * (1 - dawn), 3);
    }
    if (hurtT > 0) { const vec3 q = c.head + c.forward() * 0.2f, u = c.look * Y; b.decal(q, -c.forward(), u, 0.9f, 0.9f, D_EDGE, {0.7f, 0.0f, 0.0f}, hurtT * 0.5f, 2); }
}
void Jungle::wrist(std::string& big, std::string& small) const {
    big = std::string(state == 1 ? "NIGHT " : "DAY ") + std::to_string(night);
    small = std::to_string((int)std::ceil(std::max(0.0f, left))) + "s   HEARTS " + std::to_string(hearts);
}
std::string Jungle::objective() const { return state == 1 ? "Stay by the fire until morning" : "Gather wood and find the babies"; }
}  // namespace arcade
