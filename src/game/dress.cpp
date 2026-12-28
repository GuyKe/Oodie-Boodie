#include "game/dress.h"

using glm::vec3;

namespace {
const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
vec3 pick(Rng& g, std::initializer_list<vec3> l) { return *(l.begin() + g.i((int)l.size())); }
}

Style safeStyle() {
    Style s;
    s.floor = Mat(M_TILE, vec3(0.86f, 0.9f, 0.92f), 0, 2);
    s.wallLow = Mat(M_PANEL, vec3(0.5f, 0.62f, 0.68f), 0.1f, 2.2f);
    s.wallUp = Mat(M_PANEL, vec3(0.88f, 0.9f, 0.9f), 0.05f, 3);
    s.ceil = Mat(M_CEILING, vec3(0.95f), 0, 2.4f);
    s.trim = Mat(M_METAL, vec3(0.5f, 0.55f, 0.6f), 0.5f, 1);
    s.stripe = {0.95f, 0.62f, 0.15f};
    s.dirt = 0.15f;
    s.lamp = LAMP_PANEL;
    s.lampCol = {1.0f, 0.93f, 0.82f};
    s.lampPower = 3.4f;
    return s;
}
Style dangerStyle() {
    Style s;
    s.floor = Mat(M_FLOOR, vec3(0.72f), 0, 3);
    s.wallLow = Mat(M_CONCRETE, vec3(0.58f, 0.64f, 0.6f), 0, 2.4f);
    s.wallUp = Mat(M_CONCRETE, vec3(0.75f, 0.74f, 0.7f), 0, 3);
    s.ceil = Mat(M_CONCRETE, vec3(0.5f), 0, 3);
    s.trim = Mat(M_METAL, vec3(0.38f, 0.4f, 0.42f), 0.5f, 1);
    s.stripe = {0.72f, 0.2f, 0.12f};
    s.dirt = 0.75f;
    s.gore = 0.18f;
    s.ceiling = CEIL_PIPES;
    s.lamp = LAMP_TUBE;
    s.lampCol = {0.78f, 0.9f, 1.0f};
    s.lampPower = 2.4f;
    s.lampStep = 7;
    s.lampDead = 0.34f;
    return s;
}

vec3 Dresser::wallPos(int side, float t, float out) const {
    const float k = kWall + out;
    switch (side) {
    case N_: return {r.x0 + t, 0, r.z0 + k};
    case S_: return {r.x0 + t, 0, r.z1 - k};
    case W_: return {r.x0 + k, 0, r.z0 + t};
    default: return {r.x1 - k, 0, r.z0 + t};
    }
}
bool Dresser::doorNear(const vec3& p, float rad) const {
    for (const Door& d : m.doors) {
        if (d.a != id && d.b != id) continue;
        const vec3 h = d.alongX ? vec3(d.w / 2, 0, 1.1f) : vec3(1.1f, 0, d.w / 2);
        const vec3 q = glm::max(glm::abs(p - d.pos) - h, vec3(0));
        if (std::hypot(q.x, q.z) < rad) return true;
    }
    return false;
}
// moves something mounted flat on a wall off the nearest rib
static float offRib(const Dresser& d, int side, float t, float hw) {
    const float R = d.R.s.ribs, w0 = side == N_ || side == S_ ? d.r.x0 : d.r.z0;
    if (R <= 0) return t;
    const float rib = std::round((w0 + t) / R) * R - w0, k = t - rib;
    return std::fabs(k) < hw + 0.16f ? rib + (k < 0 ? -1 : 1) * (hw + 0.16f) : t;
}
bool Dresser::wall(int side, float t, float hw, float depth, const std::function<void()>& f, float y) {
    if (y > 0 && depth < 0.05f) { if (hw < 0.8f) t = offRib(*this, side, t, hw); else depth = 0.13f; }
    if (t - hw < 0.2f || t + hw > len(side) - 0.2f) return false;
    const vec3 p = wallPos(side, t, depth);
    if (doorNear(p, hw + 0.25f)) return false;
    if (y == 0) { for (const auto& q : taken) if (std::hypot(q.x - p.x, q.y - p.z) < q.z + hw * 0.9f) return false; taken.push_back({p.x, p.z, std::max(hw, depth), 0}); }
    auto s = b.at(p + Y * y, yaw(side));
    f();
    return true;
}
bool Dresser::at(float x, float z, float rad, float yw, const std::function<void()>& f) {
    if (doorNear({x, 0, z}, rad + 0.3f)) return false;
    for (const auto& q : taken) if (std::hypot(q.x - x, q.y - z) < q.z + rad) return false;
    taken.push_back({x, z, rad, 0});
    auto s = b.at({x, 0, z}, yw);
    f();
    return true;
}
void Dresser::many(int n, float rad, const std::function<void()>& f, bool edge) {
    for (int i = 0, tries = 0; i < n && tries < n * 14; ++tries) {
        const float k = rad + kWall + 0.1f;
        float x = g.range(r.x0 + k, r.x1 - k), z = g.range(r.z0 + k, r.z1 - k);
        if (edge) { if (g.chance(0.5f)) x = g.chance(0.5f) ? r.x0 + k : r.x1 - k; else z = g.chance(0.5f) ? r.z0 + k : r.z1 - k; }
        if (at(x, z, rad, g.range(0, 6.28f), f)) ++i;
    }
}
void Dresser::floorLoot(int n) {
    n = (int)std::ceil(n * loot);
    for (int i = 0, tries = 0; i < n && tries < n * 20; ++tries) {
        const float x = g.range(r.x0 + 0.7f, r.x1 - 0.7f), z = g.range(r.z0 + 0.7f, r.z1 - 0.7f);
        bool ok = true;
        for (const auto& q : taken) ok &= std::hypot(q.x - x, q.y - z) > q.z + 0.25f;
        if (!ok) continue;
        drop(x, 0.15f, z, std::min(3, tier + (g.chance(0.2f) ? 1 : 0)));
        ++i;
    }
}
void Dresser::webs(int n) {
    for (int i = 0; i < n; ++i) {
        const int c = g.i(4);
        const vec3 p(c == 0 || c == 3 ? r.x0 + kWall : r.x1 - kWall, R.h - 0.1f, c < 2 ? r.z0 + kWall : r.z1 - kWall);
        auto s = b.at(p, c * -1.5707963f);
        prop::web(b, g.range(0.8f, 1.5f));
    }
}
void Dresser::poster(int side, float t, float y, int layer, float size) {
    t = offRib(*this, side, t, size / 2);
    if (t < 0.4f || t > len(side) - 0.4f) return;
    const vec3 p = wallPos(side, t, 0.012f);
    if (doorNear(p, size / 2 + 0.2f)) return;
    const float a = yaw(side);
    auto s = b.at(p + Y * y, a);
    b.decal({0, 0, 0.0f}, Z, glm::normalize(Y + X * g.range(-0.06f, 0.06f)), size, size, layer);
}

void Dresser::trail(std::vector<vec3> path) {
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        const vec3 d = path[i + 1] - path[i];
        const float len = glm::length(d);
        const vec3 u = d / std::max(len, 0.01f), side(-u.z, 0, u.x);
        const int n = std::max(1, (int)(len / 0.95f));
        for (int k = 0; k < n; ++k) {
            if (g.chance(0.12f)) continue;   // it lifted the body here
            const vec3 c = path[i] + u * ((k + 0.5f) * len / n) + side * (0.10f * std::sin(k * 0.9f));
            const float tw = 0.75f * g.range(0.85f, 1.1f), ta = g.range(0.85f, 1.0f);
            b.decal({c.x, 0.0065f, c.z}, Y, u, tw, len / n * 1.02f, D_TRAIL, vec3(1), ta);
            if (g.chance(0.22f)) { const vec3 p = c + side * g.range(-0.5f, 0.5f); b.decal({p.x, 0.008f, p.z}, Y, u + side * g.range(-0.6f, 0.6f), 0.24f, 0.26f, D_HAND, vec3(0.9f), 0.9f, 4); }
        }
    }
}
void Dresser::details(int bodies, bool hang) {
    b.fine = true;
    // on the walls, above the furniture
    for (int s = 0; s < 4 && R.s.wallUp.layer != M_ROCK; ++s) for (float t = g.range(1.0f, 2.2f); t < len(s) - 1.0f; t += g.range(1.8f, 3.4f)) {
        const int k = g.i(prop::kFixtures);
        static const float hw[prop::kFixtures] = {0.3f, 0.6f, 0.4f, 0.46f, 0.2f, 0.92f, 0.28f, 0.2f, 0.1f, 0.5f, 0.6f};
        const float top = R.h - (R.s.ceiling == CEIL_PIPES ? 0.95f : 0.5f), y = k == 5 ? std::min(top, 2.55f) : k == 4 || k == 2 ? std::min(top, 2.35f) : k == 7 || k == 8 ? 1.45f : std::min(top - 0.4f, g.range(1.75f, 2.0f));
        const vec3 p = wallPos(s, t, 0.3f);
        bool busy = false;
        if (y < 2.2f) for (const auto& q : taken) busy |= std::hypot(q.x - p.x, q.y - p.z) < q.z + hw[k];
        if (!busy) wall(s, t, hw[k], 0, [&] { prop::fixture(b, k, g); }, y);
    }
    // on the floor
    const float area = r.w() * r.d();
    for (int i = 0; i < std::min(26, (int)(area / 7)); ++i) {
        const vec3 p{g.range(r.x0 + 0.5f, r.x1 - 0.5f), 0.002f, g.range(r.z0 + 0.5f, r.z1 - 0.5f)};
        bool ok = true;
        for (const auto& q : taken) ok &= std::hypot(q.x - p.x, q.y - p.z) > q.z + 0.12f;
        if (ok) { auto s = b.at(p, g.range(0, 6.28f)); prop::litter(b, g); }
    }
    for (int i = 0; i < (int)(area / 90) + 1 && R.s.floor.layer != M_ROCK && R.s.floor.layer != M_SOIL; ++i) { const float x = g.range(r.x0 + 1.2f, r.x1 - 1.2f), z = g.range(r.z0 + 1.2f, r.z1 - 1.2f); at(x, z, 0.24f, 0, [&] { prop::drain(b); }); }
    b.fine = false;
    // the dead
    if (hang) for (int i = 0, tries = 0; i < 2 && tries < 30; ++tries) {
        const float x = g.range(r.x0 + 1.4f, r.x1 - 1.4f), z = g.range(r.z0 + 1.4f, r.z1 - 1.4f);
        if (at(x, z, 0.7f, g.range(0, 6.28f), [&] { if (i) { auto s = b.at({0, R.h - (R.s.ceiling == CEIL_PIPES ? 0.35f : 0.02f), 0}); prop::hooks(b, std::max(0.3f, R.h - 2.9f), g); } b.decal({0, 0.007f, 0}, Y, Z, 1.5f, 1.5f, D_POOL, vec3(0.85f), 1, 4); })) { if (!i) m.mark("body2", {x, 0.35f, z}, g.range(-3, 3)); ++i; }
    }
    for (int i = 0, tries = 0; i < bodies && tries < bodies * 25; ++tries) {
        const int kind = g.chance(0.5f) ? 0 : g.chance(0.45f) ? 3 : g.chance(0.6f) ? 1 : 4;
        const float a = g.range(0, 6.28f);
        if (kind == 0) {
            const int s = g.i(4);
            const float t = offRib(*this, s, g.range(0.8f, len(s) - 0.8f), 0.5f);
            if (wall(s, t, 0.45f, 0.30f, [&] {
                    b.decal({0.02f, 0.80f, -0.293f}, Z, Y, 0.85f, 0.95f, D_BLOOD, vec3(0.9f), 1, 4);
                    b.decal({0, 0.42f, -0.291f}, Z, Y, 0.75f, 0.85f, D_DRIP, vec3(0.9f), 0.9f, 4);
                    b.decal({0.05f, 0.007f, 0.15f}, Y, Z, 1.5f, 1.3f, D_POOL, vec3(0.85f), 1, 4);
                })) { m.mark("body0", wallPos(s, t, 0.2f), yaw(s)); ++i; }
        } else {
            const float x = g.range(r.x0 + 1.2f, r.x1 - 1.2f), z = g.range(r.z0 + 1.2f, r.z1 - 1.2f);
            if (at(x, z, 0.6f, a, [&] {
                    if (kind == 4) { prop::bodyBag(b, g); return; }
                    b.decal({0, 0.007f, 0}, Y, Z, 1.7f, 1.6f, D_POOL, vec3(0.85f), 1, 4);
                    b.decal({0.3f, 0.009f, -0.7f}, Y, -Z, 1.3f, 1.6f, D_SPRAY, vec3(0.85f), 0.95f, 4);
                    if (kind == 3) for (int k = 0; k < 3; ++k) { std::vector<vec3> p; float w = 3.14f + g.range(-0.7f, 0.7f); vec3 q(0, 0.03f, -0.12f); for (int j = 0; j < 12; ++j) { p.push_back(q); w += g.range(-0.9f, 0.9f); q += vec3(std::sin(w), 0, std::cos(w)) * 0.075f; q.y = 0.022f; } b.tube(p, 0.019f, 6, Mat(M_FLESH, vec3(0.9f, 0.55f, 0.5f), 0, 0.15f)); }
                })) { if (kind != 4) m.mark(kind == 3 ? "body3" : "body1", {x, 0, z}, a); ++i; }
        }
    }
}

namespace dress {
void corridor(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    const bool lx = d.r.w() > d.r.d();
    const int A = lx ? N_ : W_, B = lx ? S_ : E_;
    const float L = d.len(A);
    for (float t = 2; t < L - 1.5f; t += g.range(2.4f, 4.6f)) {
        const int side = g.chance(0.5f) ? A : B;
        switch (g.i(12)) {
        case 0: d.wall(side, t, 0.45f, 0.32f, [&] { const vec3 col = pick(g, {{0.8f, 0.6f, 0.2f}, {0.3f, 0.45f, 0.5f}, {0.6f, 0.2f, 0.15f}}); const bool tipped = g.chance(0.4f); prop::barrel(b, col, tipped); }); break;
        case 1: d.wall(side, t, 0.55f, 0.02f, [&] { prop::valvePipe(b, d.R.h, g); }); break;
        case 2: d.wall(side, t, 0.8f, 0.35f, [&] { prop::boxes(b, g); }); break;
        case 3: d.wall(side, t, 0.3f, 0, [&] { prop::fuseBox(b, g); }, 1.45f); break;
        case 4: d.wall(side, t, 0.3f, 0, [&] { prop::extinguisher(b); }, 1.1f); break;
        case 5: d.poster(side, t, 1.65f, D_POSTER_HEAR + g.i(6), 0.85f); break;
        case 6: d.wall(side, t, 0.8f, 0.35f, [&] { prop::bags(b, g); }); break;
        case 7: d.wall(side, t, 0.9f, 0.2f, [&] { prop::bench(b, 1.6f); }); break;
        case 8: d.wall(side, t, 0.55f, 0.45f, [&] { prop::rubble(b, 0.55f, g); }); break;
        case 9: d.wall(side, t, 0.5f, 0.3f, [&] { prop::cart(b, g); }); break;
        case 10: d.wall(side, t, 0.3f, 0, [&] { prop::camera(b); }, d.R.h - 0.9f); break;
        default: d.wall(side, t, 0.35f, 0.3f, [&] { prop::bin(b, {0.3f, 0.42f, 0.35f}); }); break;
        }
    }
    d.webs(2);
    d.floorLoot((int)(L / 9));
}

void cafeteria(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float x = d.r.x0 + 3; x < d.r.x1 - 1.5f; x += 3.6f)
        for (float z = d.r.z0 + 4.2f; z < d.r.z1 - 1.6f; z += 3.1f) {
            const bool flipped = g.chance(0.14f);
            if (d.at(x, z, 1.25f, g.range(-0.08f, 0.08f), [&] {
                    if (flipped) { auto s = b.at({0, 0.42f, 0}, 0.4f, 1.45f); prop::table(b, 2.0f, 0.8f, Mat(M_PLAIN, {0.78f, 0.8f, 0.76f}, 0.1f)); }
                    else prop::diner(b, g);
                }) && !flipped && g.chance(0.55f)) d.drop(x + g.range(-0.8f, 0.8f), 0.9f, z, d.tier);
        }
    for (float t = 2; t < d.len(N_) - 2; t += 2.05f) d.wall(N_, t, 1.0f, 0.4f, [&] { prop::counter(b, 2.0f, Mat(M_TILE, {0.7f, 0.85f, 0.8f}, 0, 1)); });
    d.wall(E_, 3.0f, 0.5f, 0.42f, [&] { prop::vending(b, {0.75f, 0.12f, 0.12f}, "GUT PUNCH"); });
    d.wall(E_, 4.1f, 0.5f, 0.42f, [&] { prop::vending(b, {0.12f, 0.35f, 0.7f}, "APE COLA"); });
    d.wall(W_, d.len(W_) - 2.2f, 0.4f, 0.35f, [&] { prop::bin(b, {0.25f, 0.4f, 0.3f}); });
    d.wall(W_, d.len(W_) - 3.2f, 0.6f, 0.35f, [&] { prop::bags(b, g); });
    d.wall(N_, d.len(N_) / 2, 1.5f, 0, [&] { prop::board(b, 3.0f, 1.2f, "TODAY'S MENU", {"MONDAY    Banana stew", "TUESDAY   Banana stew, cold", "WEDNESDAY   Do not eat the stew", "THURSDAY   Kitchen closed. Do not knock."}); }, 2.4f);
    d.poster(W_, 2.4f, 1.9f, D_POSTER_FRUIT, 1.2f);
    d.poster(E_, 7.4f, 1.9f, D_POSTER_HEAR, 1.2f);
    { auto s = b.at(d.wallPos(S_, d.len(S_) * 0.3f, 0) + Y * 2.7f, 3.14159f); prop::clock(b); }
    d.floorLoot(4);
    d.webs(3);
}

void kitchen(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    float t = 0.9f;
    d.wall(N_, t + 0.1f, 0.45f, 0.38f, [&] { prop::fridge(b); });
    for (t = 2.2f; t < d.len(N_) - 0.8f; t += 1.0f) { const int k = g.i(3); d.wall(N_, t, 0.5f, 0.38f, [&] { if (k == 0) prop::stove(b); else prop::counter(b, 0.95f, Mat(M_METAL, vec3(0.6f), 0.6f)); }); if (k) d.drop(d.r.x0 + t, 1.05f, d.r.z0 + 0.6f, d.tier); }
    for (float z = 1.4f; z < d.len(W_) - 1; z += 1.05f) d.wall(W_, z, 0.5f, 0.38f, [&] { prop::counter(b, 1.0f, Mat(M_PLAIN, {0.7f, 0.78f, 0.75f}, 0.1f)); });
    d.at(d.r.mid().x + 0.6f, d.r.mid().z + 0.4f, 1.3f, 0, [&] {
        prop::counter(b, 2.2f, Mat(M_METAL, vec3(0.6f), 0.6f));
        b.box({0.3f, 0.96f, 0}, {0.3f, 0.02f, 0.2f}, prop::Wood, 0.008f);
        b.sphere({0.3f, 1.02f, 0}, {0.15f, 0.06f, 0.1f}, Mat(M_FLESH, vec3(1), 0, 0.5f), 6, 9);
        b.box({0.52f, 0.985f, 0.1f}, {0.12f, 0.004f, 0.03f}, prop::Steel, 0.001f);
        b.decal({0.2f, 0.945f, 0}, Y, -Z, 0.9f, 0.6f, D_BLOOD, vec3(1), 1, 4);
        for (int i = 0; i < 5; ++i) { const float x = -0.9f + i * 0.32f; b.tube({{x, 2.6f, 0}, {x, 2.15f, 0}}, 0.008f, 4, prop::Steel); b.lathe({x, 1.95f, 0}, {{0, 0}, {0.09f, 0.01f}, {0.12f, 0.1f}, {0.11f, 0.1f}, {0.08f, 0.03f}}, 12, prop::Steel); }
        b.tube({{-1.1f, 2.6f, 0}, {1.0f, 2.6f, 0}}, 0.018f, 6, prop::Dark);
    });
    d.many(2, 0.45f, [&] { prop::crate(b, 0.7f, g); }, true);
    d.wall(E_, d.len(E_) - 1.5f, 0.6f, 0.4f, [&] { prop::bags(b, g); });
    d.floorLoot(2);
}

void washroom(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float t = 1.1f; t < d.len(N_) - 0.8f; t += 1.5f)
        d.wall(N_, t, 0.7f, 0.5f, [&] {
            prop::toilet(b);
            const Mat p(M_PLAIN, {0.45f, 0.55f, 0.52f}, 0.05f);
            b.solid({0.72f, 1.0f, 0.35f}, {0.02f, 0.85f, 0.75f}, p, 0.006f);
            auto s = b.at({-0.6f, 0, 1.08f}, g.range(-1.6f, 0.0f));
            b.box({0.5f, 1.0f, 0}, {0.5f, 0.82f, 0.015f}, p, 0.006f);
            if (g.chance(0.5f)) b.decal({0.5f, 1.0f, 0.02f}, Z, Y, 0.3f, 0.3f, D_HAND, vec3(1), 1, 4);
        });
    for (float t = 1.2f; t < d.len(W_) - 1; t += 1.0f) d.wall(W_, t + 2.4f, 0.4f, 0.22f, [&] { prop::sink(b); });
    d.at(d.r.mid().x + 1.5f, d.r.z1 - 2.6f, 0.7f, 0, [&] { prop::bench(b, 1.4f); });
    d.wall(E_, 2.6f, 0.5f, 0.35f, [&] { prop::bin(b, {0.3f, 0.35f, 0.4f}); });
    for (int i = 0; i < 3; ++i) { const vec3 p{g.range(d.r.x0 + 2, d.r.x1 - 2), 0.005f, g.range(d.r.z0 + 3, d.r.z1 - 1.5f)}; b.decal(p, Y, Z, 2.4f, 2.4f, D_PUDDLE, vec3(0.7f), 0.85f, 4); }
    d.floorLoot(3);
    d.webs(2);
}

void offices(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    // cubicles with fabric partitions
    for (float x = d.r.x0 + 2.8f; x < d.r.x1 - 2; x += 3.4f)
        for (float z = d.r.z0 + 2.6f; z < d.r.z1 - 2; z += 3.4f) {
            const bool ok = d.at(x, z, 1.25f, g.chance(0.5f) ? 0.0f : 3.14159f, [&] {
                const Mat p(M_FABRIC, pick(g, {{0.35f, 0.42f, 0.48f}, {0.5f, 0.42f, 0.35f}}), 0, 0.6f);
                b.solid({0, 0.62f, -0.62f}, {1.05f, 0.62f, 0.03f}, p, 0.01f);
                b.solid({-1.05f, 0.62f, 0}, {0.03f, 0.62f, 0.62f}, p, 0.01f);
                b.box({0, 1.25f, -0.62f}, {1.07f, 0.015f, 0.04f}, prop::Dark, 0.005f);
                { auto s = b.at({0.05f, 0, -0.15f}); prop::desk(b, g); }
                { auto s = b.at({0.2f, 0, 0.72f}, 3.14f + g.range(-0.9f, 0.9f)); prop::chair(b, pick(g, {{0.2f, 0.22f, 0.25f}, {0.45f, 0.15f, 0.12f}})); }
                if (g.chance(0.5f)) b.decal({0.4f, 0.95f, -0.585f}, Z, Y, 0.4f, 0.4f, D_PAPER);
            });
            if (ok && g.chance(0.6f)) d.drop(x + 0.35f, 0.9f, z + 0.05f, d.tier);
        }
    for (float t = 1.2f; t < d.len(W_) - 1; t += 0.52f) if (g.chance(0.6f)) d.wall(W_, t, 0.25f, 0.32f, [&] { prop::cabinet(b, g); });
    for (float t = 1.6f; t < d.len(S_) - 1.4f; t += 1.7f) d.wall(S_, t, 0.75f, 0.22f, [&] { prop::shelf(b, 1.4f, 2.0f, g, 0); });
    d.wall(E_, 2.6f, 0.5f, 0.35f, [&] { prop::plant(b, g); });
    d.wall(N_, d.len(N_) - 3.2f, 1.0f, 0, [&] { prop::board(b, 2.0f, 1.1f, "INCIDENT REPORT 41", {"Subject has no eyes left.", "It heard Dr. Mango sneeze", "from two floors away.", "Do NOT run in the halls."}); }, 1.8f);
    { auto s = b.at(d.wallPos(N_, 2.0f, 0) + Y * 2.3f); prop::clock(b); }
    d.floorLoot(2);
    d.webs(2);
}

void servers(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float z = d.r.z0 + 2.4f; z < d.r.z1 - 1.8f; z += 2.7f)
        for (float x = d.r.x0 + 2; x < d.r.x1 - 2; x += 0.68f)
            if (std::fabs(x - d.r.mid().x) > 1.2f) d.at(x, z, 0.33f, 0, [&] { prop::server(b, g); });
    for (float z = d.r.z0 + 2.4f; z < d.r.z1 - 1.8f; z += 2.7f)
        for (int s = -1; s <= 1; s += 2) d.m.lampAt({d.r.mid().x + s * d.r.w() * 0.25f, 1.2f, z + 1.3f}, {0.25f, 0.55f, 1.0f}, 0.5f, 5);
    d.wall(W_, d.len(W_) / 2, 1.1f, 0.45f, [&] { prop::console(b, 2.0f, g); });
    d.wall(E_, d.len(E_) - 2.4f, 1.0f, 0.4f, [&] { prop::desk(b, g); });
    for (int i = 0; i < 6; ++i) { const float x = g.range(d.r.x0 + 1, d.r.x1 - 3), z = g.range(d.r.z0 + 1, d.r.z1 - 1); std::vector<vec3> p; for (int k = 0; k < 7; ++k) p.push_back({x + k * 0.35f, 0.015f, z + 0.25f * std::sin(k * 1.3f + i)}); b.tube(p, 0.013f, 4, Mat(M_PLAIN, pick(g, {{0.1f, 0.1f, 0.1f}, {0.1f, 0.25f, 0.6f}, {0.7f, 0.5f, 0.1f}}))); }
    d.floorLoot(4);
}

void labs(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    const vec3 green(0.35f, 1.0f, 0.45f), blue(0.3f, 0.75f, 1.0f);
    for (float t = 2.0f; t < d.len(N_) - 1.2f; t += 2.3f) {
        const bool gr = g.chance(0.6f);
        if (d.wall(N_, t, 0.7f, 0.75f, [&] { prop::tank(b, 0.5f, std::min(3.0f, d.R.h - 0.5f), gr ? green : blue, g.chance(0.7f)); })) d.m.lampAt({d.r.x0 + t, 1.5f, d.r.z0 + 1.7f}, gr ? green : blue, 0.9f, 6);
    }
    for (float z = d.r.z0 + 5.2f; z < d.r.z1 - 2.5f; z += 3.4f)
        for (float x = d.r.x0 + 3.2f; x < d.r.x1 - 2.6f; x += 4.4f)
            if (d.at(x, z, 1.35f, g.chance(0.5f) ? 0.0f : 3.14159f, [&] { prop::labBench(b, 2.4f, g); { auto s = b.at({0.4f, 0, 0.75f}); prop::stool(b, {0.15f, 0.2f, 0.22f}); } }) && g.chance(0.7f)) d.drop(x + g.range(-0.9f, 0.9f), 1.1f, z, d.tier);
    d.at(d.r.x1 - 3.4f, d.r.z1 - 3.0f, 1.5f, 0.3f, [&] { prop::surgery(b); });
    for (float t = 2.0f; t < d.len(W_) - 1.5f; t += 1.9f) d.wall(W_, t, 0.8f, 0.22f, [&] { prop::shelf(b, 1.5f, 2.0f, g, 1); });
    d.wall(E_, d.len(E_) - 1.6f, 0.4f, 0.3f, [&] { prop::cart(b, g); });
    d.poster(S_, 3.2f, 1.8f, D_POSTER_BIO, 1.0f);
    d.poster(E_, 3.2f, 1.8f, D_POSTER_QUIET, 1.0f);
    d.wall(S_, d.len(S_) - 5.4f, 1.1f, 0, [&] { prop::board(b, 2.2f, 1.2f, "SPECIMEN 04: THE HUSK", {"Sight: none. Mask stitched on.", "Hearing: exceptional.", "Climbs. Never sleeps.", "It looks at them before it kills them."}); }, 1.8f);
    d.floorLoot(3);
    d.webs(2);
}

void containment(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float t = 2.2f; t < d.len(N_) - 1.8f; t += 3.6f)
        d.wall(N_, t, 1.7f, 1.45f, [&] {
            prop::cage(b, 3.2f, 2.9f, std::min(3.2f, d.R.h - 0.6f), g);
            b.box({0, d.R.h > 4 ? 3.4f : 3.0f, 1.5f}, {0.5f, 0.14f, 0.02f}, prop::Dark, 0.01f);
            b.text("CELL " + std::to_string((int)t), {0, d.R.h > 4 ? 3.4f : 3.0f, 1.525f}, X, Y, 0.14f, {1, 0.75f, 0.3f}, 1);
            if (g.chance(0.5f)) { auto s = b.at({-0.9f, 0, -0.6f}, 0.6f); prop::bones(b, g); } else { auto s = b.at({0.9f, 0, -0.5f}); prop::bed(b, true); }
            b.decal({0.2f, 1.2f, -1.44f}, Z, Y, 1.4f, 1.8f, D_CLAW);
            b.decal({0, 0.01f, 0.4f}, Y, Z, 2.2f, 2.4f, D_BLOOD, vec3(1), 0.95f, 4);
        });
    d.wall(S_, d.len(S_) * 0.3f, 1.4f, 0.45f, [&] { prop::console(b, 2.6f, g); });
    d.wall(S_, d.len(S_) * 0.3f, 1.4f, 0.0f, [&] { prop::screenWall(b, 4, 2, g); }, 2.2f);
    d.at(d.r.mid().x + 1, d.r.z1 - 4.6f, 1.6f, 0.2f, [&] { prop::surgery(b); });
    d.many(2, 0.6f, [&] { prop::growth(b, 0.5f, g); }, true);
    d.poster(E_, 2.0f, 1.8f, D_POSTER_BIO, 1.1f);
    d.floorLoot(4);
    d.webs(2);
}

void medbay(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float t = 1.8f; t < d.len(N_) - 1.2f; t += 2.6f) {
        if (d.wall(N_, t, 0.6f, 1.05f, [&] { prop::bed(b, g.chance(0.6f)); }) && g.chance(0.4f)) d.drop(d.r.x0 + t, 0.8f, d.r.z0 + 1.6f, d.tier);
        d.wall(N_, t + 1.0f, 0.25f, 0.35f, [&] { prop::ivStand(b); });
        const vec3 p = d.wallPos(N_, t + 1.35f, 0);   // a curtain on a rail
        if (!d.doorNear(p + Z, 0.8f)) { auto s = b.at(p, 0); b.tube({{0, 2.3f, 0}, {0, 2.3f, 2.3f}}, 0.015f, 5, prop::Steel); for (int k = 0; k < 9; ++k) b.box({(k % 2 ? 0.03f : -0.03f), 1.3f, 0.25f + k * 0.16f}, {0.012f, 0.98f, 0.085f}, Mat(M_FABRIC, {0.5f, 0.68f, 0.64f}, 0, 0.5f), 0.008f); }
    }
    for (float t = 2; t < d.len(S_) - 1.2f; t += 2.2f) d.wall(S_, t, 0.8f, 0.24f, [&] { prop::shelf(b, 1.5f, 1.9f, g, 1); });
    d.at(d.r.mid().x, d.r.mid().z + 1.0f, 1.5f, 0, [&] { prop::surgery(b); });
    d.at(d.r.mid().x + 2.4f, d.r.mid().z + 1.6f, 0.5f, 0.4f, [&] { prop::cart(b, g); });
    d.wall(W_, d.len(W_) / 2, 0.9f, 0.4f, [&] { prop::desk(b, g); });
    d.poster(E_, 2.2f, 1.7f, D_POSTER_HEAR, 0.9f);
    d.floorLoot(3);
}

void quarters(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float t = 1.6f; t < d.len(W_) - 1.0f; t += 2.5f)
        d.wall(W_, t, 0.6f, 1.05f, [&] {   // bunk beds
            prop::bed(b, g.chance(0.3f));
            auto s = b.at({0, 1.1f, 0});
            b.box({0, 0.4f, 0}, {0.42f, 0.03f, 0.95f}, prop::Steel, 0.01f);
            b.box({0, 0.49f, 0}, {0.4f, 0.07f, 0.92f}, Mat(M_FABRIC, {0.35f, 0.42f, 0.3f}, 0, 0.5f), 0.04f);
            for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) b.cyl({i * 0.38f, -0.3f, j * 0.92f}, {i * 0.38f, 0.75f, j * 0.92f}, 0.018f, 0.018f, 6, prop::Steel);
            b.cbox({0, 0.45f, 0}, {0.42f, 0.09f, 0.95f});
        });
    d.wall(N_, d.len(N_) / 2 + 1.5f, 1.4f, 0.26f, [&] { prop::lockers(b, 6, {0.35f, 0.45f, 0.42f}, g); });
    d.at(d.r.mid().x + 1.5f, d.r.mid().z, 1.6f, 0, [&] { prop::rug(b, 3, 2.4f, {0.4f, 0.14f, 0.12f}, {0.55f, 0.45f, 0.3f}); { auto s = b.at({0, 0, -0.9f}); prop::sofa(b, 1.8f, {0.3f, 0.35f, 0.25f}); } { auto s = b.at({0, 0, 0.3f}); b.solid({0, 0.2f, 0}, {0.45f, 0.2f, 0.28f}, prop::Wood, 0.015f); auto q = b.at({0.1f, 0.4f, 0}); prop::lantern(b); } });
    d.m.lampAt({d.r.mid().x + 1.5f, 0.75f, d.r.mid().z + 0.3f}, {1.0f, 0.6f, 0.25f}, 0.9f, 6);
    d.drop(d.r.mid().x + 1.2f, 0.55f, d.r.mid().z + 0.25f, d.tier + 1);
    d.wall(S_, 2, 0.8f, 0.24f, [&] { prop::shelf(b, 1.4f, 1.6f, g, 0); });
    d.poster(E_, 3, 1.7f, D_POSTER_PLUSH, 1.0f);
    d.floorLoot(3);
    d.webs(2);
}

void warehouse(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float x = d.r.x0 + 4.0f; x < d.r.x1 - 6; x += 5.4f)
        for (float z = d.r.z0 + 5; z < d.r.z1 - 4; z += 6.8f)
            if (d.at(x, z, 2.3f, 1.5707963f, [&] { prop::rack(b, 4.4f, 4.8f, g); }))
                for (float y : {1.45f, 2.8f, 4.15f}) if (g.chance(0.75f)) d.drop(x + 0.42f, y, z + g.range(-1.8f, 1.8f), std::min(3, d.tier + (y > 3 ? 1 : 0)));
    // an office box on a mezzanine you can climb to
    const float px = d.r.x1 - 3.4f, pz = d.r.z0 + 6;
    if (d.at(px, pz, 2.6f, 0, [&] {
            prop::platform(b, 5.4f, 5.0f, 3.2f);
            { auto s = b.at({0, 3.2f, 2.45f}); prop::railing(b, 5.2f); }
            { auto s = b.at({-1.3f, 3.2f, -1.6f}); prop::desk(b, g); }
            { auto s = b.at({1.5f, 3.2f, -1.9f}); prop::cabinet(b, g); }
            { auto s = b.at({1.6f, 3.2f, 0.8f}); prop::crate(b, 0.7f, g); }
        })) { d.drop(px - 1.2f, 3.95f, pz - 1.4f, 3); d.drop(px + 0.4f, 3.4f, pz + 1, 2); d.drop(px - 1.8f, 3.4f, pz + 0.6f, 2); d.m.lampAt({px, 5.2f, pz}, {1.0f, 0.75f, 0.45f}, 1.6f, 8); }
    d.at(d.r.x0 + 8.2f, d.r.z1 - 3.0f, 1.5f, 1.9f, [&] { prop::forklift(b); });
    d.many(5, 0.75f, [&] { prop::pallet(b); auto s = b.at({0, 0.13f, 0}); prop::crate(b, g.range(0.7f, 1.0f), g); });
    d.many(4, 0.75f, [&] { prop::boxes(b, g); });
    d.many(3, 0.6f, [&] { prop::spool(b); }, true);
    d.many(4, 0.4f, [&] { const vec3 col = pick(g, {{0.75f, 0.55f, 0.2f}, {0.25f, 0.4f, 0.55f}, {0.6f, 0.18f, 0.14f}}); const bool tipped = g.chance(0.4f); prop::barrel(b, col, tipped); }, true);
    d.many(3, 0.25f, [&] { prop::cone(b); });
    d.wall(S_, 3, 0.95f, 0.4f, [&] { prop::workbench(b, g); });
    { auto s = b.at({d.r.mid().x, d.R.h - 1.4f, d.r.mid().z}); b.box({0, 0.3f, 0}, {d.r.w() / 2 - 0.4f, 0.18f, 0.16f}, prop::Yellow, 0.03f); b.box({2, 0.0f, 0}, {0.4f, 0.22f, 0.3f}, prop::Dark, 0.04f); b.tube({{2, -0.2f, 0}, {2, -2.2f, 0}}, 0.015f, 5, prop::Steel); b.torus({2, -2.35f, 0}, Z, 0.13f, 0.03f, 12, 6, prop::Steel, 4.6f); }
    for (int i = 0; i < 3; ++i) b.text("BAY " + std::to_string(i + 1), {d.r.x0 + 5 + i * 8.0f, 0.007f, d.r.z1 - 1.6f}, X, -Z, 0.5f, {0.9f, 0.7f, 0.15f}, 0, 0, true);
    d.floorLoot(9);
    d.webs(4);
}

void dock(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float z = 3.2f; z < d.len(E_) - 2; z += 5) {   // roller shutters
        const vec3 p = d.wallPos(E_, z, 0.05f);
        if (d.doorNear(p, 2.0f)) continue;
        auto s = b.at(p, Dresser::yaw(E_));
        b.box({0, 1.8f, 0}, {1.7f, 1.8f, 0.03f}, Mat(M_CORRUGATED, {0.7f, 0.74f, 0.72f}, 0.2f, 1.5f), 0.006f);
        for (int i = -1; i <= 1; i += 2) b.box({i * 1.78f, 1.85f, 0.03f}, {0.1f, 1.85f, 0.07f}, Mat(M_HAZARD, vec3(1), 0, 0.6f), 0.012f);
        b.box({0, 3.72f, 0.08f}, {1.88f, 0.16f, 0.14f}, prop::Dark, 0.03f);
        if (g.chance(0.6f)) b.decal({0.3f, 1.3f, 0.037f}, Z, Y, 1.6f, 1.8f, D_CLAW);
    }
    d.at(d.r.mid().x - 1, d.r.mid().z + 2.6f, 1.6f, 0.5f, [&] { prop::forklift(b); });
    d.many(5, 0.75f, [&] { prop::pallet(b); auto s = b.at({0, 0.13f, 0}, 0.1f); prop::crate(b, 0.95f, g); });
    d.many(3, 0.9f, [&] { prop::barrier(b); });
    d.many(2, 1.05f, [&] { prop::sandbags(b, g); });
    d.many(4, 0.25f, [&] { prop::cone(b); });
    d.wall(W_, 3, 0.95f, 0.4f, [&] { prop::workbench(b, g); });
    d.wall(N_, 3, 0.8f, 0.24f, [&] { prop::shelf(b, 1.5f, 2.0f, g, 3); });
    d.wall(N_, 5, 1.3f, 0.65f, [&] { prop::generator(b); });
    d.floorLoot(6);
    d.webs(2);
}

void reactor(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    const vec3 c = d.r.mid();
    d.at(c.x, c.z, 2.8f, 0, [&] { prop::reactor(b, d.R.h); });
    for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; d.m.lampAt({c.x + std::cos(a) * 1.9f, 2.2f + (i % 2) * 2.6f, c.z + std::sin(a) * 1.9f}, {0.35f, 0.85f, 1.0f}, 2.2f, 13, 0.4f); }
    d.at(c.x, c.z + 4.7f, 1.2f, 0, [&] {   // the main switchboard: three fuses and a lever (the moving parts are drawn by the game)
        b.solid({0, 0.66f, -0.22f}, {1.12f, 0.66f, 0.2f}, Mat(M_PANEL, vec3(0.32f, 0.36f, 0.38f), 0.3f, 1.2f), 0.03f);
        b.box({0, 1.35f, -0.22f}, {1.16f, 0.03f, 0.24f}, Mat(M_HAZARD, vec3(0.95f), 0, 0.8f), 0.01f);
        b.box({-0.30f, 0.72f, -0.015f}, {0.68f, 0.26f, 0.012f}, prop::Dark, 0.01f);
        for (int i = 0; i < 3; ++i) for (int k = -1; k <= 1; k += 2) b.box({-0.72f + 0.42f * i, 0.72f + k * 0.15f, 0.02f}, {0.045f, 0.028f, 0.03f}, Mat(M_GOLD, vec3(0.7f), 0.8f, 0.4f), 0.006f);
        b.box({0.78f, 0.80f, 0}, {0.05f, 0.30f, 0.012f}, prop::Steel, 0.006f);
        b.box({-0.30f, 1.13f, -0.005f}, {0.5f, 0.09f, 0.01f}, Mat(M_PLAIN, vec3(0.03f)), 0.004f);
        b.text("MAINS", {0.78f, 1.20f, -0.005f}, X, Y, 0.07f, {1.0f, 0.7f, 0.2f}, 1.2f);
        b.tube({{-1.0f, 0.1f, -0.42f}, {-1.3f, 0.05f, -1.0f}, {-0.8f, 0.05f, -1.9f}}, 0.05f, 7, Mat(M_RUBBER, vec3(0.1f)));
        b.tube({{0.9f, 0.1f, -0.42f}, {1.2f, 0.05f, -1.1f}, {0.7f, 0.05f, -1.9f}}, 0.05f, 7, Mat(M_RUBBER, vec3(0.1f)));
    });
    d.m.mark("power", {c.x, 0, c.z + 4.7f}, 0);
    d.m.lampAt({c.x, 1.6f, c.z + 5.6f}, {1.0f, 0.55f, 0.25f}, 1.2f, 6);
    // a gantry around it
    const float gx = std::min(d.r.w(), d.r.d()) / 2 - 2.4f;
    for (int s = -1; s <= 1; s += 2) {
        d.taken.push_back({c.x, c.z + s * gx, 0.8f, 0});
        { auto q = b.at({c.x, 0, c.z + s * gx}); prop::platform(b, gx * 2 + 1.6f, 1.6f, 3.2f, false); for (int k = -1; k <= 1; k += 2) b.solid({k * (gx - 1.0f), 1.55f, 0}, {0.08f, 1.55f, 0.08f}, prop::Dark, 0.02f); auto h = b.at({0, 3.2f, -s * 0.76f}); prop::railing(b, gx * 2 - 1.6f); }
        { auto q = b.at({c.x + s * gx, 0, c.z}, 1.5707963f); prop::platform(b, gx * 2 - 1.6f, 1.6f, 3.2f, false); auto h = b.at({0, 3.2f, -s * 0.76f}); prop::railing(b, gx * 2 - 1.8f); }
        d.drop(c.x + s * gx, 3.4f, c.z + s * 2.0f, 2);
        d.drop(c.x - s * 2.0f, 3.4f, c.z + s * gx, 2);
        // stacked crates make the way up
        auto q = b.at({c.x + s * (gx - 2.2f), 0, c.z + s * (gx - 1.4f)}, 0.1f);
        prop::crate(b, 1.2f, g);
        d.taken.push_back({c.x + s * (gx - 2.2f), c.z + s * (gx - 1.4f), 0.9f, 0});
        auto q2 = b.at({0.15f, 1.2f, 0.1f}, 0.2f);
        prop::crate(b, 0.95f, g);
    }
    for (float t = 3; t < d.len(N_) - 2; t += 3.2f) d.wall(N_, t, 1.5f, 0.45f, [&] { prop::console(b, 2.8f, g); });
    for (float t = 3; t < d.len(E_) - 2; t += 4.2f) d.wall(E_, t, 1.3f, 0.7f, [&] { prop::generator(b); });
    for (float t = 3; t < d.len(W_) - 2; t += 3.0f) d.wall(W_, t, 0.55f, 0.02f, [&] { prop::valvePipe(b, 5.5f, g); });
    d.poster(S_, 3, 2.0f, D_POSTER_VOLT, 1.2f);
    d.wall(S_, d.len(S_) - 4, 0.3f, 0, [&] { prop::fuseBox(b, g); }, 1.5f);
    d.floorLoot(5);
}

void toyline(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    const vec3 c = d.r.mid();
    const bool lx = d.r.w() > d.r.d();
    for (int s = -1; s <= 1; s += 2) d.at(c.x + (lx ? 0 : s * 2.4f), c.z + (lx ? s * 2.4f : 0), 1.0f, lx ? 1.5707963f : 0.0f, [&] { prop::conveyor(b, (lx ? d.r.w() : d.r.d()) - 5.5f, g); });
    for (float t = 2; t < d.len(N_) - 1.5f; t += 1.9f) d.wall(N_, t, 0.8f, 0.24f, [&] { prop::shelf(b, 1.6f, 2.3f, g, 2); });
    d.wall(E_, 2.0f, 0.65f, 0.6f, [&] { prop::clawMachine(b, g); });
    d.wall(W_, d.len(W_) - 2.2f, 0.65f, 0.6f, [&] { prop::clawMachine(b, g); });
    d.wall(S_, 3, 0.75f, 0.75f, [&] { b.solid({0, 1.2f, 0}, {0.7f, 1.2f, 0.7f}, Mat(M_PLAIN, {0.35f, 0.55f, 0.6f}, 0.2f), 0.06f); auto s = b.at({0, 1.4f, 0.75f}, 0, 1.57f); prop::gear(b, 0.4f, prop::Yellow); auto q = b.at({0.52f, 0, 0.35f}, 0.3f); prop::gear(b, 0.25f, prop::Steel); });
    { const vec3 p = d.wallPos(N_, d.len(N_) / 2, 0.16f); auto s = b.at(p + Y * (d.R.h - 0.9f)); b.box({0, 0, 0}, {2.3f, 0.36f, 0.03f}, Mat(M_PLAIN, {0.5f, 0.08f, 0.12f}), 0.02f); b.text("SECTOR 9 TOY DIVISION", {0, 0, 0.04f}, X, Y, 0.21f, {1.0f, 0.85f, 0.5f}, 1.5f); }
    d.poster(S_, d.len(S_) - 3, 1.8f, D_POSTER_PLUSH, 1.3f);
    d.many(4, 0.7f, [&] { prop::boxes(b, g); });
    for (int i = 0; i < 8; ++i) d.many(1, 0.25f, [&] { const vec3 col = pick(g, {{0.6f, 0.12f, 0.14f}, {0.35f, 0.3f, 0.5f}, {0.7f, 0.55f, 0.3f}}); const float size = g.range(0.35f, 0.6f); prop::plushie(b, col, size, g); });
    d.floorLoot(5);
    d.webs(2);
}

void vault(Dresser& d) {
    Builder& b = d.b;
    const Mat gold(M_GOLD, vec3(1), 0.9f, 0.6f);
    for (int s : {N_, S_}) for (float t = 1.7f; t < d.len(s) - 1; t += 2.3f)
        if (d.wall(s, t, 1.0f, 0.3f, [&] {
                b.solid({0, 1.1f, 0}, {1.0f, 1.1f, 0.28f}, Mat(M_METAL, vec3(0.42f, 0.44f, 0.47f), 0.7f), 0.015f);
                for (int y = 0; y < 5; ++y) for (int x = 0; x < 5; ++x) { const vec3 c(-0.78f + x * 0.39f, 0.26f + y * 0.42f, 0.285f); b.box(c, {0.175f, 0.185f, 0.012f}, Mat(M_METAL, vec3(0.66f, 0.62f, 0.5f), 0.8f), 0.01f); b.cyl(c + vec3(0.09f, 0, 0.01f), c + vec3(0.09f, 0, 0.03f), 0.025f, 0.025f, 8, prop::Dark); }
            })) d.drop(d.r.x0 + t, 2.35f, s == N_ ? d.r.z0 + 0.5f : d.r.z1 - 0.5f, 2);
    d.at(d.r.mid().x, d.r.mid().z, 1.3f, 0, [&] {
        b.solid({0, 0.35f, 0}, {1.1f, 0.35f, 0.6f}, Mat(M_PANEL, vec3(0.5f, 0.52f, 0.55f), 0.4f, 1), 0.03f);
        for (int l = 0; l < 3; ++l) for (int x = 0; x < 6 - l; ++x) for (int z = 0; z < 2; ++z) b.box({-0.6f + l * 0.12f + x * 0.245f, 0.745f + l * 0.085f, -0.17f + z * 0.32f}, {0.115f, 0.04f, 0.145f}, gold, 0.014f);
    });
    d.m.spotAt({d.r.mid().x, d.R.h - 0.3f, d.r.mid().z}, {0, -1, 0}, 0.75f, {1.0f, 0.85f, 0.55f}, 9, 10);
    for (int i = 0; i < 4; ++i) d.drop(d.r.mid().x - 0.9f + i * 0.6f, 1.25f, d.r.mid().z, 3);
    for (int i = 0; i < 5; ++i) d.drop(d.r.x1 - 1.2f - (i % 2) * 0.6f, 0.2f, d.r.z0 + 2.0f + i * 1.6f, 2);
    // the great round door, blown open
    d.wall(E_, d.len(E_) / 2, 1.3f, 0.35f, [&] { auto s = b.at({0, 1.35f, 0.25f}, 0, 1.4f); b.cyl({0, -0.16f, 0}, {0, 0.16f, 0}, 1.25f, 1.25f, 32, Mat(M_METAL, vec3(0.6f), 0.8f)); b.cyl({0, 0.16f, 0}, {0, 0.24f, 0}, 0.95f, 0.9f, 28, prop::Dark); b.torus({0, 0.32f, 0}, Y, 0.4f, 0.035f, 24, 6, prop::Steel); for (int i = 0; i < 8; ++i) { const float a = i * 0.785f; b.cyl({std::cos(a) * 1.05f, 0, std::sin(a) * 1.05f}, {std::cos(a) * 1.38f, 0, std::sin(a) * 1.38f}, 0.07f, 0.07f, 10, prop::Steel); } b.cbox({0, 0, 0}, {1.0f, 0.18f, 1.0f}); });
    d.floorLoot(4);
}

void tunnel(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    for (float t = 2; t < d.len(N_) - 1; t += 1.6f) if (g.chance(0.75f)) d.wall(N_, t, 0.55f, 0.02f, [&] { prop::valvePipe(b, d.R.h, g); });
    for (float t = 4; t < d.len(S_) - 1; t += 5) d.wall(S_, t, 1.0f, 0, [&] { b.box({0, 0, 0.02f}, {0.5f, 0.35f, 0.02f}, Mat(M_VENT, vec3(0.7f), 0.4f).fit(), 0.005f); }, 2.2f);
    { auto s = b.at({d.r.mid().x, 0, d.r.z1 - 1.5f}, 1.5707963f); prop::rails(b, d.r.w() - 4); }
    d.at(d.r.x0 + d.r.w() * 0.35f, d.r.z1 - 1.5f, 0.9f, 1.5707963f, [&] { prop::minecart(b, g); });
    d.at(d.r.x0 + d.r.w() * 0.72f, d.r.z1 - 1.5f, 0.9f, 1.5707963f, [&] { prop::minecart(b, g); });
    d.drop(d.r.x0 + d.r.w() * 0.35f, 1.2f, d.r.z1 - 1.5f, 2);
    d.many(7, 0.6f, [&] { prop::rubble(b, 0.5f, g); }, true);
    d.many(4, 0.4f, [&] { prop::bones(b, g); });
    for (int i = 0; i < 6; ++i) { const float x = g.range(d.r.x0 + 3, d.r.x1 - 3); if (d.at(x, d.r.z0 + 1.0f, 0.3f, 0, [&] { prop::lantern(b); })) d.m.lampAt({x, 0.35f, d.r.z0 + 1.1f}, {1.0f, 0.55f, 0.2f}, 0.9f, 7); }
    d.floorLoot(9);
    d.webs(4);
}

void lair(Dresser& d) {
    Builder& b = d.b;
    Rng& g = d.g;
    const vec3 cyan(0.35f, 0.85f, 1.0f), vio(0.75f, 0.4f, 1.0f);
    // rough rock against every wall hides the straight lines
    for (int s = 0; s < 4; ++s)
        for (float t = 0.4f; t < d.len(s); t += g.range(0.9f, 1.5f)) {
            const vec3 p = d.wallPos(s, t, 0);
            if (d.doorNear(p, 1.1f)) continue;
            for (float y = 0.1f; y < d.R.h; y += g.range(1.0f, 1.7f)) { const float k = g.range(0.45f, 0.95f) * (y < 1 ? 1.15f : 0.8f); const float tall = k * g.range(0.8f, 1.2f); const uint32_t seed = g.next(); b.rock(p + Y * y, {k, tall, k}, seed, d.R.s.wallUp, 1); }
            b.cbox(p + Y * 1.0f, {0.45f, 1.0f, 0.45f});
        }
    for (int i = 0; i < 7; ++i) {
        const bool v = g.chance(0.4f);
        d.many(1, 0.8f, [&] { prop::crystals(b, g.range(0.6f, 1.2f), v ? vio : cyan, g); });
        const glm::vec4& q = d.taken.back();
        d.m.lampAt({q.x, 0.9f, q.y}, v ? vio : cyan, 3.4f, 12, 0.3f);
        d.drop(q.x + 0.95f, 0.2f, q.y, 2);
    }
    for (int i = 0; i < 6; ++i) d.m.lampAt({d.r.x0 + d.r.w() * (0.2f + 0.3f * (i % 3)), d.R.h - 1.2f, d.r.z0 + d.r.d() * (i < 3 ? 0.27f : 0.73f)}, {0.4f, 0.5f, 0.75f}, 1.3f, 14, 0.6f);
    // the nest
    const vec3 c = d.r.mid();
    d.at(c.x + 2, c.z - 3, 2.0f, 0, [&] { prop::growth(b, 1.7f, g); for (int i = 0; i < 5; ++i) { auto s = b.at({g.range(-1.5f, 1.5f), 0.1f, g.range(-1.5f, 1.5f)}); prop::bones(b, g); } });
    d.m.lampAt({c.x + 2, 1.2f, c.z - 3}, {1.0f, 0.3f, 0.15f}, 4.5f, 13, 0.4f);
    for (int i = 0; i < 4; ++i) d.drop(c.x + 2 + std::cos(i * 1.57f) * 2.4f, 0.2f, c.z - 3 + std::sin(i * 1.57f) * 2.4f, 3);
    d.at(c.x - 3.2f, c.z + 2.4f, 1.0f, 0, [&] { prop::altar(b, g); });
    d.m.mark("heart", {c.x - 3.2f, 0.66f, c.z + 2.4f}, 0);
    d.m.lampAt({c.x - 3.2f, 1.5f, c.z + 2.4f}, {1.0f, 0.18f, 0.10f}, 1.8f, 9, 0.2f);
    d.many(4, 0.7f, [&] { prop::rubble(b, 0.7f, g); });
    d.many(6, 0.45f, [&] { prop::bones(b, g); });
    d.many(3, 0.8f, [&] { b.cyl({0, -0.1f, 0}, {0.05f, g.range(1.0f, 1.9f), 0}, 0.4f, 0.03f, 7, d.R.s.wallUp, false); b.cbox({0, 0.4f, 0}, {0.25f, 0.4f, 0.25f}); });
    d.floorLoot(6);
}
}  // namespace dress
