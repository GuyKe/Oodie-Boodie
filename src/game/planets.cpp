// PLANETS COLLIDE: the missions, the physics, and the rooftop you start from. The playing of it is in planetsplay.cpp.
#include "game/planets.h"

#include <algorithm>
#include <cmath>

#include "game/dress.h"

using glm::vec3;

namespace planets {
const Mission kMission[kMissions] = {
    {"TUTORIAL: TWIN MOONS", 200, 9, 110, LOOK_MOON, 120, {0.15f, 0.55f, -1.0f}},
    {"TWIN EARTHS", 480, 20, 95, LOOK_EARTH, 260, {-0.75f, 0.45f, -0.8f}},
    {"THE ICE SISTERS", 850, 27, 105, LOOK_ICE, 420, {0.9f, 0.6f, -0.5f}},
    {"LAVA HEARTS", 1400, 35, 120, LOOK_LAVA, 640, {-0.4f, 0.9f, 0.7f}},
    {"RING GIANTS", 2100, 46, 135, LOOK_GIANT, 900, {0.8f, 0.5f, 0.8f}},
    {"THE LAST TWO", 3000, 62, 150, LOOK_DARK, 1500, {-0.1f, 0.7f, 1.0f}},
};
const Hero kHero[kHeroes] = {
    {"NO BORROWED POWER", "", "just you", 0, {0.7f, 0.75f, 0.8f}},
    {"COMET KID", "SPEED", "fly 60% faster", 1, {1.0f, 0.75f, 0.2f}},
    {"TITAN TESS", "MIGHT", "push and punch 60% harder", 2, {1.0f, 0.3f, 0.25f}},
    {"NOVA", "STAR BEAM", "hold B / Y: burn a world from afar", 3, {0.75f, 0.45f, 1.0f}},
    {"WARDEN FROST", "FREEZE", "B / Y: stop both worlds for 8 seconds", 4, {0.4f, 0.9f, 1.0f}},
};
void Pair::start(const Mission& m, const vec3& centre) {
    const vec3 across = glm::normalize(glm::cross(vec3(0, 1, 0), glm::normalize(m.dir)));
    const float gap = 2.2f * m.radius, sep = 2 * m.radius + gap;
    for (int i = 0; i < 2; ++i) {
        const float side = i ? 1.0f : -1.0f;
        b[i].r = m.radius;
        b[i].pos = centre + across * (side * sep / 2);
        b[i].vel = -across * (side * gap / m.time * 0.45f);
        b[i].maxHp = b[i].hp = 220.0f * std::pow(m.radius / 9.0f, 1.4f);
    }
    pull = 0.09f * gap / (m.time * m.time);
    pull0 = sep;
}
vec3 Pair::gravity(int i) const {
    const vec3 d = b[1 - i].pos - b[i].pos;
    const float len = std::max(glm::length(d), b[0].r);
    return d / len * (pull * (pull0 * pull0) / (len * len));
}
void Pair::step(float dt) {
    const vec3 g0 = gravity(0), g1 = gravity(1);
    b[0].vel += g0 * dt;
    b[1].vel += g1 * dt;
    for (Body& q : b) q.pos += q.vel * dt;
}
float Pair::miss(float horizon, float* when) const {
    Pair p = *this;
    const float touch = b[0].r + b[1].r;
    float best = glm::length(p.b[0].pos - p.b[1].pos) - touch, at = 0;
    for (float t = 0; t < horizon && best > 0; t += 0.5f) {
        p.step(0.5f);
        const float d = glm::length(p.b[0].pos - p.b[1].pos) - touch;
        if (d < best) { best = d; at = t + 0.5f; }
    }
    if (when) *when = at;
    return best;
}
float pushAccel(float radius, float s) { return 0.065f * s * std::pow(9.0f / radius, 1.5f); }
float punchDamage(float s, float speed) { return 9.0f * s * std::clamp(speed / 3.0f, 0.5f, 1.6f); }
int upgradeCost(int level) { return 120 + 140 * level; }
float topSpeed(int level, int hero) { return (30.0f + 14.0f * level) * (hero == HERO_COMET ? 1.6f : 1.0f); }
float strength(int level, int hero) { return (1.0f + 0.8f * level) * (hero == HERO_TITAN ? 1.6f : 1.0f); }

// The rooftop of a tower on your own earth: where you arrive, spend what you earn and borrow the powers of others.
void build(Map& m) {
    m.name = "Home Earth";
    m.lightFile = "planets.olv";
    m.rng = Rng(5150);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    constexpr float C = kSize / 2;
    Style s = safeStyle();
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("HOME ROOFTOP", 0, 0, kSize, kSize, 6, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    // the sun is painted on: every face has its own brightness, and none of it needs a lamp
    auto lit = [&](const vec3& c, const vec3& h, const vec3& col, uint8_t layer, float scale, bool solid) {
        auto face = [&](const vec3& o, const vec3& u, const vec3& v, float k) { b.quad(o - u - v, o + u - v, o + u + v, o - u + v, Mat(layer, col * k, 0, scale, 1.6f)); };
        const vec3 x(h.x, 0, 0), y(0, h.y, 0), z(0, 0, h.z);
        face(c + y, x, -z, 0.62f);
        face(c + x, -z, y, 0.50f);
        face(c - x, z, y, 0.36f);
        face(c + z, x, y, 0.44f);
        face(c - z, -x, y, 0.32f);
        if (solid) b.cbox(c, h);
    };
    lit({C, -0.6f, C}, {9.2f, 0.6f, 9.2f}, {0.62f, 0.65f, 0.70f}, M_CONCRETE, 3, false);   // the deck
    b.worldUv = true;
    b.quad({C - 9, 0.012f, C + 9}, {C + 9, 0.012f, C + 9}, {C + 9, 0.012f, C - 9}, {C - 9, 0.012f, C - 9}, Mat(M_TILE, vec3(0.34f, 0.36f, 0.42f), 0, 2, 1.6f));
    b.worldUv = false;
    for (int e = -1; e <= 1; e += 2) {   // the railing
        for (int axis = 0; axis < 2; ++axis) {
            const vec3 c = axis ? vec3(C + e * 9.0f, 0, C) : vec3(C, 0, C + e * 9.0f), h = axis ? vec3(0.07f, 0.06f, 9.0f) : vec3(9.0f, 0.06f, 0.07f);
            lit(c + vec3(0, 1.0f, 0), h, {1.0f, 0.75f, 0.25f}, M_PLAIN, 1, false);
            b.cbox(c + vec3(0, 0.55f, 0), {h.x, 0.55f, h.z});
            for (float k = -8.5f; k < 9; k += 1.7f) lit(c + (axis ? vec3(0, 0.5f, k) : vec3(k, 0.5f, 0)), {0.04f, 0.5f, 0.04f}, {0.5f, 0.55f, 0.65f}, M_PLAIN, 1, false);
        }
    }
    b.torus({C, 0.02f, C}, {0, 1, 0}, 1.6f, 0.06f, 56, 5, Mat(M_PLAIN, {1.0f, 0.75f, 0.2f}, 0, 1, 1.7f));   // the landing mark
    b.text("H", {C, 0.03f, C}, {1, 0, 0}, {0, 0, -1}, 1.4f, {1.0f, 0.75f, 0.2f}, 1.6f);
    // the tower under it, and the town all round, far below
    lit({C, -16, C}, {8.6f, 15, 8.6f}, {0.45f, 0.55f, 0.75f}, M_PANEL, 4, false);
    lit({C, -32, C}, {90, 0.5f, 90}, {0.24f, 0.42f, 0.24f}, M_SOIL, 12, false);
    for (int x = -5; x <= 5; ++x)
        for (int z = -5; z <= 5; ++z) {
            if (std::abs(x) < 2 && std::abs(z) < 2) continue;
            const float px = C + x * 15 + g.range(-2.5f, 2.5f);
            const float pz = C + z * 15 + g.range(-2.5f, 2.5f);
            const float h = g.range(3, 12) + (std::max(std::abs(x), std::abs(z)) >= 3 ? g.range(0, 11) : 0.0f);
            const float w = g.range(2.5f, 5);
            const float tone = g.f();
            const vec3 col = tone < 0.33f ? vec3(0.8f, 0.55f, 0.4f) : tone < 0.66f ? vec3(0.55f, 0.65f, 0.8f) : vec3(0.85f, 0.82f, 0.72f);
            lit({px, -31.5f + h, pz}, {w, h, w}, col, M_PANEL, 3, false);
        }
    // where the three boards stand
    m.mark("missions", {C, 1.55f, C - 6.5f}, 0);
    m.mark("upgrades", {C - 6.5f, 1.55f, C}, 1.5707963f);
    m.mark("heroes", {C + 6.5f, 1.55f, C}, -1.5707963f);
    for (const vec3& p : {vec3(C, 0, C - 6.6f), vec3(C - 6.6f, 0, C), vec3(C + 6.6f, 0, C)}) lit(p + vec3(0, 0.2f, 0), {0.35f, 0.2f, 0.35f}, {0.4f, 0.45f, 0.55f}, M_METAL, 1, true);
    for (int i = 0; i < 4; ++i) lit({C - 3.75f + i * 2.5f, 0.15f, C + 6.8f}, {0.55f, 0.15f, 0.55f}, {0.75f, 0.77f, 0.82f}, M_METAL, 1, true);   // the heroes stand here
    m.mark("spawn", {C, 0, C}, 0);
    for (const float x : {C - 6, C + 6}) for (const float z : {C - 6, C + 6}) m.lampAt({x, 4.5f, z}, {1.0f, 0.95f, 0.85f}, 2.2f, 16);   // for the apes
    m.finish();
}
}  // namespace planets
