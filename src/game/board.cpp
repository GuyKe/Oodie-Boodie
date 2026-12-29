// BANANA GAMBIT: chess on a carpet in a treehouse, against Professor Kong.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "game/chess.h"
#include "game/party.h"
#include "game/props.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace chess {
State start() {
    static const int8_t back[8] = {ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK};
    State s{};
    for (int i = 0; i < 8; ++i) { s.b[i] = back[i]; s.b[8 + i] = PAWN; s.b[48 + i] = -PAWN; s.b[56 + i] = -back[i]; }
    s.white = true;
    s.castle = 15;
    s.ep = -1;
    return s;
}
static const int kKnight[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
static const int kRay[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
bool attacked(const State& s, int sq, bool white) {
    const int x = sq & 7, y = sq >> 3, k = white ? 1 : -1;
    for (int dx = -1; dx <= 1; dx += 2) { const int px = x + dx, py = y - k; if (px >= 0 && px < 8 && py >= 0 && py < 8 && s.b[py * 8 + px] == k * PAWN) return true; }
    for (const auto& d : kKnight) { const int px = x + d[0], py = y + d[1]; if (px >= 0 && px < 8 && py >= 0 && py < 8 && s.b[py * 8 + px] == k * KNIGHT) return true; }
    for (int r = 0; r < 8; ++r) for (int n = 1; n < 8; ++n) {
        const int px = x + kRay[r][0] * n, py = y + kRay[r][1] * n;
        if (px < 0 || px > 7 || py < 0 || py > 7) break;
        const int p = s.b[py * 8 + px] * k;
        if (!s.b[py * 8 + px]) continue;
        if (p == QUEEN || (n == 1 && p == KING) || (r < 4 ? p == ROOK : p == BISHOP)) return true;
        break;
    }
    return false;
}
static int king(const State& s, bool white) { for (int i = 0; i < 64; ++i) if (s.b[i] == (white ? KING : -KING)) return i; return 0; }
bool check(const State& s) { return attacked(s, king(s, s.white), !s.white); }
State after(const State& s, const Move& m) {
    State r = s;
    const int p = s.b[(int)m.from], k = p > 0 ? 1 : -1, a = std::abs(p);
    r.quiet = a == PAWN || s.b[(int)m.to] ? 0 : s.quiet + 1;
    r.b[(int)m.to] = m.promo ? (int8_t)(k * m.promo) : (int8_t)p;
    r.b[(int)m.from] = 0;
    r.ep = -1;
    if (a == PAWN && m.to == s.ep) r.b[m.to - 8 * k] = 0;
    if (a == PAWN && std::abs(m.to - m.from) == 16) r.ep = (int8_t)((m.to + m.from) / 2);
    if (a == KING && std::abs(m.to - m.from) == 2) { const bool shortSide = m.to > m.from; const int row = m.from & ~7; r.b[row + (shortSide ? 5 : 3)] = (int8_t)(k * ROOK); r.b[row + (shortSide ? 7 : 0)] = 0; }
    for (const int q : {(int)m.from, (int)m.to}) {
        if (q == 4) r.castle &= ~3; else if (q == 60) r.castle &= ~12;
        else if (q == 7) r.castle &= ~1; else if (q == 0) r.castle &= ~2; else if (q == 63) r.castle &= ~4; else if (q == 56) r.castle &= ~8;
    }
    r.white = !s.white;
    return r;
}
static void pseudo(const State& s, std::vector<Move>& out, bool takes) {
    const int k = s.white ? 1 : -1;
    for (int i = 0; i < 64; ++i) {
        const int p = s.b[i] * k, x = i & 7, y = i >> 3;
        if (p <= 0) continue;
        auto put = [&](int to) { if (p == PAWN && (to >> 3) % 7 == 0) out.push_back({(int8_t)i, (int8_t)to, QUEEN}); else out.push_back({(int8_t)i, (int8_t)to, 0}); };
        if (p == PAWN) {
            const int f = i + 8 * k;
            if (!takes || (f >> 3) % 7 == 0) if (!s.b[f]) { put(f); if (!takes && y == (k > 0 ? 1 : 6) && !s.b[f + 8 * k]) put(f + 8 * k); }
            for (int dx = -1; dx <= 1; dx += 2) if (x + dx >= 0 && x + dx < 8 && (s.b[f + dx] * k < 0 || f + dx == s.ep)) put(f + dx);
        } else if (p == KNIGHT || p == KING) {
            for (int d = 0; d < 8; ++d) {
                const int px = x + (p == KING ? kRay[d][0] : kKnight[d][0]), py = y + (p == KING ? kRay[d][1] : kKnight[d][1]);
                if (px < 0 || px > 7 || py < 0 || py > 7) continue;
                const int q = s.b[py * 8 + px] * k;
                if (q < 0 || (q == 0 && !takes)) put(py * 8 + px);
            }
            if (p == KING && !takes && (s.castle >> (s.white ? 0 : 2) & 3) && !attacked(s, i, !s.white)) {
                const int c = s.castle >> (s.white ? 0 : 2);
                if ((c & 1) && !s.b[i + 1] && !s.b[i + 2] && !attacked(s, i + 1, !s.white)) put(i + 2);
                if ((c & 2) && !s.b[i - 1] && !s.b[i - 2] && !s.b[i - 3] && !attacked(s, i - 1, !s.white)) put(i - 2);
            }
        } else for (int r = p == BISHOP ? 4 : 0; r < (p == ROOK ? 4 : 8); ++r) for (int n = 1; n < 8; ++n) {
            const int px = x + kRay[r][0] * n, py = y + kRay[r][1] * n;
            if (px < 0 || px > 7 || py < 0 || py > 7) break;
            const int q = s.b[py * 8 + px] * k;
            if (q > 0) break;
            if (q < 0 || !takes) put(py * 8 + px);
            if (q < 0) break;
        }
    }
}
std::vector<Move> legal(const State& s) {
    std::vector<Move> all, ok;
    pseudo(s, all, false);
    for (const Move& m : all) { const State n = after(s, m); if (!attacked(n, king(n, s.white), !s.white)) ok.push_back(m); }
    return ok;
}
static const int kWorth[7] = {0, 100, 315, 330, 500, 930, 20000};
int score(const State& s) {
    int v = 0, big = 0;
    for (int i = 0; i < 64; ++i) { const int a = std::abs(s.b[i]); if (a > PAWN && a < KING) big += kWorth[a]; }
    for (int i = 0; i < 64; ++i) {
        const int p = s.b[i];
        if (!p) continue;
        const int k = p > 0 ? 1 : -1, a = std::abs(p), x = i & 7, y = p > 0 ? i >> 3 : 7 - (i >> 3);
        const int mid = 6 - std::abs(2 * x - 7) - (std::abs(2 * y - 7) - 1) + 1;   // -7 in a corner, 6 in the middle
        int q = kWorth[a];
        if (a == PAWN) q += y * y * 2 + (x > 1 && x < 6 ? 4 * y : 0) + (big < 2600 ? 6 * y : 0);
        else if (a == KNIGHT) q += mid * 6;
        else if (a == BISHOP) q += mid * 4 + (y == 0 ? -10 : 0);
        else if (a == ROOK) q += y == 6 ? 25 : (x > 2 && x < 5 ? 8 : 0);
        else if (a == QUEEN) q += mid * 2;
        else q += big > 2600 ? (y == 0 ? (x == 6 || x == 2 ? 45 : 5) : -30 * y) : mid * 8;
        v += k * q;
    }
    return s.white ? v : -v;
}
static int rank(const State& s, const Move& m) { return m.promo ? 900 : s.b[(int)m.to] ? 1000 + kWorth[std::abs(s.b[(int)m.to])] - kWorth[std::abs(s.b[(int)m.from])] / 10 : 0; }
static int calm(const State& s, int a, int b, int depth) {
    const int stand = score(s);
    if (stand >= b || depth == 0) return stand;
    a = std::max(a, stand);
    std::vector<Move> q;
    pseudo(s, q, true);
    std::sort(q.begin(), q.end(), [&](const Move& l, const Move& r) { return rank(s, l) > rank(s, r); });
    for (const Move& m : q) {
        if (std::abs(s.b[(int)m.to]) == KING) return 30000;
        const int v = -calm(after(s, m), -b, -a, depth - 1);
        if (v >= b) return v;
        a = std::max(a, v);
    }
    return a;
}
int search(const State& s, int depth, int a, int b) {
    if (depth <= 0) return calm(s, a, b, 5);
    std::vector<Move> q;
    pseudo(s, q, false);
    std::sort(q.begin(), q.end(), [&](const Move& l, const Move& r) { return rank(s, l) > rank(s, r); });
    bool any = false;
    int best = -32000;
    for (const Move& m : q) {
        if (std::abs(s.b[(int)m.to]) == KING) return 30000;
        const State n = after(s, m);
        if (attacked(n, king(n, s.white), !s.white)) continue;
        any = true;
        best = std::max(best, -search(n, depth - 1, -b, -a));
        a = std::max(a, best);
        if (a >= b) break;
    }
    if (!any) return check(s) ? -29000 - depth : 0;
    return best;
}
bool bare(const State& s) {
    int small = 0;
    for (int i = 0; i < 64; ++i) { const int a = std::abs(s.b[i]); if (a == PAWN || a == ROOK || a == QUEEN) return false; small += a == KNIGHT || a == BISHOP; }
    return small < 2;
}
}  // namespace chess

namespace arcade {
using namespace chess;
static constexpr float kSq = 0.15f, kTop = 0.10f, kHere = 6.5f;
static vec3 square(int i) { return {kHere + ((i & 7) - 3.5f) * kSq, kTop, kHere - ((i >> 3) - 3.5f) * kSq}; }
static const char* const kLevel[3] = {"EASY", "MEDIUM", "HARD"};
static const char* const kChat[] = {"Hmm. Interesting. Wrong, but interesting.", "I once beat a coconut in four moves.", "Are you sure? Too late now.", "My mother plays like that. She is a tree.", "Aha! No. Wait. Yes. Aha!", "I could do this with my feet. I have no feet.", "You smell of bananas. That is a compliment.", "This one is called the Slippery Peel."};

struct Gambit : More {
    State s = start();
    std::vector<State> past;
    std::vector<Move> can;
    int level = -1, held = -1, hand = -1, root = 0, bestV = -99999, moves = 0;
    float think = 0, moveT = 0, talk = 0;
    Move best, last{-1, -1, 0};
    vec3 heldAt{0};
    std::vector<int8_t> gone;                        // taken pieces, in order
    static vec3 pad(int k) { return {kHere + (k - 1) * 0.42f, 0.42f, kHere + 0.10f}; }
    void enter(Ctx& c, const Map&) override {
        const int keep = id;
        *this = Gambit();
        id = keep;
        can = legal(s);
        c.banner("BANANA GAMBIT", "How clever is he today?", 5, {1.0f, 0.8f, 0.3f});
        c.tell("Slap EASY, MEDIUM or HARD (or point and pull the trigger)", 9);
    }
    int pointed(const HandIn& g) const {                 // the square a hand is over, or points at
        if (!g.active) return -1;
        vec3 p = g.pos;
        if (std::fabs(p.x - kHere) > 4 * kSq || std::fabs(p.z - kHere) > 4 * kSq || p.y > kTop + 0.28f) {
            const vec3 d = aimOf(g);
            if (d.y > -0.02f) return -1;
            p += d * ((kTop - p.y) / d.y);
        }
        const int x = (int)std::floor((p.x - kHere) / kSq + 4), y = (int)std::floor(4 - (p.z - kHere) / kSq);
        return x < 0 || y < 0 || x > 7 || y > 7 ? -1 : y * 8 + x;
    }
    void play(Ctx& c, const Move& m) {
        const int took = s.b[(int)m.to] ? s.b[(int)m.to] : std::abs(s.b[(int)m.from]) == PAWN && m.to == s.ep ? (s.white ? -PAWN : PAWN) : 0;
        if (took) gone.push_back((int8_t)took);
        past.push_back(s);
        s = after(s, m);
        last = m;
        moveT = 0.45f;
        ++moves;
        can = legal(s);
        c.soundAt(took ? SND_POP : SND_TOCK, square(m.to), 0.9f, took ? 0.8f : 1);
        int same = 0;
        for (const State& q : past) same += q.white == s.white && !std::memcmp(q.b, s.b, 64);
        if (can.empty() && check(s)) {
            if (!s.white) { win(c, "CHECKMATE!", 80 + 120 * level, level * 1000 + std::max(1, 300 - moves)); c.tell("Kong: That does not count. I was hungry.", 6); }
            else { lose(c, "CHECKMATE", "Kong: A pleasure. For me."); }
        } else if (can.empty() || same >= 2 || s.quiet >= 100 || bare(s)) {
            phase = 2;
            overT = 0;
            c.coins(30);
            c.banner("A DRAW", can.empty() ? "nobody can move   +30 COINS" : "nobody can win   +30 COINS", 6, {0.6f, 0.85f, 1.0f});
        } else if (check(s)) { c.tell("CHECK!", 2); c.sound(SND_BELL, 0.6f, 1.4f); }
        root = 0;
        bestV = -99999;
        think = 0;
    }
    void choose(Ctx& c, int k) { level = k; c.sound(SND_CONFIRM); c.tell("You are white. Grip a piece, or point at it and hold the trigger. Let go where it should stand.", 8); }
    void update(Ctx& c, const Map& m) override {
        if (over(c, m, 12)) return;
        moveT = std::max(0.0f, moveT - c.dt);
        const bool click0 = click(c, 0), click1 = click(c, 1);
        if (level < 0) {
            for (int k = 0; k < 3; ++k) {
                bool hit = slapped(c, pad(k), 0.15f) >= 0;
                for (int h = 0; h < 2; ++h) if ((h ? click1 : click0)) { const vec3 q = pad(k) - c.hands[h].pos, d = aimOf(c.hands[h]); hit |= glm::length(q - d * glm::dot(q, d)) < 0.13f && glm::dot(q, d) > 0; }
                if (hit) { choose(c, k); return; }
            }
            return;
        }
        if (s.white) {
            if (held < 0) for (int h = 0; h < 2; ++h) {
                if (!c.grab[h] && !(h ? click1 : click0)) continue;
                const int q = pointed(c.hands[h]);
                if (q >= 0 && s.b[q] > 0) { held = q; hand = h; c.sound(SND_PICKUP, 0.6f, 1.2f); c.buzz(h, 0.4f); break; }
            }
            if (held >= 0) {
                const HandIn& g = c.hands[hand];
                const int q = pointed(g);
                heldAt = q >= 0 ? square(q) + Y * 0.13f : g.pos + aimOf(g) * 0.15f;
                if (g.squeeze < 0.3f && g.trigger < 0.3f) {
                    const int from = held;
                    held = -1;
                    for (const Move& w : can) if (w.from == from && w.to == q) { play(c, w); return; }
                    if (q != from) { c.sound(SND_BUZZ, 0.4f); c.tell(check(s) ? "You are in check: look after your king" : "It cannot go there", 2); }
                }
            }
            return;
        }
        // Kong: one of his moves is looked at in every frame, so nobody notices how hard he works
        think += c.dt;
        if (root < (int)can.size()) {
            const Move& w = can[root++];
            const int noise = level == 0 ? c.rng->i(260) - 130 : level == 1 ? c.rng->i(50) - 25 : c.rng->i(7);
            const int luck = level == 0 ? 130 : level == 1 ? 25 : 7;
            const int v = -search(after(s, w), level, -32000, std::min(32000, luck - bestV)) + noise;   // no need to know how bad the bad ones are
            if (v > bestV) { bestV = v; best = w; }
            return;
        }
        if (think < 1.3f) return;
        const Move w = best;
        play(c, w);
        if (!phase && c.rng->chance(0.22f)) { talk = 3.5f; c.tell(std::string("Kong: ") + kChat[c.rng->i(8)], 3.5f); c.soundAt(SND_GROWL, {kHere, 1, kHere - 1.4f}, 0.4f, 1.5f); }
    }
    static void piece(Builder& b, int p, const vec3& at, float lift) {
        const bool white = p > 0;
        const int a = std::abs(p);
        const vec3 body = white ? vec3(1.0f, 0.86f, 0.35f) : vec3(0.42f, 0.24f, 0.52f), trim = white ? vec3(0.98f, 0.97f, 0.9f) : vec3(1.0f, 0.45f, 0.25f);
        const Mat q = paint(body, 2.3f), w = paint(trim, 2.5f), eye = paint({0.05f, 0.03f, 0.05f}, 2);
        const vec3 o = at + Y * lift, f = white ? -Z : Z;
        const float h = a == PAWN ? 0.055f : a == KING ? 0.125f : a == QUEEN ? 0.115f : a == BISHOP ? 0.095f : a == KNIGHT ? 0.075f : 0.085f;
        b.lathe(o, {{0.052f, 0}, {0.054f, 0.012f}, {0.040f, 0.022f}, {a == ROOK ? 0.036f : 0.022f, 0.035f}, {a == ROOK ? 0.034f : 0.018f, h}, {a == ROOK ? 0.045f : 0.028f, h + 0.008f}, {0.001f, h + 0.012f}}, 12, q);
        b.torus(o + Y * 0.013f, Y, 0.052f, 0.005f, 16, 4, w);
        const vec3 top = o + Y * (h + 0.03f);
        auto face = [&](const vec3& c, float r) {
            b.sphere(c, vec3(r), q, 6, 10);
            b.sphere(c + f * (r * 0.55f) - Y * (r * 0.22f), vec3(0.62f, 0.5f, 0.6f) * r, w, 5, 8);
            for (int e = -1; e <= 1; e += 2) { b.sphere(c + X * (e * r * 1.0f), vec3(0.20f, 0.38f, 0.38f) * r, w, 4, 7); b.sphere(c + f * (r * 0.86f) + X * (e * r * 0.36f) + Y * (r * 0.28f), vec3(r * 0.16f), eye, 3, 5); }
        };
        if (a == PAWN) face(top, 0.032f);
        else if (a == ROOK) { for (int i = 0; i < 6; ++i) { const float t = i * 1.047f; b.box(o + vec3(std::cos(t) * 0.034f, h + 0.018f, std::sin(t) * 0.034f), vec3(0.010f), w, 0); } }
        else if (a == KNIGHT) {   // the one who jumps: an ape with a helmet and a long nose
            b.tube({o + Y * h, o + Y * (h + 0.045f) + f * 0.008f, o + Y * (h + 0.062f) + f * 0.045f}, 0.022f, 8, q);
            b.sphere(o + Y * (h + 0.060f) + f * 0.055f, {0.021f, 0.018f, 0.021f}, w, 5, 8);
            b.tube({o + Y * (h + 0.02f) - f * 0.02f, o + Y * (h + 0.078f) - f * 0.012f, o + Y * (h + 0.088f) + f * 0.028f}, 0.012f, 6, w);
            for (int e = -1; e <= 1; e += 2) b.sphere(o + Y * (h + 0.070f) + f * 0.030f + X * (e * 0.018f), vec3(0.006f), eye, 3, 5);
        } else if (a == BISHOP) { b.lathe(o + Y * h, {{0.022f, 0}, {0.031f, 0.02f}, {0.026f, 0.05f}, {0.006f, 0.075f}, {0.001f, 0.078f}}, 10, q); b.sphere(o + Y * (h + 0.082f), vec3(0.008f), w, 4, 6); b.torus(o + Y * (h + 0.024f), Y, 0.030f, 0.004f, 14, 4, w); }
        else {
            face(top, 0.034f);
            for (int i = 0; i < (a == KING ? 4 : 7); ++i) { const float t = i * 6.283f / (a == KING ? 4 : 7) + 0.4f; b.cyl(top + vec3(std::cos(t) * 0.022f, 0.024f, std::sin(t) * 0.022f), top + vec3(std::cos(t) * 0.032f, 0.052f, std::sin(t) * 0.032f), 0.008f, 0.001f, 5, w); }
            if (a == KING) banana(b, top + Y * 0.048f, 0.07f, white ? vec3(1.0f, 0.95f, 0.6f) : vec3(1.0f, 0.5f, 0.2f), 3, 1.57f);
            else b.sphere(top + Y * 0.055f, vec3(0.010f), w, 4, 6);
        }
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& f, Builder& b) override {
        const float t = c.time;
        daylight(f, {kHere, 0, kHere}, {1.0f, 0.86f, 0.68f}, 5.5f);
        sky(b, c.head, {0.36f, 0.30f, 0.70f}, {1.5f, 0.85f, 0.55f}, {0.4f, 0.3f, 0.4f}, 0.4f);
        b.sphere(c.head + glm::normalize(vec3(-0.5f, 0.16f, -1)) * 140.0f, vec3(13), Glow({1.0f, 0.65f, 0.35f}, 4), 9, 16);
        clouds(b, c.head, t, {1.0f, 0.75f, 0.70f});
        // Kong thinks with his whole body
        ApeLook k;
        k.pos = {kHere, 0, kHere - 1.75f};
        k.scale = 1.9f;
        k.fur = 1;
        k.hat = 3;
        k.tint = {2.6f, 2.0f, 1.7f};
        k.turn = s.white ? 0.12f * std::sin(t * 0.7f) : 0.05f * std::sin(t * 3);
        k.bob = 0.02f * std::sin(t * 1.3f);
        k.arm[0] = true;
        k.hand[0] = {kHere + 0.30f, 1.35f + 0.03f * std::sin(t * 2), kHere - 1.10f};   // his hand on his chin
        if (moveT > 0 && s.white && last.to >= 0) { k.arm[1] = true; k.hand[1] = square(last.to) + Y * (0.22f + 0.2f * (1 - moveT / 0.45f)); }
        if (phase == 1) { k.arm[1] = true; k.hand[1] = {kHere - 0.30f, 1.55f, kHere - 1.15f}; }
        ape(f, b, m, t, k);
        sign(b, c.head, {kHere, 2.62f, kHere - 1.8f}, "PROFESSOR KONG", 0.13f, {1.0f, 0.75f, 0.3f}, 1.5f);
        if (level >= 0 && !s.white && !phase) for (int i = 0; i < 3; ++i) b.sphere({kHere + 0.55f + 0.16f * i, 2.05f + 0.10f * i, kHere - 1.6f}, vec3(0.04f + 0.03f * i) * (0.8f + 0.2f * std::sin(t * 5 + i)), paint({1, 1, 1}), 6, 10);
        for (int h = 0; h < 2; ++h) if (level >= 0 && s.white && held < 0) { const int q = pointed(c.hands[h]); if (q >= 0) b.quad(square(q) + vec3(-kSq / 2, 0.003f, kSq / 2), square(q) + vec3(kSq / 2, 0.003f, kSq / 2), square(q) + vec3(kSq / 2, 0.003f, -kSq / 2), square(q) + vec3(-kSq / 2, 0.003f, -kSq / 2), Glow(s.b[q] > 0 ? vec3(0.3f, 0.9f, 1.0f) : vec3(0.7f), 2.4f)); }
        if (last.to >= 0) for (const int q : {(int)last.from, (int)last.to}) b.torus(square(q) + Y * 0.004f, Y, 0.062f, 0.004f, 20, 4, Glow({1.0f, 0.6f, 0.2f}, 2.5f));
        for (int i = 0; i < 64; ++i) if (s.b[i] && i != held) {
            vec3 at = square(i);
            float up = 0;
            if (i == last.to && moveT > 0) { const float q = smooth01(1 - moveT / 0.45f); at = glm::mix(square(last.from), at, q); up = 0.16f * std::sin(q * 3.14159f); }
            piece(b, s.b[i], at, up);
        }
        if (held >= 0) {
            piece(b, s.b[held], heldAt, 0);
            for (const Move& w : can) if (w.from == held) { if (s.b[(int)w.to]) b.torus(square(w.to) + Y * 0.006f, Y, 0.066f, 0.007f, 22, 5, Glow({1.0f, 0.3f, 0.25f}, 3.5f)); else b.cyl(square(w.to), square(w.to) + Y * 0.006f, 0.026f, 0.026f, 12, Glow({0.35f, 1.0f, 0.5f}, 3)); }
        }
        int side[2] = {0, 0};
        for (const int8_t p : gone) { const int w = p > 0; const int n = side[w]++; piece(b, p, {kHere + (w ? -1 : 1) * (0.76f + 0.11f * (n / 8)), kTop - 0.03f, kHere + (w ? -1 : 1) * (0.5f - 0.13f * (n % 8))}, 0); }
        if (level < 0) for (int k2 = 0; k2 < 3; ++k2) {
            static const vec3 col[3] = {{0.4f, 0.95f, 0.45f}, {1.0f, 0.8f, 0.2f}, {1.0f, 0.35f, 0.3f}};
            const vec3 p = pad(k2) + Y * (0.015f * std::sin(t * 2 + k2));
            b.cyl(p - Z * 0.05f, p, 0.13f, 0.14f, 22, Mat(M_WOOD, {0.8f, 0.5f, 0.3f}, 0, 0.4f, 1.8f));
            b.cyl(p, p + Z * 0.015f, 0.125f, 0.12f, 22, paint(col[k2]));
            b.text(kLevel[k2], p + Z * 0.02f, X, Y, 0.038f, {0.1f, 0.06f, 0.1f}, 0.1f);
        }
    }
    void wrist(std::string& big, std::string& small) const override {
        big = level < 0 ? "CHESS" : s.white ? "YOUR MOVE" : "HE THINKS";
        small = level < 0 ? "PICK A LEVEL" : std::string(kLevel[level]) + "   MOVE " + std::to_string(moves / 2 + 1);
    }
    std::string objective() const override { return "Take the king"; }
    void bot(Ctx& c, const Map&) override {
        for (HandIn& h : c.hands) { h.active = true; h.vel = vec3(0); h.trigger = h.squeeze = 0; h.pos = c.head - Y * 0.1f + Z * 0.2f; }
        if (level < 0) { c.hands[1].pos = pad(0); c.hands[1].vel = {0, 0, -1}; return; }
        if (!s.white || phase) return;
        HandIn& g = c.hands[1];
        if (held < 0) {   // looks one deeper than an easy Kong
            Move top;
            int v = -99999;
            for (const Move& w : can) {
                const State n = after(s, w);
                int again = 0;
                for (const State& q : past) again += !std::memcmp(q.b, n.b, 64);
                const int q = -search(n, 2, -32000, 32000) - 60 * again;
                if (q > v) { v = q; top = w; }
            }
            botTo = top.to;
            g.pos = square(top.from) + Y * 0.05f;
            g.squeeze = 1;
            c.grab[1] = true;
        } else if (hold++ < 3) { g.pos = square(held) + Y * 0.05f; g.squeeze = 1; }
        else { g.pos = square(botTo) + Y * 0.05f; hold = 0; }
    }
    int botTo = 0, hold = 0;
    void shot(Ctx& c, const Map&, int which, vec3& head, vec3& at) override {
        if (which) {
            level = 1;
            static const Move open[] = {{12, 28, 0}, {52, 36, 0}, {6, 21, 0}, {57, 42, 0}, {5, 26, 0}, {61, 34, 0}, {26, 53, 0}, {60, 53, 0}};
            for (const Move& w : open) play(c, w);
            moveT = 0;
            held = 21;
            heldAt = square(38) + Y * 0.12f;
        }
        head = {kHere + (which ? 0.25f : 0), which ? 0.75f : 0.5f, kHere + (which ? 1.05f : 1.05f)};
        at = {kHere, which == 9 ? 0.62f : 0.45f, kHere - 0.9f};
    }
};
void buildChess(Map& m) {
    outdoors(m, "Banana Gambit", "chess", 13, 901);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 mid(kHere, 0, kHere);
    slab(b, -40, -40, 53, 53, -6.0f, {0.20f, 0.36f, 0.26f}, 1.6f);
    for (int i = 0; i < 24; ++i) block(b, {0.27f + i * 0.54f, -0.05f, kHere}, {0.262f, 0.06f, 6.5f}, vec3(0.78f, 0.52f, 0.32f) * g.range(0.86f, 1.1f), M_WOOD, 1.2f, false);   // the deck
    for (int e = 0; e < 4; ++e) {   // a rail of rope and posts
        const float a = e * 1.5708f;
        const vec3 n(std::sin(a), 0, std::cos(a)), s(n.z, 0, -n.x);
        for (int i = -3; i <= 3; ++i) { const vec3 p = mid + n * 6.3f + s * (i * 2.05f); b.cyl(p, p + Y * 1.0f, 0.09f, 0.07f, 8, Mat(M_WOOD, {0.6f, 0.4f, 0.25f}, 0, 1, 1.7f)); b.sphere(p + Y * 1.04f, vec3(0.10f), paint({1.0f, 0.8f, 0.3f}, 2.2f), 6, 9); }
        for (int i = -3; i < 3; ++i) for (const float y : {0.45f, 0.85f}) { const vec3 p = mid + n * 6.3f + s * (i * 2.05f), q = p + s * 2.05f; b.tube({p + Y * y, (p + q) * 0.5f + Y * (y - 0.12f), q + Y * y}, 0.025f, 5, paint({0.85f, 0.72f, 0.5f}, 1.8f)); }
    }
    // a carpet, the board on it, and a tea table
    b.cyl(mid + vec3(0, 0.012f, -0.4f), mid + vec3(0, 0.018f, -0.4f), 3.1f, 3.1f, 48, paint({0.62f, 0.16f, 0.22f}, 1.8f));
    for (const float r : {2.95f, 2.6f, 2.5f}) b.torus(mid + vec3(0, 0.02f, -0.4f), Y, r, 0.03f, 56, 4, paint({1.0f, 0.75f, 0.35f}, 2));
    for (int i = 0; i < 16; ++i) { const float a = i * 0.3927f; b.gem(mid + vec3(std::cos(a) * 2.77f, 0.03f, -0.4f + std::sin(a) * 2.77f), 0.07f, 0.02f, 4, paint({0.95f, 0.85f, 0.6f}, 2)); }
    block(b, mid + Y * (kTop / 2 - 0.004f), {4 * kSq + 0.06f, kTop / 2 - 0.004f, 4 * kSq + 0.06f}, {0.55f, 0.32f, 0.20f}, M_WOOD, 0.7f, false);
    for (int i = 0; i < 64; ++i) { const vec3 p = square(i); const bool dark = ((i & 7) + (i >> 3)) % 2 == 0; b.quad(p + vec3(-kSq / 2, 0, kSq / 2), p + vec3(kSq / 2, 0, kSq / 2), p + vec3(kSq / 2, 0, -kSq / 2), p + vec3(-kSq / 2, 0, -kSq / 2), paint(dark ? vec3(0.30f, 0.52f, 0.36f) : vec3(0.96f, 0.92f, 0.76f), 2)); }
    for (int i = 0; i < 8; ++i) { b.text(std::string(1, (char)('A' + i)), square(i) + vec3(0, 0.002f, 0.105f), X, -Z, 0.028f, {1, 0.85f, 0.5f}, 0.6f); b.text(std::to_string(i + 1), square(i * 8) + vec3(-0.105f, 0.002f, 0), X, -Z, 0.028f, {1, 0.85f, 0.5f}, 0.6f); }
    // his library
    for (int e = -1; e <= 1; e += 2) {
        for (int k = 0; k < 2; ++k) { auto q = b.at({kHere + e * (2.7f + 1.5f * k), 0, kHere - 4.4f + 0.7f * k}, -e * (0.25f + 0.4f * k)); prop::shelf(b, 1.4f, 2.3f, g, 0); b.cbox({0, 1.1f, 0}, {0.7f, 1.1f, 0.2f}); }
        const vec3 l = mid + vec3(e * 2.3f, 0, 1.1f);
        b.cyl(l, l + Y * 1.5f, 0.04f, 0.03f, 8, paint({0.45f, 0.3f, 0.2f}, 1.8f));
        b.sphere(l + Y * 1.6f, vec3(0.16f), Glow({1.0f, 0.75f, 0.4f}, 3), 8, 12);
        for (int k = 0; k < 4; ++k) b.torus(l + Y * (1.48f + 0.08f * k), Y, 0.13f + 0.04f * (k == 1 || k == 2), 0.008f, 14, 4, paint({0.35f, 0.2f, 0.14f}, 1.8f));
        m.lampAt(l + Y * 1.9f, {1.0f, 0.75f, 0.45f}, 2.5f, 8);
    }
    for (int i = 0; i < 12; ++i) { const float a = i * 0.5236f + 0.2f; palm(b, {kHere + std::cos(a) * g.range(9, 14), -6, kHere + std::sin(a) * g.range(9, 14)}, g.range(9, 14), g.range(0.5f, 2.5f), 300 + i); }
    for (int i = 0; i < 26; ++i) { const float a = g.range(0, 6.28f), r = g.range(20, 40); tree(b, {kHere + std::cos(a) * r, -6, kHere + std::sin(a) * r}, g.range(6, 11), {0.24f, 0.44f, 0.30f}, 60 + i); }
    m.mark("spawn", mid + Z * 1.02f, 3.14159f);
    lamps(m, 13, {1.0f, 0.85f, 0.7f}, 4);
    m.finish();
}
More* makeChess() { return new Gambit(); }
}  // namespace arcade
