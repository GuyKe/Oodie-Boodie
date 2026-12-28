// SCRIBBLE BEAST: draw a monster on the paper. It climbs off the page and hunts you through a giant notebook until you rub it out.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Scribble::kSize / 2;
static const char* const kMaze[Scribble::kCells] = {
    ".............",
    ".##.###.##.#.",
    ".#....#....#.",
    "...##...##...",
    ".#.#..#..#.#.",
    ".#...###...#.",
    "...#.....#...",
    ".#...###...#.",
    ".#.#..#..#.#.",
    "...##...##...",
    ".#....#....#.",
    ".#.##.###.##.",
    ".............",
};
static const vec3 kInk[Scribble::kInks] = {{0.07f, 0.07f, 0.11f}, {0.95f, 0.10f, 0.10f}, {0.10f, 0.35f, 0.95f}, {1.0f, 0.62f, 0.03f}, {0.60f, 0.15f, 0.88f}};
static const char* const kInkName[Scribble::kInks] = {"BLACK", "RED", "BLUE", "YELLOW", "PURPLE"};
static const char* const kInkWhat[Scribble::kInks] = {"plain", "fast", "huge", "loves to dance", "teleports"};
static const vec3 kPaper(0.97f, 0.95f, 0.88f);
static Mat paint(const vec3& c, float k = 2.6f) { return Mat(M_PLAIN, c, 0, 1, k); }

bool Scribble::wall(int cx, int cz) { return cx < 0 || cz < 0 || cx >= kCells || cz >= kCells || kMaze[cz][cx] == '#'; }
static bool wallAt(const vec3& p) { return Scribble::wall((int)std::floor(p.x / Scribble::kCell), (int)std::floor(p.z / Scribble::kCell)); }
vec3 Scribble::board() { return {7.5f * kCell, 0.95f, 12 * kCell + 0.05f}; }
static vec3 atBoard() { return {7.5f * Scribble::kCell, 0, 12 * Scribble::kCell + 1.15f}; }

// ---------------------------------------------------------------------------------------------- the notebook
// little drawings on the walls: lines of crayon standing a finger off the paper
static void doodle(Builder& b, const vec3& c, const vec3& r, const vec3& u, int kind, float s, const vec3& col) {
    auto line = [&](std::vector<vec2> q) {
        std::vector<vec3> p;
        for (const vec2& v : q) p.push_back(c + r * (v.x * s) + u * (v.y * s));
        b.tube(p, 0.022f, 4, paint(col), false);
    };
    auto ring = [&](float x, float y, float k, float turns = 1, float shrink = 0) {
        std::vector<vec2> q;
        const int n = (int)(12 * turns);
        for (int i = 0; i <= n; ++i) { const float a = i / 12.0f * 6.2831853f, d = k * (1 - shrink * i / n); q.push_back({x + std::cos(a) * d, y + std::sin(a) * d}); }
        line(q);
    };
    switch (kind % 7) {
    case 0: { std::vector<vec2> q; for (int i = 0; i <= 5; ++i) { const float a = 1.5708f + i * 2.51327f; q.push_back({std::cos(a), std::sin(a)}); } line(q); break; }   // a star
    case 1: ring(0, 0, 1, 3, 0.9f); break;                                                                                                                             // a spiral
    case 2: ring(0, 0, 1); ring(-0.35f, 0.3f, 0.12f); ring(0.35f, 0.3f, 0.12f); line({{-0.55f, -0.2f}, {-0.3f, -0.5f}, {0, -0.6f}, {0.3f, -0.5f}, {0.55f, -0.2f}}); break;   // a face
    case 3: line({{-0.8f, -0.9f}, {-0.8f, 0.2f}, {0, 0.95f}, {0.8f, 0.2f}, {0.8f, -0.9f}, {-0.8f, -0.9f}}); line({{-0.2f, -0.9f}, {-0.2f, -0.3f}, {0.2f, -0.3f}, {0.2f, -0.9f}}); break;   // a house
    case 4: ring(0, 0, 0.5f); for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; line({{std::cos(a) * 0.68f, std::sin(a) * 0.68f}, {std::cos(a) * 1.0f, std::sin(a) * 1.0f}}); } break;   // a sun
    case 5: line({{-0.9f, 0.5f}, {-0.6f, -0.2f}, {0, -0.55f}, {0.6f, -0.3f}, {0.95f, 0.35f}, {0.4f, 0.05f}, {-0.1f, -0.08f}, {-0.6f, 0.2f}, {-0.9f, 0.5f}}); break;                          // a banana
    default: ring(0, 0.62f, 0.32f); line({{0, 0.3f}, {0, -0.35f}, {-0.4f, -0.95f}}); line({{0, -0.35f}, {0.4f, -0.95f}}); line({{-0.55f, 0.15f}, {0, 0.05f}, {0.55f, 0.15f}}); break;        // somebody
    }
}
static void inked(Builder& b, const vec3& c, const vec3& h) {   // the black edges of a drawn box
    const Mat k = paint({0.06f, 0.06f, 0.09f}, 2.0f);
    const float w = 0.022f;
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) {
        b.box(c + vec3(0, i * h.y, j * h.z), {h.x + w, w, w}, k, 0);
        b.box(c + vec3(i * h.x, 0, j * h.z), {w, h.y + w, w}, k, 0);
        b.box(c + vec3(i * h.x, j * h.y, 0), {w, w, h.z + w}, k, 0);
    }
}
void Scribble::build(Map& m) {
    m.name = "Scribble Beast";
    m.lightFile = "scribble.olv";
    m.rng = Rng(5150);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("THE NOTEBOOK", 0, 0, kSize, kSize, 7, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 9);
    // ruled paper as far as you can see
    b.quad({-40, 0.004f, kSize + 40}, {kSize + 40, 0.004f, kSize + 40}, {kSize + 40, 0.004f, -40}, {-40, 0.004f, -40}, paint(kPaper));
    for (float z = -30; z < kSize + 30; z += 0.55f) b.quad({-30, 0.010f, z + 0.018f}, {kSize + 30, 0.010f, z + 0.018f}, {kSize + 30, 0.010f, z - 0.018f}, {-30, 0.010f, z - 0.018f}, paint({0.55f, 0.75f, 0.95f}));
    for (const float x : {1.0f, 1.12f}) b.quad({x - 0.02f, 0.014f, kSize + 30}, {x + 0.02f, 0.014f, kSize + 30}, {x + 0.02f, 0.014f, -30}, {x - 0.02f, 0.014f, -30}, paint({0.95f, 0.45f, 0.50f}));
    static const vec3 cover[7] = {{0.95f, 0.30f, 0.28f}, {0.20f, 0.62f, 0.95f}, {0.98f, 0.76f, 0.18f}, {0.35f, 0.80f, 0.42f}, {0.68f, 0.42f, 0.92f}, {1.0f, 0.55f, 0.20f}, {0.95f, 0.50f, 0.72f}};
    const float half = kCell / 2 - 0.02f;
    for (int cz = 0; cz < kCells; ++cz) for (int cx = 0; cx < kCells; ++cx) {
        if (kMaze[cz][cx] != '#') continue;
        const vec3 c = cell(cx, cz);
        const int kind = cz == 11 && cx >= 6 && cx <= 8 ? 3 : (cx * 5 + cz * 3) % 4;
        const vec3 col = cover[(cx * 3 + cz * 5) % 7];
        b.cbox(c + Y * (kWallH / 2), {half, kWallH / 2, half});
        if (kind == 0) {   // a stack of books
            float y = 0;
            for (int k = 0; y < kWallH - 0.05f; ++k) {
                const float h = std::min(g.range(0.36f, 0.62f), kWallH - y), in = 0.03f + 0.05f * (k & 1);
                const vec3 mid = c + Y * (y + h / 2), cc = cover[(cx + cz + k * 2) % 7];
                block(b, mid, {half - in - 0.05f, h / 2 - 0.04f, half - in - 0.05f}, kPaper, M_PLAIN, 1, false);
                for (int e = -1; e <= 1; e += 2) block(b, mid + Y * (e * (h / 2 - 0.02f)), {half - in, 0.02f, half - in}, cc, M_PLAIN, 1, false);
                block(b, mid - X * (half - in), {0.03f, h / 2, half - in}, cc * 0.9f, M_PLAIN, 1, false);
                inked(b, mid, {half - in, h / 2, half - in});
                y += h;
            }
        } else if (kind == 1) {   // a box of crayons
            block(b, c + Y * 0.85f, {half, 0.85f, half}, col, M_PLAIN, 1, false);
            block(b, c + Y * 1.0f, {half + 0.01f, 0.16f, half + 0.01f}, {0.98f, 0.96f, 0.90f}, M_PLAIN, 1, false);
            inked(b, c + Y * 0.85f, {half, 0.85f, half});
            for (int i = 0; i < 9; ++i) {
                const vec3 p = c + vec3((i % 3 - 1) * 0.66f, 1.7f, (i / 3 - 1) * 0.66f), cc = cover[(i * 2 + cx) % 7];
                const float h = 0.30f + 0.09f * ((i * 7 + cz) % 4);
                b.cyl(p, p + Y * h, 0.27f, 0.27f, 10, paint(cc), false);
                b.cyl(p + Y * h, p + Y * (h + 0.32f), 0.25f, 0.07f, 10, paint(cc * 0.85f), true);
                b.torus(p + Y * (h - 0.05f), Y, 0.272f, 0.018f, 14, 4, paint({0.06f, 0.06f, 0.09f}, 2.0f));
            }
        } else if (kind == 2) {   // a rubber in its sleeve
            block(b, c + Y * 0.75f, {half, 0.75f, half}, {0.25f, 0.42f, 0.90f}, M_PLAIN, 1, false);
            block(b, c + Y * 1.9f, {half - 0.05f, 0.40f, half - 0.05f}, {1.0f, 0.62f, 0.70f}, M_PLAIN, 1, false);
            block(b, c + Y * 1.42f, {half + 0.012f, 0.10f, half + 0.012f}, {0.97f, 0.97f, 0.97f}, M_PLAIN, 1, false);
            inked(b, c + Y * 0.75f, {half, 0.75f, half});
            inked(b, c + Y * 1.9f, {half - 0.05f, 0.40f, half - 0.05f});
        } else {   // squared paper, for drawing on
            block(b, c + Y * (kWallH / 2), {half, kWallH / 2, half}, {0.93f, 0.96f, 1.0f}, M_PLAIN, 1, false);
            if (cz == 11 && cx >= 6 && cx <= 8) for (float v = 0.3f; v < 2.2f; v += 0.3f) b.quad(c + vec3(-half - 0.02f, v - 0.004f, half + 0.004f), c + vec3(half + 0.02f, v - 0.004f, half + 0.004f), c + vec3(half + 0.02f, v + 0.004f, half + 0.004f), c + vec3(-half - 0.02f, v + 0.004f, half + 0.004f), paint({0.62f, 0.78f, 0.95f}));
            else inked(b, c + Y * (kWallH / 2), {half, kWallH / 2, half});
        }
        // a doodle on every side you can walk past
        if (cz == 11 && cx >= 6 && cx <= 8) continue;
        static const int nx[4] = {1, -1, 0, 0}, nz[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; ++d) {
            if (wall(cx + nx[d], cz + nz[d]) || kind == 0) continue;
            const vec3 n((float)nx[d], 0, (float)nz[d]), r = glm::cross(Y, n);
            doodle(b, c + n * (half + 0.03f) + Y * (kind == 3 ? 1.2f : kind == 1 ? 0.42f : 0.72f), r, Y, cx + cz * 2 + d * 3, kind == 3 ? 0.62f : kind == 1 ? 0.30f : 0.48f, kind == 3 ? cover[(cx + cz + d) % 7] * 0.9f : vec3(0.98f, 0.97f, 0.92f));
        }
    }
    for (int i = 0; i < 26; ++i) {   // drawn on the floor too
        const int cx = (i * 5 + 2) % kCells, cz = (i * 3 + i / 13) % kCells;
        if (!wall(cx, cz)) doodle(b, cell(cx, cz) + Y * 0.02f, X, -Z, i, 0.5f, cover[i % 7]);
    }
    // the easel: a wooden frame round the paper
    const vec3 q = board();
    const float w = kBoardW / 2, h = kBoardH / 2;
    block(b, q - Z * 0.02f, {w + 0.02f, h + 0.02f, 0.015f}, {1, 1, 1}, M_PLAIN, 1, false);
    for (int e = -1; e <= 1; e += 2) {
        block(b, q + Y * (e * (h + 0.05f)), {w + 0.10f, 0.05f, 0.04f}, {0.85f, 0.60f, 0.32f}, M_WOOD, 0.8f, false);
        block(b, q + X * (e * (w + 0.05f)), {0.05f, h + 0.10f, 0.04f}, {0.85f, 0.60f, 0.32f}, M_WOOD, 0.8f, false);
    }
    m.mark("spawn", atBoard(), 3.14159f);
    for (int i = 0; i < 9; ++i) m.lampAt({kC + (i % 3 - 1) * 10.0f, 6, kC + (i / 3 - 1) * 11.5f}, {1.0f, 0.97f, 0.9f}, 6.0f, 18);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- drawing
void Scribble::toBoard(Ctx& c) {
    state = DRAW;
    segs.clear();
    hull.clear();
    bits.clear();
    hits = 0;
    hearts = kHearts;
    t = stun = hurtT = trick = dance = beastY = 0;
    down[0] = down[1] = false;
    for (Rubber& r : rubber) r = {{0, 0, 0}, {0, 0, 0}, 3, -1, 0};
    c.teleport(atBoard());
    c.banner("DRAW A MONSTER", "level " + std::to_string(level), 4, {0.95f, 0.35f, 0.45f});
    c.tell("Point at the paper and hold the trigger to draw. Then press DONE.", 8);
}
void Scribble::enter(Ctx& c, const Map&) {
    level = 1;
    ink = 0;
    toBoard(c);
}
void Scribble::line(const vec2& a, const vec2& b) {
    if ((int)segs.size() < kMaxSegs) segs.push_back({a, b, (uint8_t)ink, true});
}
void Scribble::finishDrawing(Ctx& c) {
    if (segs.size() < 8) { c.tell("Draw something first!", 2.5f); c.sound(SND_BUZZ, 0.7f); return; }
    vec2 lo(9), hi(-9);
    float len[kInks] = {}, all = 0;
    for (const Seg& s : segs) {
        lo = glm::min(lo, glm::min(s.a, s.b));
        hi = glm::max(hi, glm::max(s.a, s.b));
        const float l = glm::length(s.b - s.a) + 0.002f;
        len[s.ink] += l;
        all += l;
    }
    for (int i = 0; i < kInks; ++i) share[i] = len[i] / all;
    const vec2 size = glm::max(hi - lo, vec2(0.05f));
    const float k = std::min(1.0f / size.y, 1.3f / size.x), mid = (lo.x + hi.x) / 2;
    for (Seg& s : segs) { s.a = (s.a - vec2(mid, lo.y)) * k; s.b = (s.b - vec2(mid, lo.y)) * k; }
    // the paper round it: the hull of the drawing, a little larger
    std::vector<vec2> p;
    for (const Seg& s : segs) { p.push_back(s.a); p.push_back(s.b); }
    for (int i = 0; i < 8; ++i) { const float a = i * 0.7854f; p.push_back(vec2(std::cos(a) * 0.22f, size.y * k * 0.5f + std::sin(a) * 0.22f)); }   // never just a line
    std::sort(p.begin(), p.end(), [](const vec2& a, const vec2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    hull.clear();
    auto turn = [](const vec2& o, const vec2& a, const vec2& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    for (int pass = 0; pass < 2; ++pass) {
        const size_t from = hull.size();
        for (const vec2& q : p) {
            while (hull.size() >= from + 2 && turn(hull[hull.size() - 2], hull.back(), q) <= 0) hull.pop_back();
            hull.push_back(q);
        }
        hull.pop_back();
        std::reverse(p.begin(), p.end());
    }
    vec2 heart(0);
    for (const vec2& q : hull) heart += q / (float)hull.size();
    for (vec2& q : hull) { const vec2 d = q - heart; q += d / std::max(0.01f, glm::length(d)) * 0.07f; }
    state = BIRTH;
    t = 0;
    hits = 0;
    beast = Walker();
    beast.pos = board() - Y * board().y + Z * 0.12f;
    beastY = 0.35f;
    face = 0;
    grow = 0.4f;
    std::string traits;
    for (int i = 1; i < kInks; ++i) if (has(i)) traits += (traits.empty() ? "" : " and ") + std::string(kInkWhat[i]);
    c.banner("IT IS ALIVE!", traits.empty() ? "a plain, hungry scribble" : "it is " + traits, 3.5f, {1.0f, 0.3f, 0.35f});
    c.sound(SND_SWELL, 0.8f, 1.4f);
    c.sound(SND_TEAR, 0.9f, 0.8f);
}
vec3 Scribble::onBeast(const vec2& p) const {
    const vec3 fw = dirOf(face), side = glm::cross(Y, fw);
    const float S = size() * grow, sy = 1 + (dance > 0 ? 0.20f : 0.09f) * std::sin(hop * 2), roll = (dance > 0 ? 0.35f : 0.09f) * std::sin(hop), u = p.x / sy, v = p.y * sy;
    return beast.pos + Y * (beastY + S * 0.17f + std::fabs(std::sin(hop)) * 0.10f) + (side * (u * std::cos(roll) - v * std::sin(roll)) + Y * (u * std::sin(roll) + v * std::cos(roll))) * S;
}

// ---------------------------------------------------------------------------------------------- the chase
void Scribble::putRubber(Ctx& c, int i) {
    for (int tries = 0; tries < 40; ++tries) {
        const int cx = c.rng->i(kCells), cz = c.rng->i(kCells);
        const vec3 p = cell(cx, cz) + Y * 0.55f;
        bool ok = !wall(cx, cz) && xzDist(p, c.head) > 4;
        for (int k = 0; k < kRubbers; ++k) if (k != i && rubber[k].state != 3) ok &= xzDist(p, rubber[k].pos) > 5;
        if (!ok && tries < 39) continue;
        if (wall(cx, cz)) { rubber[i].pos = cell(6, 0) + Y * 0.55f; } else rubber[i].pos = p;
        break;
    }
    rubber[i].state = 0;
    rubber[i].hand = -1;
    rubber[i].vel = vec3(0);
}
void Scribble::rub(Ctx& c, const vec3& at) {
    // the fifth of the drawing nearest to where it was hit
    std::vector<std::pair<float, int>> near;
    for (int i = 0; i < (int)segs.size(); ++i) if (segs[i].alive) near.push_back({glm::length(onBeast((segs[i].a + segs[i].b) * 0.5f) - at), i});
    std::sort(near.begin(), near.end());
    ++hits;
    const size_t n = hits >= kHits ? near.size() : std::min(near.size(), segs.size() / kHits + 1);
    for (size_t i = 0; i < n; ++i) {
        Seg& s = segs[near[i].second];
        s.alive = false;
        if (bits.size() < 90 && i % 3 == 0) {
            const vec3 u = c.rng->unit();
            bits.push_back({onBeast(s.a), u * 1.6f + Y * 1.5f, 1.2f, s.ink});
        }
    }
    stun = 2.2f;
    dance = 0;
    c.soundAt(SND_POP, at, 1, 0.8f);
    c.soundAt(SND_TEAR, at, 0.8f, 1.3f);
    c.soundAt(SND_SHRIEK, at, 0.5f, 1.6f);
    if (hits < kHits) { c.tell("RUBBED OUT!  " + std::to_string(kHits - hits) + " more", 2.2f); return; }
    state = WON;
    t = 0;
    const int pay = 60 + 30 * std::min(level, 8);
    c.coins(pay);
    ++c.save->scribbleWins;
    c.save->scribbleBest = std::max(c.save->scribbleBest, level);
    c.banner("RUBBED OUT!", "level " + std::to_string(level) + " done   +" + std::to_string(pay) + " COINS", 5.5f, {0.35f, 0.9f, 0.5f});
    c.sound(SND_LEVELUP);
    c.sound(SND_QUEST);
}
void Scribble::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    t += dt;
    hurtT = std::max(0.0f, hurtT - dt);
    for (size_t i = 0; i < bits.size();) {
        Bit& q = bits[i];
        q.vel.y -= 5 * dt;
        q.pos += q.vel * dt;
        if (q.pos.y < 0.03f) { q.pos.y = 0.03f; q.vel = vec3(0); }
        if ((q.life -= dt) <= 0) { q = bits.back(); bits.pop_back(); } else ++i;
    }
    if (state == DRAW) {
        scratch -= dt;
        for (int h = 0; h < 2; ++h) {
            const HandIn& g = c.hands[h];
            const bool press = g.shooting(), click = press && !was[h];
            was[h] = press;
            const vec3 dir = glm::normalize(g.rot * vec3(0, -0.35f, -1));
            const float far = dir.z < -0.05f ? (board().z - g.pos.z) / dir.z : -1;
            pen[h] = vec2(99);
            if (!g.active || far < 0 || far > 3) { down[h] = false; continue; }
            const vec3 at = g.pos + dir * far - board();
            const vec2 p(at.x, at.y);
            pen[h] = p;
            const bool on = std::fabs(p.x) < kBoardW / 2 && std::fabs(p.y) < kBoardH / 2;
            if (click) {
                for (int i = 0; i < kInks; ++i) if (glm::length(p - vec2(-1.02f, 0.40f - i * 0.20f)) < 0.13f) { ink = i; c.sound(SND_SELECT, 0.7f, 1 + 0.1f * i); c.buzz(h, 0.3f); c.tell(std::string(kInkName[i]) + ": " + kInkWhat[i], 2); }
                if (std::fabs(p.x - 1.10f) < 0.23f && std::fabs(p.y - 0.22f) < 0.12f) { finishDrawing(c); return; }
                if (std::fabs(p.x - 1.10f) < 0.23f && std::fabs(p.y + 0.10f) < 0.12f) { segs.clear(); c.sound(SND_TEAR, 0.6f, 1.4f); }
            }
            if (!press || !on) { down[h] = false; continue; }
            if (!down[h]) { down[h] = true; last[h] = p; line(p, p + vec2(0.006f, 0)); continue; }
            if (glm::length(p - last[h]) > 0.018f) {
                line(last[h], p);
                last[h] = p;
                if (scratch <= 0) { scratch = 0.13f; c.sound(SND_SCRIBBLE, 0.35f, 0.9f + 0.3f * c.rng->f()); c.buzz(h, 0.12f); }
                if ((int)segs.size() == kMaxSegs) c.tell("The crayon is used up. Press DONE!", 3);
            }
        }
        return;
    }
    if (state == BIRTH) {
        hop += dt * 6;
        grow = 0.4f + 0.6f * smooth01(t / 1.8f);
        beastY = 0.35f * (1 - smooth01(t / 1.8f));
        beast.pos.z = board().z + 0.12f + 0.25f * smooth01(t / 1.8f);
        if (t > 2.0f && t - dt <= 2.0f) { c.sound(SND_ROAR, 0.8f, 1.5f); c.buzz(-1, 0.8f); }
        if (t > 3.2f) {
            state = RUN;
            t = 0;
            grow = 1;
            beastY = 0;
            beast.pos = cell(7, 12);
            beast.path.clear();
            stun = 3.5f;
            trick = 6;
            for (int i = 0; i < kRubbers; ++i) putRubber(c, i);
            c.teleport(cell(7, 0));
            c.banner("RUN!", "find the rubbers and throw them at it", 4, {1.0f, 0.35f, 0.3f});
            c.sound(SND_STINGER, 0.7f, 1.2f);
        }
        return;
    }
    if (state == WON) { if (t > 6) { ++level; toBoard(c); } return; }
    if (state == LOST) { hop += dt * 9; dance = 1; if (t > 7) { level = 1; toBoard(c); } return; }

    // ---- the rubbers
    const float S = size();
    const vec3 middle = beast.pos + Y * (beastY + S * 0.65f);
    auto touches = [&](const vec3& p) { return xzDist(p, beast.pos) < 0.34f * S + 0.12f && p.y > beastY && p.y < beastY + S * 1.35f; };
    for (int i = 0; i < kRubbers; ++i) {
        Rubber& r = rubber[i];
        if (r.state == 3) { if ((r.t -= dt) <= 0) putRubber(c, i); continue; }
        if (r.state == 0) {
            for (int h = 0; h < 2; ++h) {
                bool full = false;
                for (const Rubber& o : rubber) full |= o.state == 1 && o.hand == h;
                if (c.grab[h] && !full && glm::length(c.hands[h].pos - r.pos) < 0.50f) { r.state = 1; r.hand = h; c.sound(SND_PICKUP, 0.9f); c.buzz(h, 0.5f); c.tell("Throw it!", 1.5f); break; }
            }
        } else if (r.state == 1) {
            const HandIn& g = c.hands[r.hand];
            r.pos = g.pos;
            if (g.squeeze < 0.3f || !g.active) {
                r.state = 2;
                r.t = 0;
                r.vel = g.vel * 1.35f;
                if (glm::length(r.vel) > 11) r.vel *= 11 / glm::length(r.vel);
                c.sound(SND_ROPE, 0.25f, 1.8f);
            }
        } else {
            const vec3 to = middle - r.pos;
            const float d = glm::length(to), v = glm::length(r.vel);
            if (d < 6 && d > 0.01f && v > 1.5f && glm::dot(to / d, r.vel / v) > 0.75f) r.vel = glm::mix(r.vel, to / d * v, std::min(1.0f, 5 * dt));   // a little help
            r.vel.y -= 5.5f * dt;
            const vec3 old = r.pos;
            r.pos += r.vel * dt;
            r.t += dt;
            const bool in = wallAt(r.pos) && r.pos.y < kWallH;
            if (in || r.pos.y < 0.12f || r.t > 5) {   // it lies there until you fetch it
                if (in && !wallAt(old)) r.pos = {old.x, r.pos.y, old.z};
                if (wallAt(r.pos)) r.pos.y = kWallH + 0.35f; else r.pos.y = 0.45f;
                r.state = 0;
                r.hand = -1;
                c.soundAt(SND_BOING, r.pos, 0.4f, 1.6f);
            }
        }
        if (r.state != 0 && stun <= 0.4f && touches(r.pos)) {
            const vec3 at = r.pos;
            if (r.state == 1) c.buzz(r.hand, 1);
            r.state = 3;
            r.hand = -1;
            r.t = 4;
            rub(c, at);
            if (state != RUN) return;
        }
    }

    // ---- the beast
    const float dist = xzDist(beast.pos, c.head);
    face = yawOf(glm::normalize(flat(c.head - beast.pos) + vec3(0, 0, 0.001f)));
    if (stun > 0) { stun -= dt; hop += dt * 14; return; }
    if (has(3)) {   // it cannot help itself
        if (dance > 0) { dance -= dt; hop += dt * 9; if (dance <= 0) trick = 7; return; }
        if ((trick -= dt) < 0 && dist > 2) { dance = 2.4f; c.soundAt(SND_GIGGLE, middle, 0.8f, 1.3f); return; }
    }
    if (has(4) && !has(3) && (trick -= dt) < 0 && dist > 7) {
        trick = 9;
        for (int i = 0; i < 12; ++i) { const vec3 u = c.rng->unit(); bits.push_back({middle, u * 2.0f, 0.8f, 4}); }
        c.soundAt(SND_POP, middle, 1, 0.6f);
        const float a = c.rng->range(0, 6.28f);
        beast.pos = flat(m.nav.nearest(flat(c.head) + dirOf(a) * 5.0f));
        beast.path.clear();
        stun = 0.9f;
        c.soundAt(SND_WHISPER, beast.pos + Y, 1, 1.3f);
        return;
    }
    hop += dt * (5 + 2.0f * speed());
    const bool up = c.head.y > kWallH + 0.1f, inside = wallAt(beast.pos);
    if (up || inside) {   // climbing on top of things does not help: paper climbs too
        const vec3 to = flat(c.head - beast.pos);
        if (glm::length(to) > 0.05f) beast.pos += glm::normalize(to) * (speed() * 0.75f * dt);
        beast.pos.x = std::clamp(beast.pos.x, 0.3f, kSize - 0.3f);
        beast.pos.z = std::clamp(beast.pos.z, 0.3f, kSize - 0.3f);
        beast.path.clear();
    } else {
        if (beast.done() || xzDist(beast.goal, c.head) > 0.8f) if (!beast.route(m, flat(c.head))) beast.route(m, m.nav.nearest(flat(c.head)));
        beast.step(dt, speed(), 6);
    }
    beastY += ((wallAt(beast.pos) ? kWallH : 0.0f) - beastY) * std::min(1.0f, 7 * dt);
    if ((growl -= dt) < 0) { growl = 1.2f + 0.16f * dist; c.soundAt(SND_GROWL, middle, 0.9f, 1.35f); }
    if (dist < 0.85f && c.head.y > beastY - 0.3f && c.head.y < beastY + S * 1.35f + 0.2f) {
        --hearts;
        hurtT = 1.2f;
        c.sound(SND_BITE, 1);
        c.sound(SND_TEAR, 1, 0.7f);
        c.buzz(-1, 1);
        for (Rubber& r : rubber) if (r.state == 1) { r.state = 0; r.hand = -1; r.pos = flat(c.head) + Y * 0.45f; if (wallAt(r.pos)) r.pos.y = kWallH + 0.35f; }
        if (hearts <= 0) {
            state = LOST;
            t = 0;
            c.banner("SCRIBBLED ALL OVER", "you reached level " + std::to_string(level), 6, {1.0f, 0.3f, 0.3f});
            c.sound(SND_GIGGLE, 1, 0.8f);
            return;
        }
        c.tell(hearts == 1 ? "Last heart!" : std::to_string(hearts) + " hearts left", 2.5f);
        vec3 far = cell(0, 0);
        for (const vec3& p : {cell(12, 0), cell(0, 12), cell(12, 12)}) if (xzDist(p, beast.pos) > xzDist(far, beast.pos)) far = p;
        c.teleport(far);
        stun = 2.5f;
    }
}

// ---------------------------------------------------------------------------------------------- the picture
void Scribble::draw(const Ctx& c, const Map&, SceneFrame& s, Builder& b) {
    s.fog = glm::vec4(0);
    const float time = c.time;
    daylight(s, flat(c.head), {1.0f, 0.97f, 0.9f}, 5.0f);
    sky(b, c.head, {0.42f, 0.72f, 0.98f}, {1.45f, 1.45f, 1.4f}, {0.9f, 0.88f, 0.8f}, 0);
    {   // a sun and some clouds, in crayon; they are redrawn a little differently three times a second
        Rng w(100 + (uint32_t)(time * 3));
        auto wob = [&] { return w.range(-0.6f, 0.6f); };
        auto loop = [&](const vec3& mid, float rx, float ry, int n, const vec3& col, float thick, float bump) {
            const vec3 fw = glm::normalize(c.head - mid), r = glm::normalize(glm::cross(Y, fw)), u = glm::cross(fw, r);
            std::vector<vec3> p;
            for (int i = 0; i <= n; ++i) { const float a = i * 6.2831853f / n, k = 1 + bump * std::fabs(std::sin(a * 3.5f)); const float dx = wob(), dy = wob(); p.push_back(mid + r * (std::cos(a) * rx * k + dx) + u * (std::sin(a) * ry * k + dy)); }
            b.tube(p, thick, 4, paint(col), false);
        };
        const vec3 sun = c.head + glm::normalize(vec3(0.5f, 0.62f, -0.6f)) * 120.0f;
        b.sphere(sun, vec3(11), paint({1.0f, 0.85f, 0.25f}), 8, 14);
        loop(sun, 13, 13, 18, {1.0f, 0.55f, 0.1f}, 0.7f, 0);
        loop(sun, 17, 17, 28, {1.0f, 0.65f, 0.1f}, 0.5f, 0.25f);
        for (int i = 0; i < 6; ++i) { const float a = i * 1.05f + time * 0.004f; loop(c.head + vec3(std::sin(a) * 105, 38 + 9 * (i % 3), std::cos(a) * 105), 15 + 4 * (i % 2), 5, 22, {1, 1, 1}, 0.9f, 0.45f); }
    }
    const vec3 q = board();
    auto ribbon = [&](const vec3& a, const vec3& e, const vec3& n, float w, const vec3& col) {   // seen from the side n points to
        const vec3 d = e - a;
        const float l = glm::length(d);
        const vec3 along = l > 1e-4f ? d / l : glm::cross(Y, n), k = glm::cross(n, along) * w, x = along * (w * 0.7f);
        b.quad(a - x - k, e + x - k, e + x + k, a - x + k, paint(col));
    };
    if (state == DRAW) {
        for (size_t i = 0; i < segs.size(); ++i) { const Seg& g = segs[i]; const float up = 0.004f + 0.00002f * i; ribbon(q + vec3(g.a, up), q + vec3(g.b, up), Z, 0.013f, kInk[g.ink]); }
        for (int i = 0; i < kInks; ++i) {   // crayons to pick
            const vec3 p = q + vec3(-1.02f, 0.40f - i * 0.20f, 0.02f);
            const float out = ink == i ? 0.17f : 0.08f;
            b.cyl(p, p + Z * out, 0.055f, 0.055f, 12, paint(kInk[i]), true);
            b.cyl(p + Z * out, p + Z * (out + 0.07f), 0.05f, 0.012f, 12, paint(kInk[i] * 0.85f), true);
            if (ink == i) b.torus(p + Z * 0.01f, Z, 0.085f, 0.012f, 24, 5, paint({0.2f, 0.85f, 0.4f}, 3));
            b.text(kInkWhat[i], p + vec3(0, -0.092f, 0.01f), X, Y, 0.028f, {0.15f, 0.15f, 0.22f}, 0.2f);
        }
        auto button = [&](float y, const char* label, const vec3& col) {
            bool over = false;
            for (int h = 0; h < 2; ++h) over |= std::fabs(pen[h].x - 1.10f) < 0.23f && std::fabs(pen[h].y - y) < 0.12f;
            block(b, q + vec3(1.10f, y, over ? 0.035f : 0.02f), {0.21f, 0.10f, 0.03f}, col * (over ? 1.15f : 1.0f), M_PLAIN, 1, false);
            b.text(label, q + vec3(1.10f, y, over ? 0.07f : 0.055f), X, Y, 0.075f, {1, 1, 1}, 1.0f);
        };
        button(0.22f, "DONE", {0.25f, 0.78f, 0.38f});
        button(-0.10f, "CLEAR", {0.92f, 0.38f, 0.34f});
        b.text("crayon left " + std::to_string((kMaxSegs - (int)segs.size()) * 100 / kMaxSegs) + "%", q + vec3(1.10f, -0.32f, 0.01f), X, Y, 0.036f, {0.2f, 0.2f, 0.3f}, 0.2f);
        b.text("DRAW YOUR MONSTER", q + vec3(0, 0.80f, 0.03f), X, Y, 0.12f, {0.92f, 0.28f, 0.42f}, 0.6f);
        if (segs.empty()) b.text("give it teeth", q + vec3(0, 0, 0.004f), X, Y, 0.07f, {0.78f, 0.80f, 0.86f}, 0.1f);
        for (int h = 0; h < 2; ++h) if (c.hands[h].active && std::fabs(pen[h].x) < 1.5f && std::fabs(pen[h].y) < 0.8f) {
            const vec3 p = q + vec3(pen[h], 0.012f);
            b.sphere(p, vec3(0.013f), paint(kInk[ink]), 5, 8);
            b.torus(p, Z, 0.026f, 0.003f, 16, 4, paint({0.3f, 0.3f, 0.4f}));
        }
        return;
    }
    // ---- the paper it came from, torn
    b.quad(q + vec3(-0.4f, -0.42f, 0.003f), q + vec3(0.36f, -0.45f, 0.003f), q + vec3(0.30f, 0.40f, 0.003f), q + vec3(-0.33f, 0.44f, 0.003f), paint({0.16f, 0.14f, 0.20f}));
    // ---- the beast
    if (state != WON && !hull.empty()) {
        const float S = size() * grow;
        const vec3 fw = dirOf(face), side = glm::cross(Y, fw);
        const bool dizzy = stun > 0 && state == RUN;
        vec2 mid(0);
        for (const vec2& p : hull) mid += p / (float)hull.size();
        const vec3 cen = onBeast(mid);
        std::vector<vec3> edge;
        for (size_t i = 0; i < hull.size(); ++i) {
            const vec3 a = onBeast(hull[i]), e = onBeast(hull[(i + 1) % hull.size()]);
            b.quad(cen + fw * 0.02f, a + fw * 0.02f, e + fw * 0.02f, e + fw * 0.02f, paint(kPaper));
            b.quad(cen - fw * 0.02f, e - fw * 0.02f, a - fw * 0.02f, a - fw * 0.02f, paint(kPaper * 0.8f));
            edge.push_back(a);
        }
        edge.push_back(edge.front());
        b.tube(edge, 0.025f, 5, paint({0.06f, 0.06f, 0.09f}, 2), false);
        for (size_t i = 0; i < segs.size(); ++i) if (const Seg& g = segs[i]; g.alive) {
            const vec3 up = fw * (0.030f + 0.00006f * i);   // what was drawn last lies on top
            const vec3 a = onBeast(g.a), e = onBeast(g.b);
            ribbon(a + up, e + up, fw, 0.016f * S, kInk[g.ink]);
            ribbon(a - up, e - up, -fw, 0.016f * S, kInk[g.ink]);
        }
        const vec3 ink0 = kInk[0];
        for (int e = -1; e <= 1; e += 2) {   // legs and grabbing arms, in one line each
            const float k = std::sin(hop + (e > 0 ? 3.14159f : 0)), lift = std::max(0.0f, k) * 0.12f;
            const vec3 hip = onBeast({0.14f * e, 0.03f}), foot = beast.pos + Y * (beastY + 0.03f + lift) + side * (0.19f * e * S) + fw * (0.16f * k * S);
            b.tube({hip, (hip + foot) * 0.5f + fw * 0.10f * S, foot, foot + fw * 0.13f * S}, 0.020f * S, 5, paint(ink0, 2));
            const vec3 arm = onBeast({0.30f * e, 0.52f}), hand = arm + side * (0.22f * e * S) + fw * (0.34f * S) + Y * (S * (0.10f + 0.10f * std::sin(hop * 1.3f + e)));
            b.tube({arm, (arm + hand) * 0.5f + side * (0.10f * e * S) - Y * 0.06f * S, hand}, 0.018f * S, 5, paint(ink0, 2));
            for (int f = -1; f <= 1; ++f) b.tube({hand, hand + (fw * 0.10f + side * (0.05f * f) - Y * 0.03f) * S}, 0.012f * S, 4, paint(ink0, 2), false);
        }
        float top = 0;
        for (const vec2& p : hull) top = std::max(top, p.y);
        for (int e = -1; e <= 1; e += 2) {   // and it can see you
            const vec3 eye = onBeast({mid.x + 0.12f * e, top * 0.74f}) + fw * (0.05f * S);
            const float r = 0.072f * S;
            b.sphere(eye, {r, r, r}, paint({1, 1, 1}), 7, 12);
            const vec3 to = glm::normalize(c.head - eye), aim = dizzy ? glm::normalize(fw + side * (0.7f * std::cos(time * 11)) + Y * (0.7f * std::sin(time * 11))) : to;
            b.sphere(eye + aim * (r * 0.66f), vec3(r * 0.48f), paint({0.85f, 0.04f, 0.06f}), 6, 10);
            b.sphere(eye + aim * (r * 1.0f), vec3(r * 0.22f), paint({0.02f, 0.02f, 0.03f}, 2), 5, 8);
            const vec3 brow = eye + Y * (r * 1.35f) + fw * (r * 0.6f);
            b.tube({brow - side * (r * e) - Y * (r * 0.55f), brow + side * (r * 1.1f * e) + Y * (r * 0.35f)}, 0.018f * S, 5, paint(ink0, 2), false);
        }
        b.decal(beast.pos + Y * (beastY + 0.02f), Y, Z, S * 0.8f, S * 0.8f, D_SHADOW, vec3(0), 0.45f, 2);
        if (dizzy) for (int i = 0; i < 5; ++i) { const float a = time * 4 + i * 1.2566f; banana(b, onBeast({mid.x, top + 0.12f}) + side * (std::cos(a) * 0.32f * S) + fw * (std::sin(a) * 0.32f * S), 0.16f, {1.0f, 0.8f, 0.1f}, 2.4f, a); }
        for (int i = 0; i < kHits; ++i) {   // how much is left of it
            const vec3 p = onBeast({mid.x + (i - 2) * 0.10f, top + 0.24f});
            b.sphere(p, vec3(0.030f * S), paint(i < kHits - hits ? vec3(0.95f, 0.15f, 0.2f) : vec3(0.75f)), 5, 8);
        }
    }
    if (state != RUN && bits.empty()) return;
    for (const Rubber& r : rubber) {
        if (r.state == 3) continue;
        const float y = r.state == 0 ? 0.06f * std::sin(time * 3 + r.pos.x) : 0;
        {
            auto f = b.at(r.pos + Y * y, r.state == 0 ? time * 1.4f : time * 9);
            block(b, {0, 0, 0.045f}, {0.075f, 0.05f, 0.08f}, {1.0f, 0.50f, 0.62f}, M_PLAIN, 1, false);
            block(b, {0, 0, -0.06f}, {0.079f, 0.054f, 0.05f}, {0.22f, 0.45f, 0.95f}, M_PLAIN, 1, false);
        }
        if (r.state == 0) {
            b.cyl(r.pos + Y * 0.3f, r.pos + Y * 7.0f, 0.035f, 0.012f, 6, Glow({1.0f, 0.35f, 0.60f}, 3), false);   // seen over the walls
            b.torus(vec3(r.pos.x, r.pos.y - 0.40f, r.pos.z), Y, 0.32f + 0.05f * std::sin(time * 4), 0.014f, 26, 5, Glow({1.0f, 0.4f, 0.65f}, 3));
            if (glm::length(r.pos - c.head) < 7) sign(b, c.head, r.pos + Y * 0.34f, "GRIP", 0.07f, {0.85f, 0.15f, 0.4f}, 0.8f);
        }
    }
    for (const Bit& p : bits) b.box(p.pos, vec3(0.035f * std::min(1.0f, p.life * 2)), paint(kInk[p.ink]), 0);
    if (hurtT > 0) { const vec3 p = c.head + c.forward() * 0.2f, u = c.look * Y; b.decal(p, -c.forward(), u, 0.9f, 0.9f, D_EDGE, {0.7f, 0.0f, 0.1f}, hurtT * 0.6f, 2); }
}
void Scribble::wrist(std::string& big, std::string& small) const {
    if (state == DRAW) { big = "DRAW"; small = "LEVEL " + std::to_string(level); return; }
    big = std::to_string(kHits - hits) + " TO GO";
    small = "HEARTS " + std::to_string(hearts) + "   LEVEL " + std::to_string(level);
}
std::string Scribble::objective() const { return state == DRAW ? "Draw a monster" : "Rub it out"; }
}  // namespace arcade
