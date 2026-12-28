#include "game/things.h"

#include <glm/gtc/matrix_transform.hpp>

#include "game/props.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

const LootDef kLoot[L_COUNT] = {{"ROCK", 1, 0.075f, 1.0f, 15}, {"BONE", 4, 0.07f, 0.6f, 9}, {"SCRAP GEAR", 9, 0.10f, 1.2f, 18}, {"BATTERY", 14, 0.08f, 0.9f, 13}, {"STUFFED TOY", 12, 0.11f, 0.3f, 3}, {"COIN BAG", 25, 0.09f, 0.8f, 14}, {"SPECIMEN JAR", 34, 0.09f, 0.7f, 17},
                                {"GOLD BAR", 40, 0.09f, 1.8f, 16}, {"RUBY", 60, 0.06f, 0.4f, 9}, {"EMERALD", 80, 0.06f, 0.4f, 9}, {"DIAMOND", 120, 0.065f, 0.4f, 9}, {"GOLDEN APE", 220, 0.12f, 2.2f, 19}};

int rollLoot(int tier, Rng& r) {
    static const float w[4][L_COUNT] = {{30, 10, 18, 14, 14, 9, 3, 2, 0, 0, 0, 0}, {14, 5, 14, 12, 8, 14, 12, 13, 5, 3, 0, 0}, {5, 3, 4, 4, 3, 10, 10, 30, 14, 10, 7, 0}, {0, 0, 0, 0, 0, 5, 3, 34, 18, 16, 20, 4}};
    const float* q = w[std::clamp(tier, 0, 3)];
    float s = 0;
    for (int i = 0; i < L_COUNT; ++i) s += q[i];
    float k = r.f() * s;
    for (int i = 0; i < L_COUNT; ++i) if ((k -= q[i]) < 0) return i;
    return L_ROCK;
}

void drawLoot(Builder& b, int type, float t, uint32_t seed) {
    const Mat gold(M_GOLD, vec3(1), 0.9f, 0.5f), steel(M_METAL, vec3(0.75f), 0.7f, 0.5f);
    Rng r(seed);
    auto gem = [&](const vec3& c, float s) {
        b.gem({0, 0, 0}, 0.055f * s, 0.10f * s, 8, Mat(M_PLAIN, c, 0.35f, 1, 0.55f));
        const float k = 0.5f + 0.5f * std::sin(t * 2.4f + seed % 17);
        b.decal({0, 0, 0}, Y, Z, 0.34f, 0.34f, D_SOFT, c, 0.10f + 0.10f * k, 1);
        b.decal({0, 0, 0}, X, Y, 0.34f, 0.34f, D_SOFT, c, 0.10f + 0.10f * k, 1);
    };
    switch (type) {
    case L_ROCK: b.rock({0, 0, 0}, {0.085f, 0.065f, 0.075f}, seed, Mat(M_ROCK, vec3(0.8f), 0, 0.5f), 1); break;
    case L_BONE:
        b.cyl({-0.09f, 0, 0}, {0.09f, 0, 0}, 0.016f, 0.018f, 8, Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f));
        for (int i = -1; i <= 1; i += 2) for (int k = -1; k <= 1; k += 2) b.sphere({i * 0.1f, k * 0.014f, 0}, vec3(0.024f), Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f), 6, 8);
        break;
    case L_SCRAP: prop::gear(b, 0.10f, steel); break;
    case L_BATTERY:
        b.box({0, 0, 0}, {0.07f, 0.05f, 0.045f}, Mat(M_PLAIN, {0.12f, 0.13f, 0.15f}), 0.01f);
        b.box({0, 0, 0}, {0.071f, 0.022f, 0.046f}, Mat(M_HAZARD, vec3(1), 0, 0.2f), 0.002f);
        for (int i = -1; i <= 1; i += 2) b.cyl({i * 0.04f, 0.05f, 0}, {i * 0.04f, 0.068f, 0}, 0.012f, 0.012f, 8, steel);
        b.box({0.05f, 0.03f, 0.046f}, {0.008f, 0.008f, 0.002f}, Glow({0.3f, 1, 0.4f}, 4), 0.001f);
        break;
    case L_TOY: { auto s = b.at({0, -0.10f, 0}); static const vec3 c[4] = {{0.6f, 0.12f, 0.14f}, {0.35f, 0.3f, 0.55f}, {0.75f, 0.55f, 0.3f}, {0.25f, 0.5f, 0.45f}}; prop::plushie(b, c[seed % 4], 0.26f, r); break; }
    case L_COINS:
        b.lathe({0, -0.08f, 0}, {{0.05f, 0}, {0.085f, 0.03f}, {0.08f, 0.08f}, {0.035f, 0.13f}, {0.05f, 0.165f}, {0, 0.15f}}, 12, Mat(M_FABRIC, {0.55f, 0.4f, 0.2f}, 0, 0.2f));
        b.torus({0, 0.05f, 0}, Y, 0.038f, 0.007f, 12, 5, Mat(M_PLAIN, {0.5f, 0.1f, 0.08f}));
        for (int i = 0; i < 4; ++i) { const float a = i * 1.6f; b.cyl(vec3(std::cos(a) * 0.02f, 0.07f + i * 0.004f, std::sin(a) * 0.02f), vec3(std::cos(a) * 0.022f, 0.078f + i * 0.004f, std::sin(a) * 0.02f), 0.022f, 0.022f, 12, gold); }
        break;
    case L_JAR:
        b.cyl({0, -0.09f, 0}, {0, 0.06f, 0}, 0.055f, 0.055f, 14, Mat(M_PLAIN, {0.2f, 0.75f, 0.35f}, 0.1f, 1, 0.45f));
        b.cyl({0, 0.06f, 0}, {0, 0.09f, 0}, 0.058f, 0.058f, 14, steel);
        b.cyl({0, -0.1f, 0}, {0, -0.085f, 0}, 0.06f, 0.06f, 14, steel);
        b.box({0, -0.01f, 0.055f}, {0.03f, 0.025f, 0.004f}, Mat(M_PLAIN, {0.9f, 0.87f, 0.75f}), 0.002f);
        b.text("04", {0, -0.01f, 0.061f}, X, Y, 0.022f, {0.1f, 0.1f, 0.1f}, 0, 0, true);
        break;
    case L_GOLD: {
        const vec3 lo(0.095f, -0.035f, 0.048f), hi(0.075f, 0.035f, 0.032f);
        for (int i = 0; i < 4; ++i) {
            auto s = b.at({0, 0, 0}, i * 1.5707963f);
            const vec3 l = i % 2 ? vec3(lo.z, lo.y, lo.x) : lo, h = i % 2 ? vec3(hi.z, hi.y, hi.x) : hi;
            b.quad({-l.x, l.y, l.z}, {l.x, l.y, l.z}, {h.x, h.y, h.z}, {-h.x, h.y, h.z}, gold);
        }
        b.quad({-hi.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, -hi.z}, {-hi.x, hi.y, -hi.z}, gold);
        b.quad({-lo.x, lo.y, -lo.z}, {lo.x, lo.y, -lo.z}, {lo.x, lo.y, lo.z}, {-lo.x, lo.y, lo.z}, gold);
        b.text("999.9", {0, hi.y + 0.0015f, 0}, X, -Z, 0.024f, {0.35f, 0.22f, 0.04f}, 0, 0, true);
        break;
    }
    case L_RUBY: gem({1.0f, 0.12f, 0.18f}, 0.95f); break;
    case L_EMERALD: gem({0.15f, 0.95f, 0.35f}, 1.0f); break;
    case L_DIAMOND: gem({0.6f, 0.92f, 1.0f}, 1.15f); break;
    default:   // a small golden ape on a block
        b.box({0, -0.105f, 0}, {0.07f, 0.02f, 0.06f}, Mat(M_WOOD, vec3(0.4f), 0, 0.3f), 0.006f);
        b.sphere({0, 0, 0}, {0.05f, 0.065f, 0.04f}, gold, 8, 12);
        b.sphere({0, 0.085f, 0.008f}, {0.037f, 0.036f, 0.034f}, gold, 7, 10);
        for (int i = -1; i <= 1; i += 2) { b.tube({{i * 0.045f, 0.035f, 0}, {i * 0.085f, -0.02f, 0.01f}, {i * 0.06f, -0.08f, 0.035f}}, 0.017f, 7, gold); b.sphere({i * 0.036f, 0.09f, 0}, vec3(0.012f), gold, 5, 7); b.sphere({i * 0.013f, 0.092f, 0.04f}, vec3(0.006f), Glow({1, 0.2f, 0.1f}, 4), 4, 6); }
        break;
    }
}

void drawHat(Builder& b, int hat, float t) {
    const Mat gold(M_GOLD, vec3(1), 0.9f, 0.5f), steel(M_METAL, vec3(0.8f), 0.7f, 0.5f), black(M_PLAIN, vec3(0.05f));
    switch (hat) {
    case 1:
        b.lathe({0, -0.05f, 0}, {{0.155f, 0}, {0.15f, 0.05f}, {0.115f, 0.10f}, {0.06f, 0.13f}, {0, 0.135f}}, 18, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f));
        b.lathe({0, -0.052f, 0}, {{0.0f, 0.0f}, {0.185f, 0.0f}, {0.185f, 0.012f}, {0.15f, 0.018f}}, 18, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f));
        b.box({0, 0.045f, 0}, {0.018f, 0.045f, 0.12f}, Mat(M_PLAIN, {0.85f, 0.55f, 0.05f}, 0.1f), 0.015f);
        b.box({0, -0.045f, 0.175f}, {0.09f, 0.008f, 0.05f}, Mat(M_PLAIN, {0.95f, 0.65f, 0.08f}, 0.1f), 0.008f);
        break;
    case 2:
        b.cyl({0, -0.03f, 0}, {0, 0.26f, 0}, 0.095f, 0.004f, 18, Mat(M_PLAIN, {0.95f, 0.2f, 0.45f}), false);
        for (int i = 0; i < 3; ++i) b.torus({0, 0.0f + i * 0.075f, 0}, Y, 0.087f - i * 0.024f, 0.008f, 18, 5, Mat(M_PLAIN, i % 2 ? vec3(1, 0.9f, 0.3f) : vec3(0.3f, 0.85f, 1.0f), 0, 1, 0.4f));
        b.sphere({0, 0.265f, 0}, vec3(0.026f), Glow({1, 0.9f, 0.4f}, 1.5f), 6, 8);
        break;
    case 3:
        b.torus({0, -0.10f, 0}, Z, 0.165f, 0.016f, 20, 7, black, 3.1416f);
        for (int i = -1; i <= 1; i += 2) { b.cyl({i * 0.145f, -0.11f, 0}, {i * 0.195f, -0.11f, 0}, 0.062f, 0.055f, 16, black); b.torus({i * 0.196f, -0.11f, 0}, X, 0.04f, 0.006f, 16, 5, Glow({0.2f, 0.8f, 1.0f}, 3)); }
        break;
    case 4:
        b.cyl({0, -0.05f, 0}, {0, 0.05f, 0}, 0.115f, 0.115f, 18, Mat(M_FABRIC, vec3(1), 0, 0.3f), false);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; b.sphere({std::cos(a) * 0.075f, 0.1f, std::sin(a) * 0.075f}, vec3(0.075f, 0.065f, 0.075f), Mat(M_FABRIC, vec3(1), 0, 0.3f), 6, 9); }
        b.sphere({0, 0.13f, 0}, vec3(0.08f), Mat(M_FABRIC, vec3(1), 0, 0.3f), 6, 9);
        break;
    case 5:
        b.lathe({0, -0.04f, 0}, {{0, 0}, {0.2f, 0}, {0.21f, 0.014f}, {0.125f, 0.016f}, {0.12f, 0.12f}, {0.135f, 0.24f}, {0, 0.24f}}, 22, Mat(M_FABRIC, vec3(0.09f), 0, 0.3f));
        b.torus({0, 0.0f, 0}, Y, 0.122f, 0.017f, 20, 6, Mat(M_FABRIC, {0.6f, 0.05f, 0.08f}, 0, 0.3f));
        break;
    case 6:
        b.torus({0, -0.06f, 0}, Y, 0.145f, 0.018f, 20, 6, Mat(M_FABRIC, {0.75f, 0.35f, 0.1f}, 0, 0.3f));
        b.cyl({0, -0.05f, 0.14f}, {0, -0.045f, 0.2f}, 0.05f, 0.058f, 14, steel);
        b.cyl({0, -0.0448f, 0.2f}, {0, -0.0446f, 0.203f}, 0.047f, 0.047f, 14, Glow({1, 0.95f, 0.75f}, 6));
        break;
    case 7: { const float y = 0.13f + 0.012f * std::sin(t * 2.0f); b.torus({0, y, 0}, glm::normalize(vec3(0.08f, 1, -0.12f)), 0.12f, 0.013f, 26, 7, Glow({1.0f, 0.88f, 0.45f}, 4)); b.decal({0, y, 0}, Y, Z, 0.5f, 0.5f, D_SOFT, {1.0f, 0.85f, 0.4f}, 0.25f, 1); break; }
    case 8:
        b.lathe({0, -0.04f, 0}, {{0.115f, 0}, {0.125f, 0.03f}, {0.128f, 0.07f}}, 20, gold);
        b.lathe({0, -0.04f, 0}, {{0.12f, 0.07f}, {0.115f, 0.03f}, {0.107f, 0}}, 20, gold);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.0472f; const vec3 d(std::sin(a), 0, std::cos(a)); auto s = b.at(d * 0.122f, a); b.cyl({0, 0.02f, 0}, {0, 0.115f, 0.004f}, 0.03f, 0.004f, 5, gold); b.sphere({0, 0.12f, 0.004f}, vec3(0.012f), gold, 5, 7); b.gem({0, -0.005f, 0.01f}, 0.015f, 0.026f, 6, Glow(i % 2 ? vec3(1, 0.1f, 0.2f) : vec3(0.2f, 0.6f, 1.0f), 0.8f)); }
        break;
    case 9:
        b.torus({0, -0.09f, 0}, Z, 0.155f, 0.012f, 20, 6, black, 3.1416f);
        for (int i = -1; i <= 1; i += 2) { b.sphere({i * 0.115f, 0.07f, 0}, {0.062f, 0.066f, 0.03f}, Mat(M_FABRIC, {0.55f, 0.08f, 0.1f}, 0, 0.2f), 8, 12); b.sphere({i * 0.115f, 0.068f, 0.016f}, {0.036f, 0.04f, 0.02f}, Mat(M_FABRIC, {0.8f, 0.45f, 0.4f}, 0, 0.2f), 6, 9); }
        break;
    default: break;
    }
}

// ---------------------------------------------------------------------------------------------- items
void Items::fill(const Map& m, Rng& r) {
    list.clear();
    for (size_t i = 0; i < m.loot.size(); ++i) {
        if (!r.chance(0.85f)) continue;
        Item it;
        it.type = rollLoot(m.loot[i].tier, r);
        it.pos = m.loot[i].pos + vec3(0, kLoot[it.type].radius + 0.02f, 0);
        it.rot = glm::angleAxis(r.range(0, 6.28f), Y);
        it.spot = (int)i;
        it.seed = r.next() | 1u;
        it.room = m.roomAt(it.pos);
        it.rest = false;
        list.push_back(it);
    }
}
// one step of a ball that bounces and rolls; returns the speed it hit something with (0 = it did not)
static float ballStep(float dt, const CollisionWorld& w, vec3& pos, vec3& vel, float r, float bounce, bool& rest) {
    vel.y -= 9.8f * dt;
    float hitSpeed = 0;
    vec3 move = vel * dt;
    for (int i = 0; i < 3; ++i) {
        const float l = glm::length(move);
        if (l < 1e-6f) break;
        CastHit h;
        if (!w.sphereCast(pos, r, move / l, l, h)) { pos += move; break; }
        pos += move / l * std::max(0.0f, h.distance - 0.002f);
        const float vn = glm::dot(vel, h.normal);
        hitSpeed = std::max(hitSpeed, -vn);
        vel -= h.normal * vn * (1 + (vn < -0.8f ? bounce : 0.0f));
        vel -= (vel - h.normal * glm::dot(vel, h.normal)) * std::min(1.0f, 0.10f + dt * 6);
        move = move * (1 - h.distance / l);
        move -= h.normal * glm::dot(move, h.normal);
        if (h.normal.y > 0.6f && glm::length(vel) < 0.25f) { rest = true; vel = vec3(0); break; }
    }
    vec3 push;
    if (w.depenetrate(pos, r * 0.95f, push)) pos += push;
    return hitSpeed;
}
void Items::update(float dt, const CollisionWorld& w, const Map& m, std::vector<Bang>& bangs) {
    for (size_t i = 0; i < list.size(); ++i) {
        Item& it = list[i];
        if (it.held >= 0 || it.rest) continue;
        const float hit = ballStep(dt, w, it.pos, it.vel, kLoot[it.type].radius, 0.35f, it.rest);
        if (hit > 1.0f && it.thrown) bangs.push_back({it.pos, kLoot[it.type].noise * std::min(1.4f, 0.35f + hit * 0.16f)});
        if (it.rest) it.thrown = false;
        const float s = glm::length(it.spin);
        if (s > 1e-3f) { it.rot = glm::normalize(glm::angleAxis(s * dt, it.spin / s) * it.rot); it.spin *= hit > 0 ? 0.6f : 0.995f; }
        if (it.pos.y < -3) { it.pos.y = 0.3f; it.vel = vec3(0); it.rest = true; }
        it.room = m.roomAt(it.pos);
    }
}
int Items::nearest(const vec3& p, float reach) const {
    int best = -1;
    float bd = reach;
    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].held >= 0) continue;
        const float d = glm::length(list[i].pos - p) - kLoot[list[i].type].radius;
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}
void Items::draw(Builder& b, const std::vector<uint8_t>& vis, const vec3& eye, float t) const {
    for (const Item& it : list) {
        if (it.held < 0 && it.room >= 0 && it.room < (int)vis.size() && !vis[it.room]) continue;
        const float d = glm::length(it.pos - eye);
        if (it.held < 0 && d > 26) continue;
        auto s = b.with(glm::translate(glm::mat4(1), it.pos) * glm::mat4_cast(it.rot));
        drawLoot(b, it.type, t, it.seed);
        if (it.held < 0 && it.type >= L_COINS && d < 12) {   // valuables twinkle
            const float k = std::pow(std::max(0.0f, std::sin(t * 1.7f + it.seed % 23)), 14.0f);
            if (k > 0.02f) { auto q = b.with(glm::inverse(b.xf)); b.billboard(it.pos + vec3(0, 0.05f, 0), eye, 0.16f * k, D_SPARK, {1, 0.95f, 0.8f}, 0.9f, 1); }
        }
    }
}

// ---------------------------------------------------------------------------------------------- gore
glm::mat4 Piece::move() const { return glm::translate(glm::mat4(1), pos) * glm::rotate(glm::mat4(1), angle, axis) * glm::translate(glm::mat4(1), -origin); }

void Gore::burst(const vec3& p, const vec3& dir, int n, float speed, Rng& r) {
    for (int i = 0; i < n && drops_.size() < 420; ++i) drops_.push_back({p + r.unit() * 0.05f, dir * speed * r.range(0.4f, 1.1f) + r.unit() * speed * 0.45f, r.range(0.004f, 0.014f), r.range(0.9f, 2.2f)});
}
void Gore::stain(const vec3& p, const vec3& n, float size, int layer, Rng& r) {
    vec3 up = r.unit();
    up -= n * glm::dot(up, n);
    if (glm::length(up) < 0.1f) up = std::fabs(n.y) > 0.9f ? Z : Y;
    if (stains_.size() >= 140) stains_.erase(stains_.begin());
    stains_.push_back({p + n * (0.006f + 0.004f * r.f()), n, glm::normalize(up), size, 0, layer});
}
void Gore::update(float dt, const CollisionWorld& w, Rng& r) {
    for (size_t i = 0; i < drops_.size();) {
        Drop& d = drops_[i];
        d.vel.y -= 9.8f * dt;
        d.life -= dt;
        const vec3 mv = d.vel * dt;
        const float l = glm::length(mv);
        CastHit h;
        if (l > 1e-5f && w.raycast(d.pos, mv / l, l + 0.01f, h)) { if (r.chance(0.35f)) stain(h.point, h.normal, d.size * r.range(6, 16), D_BLOOD, r); d.life = 0; }
        d.pos += mv;
        if (d.life <= 0) { drops_[i] = drops_.back(); drops_.pop_back(); } else ++i;
    }
    for (Stain& s : stains_) s.age += dt;
    for (size_t i = 0; i < pieces.size();) {
        Piece& p = pieces[i];
        p.age += dt;
        if (p.heldBy < 0) {
            bool rest = false;
            const float hit = ballStep(dt, w, p.pos, p.vel, p.radius, 0.2f, rest);
            p.angle += p.spin * dt;
            p.spin *= hit > 0 ? 0.82f : 0.998f;
            if (rest) p.spin = 0;
            if (hit > 1.4f) { burst(p.pos, Y, 5, 1.2f, r); stain(p.pos - vec3(0, p.radius - 0.01f, 0), Y, r.range(0.35f, 0.7f), D_BLOOD, r); }
        }
        if (p.age < 5 && r.chance(dt * 14)) burst(vec3(p.move() * glm::vec4(p.origin, 1)), -Y, 1, 0.5f, r);
        if (p.age > p.life || p.pos.y < -4) pieces.erase(pieces.begin() + (long)i); else ++i;
    }
}
void Gore::stump(Builder& b, const vec3& p, const vec3& dir, float s) {
    const vec3 up = std::fabs(dir.y) > 0.95f ? X : Y;
    const vec3 z = glm::normalize(dir), x = glm::normalize(glm::cross(up, z)), y = glm::cross(z, x);
    auto sc = b.with(glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(p, 1)));
    const Mat flesh(M_FLESH, vec3(0.9f), 0, 0.25f);
    b.sphere({0, 0, 0}, vec3(0.085f, 0.085f, 0.04f) * s, flesh, 6, 10);
    for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; b.tube({vec3(std::cos(a), std::sin(a), 0) * 0.06f * s, vec3(std::cos(a + 0.3f) * 0.07f, std::sin(a + 0.3f) * 0.07f, 0.05f) * s, vec3(std::cos(a + 0.5f) * 0.055f, std::sin(a + 0.5f) * 0.055f - 0.02f, 0.085f + 0.02f * (i % 3)) * s}, 0.012f * s, 5, flesh); }
    b.cyl({0, 0, 0}, vec3(0, 0, 0.09f) * s, 0.026f * s, 0.022f * s, 8, Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f));
    b.sphere(vec3(0, 0, 0.088f) * s, vec3(0.03f, 0.024f, 0.016f) * s, Mat(M_PLAIN, {0.85f, 0.8f, 0.66f}, 0.05f), 5, 8);
}
void Gore::draw(Builder& b, const vec3& eye) const {
    for (const Drop& d : drops_) {
        const vec3 v = glm::length(d.vel) > 0.1f ? glm::normalize(d.vel) : Y;
        if (glm::length(d.pos - eye) > 16) continue;
        b.cyl(d.pos - v * d.size * 2.6f, d.pos + v * d.size, d.size * 0.15f, d.size, 5, Mat(M_PLAIN, {0.2f, 0.006f, 0.01f}, 0.1f));
    }
    for (const Stain& s : stains_) if (glm::length(s.pos - eye) < 22) b.decal(s.pos, s.n, s.up, s.size, s.size, s.layer, vec3(1), 0.95f * smooth01((60 - s.age) / 10), 4);
    for (const Piece& p : pieces) {
        const glm::mat4 m = p.move();
        const vec3 w(m * glm::vec4(p.origin, 1));
        // the open end looks away from the middle of the piece
        const Rig& rig = Rig::get(p.model);
        vec3 mid(0);
        if (p.keep & PART_HEAD && !(p.keep & PART_UPPER)) mid = rig.point(p.pose, rig.head());
        else if (p.keep & PART_ARM_L && !(p.keep & PART_UPPER)) mid = rig.point(p.pose, rig.hand(0));
        else if (p.keep & PART_ARM_R && !(p.keep & PART_UPPER)) mid = rig.point(p.pose, rig.hand(1));
        else if (p.keep & PART_LOWER && !(p.keep & PART_UPPER)) mid = rig.point(p.pose, rig.hips()) - vec3(0, 0.05f, 0);
        else mid = rig.point(p.pose, rig.chest());
        const vec3 d = p.origin - mid;
        stump(b, w, glm::mat3(m) * (glm::length(d) > 0.02f ? d : Y), p.keep & PART_UPPER || p.keep & PART_LOWER ? 1.25f : 0.85f);
        if (p.hat && (p.keep & PART_HEAD)) { auto s = b.with(m * rig.hatFrame(p.pose)); drawHat(b, p.hat, 0); }
    }
}
void Gore::addChars(std::vector<CharDraw>& out, const Map& m) const {
    for (const Piece& p : pieces) {
        if ((int)out.size() >= kMaxChars) return;
        CharDraw c;
        c.skin = p.skin;
        Rig::get(p.model).skin(p.pose, c, p.keep, p.move());
        c.center = p.pos;
        c.blood = p.blood;
        c.glow = 0.0f;
        c.room = m.roomAt(p.pos);
        out.push_back(c);
    }
}
