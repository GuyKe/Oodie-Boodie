// UNDERROOT: five creatures under an old tree. Dodge with your heart in your hand, and hit them or find out what they need.
#include <algorithm>
#include <cmath>

#include "game/party.h"

using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
struct Underroot : More {
    static constexpr float kMid = 9, kHalf = 0.42f;
    enum State { TALK, MENU, ACTS, SWING, DODGE, AFTER };
    struct Beast { const char* name; float hp; int hurt, need; const char* act[3]; int right; const char* hello; const char* reply[3]; const char* done; const char* line[4]; vec3 col; };
    static constexpr int kBeasts = 5;
    static const Beast& beast(int k) {
        static const Beast b[kBeasts] = {
            {"DUSTBUN", 34, 2, 2, {"SAY IT IS SOFT", "SNEEZE", "STARE"}, 0, "Dustbun rolls out from under a root.", {"It fluffs up to twice its size. It is very proud.", "It sneezes back. There is more of it now.", "It stares. It has no eyelids."}, "Dustbun wants to be picked up, and then to go home.", {"\"pff.\"", "\"pfff!\"", "\"(fluff)\"", "\"pf?\""}, {0.85f, 0.80f, 0.95f}},
            {"GRUMPSHROOM", 44, 3, 2, {"PUSH IT", "TELL A JOKE", "WATER IT"}, 1, "Grumpshroom has been in a mood since spring.", {"It does not move. It is a mushroom.", "\"What do you call a mushroom at a party? A fungi.\" It snorts.", "It is now a WET mushroom in a mood."}, "Grumpshroom is trying very hard not to smile.", {"\"Hmph.\"", "\"Get off my moss.\"", "\"In my day we had SHADE.\"", "\"Hmph!!\""}, {0.95f, 0.40f, 0.35f}},
            {"WEEPWISP", 50, 3, 3, {"LAUGH", "BLOW IT OUT", "LISTEN"}, 2, "Weepwisp drifts closer. It is raining under it.", {"It cries harder.", "How could you even think that?", "It tells you about a candle it knew. You nod."}, "Weepwisp has stopped raining. It feels lighter.", {"\"...oh...\"", "\"nobody asks how a wisp is\"", "\"drip.\"", "\"...sorry about the rain...\""}, {0.45f, 0.75f, 1.0f}},
            {"SIR CLATTER", 62, 4, 3, {"SALUTE", "RUN AWAY", "KNOCK ON HIM"}, 0, "Sir Clatter bars the way! Some of him falls off.", {"He salutes back. An arm falls off. You hand it to him.", "He runs after you, very slowly, in pieces.", "\"Come in!\" says an echo."}, "Sir Clatter says you fight with honour. He would like to stop.", {"\"Have at thee!\"", "\"Mind the elbow!\"", "\"None shall pass! ...Why did you stop?\"", "\"Clank.\""}, {0.75f, 0.80f, 0.90f}},
            {"OLD MOTHER MOSS", 90, 4, 4, {"TALK", "SHOUT", "OFFER A FIGHT"}, 0, "Old Mother Moss keeps the way out. She has kept it for a very long time.", {"You talk about the sun. She has forgotten what colour it is.", "Moss is very good at not hearing.", "\"You are small, and I am the whole hill.\""}, "Old Mother Moss would like to see the sun again. She steps aside.", {"\"Everyone who leaves forgets us.\"", "\"Stay. It is quiet here.\"", "\"Are you not tired, little one?\"", "\"The way up is steep.\""}, {0.45f, 0.85f, 0.40f}}};
        return b[k];
    }
    static vec3 box() { return {kMid, 0.72f, kMid - 0.95f}; }
    static vec3 pad(int k, int n) { return {kMid + (k - (n - 1) / 2.0f) * 0.32f, 0.36f, kMid - 0.72f}; }
    int state = TALK, who = 0, treats = 5, mercy = 0, spared = 0, beaten = 0, after = 0, turn = 0;
    float hp = 24, foe = 1, t0 = 0, safe = 0, hitT = 0, swing = 0, spawn = 0, leave = 0, len = 6;
    std::string says;
    vec2 heart{0, 0};
    struct Shot { vec2 p, v; float r, life; int kind; float a; };
    std::vector<Shot> shots;
    static constexpr float kFull = 24;
    int tune() const override { return who == 4 ? MUS_ARENA : MUS_GAMES; }
    void meet(Ctx& c, int k) { who = k; foe = beast(k).hp; mercy = turn = 0; leave = 0; state = TALK; t0 = 0; after = MENU; says = beast(k).hello; c.sound(SND_SWELL, 0.5f, 0.8f + 0.1f * k); }
    void enter(Ctx& c, const Map&) override {
        const int keep = id;
        *this = Underroot();
        id = keep;
        meet(c, 0);
        c.banner("UNDERROOT", "you fell a very long way", 4, {1.0f, 0.8f, 0.35f});
        says = "Slap the buttons below. When it attacks, your right hand moves the golden heart: dodge! Something rolls out from under a root.";
    }
    void say(const std::string& s, int then) { says = s; state = TALK; t0 = 0; after = then; }
    void attack(Ctx& c) { state = DODGE; t0 = 0; spawn = 0; shots.clear(); heart = vec2(0); len = 5.5f + 0.5f * who; says = beast(who).line[turn % 4]; ++turn; c.sound(SND_BUZZ, 0.3f, 1.6f); }
    void begone(Ctx& c, bool kind) {
        (kind ? spared : beaten)++;
        c.coins(kind ? 20 : 10);
        c.sound(kind ? SND_LEVELUP : SND_POP, 0.8f);
        leave = kind ? 1.0f : -1.0f;
        hp = std::min(kFull, hp + 8);
        if (treats < 5) ++treats;
        say(kind ? "You let it go. It waves, or something like it." : "It is gone. The moss is very quiet.", AFTER);
    }
    void update(Ctx& c, const Map& m) override {
        hitT = std::max(0.0f, hitT - c.dt);
        safe = std::max(0.0f, safe - c.dt);
        if (over(c, m, 10)) return;
        t0 += c.dt;
        const Beast& q = beast(who);
        const bool right = click(c, 1), other = click(c, 0), pull = right || other;
        auto press = [&](int n) {   // a slap, or pointing and the trigger
            for (int k = 0; k < n; ++k) { bool hit = slapped(c, pad(k, n), 0.13f, 0.3f) >= 0; if (pull) for (int h = 0; h < 2; ++h) if (c.hands[h].shooting()) { const vec3 d = aimOf(c.hands[h]), o = pad(k, n) - c.hands[h].pos; hit |= glm::dot(o, d) > 0 && glm::length(o - d * glm::dot(o, d)) < 0.10f; } if (hit) { c.sound(SND_SELECT, 0.8f); return k; } }
            return -1;
        };
        switch (state) {
        case TALK:
            if (t0 < std::max(1.8f, 0.045f * says.size()) && !(pull && t0 > 0.6f)) break;
            if (after == DODGE) attack(c);
            else if (after == AFTER) {
                if (who + 1 < kBeasts) { meet(c, who + 1); break; }
                if (beaten == 0) win(c, "THEY ALL CAME UP WITH YOU", 350, 2); else if (spared == 0) win(c, "YOU CLIMB OUT ALONE", 150, 1); else win(c, "DAYLIGHT", 220, 1);
            } else { state = after; t0 = 0; }
            break;
        case MENU: {
            const int k = press(4);
            if (k == 0) { state = SWING; t0 = 0; swing = 0; }
            else if (k == 1) { state = ACTS; t0 = 0; }
            else if (k == 2) { if (treats > 0) { --treats; hp = std::min(kFull, hp + 10); c.sound(SND_CRUNCH, 0.9f); say("You eat a honey nut. It is only a little dusty. +10", DODGE); } else c.tell("No treats left", 1.5f); }
            else if (k == 3) { if (mercy >= q.need) begone(c, true); else say("It is not ready to stop. Not yet.", DODGE); }
            break; }
        case ACTS: {
            const int k = press(3);
            if (k < 0) break;
            if (k == q.right) ++mercy;
            say(mercy >= q.need && k == q.right ? q.done : q.reply[k], DODGE);
            break; }
        case SWING: {
            swing = std::fmod(t0 * 0.85f, 1.0f);
            const bool hit = (pull && t0 > 0.15f) || (t0 > 0.15f && slapped(c, box(), 0.45f, 1.0f) >= 0);
            if (!hit && t0 < 3.4f) break;
            const float near = hit ? 1 - std::min(1.0f, std::fabs(swing - 0.5f) * 2.4f) : 0, dmg = std::round(16 * near * near);
            foe -= dmg;
            hitT = dmg > 0 ? 0.5f : 0;
            c.sound(dmg > 0 ? SND_SLAP : SND_ROPE, 1, dmg > 12 ? 0.7f : 1);
            c.buzz(-1, dmg / 16);
            if (foe <= 0) begone(c, false);
            else say(dmg <= 0 ? "You miss." : dmg > 12 ? "A mighty smack! " + std::to_string((int)dmg) : "You hit it for " + std::to_string((int)dmg) + ".", DODGE);
            break; }
        case DODGE: {
            const HandIn& h = c.hands[1];
            if (h.active) { vec2 to = vec2(h.pos.x - box().x, h.pos.y - box().y) * 1.6f; to = glm::clamp(to, vec2(-kHalf + 0.03f), vec2(kHalf - 0.03f)); const vec2 d = to - heart; const float l = glm::length(d), most = 1.5f * c.dt; heart += l > most ? d * (most / l) : d; }
            pattern(c);
            for (size_t i = 0; i < shots.size();) {
                Shot& s = shots[i];
                if (s.kind == 2 && s.life > 0) s.v += glm::normalize(heart - s.p + vec2(1e-4f)) * (0.35f * c.dt);
                s.p += s.v * c.dt;
                s.a += c.dt * 4;
                s.life -= c.dt;
                if (s.life <= 0 || std::max(std::fabs(s.p.x), std::fabs(s.p.y)) > kHalf + 0.35f) { s = shots.back(); shots.pop_back(); continue; }
                if (safe <= 0 && glm::length(s.p - heart) < s.r + 0.020f) { hp -= q.hurt; safe = 0.9f; c.sound(SND_HIT, 0.8f, 1.4f); c.buzz(1, 1); }
                ++i;
            }
            if (hp <= 0) { hp = 0; shots.clear(); lose(c, "YOUR HEART FELL ASLEEP", "do not give up, little ape"); return; }
            if (t0 > len) { shots.clear(); state = MENU; t0 = 0; says = mercy >= q.need ? q.done : q.line[turn % 4]; }
            break; }
        default: break;
        }
    }
    void pattern(Ctx& c) {
        if (t0 > len - 0.9f || (spawn -= c.dt) > 0) return;
        const float k = kHalf + 0.12f, hard = 1 + 0.08f * who;
        const int kind = who == 4 ? turn % 5 : (who + (turn > 1 && turn % 3 == 0)) % 5;
        auto put = [&](vec2 p, vec2 v, float r, int kd = 0) { shots.push_back({p, v * hard, r, 5, kd, 0}); };
        switch (kind) {
        case 0: { spawn = 0.20f; const float x = c.rng->range(-kHalf, kHalf), v = c.rng->range(0.30f, 0.50f), r = c.rng->range(0.022f, 0.040f); put({x, k}, {0, -v}, r); break; }   // fluff, falling
        case 1: { spawn = 1.05f; const float gap = c.rng->range(-0.26f, 0.26f), s = c.rng->chance(0.5f) ? 1.0f : -1.0f; for (float y = -kHalf; y <= kHalf; y += 0.075f) if (std::fabs(y - gap) > 0.12f) put({s * k, y}, {-s * 0.42f, 0}, 0.030f, 1); break; }   // walls with a hole
        case 2: { spawn = 0.62f; const float a = c.rng->range(0, 6.28f); put(vec2(std::cos(a), std::sin(a)) * k, vec2(-std::cos(a), -std::sin(a)) * 0.20f, 0.030f, 2); break; }                       // drops that look for you
        case 3: { spawn = 0.42f; const float x = heart.x + c.rng->range(-0.10f, 0.10f); const bool up = c.rng->chance(0.5f); for (int i = 0; i < 3; ++i) put({x, (up ? -k : k) + (up ? -0.065f : 0.065f) * i}, {0, up ? 0.60f : -0.60f}, 0.026f, 1); break; }   // bones of armour, thrown
        default: { spawn = 0.10f; const float a = t0 * 2.6f; for (int i = 0; i < 2; ++i) { const float q = a + i * 3.14159f; put(vec2(std::cos(q), std::sin(q)) * k, vec2(-std::cos(q + 0.55f), -std::sin(q + 0.55f)) * 0.34f, 0.022f, 3); } }   // leaves, round and round
        }
    }
    void creature(Builder& b, const Ctx& c) const {
        const float t = c.time, sh = hitT > 0 ? 0.05f * std::sin(t * 70) : 0;
        vec3 o(kMid + sh, who == 4 ? 0.0f : 0.72f, kMid - 3.1f);
        if (who < 4) { const vec3 s(kMid, 0, kMid - 3.1f); b.lathe(s, {{1.45f, 0}, {1.15f, 0.16f}, {1.0f, 0.62f}, {1.06f, 0.70f}}, 22, paint({0.30f, 0.20f, 0.17f}, 1.9f)); b.cyl(s + Y * 0.69f, s + Y * 0.715f, 1.05f, 1.05f, 22, paint({0.62f, 0.46f, 0.32f}, 1.9f)); for (int i = 1; i < 4; ++i) b.torus(s + Y * 0.715f, Y, 0.26f * i, 0.012f, 26, 4, paint({0.42f, 0.29f, 0.20f}, 1.9f)); }
        float k = 1;
        if (leave > 0 && state == TALK) o += vec3(0.9f * t0, 0.3f * std::fabs(std::sin(t0 * 6)), -0.6f * t0);
        if (leave < 0 && state == TALK) { k = std::max(0.0f, 1 - t0 * 0.8f); if (k <= 0) return; }
        const Beast& q = beast(who);
        const vec3 col = hitT > 0.3f ? vec3(1.6f) : q.col, ink(0.05f, 0.03f, 0.07f);
        const float bob = 0.05f * std::sin(t * 2);
        auto eye = [&](const vec3& p, float r, bool sad) { b.sphere(p, vec3(r) * k, paint({1, 1, 1}, 2.6f), 7, 11); b.sphere(p + glm::normalize(c.head - p) * (r * 0.62f * k), vec3(r * 0.55f) * k, paint(ink, 2), 6, 9); if (sad) b.sphere(p - Y * (0.12f + 0.3f * std::fmod(t, 1.0f)) * k + Z * 0.05f, vec3(0.03f) * k, Glow({0.5f, 0.8f, 1.0f}, 3), 4, 6); };
        const bool happy = mercy >= q.need;
        if (who == 0) {
            const vec3 p = o + Y * (0.75f + bob) * k;
            const float s = (0.62f + 0.08f * mercy) * k;
            b.sphere(p, vec3(s), paint(col, 2.1f), 10, 16);
            Rng g(3);
            for (int i = 0; i < 90; ++i) { const vec3 u = g.unit(); const float l = g.range(0.12f, 0.24f); b.gem(p + u * (s + 0.04f), 0.06f * k, l * k, 3, paint(col * g.range(0.8f, 1.1f), 2.2f)); }
            for (int e = -1; e <= 1; e += 2) { b.sphere(p + vec3(e * 0.22f * k, s * 1.15f, 0), vec3(0.11f, 0.34f, 0.08f) * k, paint(col, 2.2f), 7, 10); b.sphere(p + vec3(e * 0.22f * k, s * 1.15f, 0.06f * k), vec3(0.06f, 0.24f, 0.05f) * k, paint({1.0f, 0.65f, 0.75f}, 2.2f), 6, 9); eye(p + vec3(e * 0.21f, 0.10f, 0.58f) * k, 0.11f, false); }
            b.sphere(p + vec3(0, -0.06f, 0.70f) * k, vec3(0.05f) * k, paint({1.0f, 0.5f, 0.6f}), 5, 8);
        } else if (who == 1) {
            const vec3 p = o + Y * bob * 0.5f;
            b.lathe(p, {{0.42f * k, 0}, {0.46f * k, 0.25f * k}, {0.34f * k, 0.8f * k}, {0.36f * k, 1.0f * k}}, 20, paint({0.97f, 0.90f, 0.78f}, 2.1f));
            b.lathe(p + Y * (0.92f * k), {{0.95f * k, 0}, {0.92f * k, 0.18f * k}, {0.62f * k, 0.52f * k}, {0.25f * k, 0.70f * k}, {0.01f, 0.74f * k}}, 26, paint(col, 2.1f));
            b.cyl(p + Y * (0.915f * k), p + Y * (0.925f * k), 0.94f * k, 0.94f * k, 26, paint({0.98f, 0.84f, 0.74f}, 2));
            for (int i = 0; i < 9; ++i) { const float a = i * 2.4f, r = 0.25f + 0.07f * i; b.sphere(p + vec3(std::cos(a) * r, 1.62f - 0.075f * i, std::sin(a) * r) * k, vec3(0.10f, 0.05f, 0.10f) * k, paint({1, 1, 0.95f}, 2.3f), 5, 8); }
            for (int e = -1; e <= 1; e += 2) { eye(p + vec3(e * 0.16f, 0.66f, 0.36f) * k, 0.085f, false); b.box(p + vec3(e * 0.17f, happy ? 0.80f : 0.755f, 0.43f) * k, vec3(0.11f, 0.022f, 0.03f) * k, paint({0.35f, 0.22f, 0.16f}, 2), 0.01f); }
            b.tube({p + vec3(-0.12f, happy ? 0.44f : 0.36f, 0.42f) * k, p + vec3(0, happy ? 0.38f : 0.44f, 0.45f) * k, p + vec3(0.12f, happy ? 0.44f : 0.36f, 0.42f) * k}, 0.018f * k, 5, paint(ink, 2));
        } else if (who == 2) {
            const vec3 p = o + Y * (1.05f + 2 * bob) * k;
            for (int i = 0; i < 9; ++i) { const float a = i / 8.0f; b.sphere(p + vec3(0.10f * std::sin(t * 2 + i * 0.7f) * a, 0.5f - 1.15f * a, 0) * k, vec3(0.44f * (1 - a * 0.85f)) * k, Glow(glm::mix(col, vec3(0.8f, 0.95f, 1.0f), 1 - a), 1.9f), 8, 13); }
            b.gem(p + Y * 1.05f * k, 0.13f * k, 0.4f * k, 5, Glow({1.0f, 0.85f, 0.5f}, 4));
            for (int e = -1; e <= 1; e += 2) eye(p + vec3(e * 0.17f, 0.48f, 0.40f) * k, 0.095f, !happy);
            b.sphere(p + vec3(0, 0.27f, 0.42f) * k, vec3(0.06f, happy ? 0.03f : 0.08f, 0.04f) * k, paint({0.12f, 0.2f, 0.4f}, 2), 5, 8);
            if (!happy) { for (int e = 0; e < 3; ++e) b.sphere(p + vec3((e - 1) * 0.3f, 1.55f + 0.05f * (e == 1), 0) * k, vec3(0.28f, 0.17f, 0.2f) * k, paint({0.55f, 0.6f, 0.75f}, 2), 6, 10); for (int i = 0; i < 14; ++i) b.box(p + vec3(-0.5f + 0.077f * i, 1.4f - std::fmod(t * 1.8f + i * 0.37f, 1.9f), 0.05f) * k, vec3(0.006f, 0.05f, 0.006f), Glow({0.5f, 0.75f, 1.0f}, 2.2f), 0); }
        } else if (who == 3) {
            const vec3 p = o + Y * (0.10f + std::fabs(bob));
            const Mat st = paint(col, 2.1f), dk = paint(col * 0.55f, 2), gd = paint({1.0f, 0.78f, 0.35f}, 2.2f);
            for (int e = -1; e <= 1; e += 2) {
                b.box(p + vec3(e * 0.20f, 0.28f, 0) * k, vec3(0.12f, 0.26f, 0.13f) * k, st, 0.03f);
                b.box(p + vec3(e * 0.21f, 0.03f, 0.09f) * k, vec3(0.13f, 0.06f, 0.22f) * k, dk, 0.03f);
                const float a = std::sin(t * 2 + e) * 0.08f;
                b.sphere(p + vec3(e * 0.52f, 1.05f, 0) * k, vec3(0.20f) * k, st, 8, 12);
                b.box(p + vec3(e * 0.60f, 0.72f + a, 0.12f) * k, vec3(0.10f, 0.20f, 0.10f) * k, st, 0.03f);
                b.sphere(p + vec3(e * 0.60f, 0.46f + a, 0.18f) * k, vec3(0.12f) * k, dk, 6, 9);
            }
            b.lathe(p + Y * (0.50f * k), {{0.30f * k, 0}, {0.42f * k, 0.30f * k}, {0.46f * k, 0.52f * k}, {0.20f * k, 0.68f * k}}, 18, st);
            b.box(p + vec3(0, 0.88f, 0.40f) * k, vec3(0.03f, 0.18f, 0.05f) * k, gd, 0.01f);
            b.box(p + vec3(0, 0.93f, 0.41f) * k, vec3(0.13f, 0.03f, 0.05f) * k, gd, 0.01f);
            const vec3 h = p + vec3(0, 1.45f + 0.05f * std::fabs(std::sin(t * 4)), 0) * k;
            b.lathe(h - Y * (0.24f * k), {{0.24f * k, 0}, {0.30f * k, 0.12f * k}, {0.29f * k, 0.36f * k}, {0.10f * k, 0.54f * k}, {0.01f, 0.56f * k}}, 18, st);
            b.box(h + vec3(0, 0.02f, 0.24f) * k, vec3(0.20f, 0.055f, 0.08f) * k, paint(ink, 2), 0.01f);
            for (int e = -1; e <= 1; e += 2) b.sphere(h + vec3(e * 0.09f, 0.02f, 0.31f) * k, vec3(0.035f) * k, Glow({1.0f, 0.85f, 0.4f}, 4), 5, 8);
            b.tube({h + Y * (0.30f * k), h + vec3(0, 0.55f, -0.10f) * k, h + vec3(0, 0.50f, -0.40f) * k}, 0.06f * k, 7, paint({0.95f, 0.30f, 0.30f}, 2.2f));
            b.box(p + vec3(0.62f, 0.95f, 0.34f) * k, vec3(0.03f, 0.55f, 0.012f) * k, paint({0.9f, 0.95f, 1.0f}, 2.3f), 0.005f);
            b.box(p + vec3(0.62f, 0.44f, 0.34f) * k, vec3(0.14f, 0.025f, 0.03f) * k, gd, 0.01f);
        } else {
            const vec3 p = o - Z * 0.5f;
            for (int i = 0; i < 4; ++i) b.rock(p + Y * ((0.45f + 0.62f * i) * k), vec3(1.35f - 0.24f * i, 0.62f, 1.05f - 0.18f * i) * k, 50 + i, paint(col * (0.62f + 0.10f * i), 1.9f));
            Rng g(8);
            for (int i = 0; i < 150; ++i) { const float a = g.range(0, 6.28f), y = g.range(0.1f, 2.6f), r = 1.32f - 0.30f * y, l = g.range(0.10f, 0.30f); b.gem(p + vec3(std::cos(a) * r, y, std::sin(a) * r * 0.8f) * k, 0.05f * k, l * k, 3, paint(col * g.range(0.7f, 1.3f), 2)); }
            for (int i = 0; i < 9; ++i) { const float a = 0.35f + i * 0.305f; const vec3 u(std::cos(a), std::sin(a), 0); b.tube({p + vec3(0, 2.5f, 0) * k + u * (0.4f * k), p + vec3(0, 2.6f, 0) * k + u * (0.8f * k), p + vec3(0.08f * std::sin(i * 2.0f), 2.75f, 0.1f) * k + u * (1.2f * k)}, 0.045f * k, 6, paint({0.45f, 0.30f, 0.20f}, 2)); b.sphere(p + vec3(0, 2.75f, 0.1f) * k + u * (1.25f * k), vec3(0.09f) * k, paint(i % 2 ? vec3(1.0f, 0.75f, 0.85f) : vec3(1.0f, 0.95f, 0.6f), 2.4f), 5, 8); }
            for (int e = -1; e <= 1; e += 2) { const vec3 y = p + vec3(e * 0.30f, 1.95f, 0.72f) * k; b.sphere(y, vec3(0.15f, 0.12f, 0.08f) * k, Glow({1.0f, 0.9f, 0.5f}, happy ? 3.5f : 2.4f), 7, 11); b.box(y + Y * (happy ? 0.13f : 0.07f) * k + Z * 0.05f, vec3(0.17f, 0.04f, 0.05f) * k, paint(col * 0.5f, 2), 0.02f); b.tube({p + vec3(e * 1.05f, 1.3f, 0.3f) * k, p + vec3(e * 1.55f, 0.95f + 0.1f * std::sin(t + e), 0.6f) * k, p + vec3(e * 1.35f, 0.35f, 1.0f) * k}, 0.16f * k, 9, paint({0.42f, 0.32f, 0.22f}, 2)); }
            b.tube({p + vec3(-0.25f, happy ? 1.55f : 1.48f, 0.86f) * k, p + vec3(0, happy ? 1.47f : 1.52f, 0.92f) * k, p + vec3(0.25f, happy ? 1.55f : 1.48f, 0.86f) * k}, 0.03f * k, 6, paint({0.10f, 0.12f, 0.06f}, 2));
        }
    }
    static void heartShape(Builder& b, const vec3& p, float s, const vec3& col, float glow) {
        const Mat m = Glow(col, glow);
        for (int e = -1; e <= 1; e += 2) { b.sphere(p + vec3(e * 0.42f, 0.28f, 0) * s, vec3(0.56f, 0.56f, 0.36f) * s, m, 7, 11); b.tube({p + vec3(e * 0.62f, 0.12f, 0) * s, p + vec3(e * 0.30f, -0.42f, 0) * s, p + vec3(0, -0.86f, 0) * s}, 0.26f * s, 7, m); }
        b.sphere(p - Y * (0.15f * s), vec3(0.48f, 0.5f, 0.32f) * s, m, 6, 9);
        b.sphere(p + vec3(-0.45f, 0.45f, 0.28f) * s, vec3(0.15f) * s, Glow(vec3(1), glow + 1), 4, 6);
    }
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) override {
        (void)m;
        const float t = c.time;
        const Beast& q = beast(who);
        daylight(s, {kMid, 0, kMid}, {0.7f, 0.85f, 0.9f}, 4);
        sky(b, c.head, {0.015f, 0.03f, 0.05f}, {0.05f, 0.13f, 0.15f}, {0.02f, 0.05f, 0.05f}, 0);
        for (int i = 0; i < 34; ++i) { const float a = i * 2.4f, r = 2.5f + (i % 7), y = 0.4f + std::fmod(i * 0.61f + t * 0.10f, 3.2f); b.billboard({kMid + std::cos(a + t * 0.05f) * r, y, kMid - 1 + std::sin(a + t * 0.05f) * r}, c.head, 0.10f + 0.03f * std::sin(t * 2 + i), D_SOFT, i % 3 ? vec3(0.4f, 1.0f, 0.7f) : vec3(1.0f, 0.85f, 0.4f), 0.9f, 3); }
        for (int i = 0; i < 7; ++i) b.billboard({kMid, 1.0f + 1.6f * i, kMid - 3.7f}, c.head, 3.6f, D_SOFT, {0.35f, 0.6f, 0.55f}, 0.13f, 2);   // light from the hole, far up
        if (!(state == TALK && after == AFTER && leave < 0 && t0 > 1.3f) && phase != 1) creature(b, c);
        const vec3 o = box();
        const bool open = state == DODGE || state == SWING;
        // the frame: the words are in it, or the fight
        const float w = open ? kHalf + 0.012f : 0.72f, h = open ? kHalf + 0.012f : 0.20f, y = open ? 0 : -0.02f;
        b.box(o + vec3(0, y, -0.02f), {w, h, 0.006f}, paint({0.02f, 0.02f, 0.035f}, 1.9f), 0);
        for (int e = -1; e <= 1; e += 2) { b.box(o + vec3(e * w, y, -0.01f), {0.010f, h + 0.010f, 0.010f}, Glow({0.95f, 0.95f, 0.85f}, 3), 0); b.box(o + vec3(0, y + e * h, -0.01f), {w + 0.010f, 0.010f, 0.010f}, Glow({0.95f, 0.95f, 0.85f}, 3), 0); }
        if (!open) {
            const std::string line = state == ACTS ? "What do you do?" : says;
            const size_t shown = state == TALK ? std::min(line.size(), (size_t)(t0 * 42)) : line.size();
            std::vector<std::string> rows(1);
            size_t from = 0;
            while (from < line.size()) { size_t to = line.find(' ', from); if (to == std::string::npos) to = line.size(); const std::string word = line.substr(from, to - from); if (rows.back().size() + word.size() > 34) rows.push_back(""); rows.back() += (rows.back().empty() ? "" : " ") + word; from = to + 1; }
            size_t left = shown;
            for (size_t i = 0; i < rows.size(); ++i) { const std::string r = rows[i].substr(0, std::min(left, rows[i].size())); left -= std::min(left, rows[i].size() + 1); if (!r.empty()) b.text(r, o + vec3(-0.68f, 0.09f - 0.075f * i, 0), X, Y, 0.058f, {1, 1, 1}, 1.5f, 1); }
        }
        if (state == SWING) {
            for (int i = -10; i <= 10; ++i) { const float k = 1 - std::fabs(i) / 10.0f; b.box(o + vec3(i * 0.039f, 0, 0), {0.012f, 0.05f + 0.22f * k * k, 0.002f}, Glow(glm::mix(vec3(1.0f, 0.25f, 0.2f), vec3(0.4f, 1.0f, 0.4f), k * k), 2), 0); }
            b.box(o + vec3((swing - 0.5f) * 2 * kHalf, 0, 0.01f), {0.010f, 0.36f, 0.006f}, Glow(vec3(1), 5), 0);
            b.text("TRIGGER!", o + vec3(0, -0.36f, 0.01f), X, Y, 0.06f, {1.0f, 0.85f, 0.4f}, 2);
        }
        if (state == DODGE) {
            if (safe <= 0 || std::fmod(t * 9, 1.0f) < 0.5f) heartShape(b, o + vec3(heart, 0.02f), 0.032f, {1.0f, 0.78f, 0.18f}, 3.5f);
            for (const Shot& a : shots) {
                if (std::max(std::fabs(a.p.x), std::fabs(a.p.y)) > kHalf + 0.02f) continue;
                const vec3 p = o + vec3(a.p, 0.02f);
                const Mat k = Glow(a.kind == 2 ? vec3(0.45f, 0.8f, 1.0f) : a.kind == 3 ? vec3(0.55f, 1.0f, 0.45f) : vec3(1.0f), 3.2f);
                if (a.kind == 1) { auto f = b.at(p, 0, 0, a.a); b.box({0, 0, 0}, vec3(a.r * 0.8f, a.r * 0.8f, 0.012f), k, 0.005f); }
                else if (a.kind == 3) { auto f = b.at(p, 0, 0, a.a); b.sphere({0, 0, 0}, {a.r * 1.4f, a.r * 0.6f, 0.01f}, k, 5, 8); }
                else b.sphere(p, vec3(a.r, a.kind == 2 ? a.r * 1.3f : a.r, 0.014f), k, 6, 10);
            }
            sign(b, c.head, {kMid + 1.15f, 1.35f, kMid - 1.9f}, says, 0.07f, {1, 1, 1}, 1.6f);
        }
        const int n = state == MENU ? 4 : state == ACTS ? 3 : 0;
        for (int i = 0; i < n; ++i) {
            static const char* const name[4] = {"FIGHT", "ACT", "TREAT", "SPARE"};
            static const vec3 col[4] = {{1.0f, 0.40f, 0.30f}, {0.40f, 0.80f, 1.0f}, {0.55f, 1.0f, 0.45f}, {1.0f, 0.85f, 0.30f}};
            const vec3 p = pad(i, n), k = n == 4 ? col[i] : col[1];
            const bool gold = n == 4 && i == 3 && mercy >= q.need;
            auto f = b.at(p, 0, -0.5f);
            b.box({0, 0, 0}, {0.145f, 0.055f, 0.012f}, paint({0.03f, 0.03f, 0.05f}, 1.9f), 0.004f);
            for (int e = -1; e <= 1; e += 2) { b.box({e * 0.145f, 0, 0.004f}, {0.006f, 0.060f, 0.012f}, Glow(k, gold ? 4 + 2 * std::sin(t * 8) : 2.4f), 0); b.box({0, e * 0.055f, 0.004f}, {0.150f, 0.006f, 0.012f}, Glow(k, gold ? 4 + 2 * std::sin(t * 8) : 2.4f), 0); }
            const std::string s1 = n == 4 ? (i == 2 ? "TREAT " + std::to_string(treats) : name[i]) : q.act[i];
            const float size = std::min(0.055f, 0.055f * 0.26f / std::max(0.01f, Builder::textWidth(s1, 0.055f)));
            b.text(s1, {0, -size * 0.35f, 0.016f}, X, Y, size, k, 2);
        }
        if (!phase) {
            bar(b, c.head, {kMid - 0.98f, 0.62f, kMid - 0.9f}, 0.34f, 0.045f, hp / kFull, {1.0f, 0.82f, 0.25f});
            heartShape(b, {kMid - 1.19f, 0.625f, kMid - 0.88f}, 0.028f, {1.0f, 0.78f, 0.18f}, 2.6f);
            sign(b, c.head, {kMid - 0.98f, 0.53f, kMid - 0.9f}, std::to_string(std::max(0, (int)hp)) + " / 24", 0.045f, {1, 1, 1}, 1.4f);
            const float up = who == 4 ? 3.75f : who == 0 ? 2.75f : who == 1 ? 2.85f : 3.10f;
            sign(b, c.head, {kMid, up, kMid - 3.0f}, q.name, 0.15f, mercy >= q.need ? vec3(1.0f, 0.9f, 0.3f) : vec3(1), 1.6f);
            bar(b, c.head, {kMid, up - 0.10f, kMid - 3.0f}, 0.9f, 0.05f, foe / q.hp, {0.5f, 1.0f, 0.5f});
        }
        if (phase == 1) for (int i = 0; i < (beaten ? 0 : 5); ++i) b.billboard({kMid - 1.2f + 0.6f * i, 1.2f, kMid - 2.4f}, c.head, 0.8f, D_SOFT, beast(i).col, 0.9f, 3);
        redEdge(b, c, safe > 0.5f ? (safe - 0.5f) * 1.6f : 0);
    }
    void wrist(std::string& big, std::string& small) const override { big = std::to_string(std::max(0, (int)hp)) + " HP"; small = std::to_string(who + 1) + " OF 5   SPARED " + std::to_string(spared); }
    std::string objective() const override { return state == DODGE ? "Dodge!" : std::string(beast(who).name) + ": hit it, or be kind"; }
    void bot(Ctx& c, const Map&) override {
        c.head = {kMid, 0.8f, kMid};
        HandIn& g = c.hands[1];
        c.hands[0].active = true;
        c.hands[0].pos = c.head - Y * 0.5f + Z * 0.3f;
        g.active = true;
        g.vel = vec3(0);
        g.trigger = 0;
        g.pos = c.head - Y * 0.4f + Z * 0.3f;
        auto hit = [&](int k, int n) { if (std::fmod(t0, 0.6f) > 0.4f) { g.pos = pad(k, n); g.vel = {0, -1.5f, 0}; } };
        if (state == MENU) hit(hp < 10 && treats ? 2 : mercy >= beast(who).need ? 3 : 1, 4);
        else if (state == ACTS) hit(beast(who).right, 3);
        else if (state == DODGE) {
            vec2 best = heart;
            float low = 1e9f;
            for (int i = 0; i < 17; ++i) {
                const float a = i * 0.7854f, r = i == 0 ? 0 : i < 9 ? 0.10f : 0.22f;
                const vec2 p = glm::clamp(heart + vec2(std::cos(a), std::sin(a)) * r, vec2(-kHalf + 0.03f), vec2(kHalf - 0.03f));
                float bad = 0.4f * glm::length(p);
                for (const Shot& s : shots) for (float u : {0.0f, 0.12f, 0.25f, 0.4f}) { const vec2 me = glm::mix(heart, p, std::min(1.0f, u * 1.5f / std::max(0.02f, r))); const float d = glm::length(s.p + s.v * u - me) - s.r - 0.02f; if (d < 0.09f) bad += (0.09f - d) * 40 * (d < 0.01f ? 4.0f : 1.0f); }
                if (bad < low) { low = bad; best = p; }
            }
            g.pos = box() + vec3(best / 1.6f, 0.3f);
        }
    }
    void shot(Ctx& c, const Map&, int which, vec3& head, vec3& at) override {
        head = {kMid + 0.1f, 1.0f, kMid + (which == 9 ? 0.25f : 0.55f)};
        at = {kMid, which == 9 ? 1.5f : 1.0f, kMid - 2};
        who = which == 0 ? 1 : which == 1 ? 3 : which == 2 || which == 9 ? 4 : 1;
        foe = beast(who).hp * 0.7f;
        state = MENU;
        says = beast(who).line[1];
        if (which == 1 || which == 9) { attack(c); turn = 2; for (int i = 0; i < 230; ++i) { t0 += 1 / 90.0f; Ctx q = c; q.dt = 1 / 90.0f; pattern(q); for (Shot& s : shots) { s.p += s.v / 90.0f; s.a += 0.04f; } } heart = {0.05f, -0.12f}; }
        c.hands[0].pos = head + vec3(-0.5f, -0.5f, -0.2f);
        c.hands[1].pos = head + vec3(0.5f, -0.5f, -0.2f);
    }
};
void buildUnderroot(Map& m) {
    const float k = Underroot::kMid;
    outdoors(m, "Underroot", "underroot", 18, 1809);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 mid(k, 0, k);
    slab(b, -30, -30, 48, 48, 0.004f, {0.055f, 0.115f, 0.105f}, 1.9f);
    b.cyl(mid - Z * 1.6f + Y * 0.004f, mid - Z * 1.6f + Y * 0.012f, 4.6f, 4.6f, 40, paint({0.055f, 0.115f, 0.085f}, 1.9f));
    b.cyl(mid - Z * 3.1f + Y * 0.010f, mid - Z * 3.1f + Y * 0.018f, 2.0f, 2.0f, 32, paint({0.13f, 0.24f, 0.13f}, 1.9f));
    for (int i = 0; i < 300; ++i) { const float a = g.range(0, 6.28f), r = 7.5f * std::sqrt(g.f()), h = g.range(0.05f, 0.20f), sh = g.range(0.6f, 1.4f); const vec3 p = mid + vec3(std::cos(a) * r, 0, std::sin(a) * r - 1); b.gem(p + Y * h * 0.5f, 0.018f, h, 3, paint(vec3(0.10f, 0.30f, 0.18f) * sh, 2)); }
    for (int i = 0; i < 26; ++i) {   // the roots of a very large tree
        const float a = i * 0.2417f + g.range(-0.06f, 0.06f), r = g.range(8.4f, 11), h = g.range(6, 12), w = g.range(0.35f, 0.85f), in = g.range(1.0f, 3.5f);
        const vec3 d(std::cos(a), 0, std::sin(a)), p = mid + d * r, s = glm::cross(Y, d) * g.range(-1.6f, 1.6f);
        b.tube({p + d * 0.8f - Y * 0.5f, p + Y * (h * 0.3f) + s * 0.4f, p - d * (in * 0.4f) + Y * (h * 0.7f) + s, p - d * in + Y * h + s * 0.4f}, w, 9, paint(vec3(0.17f, 0.12f, 0.14f) * g.range(0.8f, 1.4f), 1.9f));
        for (int q = 0; q < 3; ++q) b.sphere(p + Y * (h * (0.12f + 0.17f * q)) + s * (0.15f + 0.2f * q) - d * (w * 0.75f), vec3(w * 0.45f, w * 0.18f, w * 0.45f), paint(vec3(0.12f, 0.34f, 0.17f) * g.range(0.8f, 1.2f), 2), 5, 8);
    }
    for (int i = 0; i < 30; ++i) {   // glowing caps
        const float a = g.range(0, 6.28f), r = g.range(5.0f, 8.3f), h = g.range(0.12f, 0.75f);
        const vec3 p = mid + vec3(std::cos(a) * r, 0, std::sin(a) * r);
        const vec3 col = i % 3 == 0 ? vec3(0.25f, 0.95f, 0.75f) : i % 3 == 1 ? vec3(0.45f, 0.60f, 1.0f) : vec3(1.0f, 0.75f, 0.35f);
        b.cyl(p, p + Y * h, h * 0.10f, h * 0.07f, 7, paint({0.35f, 0.42f, 0.42f}, 1.9f));
        b.lathe(p + Y * (h * 0.85f), {{h * 0.42f, 0}, {h * 0.36f, h * 0.14f}, {h * 0.12f, h * 0.28f}, {0.004f, h * 0.30f}}, 12, Glow(col, 2.4f));
        if (h > 0.5f) m.lampAt(p + Y * (h + 0.3f), col, 1.8f, 5);
    }
    {   // a small door with a light over it, far too far away, and the hole you came through
        const vec3 p = mid + vec3(0, 0, -7.6f);
        b.box(p + Y * 0.9f, {0.6f, 0.9f, 0.08f}, paint({0.16f, 0.10f, 0.08f}, 1.9f), 0.03f);
        b.torus(p + Y * 1.8f, Z, 0.6f, 0.10f, 24, 6, paint({0.20f, 0.13f, 0.10f}, 1.9f));
        b.sphere(p + vec3(0, 2.65f, 0.2f), vec3(0.09f), Glow({1.0f, 0.8f, 0.4f}, 5), 7, 10);
        b.cyl(mid + Y * 13.8f, mid + Y * 13.9f, 1.8f, 1.8f, 26, Glow({0.75f, 0.9f, 1.0f}, 2.5f));
    }
    m.mark("spawn", mid, 3.14159f);
    lamps(m, 18, {0.55f, 0.75f, 0.8f}, 2.5f);
    m.finish();
}
More* makeUnderroot() { return new Underroot(); }
}  // namespace arcade
