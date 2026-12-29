// SLICE TO FIT: cut wobbling jellies up so that they fill a tray.   POP AND PLOP: pop the red boxes, keep the green ape on his feet.
#include <algorithm>
#include <array>
#include <cmath>

#include "game/boxes.h"
#include "game/party.h"

using glm::ivec2;
using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kMid = 5;                                  // both stand in the middle of a room of 10 m
// where a hand points on an upright board that faces +z; a fingertip near the board counts as well
static bool pointAt(const HandIn& g, const vec3& board, vec2& out) {
    const vec3 d = aimOf(g);
    if (!g.active || d.z > -0.05f || g.pos.z < board.z - 0.1f) return false;
    const vec3 p = g.pos + d * ((board.z - g.pos.z) / d.z) - board;
    out = {p.x, p.y};
    return true;
}
static void cursor(Builder& b, const HandIn& g, const vec3& p, const vec3& col) {
    b.sphere(p, vec3(0.010f), Glow(col, 4), 5, 8);
    b.torus(p, Z, 0.022f, 0.0028f, 18, 4, Glow(vec3(1), 3));
    b.cyl(g.pos + aimOf(g) * 0.1f, p, 0.0014f, 0.0014f, 4, Glow(col, 1.8f), false);
}
static void button(Builder& b, const vec3& at, const vec2& half, const std::string& label, const vec3& col, bool over) {
    inkedBox(b, at + Z * (over ? 0.012f : 0), {half.x, half.y, 0.025f}, col * (over ? 1.2f : 1.0f), 0.006f, false);
    b.text(label, at + Z * (over ? 0.05f : 0.038f), X, Y, half.y * 0.75f, {1, 1, 1}, 1);
}

// ============================================================================================== SLICE TO FIT
struct Slice : More {
    static constexpr int kW = 14, kH = 7, kLevels = 12;
    static constexpr float kCell = 0.125f;
    static vec3 origin() { return {kMid - kW * kCell / 2, 0.16f, kMid - 0.9f}; }
    struct Piece { std::vector<ivec2> cells; std::vector<std::pair<ivec2, ivec2>> cuts; vec2 drag{0}; float wobble = 0; };
    std::vector<ivec2> tray;
    std::vector<std::vector<ivec2>> parts;       // how it can be done: the parts as they lie in the jelly ...
    std::vector<ivec2> shift;                    // ... and how far each of them has to go
    std::vector<Piece> piece, first;
    int level = 1, cuts = 0, par = 0, held = -1, hand = -1, total = 0;
    float doneT = 0;
    vec2 from[2]{}, grabAt{0}, pen[2]{};
    bool on[2] = {}, down[2] = {}, sliced[2] = {};
    struct Drop { vec3 pos, vel; float life; };
    std::vector<Drop> drops;
    static vec3 colour(int l) { static const vec3 c[6] = {{1.0f, 0.36f, 0.72f}, {0.35f, 0.85f, 1.0f}, {0.60f, 0.95f, 0.30f}, {1.0f, 0.62f, 0.15f}, {0.72f, 0.45f, 1.0f}, {1.0f, 0.30f, 0.30f}}; return c[l % 6]; }
    static bool has(const std::vector<ivec2>& v, const ivec2& c) { return std::find(v.begin(), v.end(), c) != v.end(); }
    static bool joined(const std::vector<ivec2>& v) {
        std::vector<ivec2> q{v[0]};
        for (size_t i = 0; i < q.size(); ++i) for (const ivec2 d : {ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1)}) if (has(v, q[i] + d) && !has(q, q[i] + d)) q.push_back(q[i] + d);
        return q.size() == v.size();
    }
    void deal(int l) {                               // the same twelve for everybody
        level = l;
        Rng g(4000 + l * 17);
        const int k = l < 3 ? 2 : l < 7 ? 3 : 4, size = std::min(6 + l * 3 / 2, 20);
        for (int tries = 0; tries < 4000; ++tries) {
            const ivec2 box(std::min(5, 3 + l / 3), std::min(5, 3 + l / 4));
            tray.clear();
            tray.push_back({box.x / 2, box.y / 2});
            for (int n = 0; n < 900 && (int)tray.size() < std::min(size, box.x * box.y - 1); ++n) {
                const int i = g.i((int)tray.size()), d = g.i(4);
                const ivec2 c = tray[i] + ivec2((d == 0) - (d == 1), (d == 2) - (d == 3));
                if (c.x >= 0 && c.y >= 0 && c.x < box.x && c.y < box.y && !has(tray, c)) tray.push_back(c);
            }
            // divide it up
            std::vector<ivec2> left = tray;
            parts.assign(k, {});
            bool good = true;
            for (int i = 0; i < k && good; ++i) {
                std::vector<ivec2>& p = parts[i];
                const int want = i == k - 1 ? (int)left.size() : std::max(2, (int)tray.size() / k + g.i(3) - 1);
                if (left.empty()) { good = false; break; }
                p.push_back(left[g.i((int)left.size())]);
                for (int n = 0; n < 300 && (int)p.size() < want; ++n) { const int q = g.i((int)p.size()), d = g.i(4); const ivec2 c = p[q] + ivec2((d == 0) - (d == 1), (d == 2) - (d == 3)); if (has(left, c) && !has(p, c)) p.push_back(c); }
                for (const ivec2& c : p) left.erase(std::find(left.begin(), left.end(), c));
                if (!left.empty() && !joined(left)) good = false;
                if ((int)p.size() < 2) good = false;
            }
            if (!good || !left.empty()) continue;
            // and stick the parts together in another way
            std::vector<ivec2> all = parts[0];
            shift.assign(k, ivec2(0));
            for (int i = 1; i < k && good; ++i) {
                bool placed = false;
                for (int n = 0; n < 200 && !placed; ++n) {
                    const ivec2 s(g.i(9) - 4, g.i(9) - 4);
                    if (s == ivec2(0) || s == shift[i - 1]) continue;
                    bool clear = true, touch = false;
                    int sides = 0;
                    for (const ivec2& c : parts[i]) { clear &= !has(all, c + s); for (const ivec2 d : {ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1)}) sides += has(all, c + s + d); }
                    touch = sides >= 1;
                    if (!clear || !touch) continue;
                    placed = true;
                    shift[i] = s;
                    for (const ivec2& c : parts[i]) all.push_back(c + s);
                }
                good = placed;
            }
            if (!good) continue;
            ivec2 lo(99), hi(-99);
            for (const ivec2& c : all) { lo = glm::min(lo, c); hi = glm::max(hi, c); }
            if (hi.x - lo.x > 6 || hi.y - lo.y > 6) continue;
            // the tray on the left, the jelly on the right
            const ivec2 t0(0, (kH - box.y) / 2), j0(kW - 1 - hi.x, (kH - 1 - hi.y - lo.y) / 2);
            bool inside = true;
            for (const ivec2& c : all) inside &= c.y + j0.y >= 0 && c.y + j0.y < kH && c.x + j0.x > box.x;
            if (!inside) continue;
            for (ivec2& c : tray) c += t0;
            for (int i = 0; i < k; ++i) { for (ivec2& c : parts[i]) c += shift[i] + j0; shift[i] = t0 - shift[i] - j0; }
            Piece p;
            for (const ivec2& c : all) p.cells.push_back(c + j0);
            first = {p};
            break;
        }
        par = k - 1 + (k > 2);
        clear();
    }
    void clear() { piece = first; cuts = 0; held = -1; doneT = 0; drops.clear(); }
    void enter(Ctx& c, const Map&) override {
        phase = 0;
        total = 0;
        deal(1);
        c.banner("SLICE TO FIT", "cut it, then make it fit", 4, {1.0f, 0.4f, 0.75f});
        c.tell("Hold the trigger and swipe along the lines to cut. GRIP a piece to move it into the tray.", 9);
    }
    int at(const vec2& p, ivec2* cell = nullptr) const {
        const ivec2 c((int)std::floor(p.x / kCell), (int)std::floor(p.y / kCell));
        if (cell) *cell = c;
        for (int i = 0; i < (int)piece.size(); ++i) if (has(piece[i].cells, c)) return i;
        return -1;
    }
    static bool severed(const Piece& p, const ivec2& a, const ivec2& b) { for (const auto& e : p.cuts) if ((e.first == a && e.second == b) || (e.first == b && e.second == a)) return true; return false; }
    bool edge(const ivec2& v, const ivec2& w) {      // the knife goes from one corner of the grid to the next
        const ivec2 lo = glm::min(v, w), a = lo, b = v.x == w.x ? lo - ivec2(1, 0) : lo - ivec2(0, 1);
        for (Piece& p : piece) if (has(p.cells, a) && has(p.cells, b) && !severed(p, a, b)) { p.cuts.push_back({a, b}); p.wobble = 1; return true; }
        return false;
    }
    void part(Ctx& c) {                              // what does not hang together any more is two
        std::vector<Piece> out;
        for (Piece& p : piece) {
            std::vector<ivec2> left = p.cells;
            while (!left.empty()) {
                std::vector<ivec2> q{left[0]};
                for (size_t i = 0; i < q.size(); ++i) for (const ivec2 d : {ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1)}) { const ivec2 n = q[i] + d; if (has(left, n) && !has(q, n) && !severed(p, q[i], n)) q.push_back(n); }
                Piece n;
                n.cells = q;
                n.wobble = p.wobble;
                for (const auto& e : p.cuts) if (has(q, e.first) && has(q, e.second)) n.cuts.push_back(e);
                for (const ivec2& w : q) left.erase(std::find(left.begin(), left.end(), w));
                out.push_back(n);
            }
        }
        if (out.size() > piece.size()) { c.sound(SND_SQUELCH, 0.8f, 1.3f); c.sound(SND_SQUEAK, 0.7f, 1.6f); }
        piece = std::move(out);
    }
    bool full() const { for (const ivec2& c : tray) if (at((vec2(c) + 0.5f) * kCell) < 0) return false; return held < 0; }
    void update(Ctx& c, const Map& m) override {
        for (size_t i = 0; i < drops.size();) { Drop& d = drops[i]; d.vel.y -= 4 * c.dt; d.pos += d.vel * c.dt; if ((d.life -= c.dt) <= 0) { d = drops.back(); drops.pop_back(); } else ++i; }
        for (Piece& p : piece) p.wobble = std::max(0.0f, p.wobble - 1.6f * c.dt);
        if (over(c, m)) return;
        if (doneT > 0) {
            if ((doneT -= c.dt) > 0) return;
            if (level == kLevels) { win(c, "EVERY TRAY FILLED!", 300, total, false); return; }
            deal(level + 1);
            c.banner("LEVEL " + std::to_string(level), std::to_string(par) + " cuts or fewer for full marks", 2.5f, colour(level));
            return;
        }
        for (int h = 0; h < 2; ++h) {
            const HandIn& g = c.hands[h];
            vec2 p;
            on[h] = pointAt(g, origin(), p);
            const bool press = click(c, h), hold = g.shooting();
            if (!on[h]) { down[h] = false; if (hand != h) continue; }
            pen[h] = p;
            if (press && std::fabs(p.x - kW * kCell / 2) < 0.20f && std::fabs(p.y + 0.075f) < 0.05f) { clear(); c.sound(SND_BACK); return; }
            // cutting
            const vec2 q = p / kCell;
            if (hold && held < 0) {
                if (!down[h]) { down[h] = true; sliced[h] = false; from[h] = glm::round(q); }
                else for (int n = 0; n < 40; ++n) {   // along the lines from corner to corner, as close to the hand as it gets
                    const vec2 d = q - from[h];
                    if (std::max(std::fabs(d.x), std::fabs(d.y)) < 0.62f) break;
                    const vec2 s = std::fabs(d.x) > std::fabs(d.y) ? vec2(d.x > 0 ? 1 : -1, 0) : vec2(0, d.y > 0 ? 1 : -1);
                    if (edge(ivec2(from[h]), ivec2(from[h] + s))) {
                        if (!sliced[h]) { sliced[h] = true; ++cuts; }
                        c.sound(SND_TEAR, 0.4f, 1.5f);
                        c.buzz(h, 0.35f);
                        for (int k = 0; k < 4 && drops.size() < 80; ++k) { const vec3 u = c.rng->unit(); const float fast = c.rng->range(0.3f, 0.8f); drops.push_back({origin() + vec3((from[h] + s * 0.5f) * kCell, 0.05f), u * fast + Z * 0.3f, 0.8f}); }
                    }
                    from[h] += s;
                }
            } else if (down[h]) { down[h] = false; part(c); }
            // moving
            if (c.grab[h] && held < 0) { const int k = at(p); if (k >= 0) { held = k; hand = h; grabAt = p; piece[k].wobble = 1; c.sound(SND_SQUEAK, 0.6f, 1.2f); c.buzz(h, 0.4f); } }
            if (held >= 0 && hand == h) {
                Piece& w = piece[held];
                if (on[h]) w.drag = p - grabAt;
                if (g.squeeze < 0.3f || !g.active) {
                    const ivec2 s = ivec2(glm::round(w.drag / kCell));
                    bool ok = true;
                    for (const ivec2& e : w.cells) { const ivec2 n = e + s; ok &= n.x >= 0 && n.y >= 0 && n.x < kW && n.y < kH; for (int i = 0; i < (int)piece.size(); ++i) if (i != held) ok &= !has(piece[i].cells, n); }
                    if (ok) { for (ivec2& e : w.cells) e += s; for (auto& e : w.cuts) { e.first += s; e.second += s; } }
                    w.drag = vec2(0);
                    w.wobble = 1;
                    held = hand = -1;
                    c.sound(ok ? SND_POP : SND_BUZZ, 0.6f, 0.8f);
                }
            }
        }
        if (!full()) return;
        doneT = 2.4f;
        const int stars = cuts <= par ? 3 : cuts <= par + 2 ? 2 : 1;
        total += cuts;
        c.coins(8 * stars);
        c.banner(stars == 3 ? "PERFECT FIT!" : stars == 2 ? "IT FITS!" : "IT FITS, MORE OR LESS", std::to_string(cuts) + " cuts   +" + std::to_string(8 * stars) + " COINS", 2.3f, {0.5f, 1.0f, 0.5f});
        c.sound(SND_LEVELUP, 0.7f, 1.2f);
    }
    void draw(const Ctx& c, const Map&, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        daylight(s, {kMid, 0, kMid}, {1, 0.97f, 0.92f}, 5);
        const vec3 o = origin();
        for (const ivec2& e : tray) {   // the tray: a pit with a wooden rim
            const vec3 p = o + vec3((e.x + 0.5f) * kCell, (e.y + 0.5f) * kCell, 0);
            const float h = kCell / 2;
            b.quad(p + vec3(-h, -h, 0.006f), p + vec3(h, -h, 0.006f), p + vec3(h, h, 0.006f), p + vec3(-h, h, 0.006f), paint({0.42f, 0.28f, 0.20f}, 1.9f));
            for (int d = 0; d < 4; ++d) {
                const ivec2 n((d == 0) - (d == 1), (d == 2) - (d == 3));
                if (has(tray, e + n)) continue;
                b.box(p + vec3(n.x, n.y, 0) * (h + 0.012f) + Z * 0.03f, {n.x ? 0.012f : h + 0.024f, n.y ? 0.012f : h + 0.024f, 0.035f}, paint({1.0f, 0.76f, 0.30f}, 2.2f), 0.004f);
            }
        }
        const vec3 col = colour(level);
        for (int i = 0; i < (int)piece.size(); ++i) {
            const Piece& p = piece[i];
            const float lift = i == held ? 0.07f : 0.0f, w = p.wobble * 0.07f * std::sin(t * 32), h = kCell / 2;
            vec2 mid(0);
            for (const ivec2& e : p.cells) mid += (vec2(e) + 0.5f) / (float)p.cells.size();
            ivec2 face = p.cells[0];
            for (const ivec2& e : p.cells) if (glm::length(vec2(e) + 0.5f - mid) < glm::length(vec2(face) + 0.5f - mid) - 0.01f) face = e;
            auto at3 = [&](const vec2& g) { const vec2 r = (g - mid) * vec2(1 + w, 1 - w) + mid; return o + vec3(r * kCell + p.drag, 0.055f + lift); };
            bool home = true;
            for (const ivec2& e : p.cells) home &= has(tray, e);
            for (const ivec2& e : p.cells) {
                const vec3 q = at3(vec2(e) + 0.5f);
                b.box(q, {h - 0.010f, h - 0.010f, 0.042f}, paint(col, 2.3f), 0.016f);
                for (const ivec2 d : {ivec2(1, 0), ivec2(0, 1)}) if (has(p.cells, e + d) && !severed(p, e, e + d)) b.box(at3(vec2(e) + 0.5f + vec2(d) * 0.5f), {d.x ? 0.02f : h - 0.016f, d.y ? 0.02f : h - 0.016f, 0.041f}, paint(col, 2.3f), 0);
                b.sphere(q + vec3(-h * 0.45f, h * 0.45f, 0.040f), {0.014f, 0.009f, 0.004f}, paint({1, 1, 1}, 2.8f), 3, 6);   // it shines
            }
            const vec3 f = at3(vec2(face) + 0.5f) + Z * 0.043f;
            const bool cry = down[0] || down[1] || i == held;
            for (int e = -1; e <= 1; e += 2) {
                b.sphere(f + vec3(e * 0.026f, 0.014f, 0), {0.017f, home ? 0.006f : 0.020f, 0.008f}, paint({1, 1, 1}), 5, 8);
                b.sphere(f + vec3(e * 0.026f, 0.014f, 0.006f), {0.008f, home ? 0.004f : 0.010f, 0.004f}, paint({0.05f, 0.02f, 0.05f}, 2), 4, 6);
                if (cry) b.sphere(f + vec3(e * 0.040f, -0.004f - 0.03f * std::fmod(t * 1.5f, 1.0f), 0.004f), vec3(0.006f), Glow({0.5f, 0.85f, 1.0f}, 3), 3, 5);
            }
            if (home) b.tube({f + vec3(-0.022f, -0.016f, 0.004f), f + vec3(0, -0.030f, 0.004f), f + vec3(0.022f, -0.016f, 0.004f)}, 0.004f, 4, paint({0.2f, 0.02f, 0.1f}, 2));
            else b.sphere(f + vec3(0, -0.026f, 0.002f), {0.014f, cry ? 0.018f : 0.008f, 0.005f}, paint({0.25f, 0.02f, 0.1f}, 2), 5, 8);
        }
        for (const Drop& d : drops) b.sphere(d.pos, vec3(0.012f), paint(col, 2.6f), 3, 5);
        button(b, o + vec3(kW * kCell / 2, -0.075f, 0.03f), {0.20f, 0.045f}, "START OVER", {0.9f, 0.4f, 0.35f}, false);
        b.text("LEVEL " + std::to_string(level), o + vec3(0.02f, kH * kCell + 0.10f, 0.02f), X, Y, 0.07f, {1, 1, 1}, 1.2f, 1);
        const std::string n = "CUTS " + std::to_string(cuts) + " / " + std::to_string(par);
        b.text(n, o + vec3(kW * kCell - Builder::textWidth(n, 0.07f), kH * kCell + 0.10f, 0.02f), X, Y, 0.07f, cuts <= par ? vec3(0.6f, 1.0f, 0.6f) : vec3(1.0f, 0.6f, 0.4f), 1.2f, 1);
        for (int h = 0; h < 2; ++h) if (on[h] && c.hands[h].active) {
            const vec3 p = o + vec3(pen[h], 0.12f);
            cursor(b, c.hands[h], p, col);
            if (down[h]) { const vec3 k = o + vec3(from[h] * kCell, 0.115f); b.cyl(k, p, 0.004f, 0.002f, 5, Glow({1, 1, 1}, 5), false); b.quad(p, p + vec3(0.02f, 0.10f, 0.02f), p + vec3(0.05f, 0.11f, 0.02f), p + vec3(0.03f, 0.02f, 0), paint({0.85f, 0.9f, 0.95f}, 2.6f)); }
        }
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(cuts) + " CUTS"; small = "LEVEL " + std::to_string(level) + " OF 12"; }
    std::string objective() const override { return "Fill the tray"; }
    int plan = 0, stage = 0;
    std::vector<ivec2> walk;
    void hover(Ctx& c, const vec2& p, float trigger, float squeeze) { HandIn& g = c.hands[1]; const vec3 q = origin() + vec3(p, 0); g.active = true; g.rot = gripFor(-Z); g.pos = q + Z * 0.5f; g.trigger = trigger; g.squeeze = squeeze; }
    void bot(Ctx& c, const Map&) override {          // knows how it was made
        c.hands[0].active = false;
        if (phase || doneT > 0) { plan = stage = 0; planMoved = false; hover(c, {-0.3f, 0}, 0, 0); return; }
        // first every cut between two parts, one short stroke for each side of a cell
        for (size_t i = 0; i < parts.size(); ++i) for (const ivec2& a : parts[i]) for (const ivec2 d : {ivec2(1, 0), ivec2(0, 1)}) {
            const ivec2 e = a + d;
            if (has(parts[i], e)) continue;
            for (const Piece& p : piece) if (has(p.cells, a) && has(p.cells, e) && !severed(p, a, e) && !planMoved) {
                const vec2 v = vec2(e), w = v + (d.x ? vec2(0, 1) : vec2(1, 0));
                const int s = stage++ % 4;
                hover(c, (s < 2 ? v : w) * kCell, s == 0 || s == 3 ? 0.0f : 1.0f, 0);
                return;
            }
        }
        if (c.hands[1].trigger > 0) { hover(c, pen[1], 0, 0); stage = 0; return; }
        planMoved = true;
        // out of the way first, then home: all of them go at once if nothing is in between, so try in turn
        for (size_t n = 0; n < parts.size(); ++n) {
            const size_t i = (plan + n) % parts.size();
            const ivec2 a = parts[i][0];
            bool there = false;
            for (const Piece& p : piece) there |= has(p.cells, a);
            if (!there) continue;
            const int s = stage++ % 6;
            const vec2 p = (vec2(a) + 0.5f) * kCell, q = p + vec2(shift[i]) * kCell;
            hover(c, s < 3 ? p : q, 0, s == 0 || s > 4 ? 0.0f : 1.0f);
            c.grab[1] = s == 1;
            if (s == 5) ++plan;
            return;
        }
        planMoved = false;
    }
    bool planMoved = false;
    void shot(Ctx& c, const Map&, int which, vec3& head, vec3& at) override {
        deal(which == 9 ? 5 : which ? 8 : 1);
        if (which) {
            std::vector<Piece> q;
            for (const auto& p : parts) { Piece n; n.cells = p; q.push_back(n); }
            for (ivec2& e : q[0].cells) e += shift[0];
            q[1].drag = vec2(shift[1]) * kCell * 0.4f + vec2(0, 0.05f);
            piece = q;
            held = 1;
            hand = 1;
            cuts = 2;
        }
        (void)c;
        head = {kMid, which == 9 ? 0.62f : 0.55f, kMid + (which == 9 ? 0.05f : 0.35f)};
        at = {kMid, 0.6f, kMid - 0.9f};
    }
};
static void toyRoom(Map& m, const vec3& wall, const vec3& floor, const vec3& trim) {   // a square of painted wall behind the board, tiles below, big toys about
    Builder& b = m.b;
    Rng& g = m.rng;
    for (int i = 0; i < 12; ++i) for (int j = 0; j < 12; ++j) { const float x = i * 0.8333f, z = j * 0.8333f; slab(b, x, z, x + 0.82f, z + 0.82f, 0.012f, floor * ((i + j) % 2 ? 1.0f : 0.88f), 2.1f); }
    slab(b, -40, -40, 50, 50, 0.004f, trim * 0.8f, 1.7f);
    b.box({kMid, 1.2f, kMid - 1.06f}, {2.99f, 1.19f, 0.03f}, paint(wall * 0.62f, 1.9f), 0);   // the joints between the tiles
    for (int i = 0; i < 10; ++i) for (int j = 0; j < 4; ++j) block(b, {kMid + (i - 4.5f) * 0.6f, 0.3f + j * 0.6f, kMid - 1.02f}, {0.293f, 0.293f, 0.05f}, wall * ((i + j) % 2 ? 1.0f : 0.94f), M_PLAIN, 1, false);
    b.cbox({kMid, 1.2f, kMid - 1.02f}, {3.0f, 1.2f, 0.06f});
    block(b, {kMid, 2.45f, kMid - 1.0f}, {3.1f, 0.06f, 0.10f}, trim, M_PLAIN, 1, false);
    for (int e = -1; e <= 1; e += 2) block(b, {kMid + e * 3.06f, 1.2f, kMid - 1.0f}, {0.07f, 1.3f, 0.10f}, trim, M_PLAIN, 1, false);
    static const vec3 toy[6] = {{1.0f, 0.35f, 0.35f}, {0.30f, 0.65f, 1.0f}, {1.0f, 0.80f, 0.20f}, {0.45f, 0.90f, 0.45f}, {0.85f, 0.45f, 1.0f}, {1.0f, 0.60f, 0.25f}};
    for (int i = 0; i < 22; ++i) {
        const float a = i * 0.2856f + 3.5f, r = g.range(5.6f, 9), k = g.range(0.5f, 1.3f);
        const vec3 p(kMid + std::sin(a) * r, 0, kMid + std::cos(a) * r), col = toy[i % 6];
        if (p.z > kMid - 2 && r < 5) continue;
        switch (i % 4) {
        case 0: inkedBox(b, p + Y * k, vec3(k), col, 0.03f, false); b.text(std::string(1, "OODIE"[i % 5]), p + vec3(0, k, k + 0.03f), X, Y, k, {1, 1, 1}, 1); break;
        case 1: b.sphere(p + Y * k, vec3(k), paint(col), 12, 18); b.torus(p + Y * k, glm::normalize(vec3(1, 1, 0.3f)), k * 1.0f, k * 0.09f, 30, 6, paint({1, 1, 1})); break;
        case 2: for (int q = 0; q < 5; ++q) b.torus(p + Y * (0.15f + q * 0.30f * k), Y, k * (0.75f - 0.12f * q), 0.17f * k, 24, 8, paint(toy[(i + q) % 6])); break;
        default: b.cyl(p, p + Y * (2.6f * k), 0.35f * k, 0.35f * k, 14, paint(col)); b.cyl(p + Y * (2.6f * k), p + Y * (3.3f * k), 0.33f * k, 0.05f * k, 14, paint(col * 0.85f)); break;
        }
    }
}
void buildSlice(Map& m) {
    outdoors(m, "Slice To Fit", "slice", 10, 77);
    Builder& b = m.b;
    toyRoom(m, {0.55f, 0.85f, 0.92f}, {0.98f, 0.94f, 0.86f}, {1.0f, 0.75f, 0.35f});
    const vec3 o = Slice::origin();
    const float w = Slice::kW * Slice::kCell, h = Slice::kH * Slice::kCell;
    block(b, o + vec3(w / 2, h / 2, -0.03f), {w / 2 + 0.06f, h / 2 + 0.06f, 0.025f}, {0.97f, 0.95f, 0.90f}, M_PLAIN, 1, false);
    for (int i = 0; i <= Slice::kW; ++i) b.box(o + vec3(i * Slice::kCell, h / 2, 0), {0.0015f, h / 2, 0.001f}, paint({0.72f, 0.80f, 0.86f}, 2), 0);
    for (int i = 0; i <= Slice::kH; ++i) b.box(o + vec3(w / 2, i * Slice::kCell, 0), {w / 2, 0.0015f, 0.001f}, paint({0.72f, 0.80f, 0.86f}, 2), 0);
    // a giant pair of scissors, forgotten on the wall
    for (int e = -1; e <= 1; e += 2) { const vec3 p(kMid + 2.1f, 1.55f, kMid - 0.93f), d = glm::normalize(vec3(e * 0.28f, 1, 0)); b.box(p, {0.05f, 0.05f, 0.02f}, paint({0.5f, 0.55f, 0.6f}), 0); b.quad(p - X * 0.05f, p + X * 0.05f, p + d * 0.8f, p + d * 0.8f, paint({0.85f, 0.9f, 0.95f})); b.torus(p - d * 0.42f, Z, 0.16f, 0.04f, 22, 7, paint({1.0f, 0.78f, 0.2f})); b.cyl(p, p - d * 0.28f, 0.04f, 0.04f, 7, paint({1.0f, 0.78f, 0.2f})); }
    m.mark("spawn", {kMid, 0, kMid + 0.1f}, 3.14159f);
    lamps(m, 10, {1, 0.97f, 0.92f}, 5);
    m.finish();
}
More* makeSlice() { return new Slice(); }

// ============================================================================================== POP AND PLOP
struct PlopLevel { std::vector<std::array<float, 5>> box; std::vector<int> order; };   // kind (0 stone, 1 red, 2 green, 3 wood), x, y, half width, half height; one way to do it
static const std::vector<PlopLevel>& plopLevels() {   // found by a search: every one can be done, and most orders of popping go wrong
    static const std::vector<PlopLevel> all = {
        {{{0, 0.00f, 0.15f, 0.26f, 0.03f}, {1, 0.00f, 0.235f, 0.06f, 0.055f}, {2, 0.00f, 0.345f, 0.06f, 0.055f}}, {1}},
        {{{0, 0.00f, 0.15f, 0.30f, 0.03f}, {1, -0.16f, 0.235f, 0.06f, 0.055f}, {1, 0.16f, 0.235f, 0.06f, 0.055f}, {3, 0.00f, 0.315f, 0.26f, 0.025f}, {2, 0.00f, 0.395f, 0.06f, 0.055f}}, {1, 2}},
        {{{0, 0.00f, 0.1400f, 0.18f, 0.030f}, {3, 0.06f, 0.1950f, 0.18f, 0.025f}, {1, 0.16f, 0.2600f, 0.10f, 0.040f}, {1, 0.02f, 0.3050f, 0.04f, 0.085f}, {3, 0.08f, 0.4150f, 0.14f, 0.025f}, {2, 0.00f, 0.4950f, 0.06f, 0.055f}}, {2, 3}},
        {{{0, 0.00f, 0.2200f, 0.22f, 0.030f}, {1, 0.02f, 0.3050f, 0.06f, 0.055f}, {1, 0.18f, 0.3600f, 0.04f, 0.110f}, {3, 0.18f, 0.4950f, 0.32f, 0.025f}, {2, 0.14f, 0.5750f, 0.06f, 0.055f}}, {1, 2}},
        {{{0, 0.00f, 0.1400f, 0.28f, 0.030f}, {1, 0.16f, 0.2700f, 0.04f, 0.100f}, {1, -0.02f, 0.2600f, 0.04f, 0.090f}, {3, 0.08f, 0.3950f, 0.30f, 0.025f}, {2, 0.26f, 0.4750f, 0.06f, 0.055f}}, {2, 1}},
        {{{0, 0.00f, 0.2000f, 0.18f, 0.030f}, {3, 0.10f, 0.2550f, 0.30f, 0.025f}, {1, 0.10f, 0.3700f, 0.04f, 0.090f}, {3, -0.04f, 0.4850f, 0.18f, 0.025f}, {2, 0.10f, 0.5650f, 0.06f, 0.055f}, {1, 0.14f, 0.7150f, 0.04f, 0.095f}}, {2, 5}},
        {{{0, 0.00f, 0.2077f, 0.16f, 0.030f}, {1, -0.14f, 0.2927f, 0.06f, 0.055f}, {1, -0.02f, 0.3477f, 0.04f, 0.110f}, {1, 0.08f, 0.2927f, 0.06f, 0.055f}, {3, -0.08f, 0.4827f, 0.24f, 0.025f}, {2, 0.08f, 0.5627f, 0.06f, 0.055f}}, {1, 3, 2}},
        {{{0, 0.00f, 0.1500f, 0.16f, 0.030f}, {1, 0.12f, 0.2800f, 0.04f, 0.100f}, {1, -0.06f, 0.2650f, 0.04f, 0.085f}, {3, 0.14f, 0.4050f, 0.34f, 0.025f}, {2, 0.16f, 0.4850f, 0.06f, 0.055f}, {1, -0.04f, 0.4700f, 0.12f, 0.040f}}, {2, 1, 5}},
        {{{0, 0.00f, 0.2000f, 0.24f, 0.030f}, {1, 0.00f, 0.2850f, 0.06f, 0.055f}, {1, 0.12f, 0.2850f, 0.06f, 0.055f}, {3, 0.20f, 0.3650f, 0.42f, 0.025f}, {2, -0.04f, 0.4450f, 0.06f, 0.055f}, {1, 0.12f, 0.4450f, 0.06f, 0.055f}}, {1, 2, 5}},
        {{{0, -0.38f, 0.1800f, 0.22f, 0.030f}, {0, 0.28f, 0.2100f, 0.16f, 0.030f}, {1, 0.20f, 0.3200f, 0.04f, 0.080f}, {1, 0.34f, 0.2950f, 0.06f, 0.055f}, {3, 0.10f, 0.4250f, 0.28f, 0.025f}, {1, -0.50f, 0.2950f, 0.04f, 0.085f}, {2, 0.34f, 0.5050f, 0.06f, 0.055f}}, {3, 2, 5}},
        {{{0, 0.00f, 0.1400f, 0.14f, 0.030f}, {1, -0.02f, 0.2800f, 0.04f, 0.110f}, {1, 0.06f, 0.2550f, 0.04f, 0.085f}, {3, 0.10f, 0.4150f, 0.32f, 0.025f}, {1, 0.06f, 0.5300f, 0.04f, 0.090f}, {1, -0.12f, 0.4950f, 0.06f, 0.055f}, {2, -0.10f, 0.6050f, 0.06f, 0.055f}}, {2, 1, 4, 5}},
        {{{0, 0.00f, 0.2095f, 0.23f, 0.030f}, {1, -0.22f, 0.2945f, 0.06f, 0.055f}, {2, 0.12f, 0.2945f, 0.06f, 0.055f}, {3, 0.04f, 0.3745f, 0.24f, 0.025f}, {3, -0.08f, 0.4245f, 0.36f, 0.025f}, {1, 0.10f, 0.5395f, 0.04f, 0.090f}, {1, -0.04f, 0.5045f, 0.06f, 0.055f}, {3, 0.14f, 0.6545f, 0.18f, 0.025f}, {1, -0.16f, 0.5045f, 0.06f, 0.055f}, {1, 0.10f, 0.7195f, 0.12f, 0.040f}, {2, 0.04f, 0.8145f, 0.06f, 0.055f}}, {8, 9, 5, 1, 6}},
    };
    return all;
}
struct Plop : More {
    static vec3 origin() { return {kMid, 0.10f, kMid - 0.9f}; }
    boxes::World w;
    int level = 0, falls = 0, taken = 0;
    float calm = 0, nextT = 0, wait = 0;
    bool fell = false;
    vec2 pen[2]{};
    bool on[2] = {};
    struct Bit { vec3 pos, vel; float life; };
    std::vector<Bit> bits;
    void deal(int l) {
        level = l;
        w = boxes::World();
        for (const auto& q : plopLevels()[l].box) {
            boxes::Body b;
            b.kind = (int)q[0];
            b.pos = {q[1], q[2]};
            b.half = {q[3], q[4]};
            if (b.kind) b.weigh(b.kind == 3 ? 0.8f : 1.0f);
            w.body.push_back(b);
        }
        calm = nextT = 0;
        taken = 0;
        fell = false;
    }
    void enter(Ctx& c, const Map&) override {
        phase = falls = 0;
        deal(0);
        c.banner("POP AND PLOP", "red ones pop, green ones must not drop", 4, {1.0f, 0.4f, 0.35f});
        c.tell("Point at a red box and pull the trigger. Keep the green ape on the stone.", 8);
    }
    int at(const vec2& p) const {
        for (int i = 0; i < (int)w.body.size(); ++i) {
            const boxes::Body& b = w.body[i];
            const vec2 d = p - b.pos, q(d.x * std::cos(b.a) + d.y * std::sin(b.a), -d.x * std::sin(b.a) + d.y * std::cos(b.a));
            if (!b.gone && std::fabs(q.x) < b.half.x + 0.008f && std::fabs(q.y) < b.half.y + 0.008f) return i;
        }
        return -1;
    }
    void pop(Ctx& c, int i, int h) {
        w.body[i].gone = true;
        ++taken;
        calm = 0;
        for (int k = 0; k < 16; ++k) { const vec3 u = c.rng->unit(); const float v = c.rng->range(0.4f, 1.3f); bits.push_back({origin() + vec3(w.body[i].pos, 0.05f), u * v + Z * 0.4f, 0.9f}); }
        c.sound(SND_POP, 1, 0.9f + 0.1f * taken);
        c.buzz(h, 0.7f);
    }
    void update(Ctx& c, const Map& m) override {
        for (size_t i = 0; i < bits.size();) { Bit& d = bits[i]; d.vel.y -= 4 * c.dt; d.pos += d.vel * c.dt; if ((d.life -= c.dt) <= 0) { d = bits.back(); bits.pop_back(); } else ++i; }
        if (over(c, m)) return;
        w.update(c.dt);
        for (boxes::Body& b : w.body) if (b.pos.y < -0.6f && b.im > 0 && b.kind != 2) b.gone = true;   // into the water
        if (nextT > 0) {
            if ((nextT -= c.dt) > 0) return;
            if (!fell && level + 1 == (int)plopLevels().size()) { win(c, "NOBODY DROPPED!", 300, falls + 1, false); return; }
            deal(fell ? level : level + 1);
            return;
        }
        for (const boxes::Body& b : w.body) if (b.kind == 2 && b.pos.y < 0.0f) {
            fell = true;
            ++falls;
            nextT = 1.8f;
            c.banner("PLOP!", "try that one again", 1.8f, {0.4f, 0.75f, 1.0f});
            c.sound(SND_SPLASH, 1);
            c.sound(SND_SQUEAK, 0.8f, 0.8f);
            return;
        }
        for (int h = 0; h < 2; ++h) {
            const HandIn& g = c.hands[h];
            const bool press = click(c, h);
            on[h] = pointAt(g, origin(), pen[h]);
            if (!on[h]) continue;
            const int k = at(pen[h]);
            if (press && std::fabs(pen[h].x) < 0.20f && std::fabs(pen[h].y + 0.055f) < 0.045f) { deal(level); c.sound(SND_BACK); return; }
            const bool poke = g.pos.z - origin().z < 0.16f && glm::length(g.vel) > 0.4f;
            if (k >= 0 && w.body[k].kind == 1 && (press || poke)) pop(c, k, h);
            else if (k >= 0 && press) { c.sound(SND_TOCK, 0.4f, 0.7f); if (w.body[k].kind == 2) c.tell("Not him!", 1.5f); }
        }
        int red = 0;
        for (const boxes::Body& b : w.body) red += b.kind == 1 && !b.gone;
        if (!red && w.stir() < 0.03f) calm += c.dt; else calm = 0;
        if (calm < 1.2f) return;
        nextT = 1.6f;
        c.coins(15);
        c.banner("SAFE!", "+15 COINS", 1.6f, {0.45f, 1.0f, 0.5f});
        c.sound(SND_LEVELUP, 0.7f, 1.3f);
    }
    void draw(const Ctx& c, const Map&, SceneFrame& s, Builder& b) override {
        const float t = c.time;
        daylight(s, {kMid, 0, kMid}, {1, 0.97f, 0.92f}, 5);
        const vec3 o = origin();
        for (int i = 0; i < 14; ++i) {   // the water it plops into
            const float x0 = -0.95f + i * 0.1357f, x1 = x0 + 0.1357f, y0 = 0.012f * std::sin(t * 2 + i), y1 = 0.012f * std::sin(t * 2 + i + 1);
            b.quad(o + vec3(x0, -0.10f, 0.10f), o + vec3(x1, -0.10f, 0.10f), o + vec3(x1, y1, 0.10f), o + vec3(x0, y0, 0.10f), paint({0.20f, 0.60f, 1.0f}, 2.3f));
            b.quad(o + vec3(x0, y0, 0.102f), o + vec3(x1, y1, 0.102f), o + vec3(x1, y1 + 0.010f, 0.102f), o + vec3(x0, y0 + 0.010f, 0.102f), paint({0.85f, 0.97f, 1.0f}, 2.6f));
        }
        for (const boxes::Body& q : w.body) {
            if (q.gone || q.pos.y < -0.25f) continue;
            const vec3 p = o + vec3(q.pos, 0.045f);
            static const vec3 col[4] = {{0.45f, 0.48f, 0.60f}, {0.98f, 0.25f, 0.22f}, {0.35f, 0.88f, 0.35f}, {0.95f, 0.70f, 0.38f}};
            auto f = b.at(p, 0, 0, q.a);
            const vec3 half(q.half - 0.002f, 0.045f);
            b.box({0, 0, 0}, half, paint(col[q.kind], 2.2f), 0.008f);
            b.box({0, 0, -0.004f}, half + vec3(0.005f, 0.005f, -0.004f), paint({0.06f, 0.05f, 0.09f}, 2), 0);
            const float r = std::min(q.half.x, q.half.y), z = 0.047f;
            if (q.kind == 1) {   // cross
                for (int e = -1; e <= 1; e += 2) { b.sphere({e * r * 0.38f, r * 0.15f, z}, {r * 0.15f, r * 0.17f, 0.004f}, paint({0.1f, 0.02f, 0.04f}, 2), 4, 7); b.tube({{e * r * 0.15f, r * 0.30f, z + 0.002f}, {e * r * 0.62f, r * 0.55f, z + 0.002f}}, r * 0.07f, 4, paint({0.1f, 0.02f, 0.04f}, 2), false); }
                b.tube({{-r * 0.3f, -r * 0.45f, z}, {0, -r * 0.28f, z}, {r * 0.3f, -r * 0.45f, z}}, r * 0.06f, 4, paint({0.1f, 0.02f, 0.04f}, 2));
            } else if (q.kind == 2) {   // the little green ape
                b.sphere({0, -r * 0.12f, z}, {r * 0.70f, r * 0.62f, 0.008f}, paint({0.80f, 1.0f, 0.70f}), 6, 12);
                for (int e = -1; e <= 1; e += 2) { b.sphere({e * (q.half.x + r * 0.15f), r * 0.2f, 0}, {r * 0.28f, r * 0.34f, 0.02f}, paint(col[2] * 0.9f, 2.1f), 5, 8); b.tube({{e * r * 0.52f, r * 0.10f, z + 0.008f}, {e * r * 0.32f, r * 0.30f, z + 0.009f}, {e * r * 0.12f, r * 0.10f, z + 0.008f}}, r * 0.07f, 4, paint({0.05f, 0.1f, 0.05f}, 2)); }
                b.sphere({0, -r * 0.32f, z + 0.006f}, {r * 0.28f, r * (fell ? 0.3f : 0.17f), 0.005f}, paint({0.35f, 0.05f, 0.08f}, 2), 5, 9);
            } else if (q.kind == 3) for (int k = -1; k <= 1; ++k) b.box({0, k * q.half.y * 0.5f, z}, {q.half.x * 0.9f, 0.0012f, 0.001f}, paint({0.55f, 0.35f, 0.16f}, 2), 0);
        }
        for (const boxes::Body& q : w.body) if (q.kind == 2 && !q.gone && q.pos.y > 0) b.torus(o + vec3(q.pos + vec2(0, 0.10f + 0.006f * std::sin(t * 3)), 0.045f), glm::normalize(vec3(0, 1, 0.25f)), 0.038f, 0.006f, 22, 5, Glow({1.0f, 0.85f, 0.3f}, 3.5f));   // his halo
        for (const Bit& q : bits) b.box(q.pos, vec3(0.014f * std::min(1.0f, q.life * 2)), paint({1.0f, 0.35f, 0.3f}, 3), 0);
        b.text("LEVEL " + std::to_string(level + 1) + " OF 12", o + vec3(0, 1.10f, 0.02f), X, Y, 0.075f, {1, 1, 1}, 1.2f);
        button(b, o + vec3(0, -0.055f, 0.13f), {0.20f, 0.040f}, "TRY AGAIN", {0.95f, 0.55f, 0.25f}, false);
        for (int h = 0; h < 2; ++h) if (on[h] && c.hands[h].active) { const int k = at(pen[h]); cursor(b, c.hands[h], o + vec3(pen[h], 0.11f), k >= 0 && w.body[k].kind == 1 ? vec3(1.0f, 0.4f, 0.3f) : vec3(0.6f, 0.8f, 1.0f)); }
    }
    void wrist(std::string& big, std::string& small) const override { big = "LEVEL " + std::to_string(level + 1); small = std::to_string(falls) + (falls == 1 ? " PLOP" : " PLOPS"); }
    std::string objective() const override { return "Pop the red ones"; }
    void bot(Ctx& c, const Map&) override {
        HandIn& g = c.hands[1];
        c.hands[0].active = false;
        g.active = true;
        g.rot = gripFor(-Z);
        g.pos = origin() + vec3(0, 1.3f, 0.6f);
        g.trigger = 0;
        const std::vector<int>& q = plopLevels()[level].order;
        if (phase || nextT > 0 || taken >= (int)q.size()) { wait = 0; return; }
        while (taken < (int)q.size() && w.body[q[taken]].gone) ++taken;
        if (taken >= (int)q.size()) return;
        if ((wait += c.dt) < 1.6f) return;
        g.pos = origin() + vec3(w.body[q[taken]].pos, 0.6f);
        if (wait > 1.7f) { g.trigger = 1; wait = 0; }
    }
    void shot(Ctx& c, const Map&, int which, vec3& head, vec3& at) override {
        deal(which == 9 ? 9 : which ? 11 : 0);
        if (which == 9) { pop(c, 5, 1); bits.clear(); for (int k = 0; k < 24; ++k) { const vec3 u = c.rng->unit(); bits.push_back({origin() + vec3(w.body[5].pos, 0.08f) + u * 0.12f, u, 0.8f}); } }
        head = {kMid + (which == 9 ? 0.1f : 0), 0.55f, kMid + (which == 9 ? 0.0f : 0.35f)};
        at = {kMid, 0.55f, kMid - 0.9f};
    }
};
void buildPlop(Map& m) {
    outdoors(m, "Pop And Plop", "plop", 10, 78);
    Builder& b = m.b;
    toyRoom(m, {0.62f, 0.78f, 1.0f}, {0.72f, 0.88f, 1.0f}, {0.30f, 0.50f, 0.95f});
    const vec3 o = Plop::origin();
    block(b, o + vec3(0, 0.50f, -0.05f), {1.02f, 0.62f, 0.03f}, {0.80f, 0.92f, 1.0f}, M_PLAIN, 1, false);
    for (int i = 0; i < 5; ++i) for (int k = 0; k < 3; ++k) b.sphere(o + vec3(-0.8f + i * 0.4f + k * 0.06f, 0.92f - 0.09f * (i % 2) + 0.015f * (k == 1), -0.018f), {0.055f, 0.035f, 0.004f}, paint({1, 1, 1}), 5, 9);
    for (int e = -1; e <= 1; e += 2) block(b, o + vec3(e * 1.0f, 0.48f, 0.05f), {0.035f, 0.62f, 0.09f}, {0.20f, 0.35f, 0.85f}, M_PLAIN, 1, false);
    block(b, o + vec3(0, -0.075f, 0.05f), {1.02f, 0.025f, 0.09f}, {0.20f, 0.35f, 0.85f}, M_PLAIN, 1, false);
    m.mark("spawn", {kMid, 0, kMid + 0.1f}, 3.14159f);
    lamps(m, 10, {1, 0.97f, 0.92f}, 5);
    m.finish();
}
More* makePlop() { return new Plop(); }
}  // namespace arcade
