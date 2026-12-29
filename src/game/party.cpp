#include "game/party.h"

#include <algorithm>
#include <cmath>

#include "game/dress.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
#define MORE(name) void build##name(Map&); More* make##name();
MORE(Chess) MORE(Airways) MORE(Portal) MORE(Knuckles) MORE(Glitch) MORE(Slice) MORE(Hush) MORE(Spirit)
MORE(Battery) MORE(Stones) MORE(Underroot) MORE(Grumble) MORE(Splat) MORE(Isles) MORE(Porch) MORE(Plop)
#undef MORE
#define MORE(file, name) {file, build##name, make##name}
const MoreGame kMoreGame[kMore] = {
    MORE("chess", Chess), MORE("airways", Airways), MORE("portal", Portal), MORE("knuckles", Knuckles), MORE("glitch", Glitch), MORE("slice", Slice), MORE("hush", Hush), MORE("spirit", Spirit),
    MORE("battery", Battery), MORE("stones", Stones), MORE("underroot", Underroot), MORE("grumble", Grumble), MORE("splat", Splat), MORE("isles", Isles), MORE("porch", Porch), MORE("plop", Plop)};
#undef MORE

glm::quat gripFor(const vec3& dir) {
    const vec3 from = glm::normalize(vec3(0, -0.35f, -1)), to = glm::normalize(dir);
    const float d = glm::dot(from, to);
    if (d < -0.9999f) return glm::quat(0, 0, 1, 0);
    const vec3 a = glm::cross(from, to);
    return glm::normalize(glm::quat(1 + d, a.x, a.y, a.z));
}

// ---------------------------------------------------------------------------------------------- winning and losing
void More::win(Ctx& c, const std::string& title, int coins, int score, bool more) {
    phase = 1;
    overT = 0;
    ++c.save->moreWins[id];
    c.save->moreBest[id] = more || !c.save->moreBest[id] ? std::max(c.save->moreBest[id], score) : std::min(c.save->moreBest[id], score);
    c.coins(coins);
    c.banner(title, "+" + std::to_string(coins) + " COINS", 6.5f, {1.0f, 0.86f, 0.25f});
    c.sound(SND_LEVELUP);
    c.sound(SND_QUEST);
}
void More::lose(Ctx& c, const std::string& title, const std::string& sub) {
    phase = 2;
    overT = 0;
    c.saveWanted = true;
    c.banner(title, sub, 6.5f, {1.0f, 0.35f, 0.3f});
    c.sound(SND_BUZZ, 1, 0.6f);
}
bool More::over(Ctx& c, const Map& m, float wait) {
    for (float& k : tapT) k = std::max(0.0f, k - c.dt);
    if (!phase) return false;
    if ((overT += c.dt) > wait) {
        c.teleport(m.marker("spawn")->pos);
        enter(c, m);
    }
    return true;
}
bool More::click(Ctx& c, int h) {
    const bool now = c.hands[h].shooting(), hit = now && !was[h];
    was[h] = now;
    return hit;
}
int More::slapped(Ctx& c, const vec3& at, float r, float speed) {
    for (int h = 0; h < 2; ++h) {
        const HandIn& g = c.hands[h];
        const vec3 tip = g.pos + aimOf(g) * 0.07f;
        if (!g.active || tapT[h] > 0 || glm::length(g.vel) < speed || std::min(glm::length(tip - at), glm::length(g.pos - at)) > r) continue;
        tapT[h] = 0.35f;
        c.buzz(h, 0.7f);
        return h;
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------- places
void outdoors(Map& m, const std::string& name, const std::string& file, float size, uint32_t seed) {
    m.name = name;
    m.lightFile = file + ".olv";
    m.rng = Rng(seed);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room(name, 0, 0, size, size, 8, s, true);
    m.shell();
    boundary(m.b, 0, 0, size, size, 12);
}
void lamps(Map& m, float size, const vec3& col, float power) {
    const int n = std::max(1, (int)std::round(size / 13));
    for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) m.lampAt({(i + 0.5f) * size / n, 6, (j + 0.5f) * size / n}, col, power, 18);
}
void slab(Builder& b, float x0, float z0, float x1, float z1, float y, const vec3& col, float glow) {
    b.quad({x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, paint(col, glow));
}
void tree(Builder& b, const vec3& at, float h, const vec3& leaf, uint32_t seed) {
    Rng g(seed);
    b.cyl(at, at + Y * (h * 0.6f), h * 0.06f, h * 0.04f, 7, Mat(M_WOOD, {0.55f, 0.38f, 0.24f}, 0, 1, 1.4f), false);
    for (int i = 0; i < 4; ++i) {
        const float a = g.range(0, 6.28f), r = i ? h * 0.18f : 0, y = h * g.range(0.62f, 0.92f), k = h * g.range(0.17f, 0.25f), shade = g.range(0.82f, 1.15f);
        b.sphere(at + vec3(std::cos(a) * r, y, std::sin(a) * r), {k, k * 0.85f, k}, paint(leaf * shade, 1.7f), 6, 9);
    }
}
void clouds(Builder& b, const vec3& eye, float t, const vec3& col, int n, float y) {
    for (int i = 0; i < n; ++i) for (int k = 0; k < 4; ++k) {
        const float a = i * 6.283f / n + t * 0.003f;
        b.sphere(eye + vec3(std::sin(a) * 118 + (k - 1.5f) * 7 * std::cos(a), y + 9 * (i % 3) + 2.5f * (k % 2), std::cos(a) * 118 - (k - 1.5f) * 7 * std::sin(a)), {8, 4.5f, 8}, paint(col), 6, 9);
    }
}
void inkedBox(Builder& b, const vec3& c, const vec3& h, const vec3& col, float w, bool solid) {
    block(b, c, h, col, M_PLAIN, 1, solid);
    const Mat k = paint({0.06f, 0.05f, 0.09f}, 2.0f);
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) {
        b.box(c + vec3(0, i * h.y, j * h.z), {h.x + w, w, w}, k, 0);
        b.box(c + vec3(i * h.x, 0, j * h.z), {w, h.y + w, w}, k, 0);
        b.box(c + vec3(i * h.x, j * h.y, 0), {w, w, h.z + w}, k, 0);
    }
}
void bar(Builder& b, const vec3& viewer, const vec3& at, float w, float h, float k, const vec3& col) {
    const vec3 to = glm::normalize(flat(viewer - at) + vec3(0, 0, 0.001f)), side = glm::cross(Y, to), v = Y * (h / 2), l = at - side * (w / 2);
    b.quad(l - side * h * 0.2f - v * 1.4f, l + side * (w + h * 0.2f) - v * 1.4f, l + side * (w + h * 0.2f) + v * 1.4f, l - side * h * 0.2f + v * 1.4f, paint({0.06f, 0.04f, 0.06f}));
    k = std::clamp(k, 0.0f, 1.0f);
    b.quad(l + to * 0.006f - v, l + to * 0.006f + side * (w * k) - v, l + to * 0.006f + side * (w * k) + v, l + to * 0.006f + v, paint(col, 2.8f));
}
void blaster(Builder& b, const HandIn& h, const vec3& col, float kick) {
    if (!h.active) return;
    const vec3 f = aimOf(h), up0 = h.up(), s = glm::normalize(glm::cross(f, glm::length(glm::cross(f, up0)) > 0.1f ? up0 : Y)), u = glm::cross(s, f), p = h.pos + f * (0.05f - 0.04f * kick) + u * 0.03f;
    b.cyl(p - f * 0.05f, p + f * 0.15f, 0.030f, 0.026f, 10, paint(col, 2.2f));
    b.cyl(p + f * 0.15f, p + f * 0.21f, 0.016f, 0.024f, 10, paint({0.2f, 0.2f, 0.26f}, 2));
    b.sphere(p + u * 0.035f, {0.026f, 0.026f, 0.026f}, Glow(glm::mix(col, vec3(1), 0.3f), 3.2f), 6, 9);
    b.torus(p + f * 0.08f, f, 0.034f, 0.006f, 14, 5, paint({0.95f, 0.9f, 0.8f}, 2.2f));
    if (kick > 0.5f) b.sphere(p + f * 0.24f, vec3(0.03f * kick), Glow(vec3(1, 0.95f, 0.7f), 6), 5, 8);
}
void redEdge(Builder& b, const Ctx& c, float k, const vec3& col) {
    if (k <= 0) return;
    b.decal(c.head + c.forward() * 0.2f, -c.forward(), c.look * Y, 0.9f, 0.9f, D_EDGE, col, std::min(1.0f, k), 2);
}
void stroll(ApeLook& q, float phase, float k) {
    const vec3 fw = dirOf(q.yaw), lf = glm::cross(Y, fw);
    for (int h = 0; h < 2; ++h) {
        const float a = phase + h * 3.14159f;
        q.arm[h] = true;
        q.hand[h] = q.pos + lf * ((h ? -0.32f : 0.32f) * q.scale) + fw * ((0.36f + 0.24f * k * std::sin(a)) * q.scale) + Y * ((0.10f + 0.20f * k * std::max(0.0f, std::cos(a))) * q.scale);
    }
    q.bob += 0.03f * k * std::sin(phase * 2) * q.scale;
}

// ---------------------------------------------------------------------------------------------- a fight
Foe& Brawl::add(const Map& m, const vec3& at, float hp, float scale) {
    Foe f;
    f.id = nextId++;
    f.w.pos = f.home = flat(m.nav.nearest(flat(at)));
    f.hp = f.full = hp;
    f.scale = scale;
    f.reach = 0.55f + 0.42f * scale;
    f.phase = f.id * 1.7f;
    f.fur = f.id % kFurs;
    f.think = 0.1f * (f.id % 7);
    foes.push_back(f);
    return foes.back();
}
int Brawl::alive(int team) const { int n = 0; for (const Foe& f : foes) n += f.hp > 0 && f.back <= 0 && (team < 0 || f.team == team); return n; }
void Brawl::sparks(Ctx& c, const vec3& at, const vec3& col, int n, float speed) {
    for (int i = 0; i < n && fx.size() < 260; ++i) { const vec3 u = c.rng->unit(); const float v = c.rng->range(0.4f, 1.2f) * speed, life = c.rng->range(0.35f, 0.7f); fx.push_back({at, u * v + Y * (0.6f * speed), life, life, c.rng->range(0.02f, 0.05f), col, 0}); }
}
void Brawl::hurt(Ctx& c, Foe& f, float dmg, const vec3& from, int by, float push) {
    if (f.hp <= 0 || f.back > 0) return;
    f.hp -= dmg;
    f.hitT = 0.14f;
    f.by = by;
    f.leash = 0;
    const vec3 d = flat(f.w.pos - from);
    if (!f.boss) f.push += (glm::length(d) > 0.01f ? glm::normalize(d) : Z) * push;
    if (push > 1.5f && !f.boss) f.wind = 0;
    if (f.hp > 0) return;
    felled.push_back(f.id);
    if (by < 0) ++kills;
    for (Foe& o : foes) if (o.id == by) ++o.score;
    sparks(c, f.mid(), f.col, 14, 3);
    fx.push_back({f.mid(), {}, 0.5f, 0.5f, 1.1f * f.scale, f.col, 2});
    c.soundAt(SND_POP, f.mid(), 0.9f, 0.7f);
    f.back = respawn > 0 && !f.boss ? respawn : 0;
}
void Brawl::hurtMe(Ctx& c, float dmg, int by) {
    if (shield > 0 || hp <= 0) return;
    hp = std::max(0.0f, hp - dmg);
    hurtT = 0.6f;
    calm = 0;
    lastHit = by;
    c.sound(SND_HIT, 0.8f, 1.1f);
    c.buzz(-1, 0.7f);
}
bool Brawl::slap(Ctx& c, float power) {
    bool any = false;
    for (int h = 0; h < 2; ++h) {
        slapT[h] = std::max(0.0f, slapT[h] - c.dt);
        const HandIn& g = c.hands[h];
        const float v = glm::length(g.vel);
        if (!g.active || slapT[h] > 0 || v < 1.2f) continue;
        for (Foe& f : foes) {
            if (f.team == 0 || f.hp <= 0 || f.back > 0) continue;
            const vec3 d = g.pos - f.mid();
            if (std::hypot(d.x, d.z) > 0.34f * f.scale + 0.16f || std::fabs(d.y) > 0.62f * f.scale + 0.15f) continue;
            slapT[h] = 0.28f;
            hurt(c, f, power * std::clamp(v / 2.6f, 0.5f, 1.6f), c.head, -1, 2.4f);
            sparks(c, g.pos, {1.0f, 0.9f, 0.4f}, 5);
            c.soundAt(SND_SLAP, g.pos, 1, 0.9f);
            c.buzz(h, 0.9f);
            any = true;
            break;
        }
    }
    return any;
}
void Brawl::shoot(Ctx& c, int hand, float speed, float dmg, float size, const vec3& col, float blast) {
    const vec3 d = aimOf(c.hands[hand]);
    bolts.push_back({c.hands[hand].pos + d * 0.22f, d * speed, 3, dmg, size, -1, 0, col, blast});
    c.buzz(hand, 0.4f);
}
void Brawl::blast(Ctx& c, const vec3& at, float r, float dmg, const vec3& col, int by, int team) {
    for (Foe& f : foes) if (f.team != team && glm::length(f.mid() - at) < r + 0.4f * f.scale) hurt(c, f, dmg, at, by, 4);
    if (team != 0 && glm::length(c.head - at) < r) hurtMe(c, dmg, by);
    fx.push_back({at, {}, 0.45f, 0.45f, r * 1.6f, col, 2});
    ring(at, col, r);
    sparks(c, at, col, 12, 3);
    c.soundAt(SND_THUD, at, 0.9f, 1.2f);
}
int Brawl::aimed(const Ctx& c, int hand, float range, float cone) const {
    const vec3 o = c.hands[hand].pos, d = aimOf(c.hands[hand]);
    int best = -1;
    float top = cone;
    for (int i = 0; i < (int)foes.size(); ++i) {
        const Foe& f = foes[i];
        if (f.team == 0 || f.hp <= 0 || f.back > 0) continue;
        const vec3 q = f.mid() - o;
        const float l = glm::length(q);
        if (l > range || l < 0.01f) continue;
        const float k = glm::dot(q / l, d);
        if (k > top) { top = k; best = i; }
    }
    return best;
}
void Brawl::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    hurtT = std::max(0.0f, hurtT - dt);
    frozen = std::max(0.0f, frozen - dt);
    shield = std::max(0.0f, shield - dt);
    if ((calm += dt) > 4 && hp > 0) hp = std::min(full, hp + heal * dt);
    const vec3 me = flat(c.head);
    for (size_t i = 0; i < foes.size(); ++i) {
        Foe& f = foes[i];
        f.hitT = std::max(0.0f, f.hitT - dt);
        if (f.back > 0) {
            if ((f.back -= dt) <= 0) { f.back = 0; f.hp = f.full; f.wind = 0; f.stun = 1; f.w = Walker(); f.w.pos = flat(m.nav.random(*c.rng)); }
            continue;
        }
        if (f.hp <= 0) continue;
        // knocked about, but never into a wall
        if (glm::length(f.push) > 0.05f) {
            const vec3 to = f.w.pos + f.push * dt;
            if (m.nav.walkable(to)) f.w.pos = to; else f.push = vec3(0);
            f.push *= std::exp(-5 * dt);
            f.w.path.clear();
        }
        f.slow = std::max(0.0f, f.slow - dt);
        if ((f.stun -= dt) > 0 || frozen > 0) continue;
        f.stun = 0;
        const float pace = f.slow > 0 ? 0.45f : 1.0f;
        // the nearest one who is not a friend
        int whom = -2;
        float d = 1e9f;
        vec3 at = me, eye = c.head;
        if (f.team != 0 && hp > 0) { d = xzDist(me, f.w.pos); whom = -1; }
        for (const Foe& o : foes) if (o.team != f.team && o.hp > 0 && o.back <= 0) { const float q = xzDist(o.w.pos, f.w.pos); if (q < d) { d = q; whom = o.id; at = o.w.pos; eye = o.mid(); } }
        if (whom == -2) { f.w.look = dirOf(f.w.yaw); continue; }
        if (f.leash > 0) { if (d > f.leash) continue; f.leash = 0; }
        f.cool -= dt * pace;
        const float want = yawOf(flatDir(f.w.pos, at));
        const bool high = whom == -1 && c.head.y > 1.35f + f.scale * 0.5f, far = f.ranged || high;
        if (f.wind > 0) {   // the blow is on its way: step back now
            f.wind -= dt * pace;
            f.w.yaw += std::clamp(std::remainder(want - f.w.yaw, 6.2831853f), -5 * dt, 5 * dt);
            if (f.wind <= 0) {
                f.wind = 0;
                f.cool = f.every * c.rng->range(0.8f, 1.3f);
                if (far) {
                    const vec3 o = f.mid() + dirOf(f.w.yaw) * (0.45f * f.scale);
                    const float ax = c.rng->range(-1, 1), ay = c.rng->range(-1, 1);
                    const vec3 aim = glm::normalize(eye - o + (glm::cross(Y, dirOf(want)) * ax + Y * (ay * 0.5f)) * (0.07f * d));
                    bolts.push_back({o, aim * 6.5f, 3, f.dmg, 0.07f * std::sqrt(f.scale), f.id, f.team, f.col, 0});
                    c.soundAt(SND_ROPE, o, 0.4f, 1.6f);
                } else if (d < f.reach + 0.25f) {
                    if (whom == -1) hurtMe(c, f.dmg, f.id);
                    else for (Foe& o : foes) if (o.id == whom) { hurt(c, o, f.dmg, f.w.pos, f.id, 2); break; }
                    c.soundAt(SND_SLAP, at + Y * 0.5f, 0.6f, 0.8f);
                }
            }
            continue;
        }
        const bool sight = far && !m.bakeWorld.blocked(f.mid(), eye);
        if (far ? sight && d < 11 : d < f.reach) {
            if (f.cool <= 0) { f.wind = far ? 0.35f : 0.5f; continue; }
            f.w.yaw += std::clamp(std::remainder(want - f.w.yaw, 6.2831853f), -6 * dt, 6 * dt);
            if (!far || d < 7) {   // circle round, so as not to stand there
                const vec3 side = glm::cross(Y, dirOf(want)) * ((f.id & 1) ? 1.0f : -1.0f), to = f.w.pos + side * (f.speed * 0.45f * pace * dt);
                if (far && m.nav.walkable(to)) { f.w.pos = to; f.phase += 5 * dt; }
                f.w.path.clear();
                continue;
            }
        }
        if ((f.think -= dt) < 0 || f.w.done()) { f.think = c.rng->range(0.5f, 0.9f); f.w.route(m, at); }
        f.w.step(dt, f.speed * pace, 7);
        f.phase += f.speed * pace * 5.5f * dt / std::max(0.7f, f.scale);
    }
    for (size_t i = 0; i < foes.size(); ++i) for (size_t j = i + 1; j < foes.size(); ++j) {   // nobody stands in anybody
        Foe &a = foes[i], &b = foes[j];
        if (a.hp <= 0 || b.hp <= 0) continue;
        const float d = xzDist(a.w.pos, b.w.pos), need = 0.32f * (a.scale + b.scale);
        if (d > need || d < 1e-4f) continue;
        const vec3 q = flat(b.w.pos - a.w.pos) / d * ((need - d) * 0.5f);
        if (m.nav.walkable(a.w.pos - q)) a.w.pos -= q;
        if (m.nav.walkable(b.w.pos + q)) b.w.pos += q;
    }
    for (size_t i = 0; i < bolts.size();) {
        Bolt& q = bolts[i];
        if (frozen > 0 && q.team != 0) { ++i; continue; }
        const vec3 old = q.pos, step = q.vel * dt;
        const float len = glm::length(step);
        CastHit h;
        bool gone = (q.life -= dt) <= 0;
        if (len > 1e-5f && m.bakeWorld.raycast(old, step / len, len + q.size, h)) gone = true;
        q.pos += step;
        bool struck = false;
        auto near = [&](const vec3& p, float r) { const float k = len > 1e-5f ? std::clamp(glm::dot(p - old, step) / (len * len), 0.0f, 1.0f) : 0; return glm::length(p - old - step * k) < r + q.size; };
        for (Foe& f : foes) if (!struck && f.team != q.team && f.hp > 0 && f.back <= 0 && (near(f.mid(), 0.36f * f.scale) || near(f.mid() + Y * (0.42f * f.scale), 0.24f * f.scale))) {
            struck = true;
            if (q.blast <= 0) hurt(c, f, q.dmg, old, q.by, 1.2f);
        }
        if (!struck && q.team != 0 && (near(c.head, 0.17f) || near(c.head - Y * 0.25f, 0.17f))) { struck = true; if (q.blast <= 0) hurtMe(c, q.dmg, q.by); }
        if (!struck && !gone) { ++i; continue; }
        const Bolt e = q;
        q = bolts.back();
        bolts.pop_back();
        if (e.blast > 0) blast(c, e.pos, e.blast, e.dmg, e.col, e.by, e.team);
        else { sparks(c, e.pos, e.col, 6); fx.push_back({e.pos, {}, 0.25f, 0.25f, e.size * 5, e.col, 2}); }
    }
    for (size_t i = 0; i < fx.size();) {
        Fx& q = fx[i];
        if (q.kind == 0) { q.vel.y -= 6 * dt; q.pos += q.vel * dt; if (q.pos.y < 0.03f) { q.pos.y = 0.03f; q.vel = vec3(0); } }
        if ((q.life -= dt) <= 0) { q = fx.back(); fx.pop_back(); } else ++i;
    }
    foes.erase(std::remove_if(foes.begin(), foes.end(), [](const Foe& f) { return f.hp <= 0 && f.back <= 0; }), foes.end());
    fell.swap(felled);
    felled.clear();
}
static void jelly(Builder& b, const Foe& f, const vec3& viewer, float t) {   // three eyes, no manners
    const float k = f.scale, hop = std::fabs(std::sin(f.phase)), sy = 0.85f + 0.25f * hop;
    const vec3 p = f.w.pos + Y * (f.y + 0.18f * hop * k), fw = dirOf(f.w.yaw), lf = glm::cross(Y, fw), col = f.hitT > 0 ? vec3(1) : f.col;
    b.sphere(p + Y * (0.42f * k * sy), vec3(0.40f / std::sqrt(sy), 0.44f * sy, 0.40f / std::sqrt(sy)) * k, paint(col, f.hitT > 0 ? 4.0f : 2.2f), 9, 14);
    b.sphere(p + Y * (0.12f * k), vec3(0.47f, 0.13f, 0.47f) * k, paint(col * 0.75f, 2.1f), 5, 14);
    for (int e = -1; e <= 1; ++e) {
        const vec3 s = p + Y * ((0.72f + (e ? 0 : 0.10f)) * k * sy) + lf * (0.19f * e * k) + fw * (0.12f * k), q = s + Y * (0.20f * k) + lf * (0.05f * e * k);
        b.cyl(s, q, 0.035f * k, 0.03f * k, 6, paint(col * 0.9f, 2.1f), false);
        b.sphere(q, vec3(0.095f * k), paint({1, 1, 1}), 6, 9);
        b.sphere(q + glm::normalize(viewer - q) * (0.062f * k), vec3(0.052f * k), paint({0.05f, 0.03f, 0.08f}, 2), 5, 7);
    }
    b.sphere(p + Y * (0.40f * k * sy) + fw * (0.36f * k), vec3(0.15f, 0.06f + (f.wind > 0 ? 0.08f : 0.02f * std::sin(t * 6)), 0.07f) * k, paint({0.20f, 0.04f, 0.12f}, 2), 5, 9);
}
void Brawl::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b, bool bars) const {
    for (const Foe& f : foes) {
        if (f.hp <= 0 || f.back > 0) continue;
        if (f.kind == 1) jelly(b, f, c.head, c.time);
        else if (f.kind != 3) {
            ApeLook q;
            q.pos = f.w.pos + Y * f.y;
            q.yaw = f.w.yaw;
            q.scale = f.scale;
            q.fur = f.fur;
            q.hat = f.hat;
            q.tint = f.hitT > 0 ? vec3(9) : f.slow > 0 ? f.tint * vec3(0.5f, 0.9f, 1.8f) : f.tint;
            stroll(q, f.phase, f.w.done() ? 0.25f : 1.0f);
            const vec3 fw = dirOf(f.w.yaw), lf = glm::cross(Y, fw);
            if (f.wind > 0) { q.hand[1] = q.pos + Y * ((1.15f + 0.1f * std::sin(c.time * 40)) * f.scale) - lf * (0.30f * f.scale) - fw * (0.08f * f.scale); b.sphere(q.hand[1] + Y * 0.1f, vec3(0.07f * f.scale), Glow(f.col, 4), 5, 8); }
            else if (f.cool > f.every * 0.72f && f.cool < f.every * 1.0f && !f.ranged) q.hand[1] = q.pos + fw * (0.85f * f.scale) + Y * (0.55f * f.scale);
            if (f.stun > 0) q.turn = 0.6f * std::sin(c.time * 8);
            ape(s, b, m, c.time, q);
            if (f.kind == 2) for (int i = 0; i < 5; ++i) { const float a = i * 1.2566f + c.time; b.rock(f.mid() + vec3(std::cos(a), 0.3f * std::sin(a * 2), std::sin(a)) * (0.62f * f.scale), vec3(0.09f * f.scale), 40 + i, paint(f.col, 2)); }
        }
        if (f.stun > 0) for (int i = 0; i < 3; ++i) { const float a = c.time * 5 + i * 2.09f; b.sphere(f.w.pos + Y * (f.y + 1.45f * f.scale) + vec3(std::cos(a), 0, std::sin(a)) * (0.25f * f.scale), vec3(0.03f), Glow({1, 0.9f, 0.3f}, 4), 4, 6); }
        const vec3 top = f.w.pos + Y * (f.y + 1.42f * f.scale + 0.12f);
        if (bars && (f.hp < f.full || f.boss)) bar(b, c.head, top, 0.55f * f.scale, 0.05f * std::sqrt(f.scale), f.hp / f.full, f.team == 0 ? vec3(0.3f, 0.8f, 1.0f) : f.col);
        if (!f.name.empty()) sign(b, c.head, top + Y * (0.09f + 0.05f * f.scale), f.name, 0.075f * std::sqrt(f.scale), f.team == 0 ? vec3(0.5f, 0.85f, 1.0f) : f.col, 1.4f);
        b.decal(f.w.pos + Y * 0.03f, Y, Z, f.scale, f.scale, D_SHADOW, vec3(0), 0.4f, 2);
    }
    for (const Bolt& q : bolts) {
        const float v = glm::length(q.vel);
        b.sphere(q.pos, vec3(q.size), Glow(q.col, 4), 6, 9);
        if (v > 0.1f) b.cyl(q.pos, q.pos - q.vel / v * std::min(0.9f, v * 0.06f), q.size * 0.8f, 0.002f, 6, Glow(q.col, 2.5f), false);
        b.billboard(q.pos, c.head, q.size * 6, D_SOFT, q.col, 0.5f, 3);
    }
    for (const Fx& q : fx) {
        const float k = 1 - q.life / q.full;
        if (q.kind == 0) b.box(q.pos, vec3(q.size * (1 - k)), Glow(q.col, 3), 0);
        else if (q.kind == 1) b.torus(q.pos, Y, 0.1f + q.size * k, 0.03f * (1 - k) + 0.002f, 32, 5, Glow(q.col, 4));
        else b.billboard(q.pos, c.head, q.size * (0.5f + k), D_SOFT, q.col, 0.8f * (1 - k), 3);
    }
    redEdge(b, c, std::max(hurtT * 1.2f, hp > 0 && hp < full * 0.3f ? 0.35f + 0.15f * std::sin(c.time * 6) : 0.0f));
}
void Brawl::bot(Ctx& c, const Map& m, float speed) const {
    const Foe* t = nullptr;
    for (const Foe& f : foes) if (f.team != 0 && f.hp > 0 && f.back <= 0 && (!t || xzDist(f.w.pos, c.head) < xzDist(t->w.pos, c.head))) t = &f;
    for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.pos = c.head - Y * 0.3f; h.trigger = 0; h.squeeze = 0; }
    if (!t) return;
    const float want = t->reach * 0.75f;
    // in for a slap, out of the way when the arm goes up
    vec3 d = flat(t->w.pos - c.head);
    const float l = std::max(0.01f, glm::length(d)), go = t->wind > 0 && t->wind < 0.35f && !t->ranged ? -speed : l > want ? speed : 0;
    d /= l;
    const vec3 to = c.head + d * (go * c.dt);
    if (l <= 2 && m.nav.walkable(to)) c.head = to;
    else if (go >= 0) {   // far off, or something in between: on the ways of the map
        if (xzDist(legs.pos, c.head) > 0.5f || xzDist(legs.goal, t->w.pos) > 1.0f || legs.done()) { legs.pos = m.nav.nearest(flat(c.head)); legs.route(m, t->w.pos); }
        legs.step(c.dt, speed, 9);
        c.head = legs.pos;
    }
    c.head.y = 0.6f;
    for (int h = 0; h < 2; ++h) {
        c.hands[h].rot = gripFor(t->mid() - c.hands[h].pos);
        if (l < want + 0.4f && std::fmod(c.time + h * 0.3f, 0.6f) < 0.1f) { c.hands[h].pos = t->mid(); c.hands[h].vel = d * 2.8f; }
    }
}

// ---------------------------------------------------------------------------------------------- hide and seek
float handNoise(const Ctx& c, float& cool) {
    float loud = 0;
    cool -= c.dt;
    if (cool > 0) return 0;
    for (const HandIn& h : c.hands) if (h.active && h.pos.y < 0.32f) loud = std::max(loud, (glm::length(h.vel) - 1.1f) * 3.2f);   // near the floor and fast: a slap
    if (loud <= 0) return 0;
    cool = 0.25f;
    return std::min(loud, 14.0f);
}
void Seeker::hear(Ctx& c, const Map& m, const vec3& at, float loud) {
    if (stun > 0 || loud * ears < xzDist(at, w.pos)) return;
    heard = at;
    wait = 0;
    lost = std::max(lost, 5.0f);
    if (!hunting) c.soundAt(SND_GROWL, w.pos + Y, 0.8f, 1.3f);
    w.route(m, at);
}
bool Seeker::update(Ctx& c, const Map& m, bool hidden) {
    const float dt = c.dt;
    if ((stun -= dt) > 0) { sees = hunting = false; return false; }
    stun = 0;
    const vec3 eye = w.pos + Y * 1.1f;
    near = glm::length(c.head - eye);
    const vec3 to = (c.head - eye) / std::max(0.01f, near);
    sees = !hidden && near < eyes && (glm::dot(flatDir(w.pos, c.head), dirOf(w.yaw)) > 0.25f || near < 1.3f) && !m.bakeWorld.blocked(eye, c.head - to * 0.05f);
    if (sees) {
        if (!hunting) { hunting = true; c.soundAt(SND_SHRIEK, eye, 0.7f, 0.9f); c.buzz(-1, 0.5f); }
        lost = 4;
        heard = flat(c.head);
        if (xzDist(w.goal, c.head) > 0.5f || w.done()) w.route(m, heard);
    } else if ((lost -= dt) <= 0) { lost = 0; hunting = false; }
    if (w.done()) {
        if ((wait -= dt) <= 0) {   // somewhere else, more often than not towards you
            wait = hunting ? 0.3f : c.rng->range(0.6f, 2.0f);
            const vec3 r = m.nav.random(*c.rng);
            w.route(m, c.rng->chance(0.4f) ? m.nav.nearest(flat(c.head) * 0.6f + r * 0.4f) : r);
        } else w.yaw += std::sin(c.time * 1.7f) * 1.3f * dt;
    } else {
        const float v = hunting ? run : lost > 0 ? (speed + run) / 2 : speed;
        w.step(dt, v, 6);
        const float old = phase;
        phase += v * 5 * dt;
        if (std::floor(phase / 3.14159f) != std::floor(old / 3.14159f)) c.soundAt(SND_THUD, w.pos, hunting ? 0.55f : 0.32f, 0.9f);
    }
    return !hidden && xzDist(w.pos, c.head) < 0.75f && c.head.y < 2.2f && (sees || near < 1.2f);
}
}  // namespace arcade
