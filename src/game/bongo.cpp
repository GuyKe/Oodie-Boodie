// BONGO BATTLE: a rival plays a tune, and you play it back on four drums hanging in front of you.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "audio/songs.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Bongo::kSize / 2, kStageY = 0.9f, kReach = 0.175f;
static const vec3 kLane[4] = {{1.0f, 0.78f, 0.08f}, {1.0f, 0.36f, 0.12f}, {0.30f, 0.95f, 0.30f}, {1.0f, 0.28f, 0.72f}};
struct Star { vec3 col, tint; int fur, hat; float scale; };
static const Star kStar[songs::kSongs] = {{{0.35f, 0.85f, 1.0f}, {1.7f, 2.4f, 3.2f}, 0, 6, 2.7f}, {{1.0f, 0.45f, 0.15f}, {3.4f, 1.7f, 1.0f}, 1, 3, 2.9f}, {{0.85f, 0.35f, 1.0f}, {2.7f, 1.5f, 3.6f}, 2, 5, 3.2f}};
static Mat paint(const vec3& c, float k = 2.4f) { return Mat(M_PLAIN, c, 0, 1, k); }

vec3 Bongo::rival() { return {kC, kStageY, 8.3f}; }
vec3 Bongo::rivalDrum(int l) { return rival() + vec3((l - 1.5f) * 1.0f, 0.85f, 2.1f); }
vec3 Bongo::drum(int l) const { const float x = l - 1.5f; return kit + vec3(x * 0.33f, 0, 0.055f * x * x); }   // a shallow arc round you
float Bongo::length() const { return songs::kPhrases * 2 * songs::phraseLen(song); }

void Bongo::build(Map& m) {
    m.name = "Bongo Battle";
    m.lightFile = "bongo.olv";
    m.rng = Rng(2024);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("THE CLEARING STAGE", 0, 0, kSize, kSize, 9, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    boundary(b, 0, 0, kSize, kSize, 9);
    ground(b, -14, -14, kSize + 14, kSize + 14, {0.20f, 0.36f, 0.30f}, M_SOIL, 4);
    // the dance floor
    static const vec3 tile[4] = {{0.36f, 0.20f, 0.62f}, {0.20f, 0.32f, 0.70f}, {0.52f, 0.20f, 0.56f}, {0.16f, 0.44f, 0.60f}};
    for (int i = 0; i < 10; ++i) for (int j = 0; j < 9; ++j) {
        const vec3 p(kC - 4.5f + i, 0.03f, 10.9f + j);
        block(b, p, {0.485f, 0.03f, 0.485f}, tile[(i * 3 + j * 5 + (i * j) % 3) % 4], M_TILE, 1, false);
    }
    // the stage: a great slice of tree
    b.cyl({kC, 0, 6.6f}, {kC, kStageY, 6.6f}, 5.2f, 5.0f, 40, Mat(M_WOOD, {0.62f, 0.40f, 0.22f}, 0, 1.5f, 1.7f), false);
    b.cyl({kC, kStageY - 0.02f, 6.6f}, {kC, kStageY, 6.6f}, 5.05f, 5.0f, 40, Mat(M_WOOD, {0.90f, 0.68f, 0.42f}, 0, 2, 1.9f), true);
    for (int k = 1; k < 6; ++k) b.torus({kC, kStageY + 0.004f, 6.6f}, Y, k * 0.86f, 0.018f, 48, 4, paint({0.42f, 0.25f, 0.12f}, 1.8f));   // its rings
    b.cbox({kC, kStageY / 2, 6.6f}, {3.6f, kStageY / 2, 3.6f});
    b.cbox({kC, kStageY / 2, 6.6f}, {4.7f, kStageY / 2, 1.8f});
    // behind it, a carved wooden face as big as a house
    const vec3 f(kC, 4.0f, 1.9f);
    b.sphere(f, {4.0f, 4.4f, 0.9f}, Mat(M_WOOD, {0.55f, 0.32f, 0.20f}, 0, 2, 1.5f), 14, 26);
    for (int e = -1; e <= 1; e += 2) {
        b.sphere(f + vec3(e * 1.45f, 1.1f, 0.72f), {0.95f, 0.62f, 0.30f}, paint({0.10f, 0.05f, 0.05f}), 9, 16);
        b.tube({f + vec3(e * 0.5f, 1.75f, 1.0f), f + vec3(e * 1.4f, 2.25f, 0.95f), f + vec3(e * 2.6f, 1.9f, 0.75f)}, 0.20f, 8, paint({0.95f, 0.65f, 0.15f}, 1.9f));
        b.torus(f + vec3(e * 4.1f, 0.2f, 0), Z, 0.7f, 0.14f, 24, 8, paint({0.95f, 0.70f, 0.15f}, 1.9f));
        for (int k = 0; k < 3; ++k) b.tube({f + vec3(e * 2.2f, -0.35f - k * 0.45f, 0.80f), f + vec3(e * 3.3f, -0.10f - k * 0.42f, 0.55f)}, 0.09f, 6, paint(kLane[k], 1.9f));
    }
    b.sphere(f + vec3(0, 0.0f, 1.0f), {0.62f, 0.85f, 0.42f}, Mat(M_WOOD, {0.70f, 0.42f, 0.25f}, 0, 1, 1.6f), 9, 14);
    b.sphere(f + vec3(0, -2.0f, 0.62f), {1.75f, 0.75f, 0.36f}, paint({0.12f, 0.03f, 0.05f}), 9, 18);
    for (int k = 0; k < 7; ++k) { const vec3 p = f + vec3((k - 3) * 0.44f, -1.42f - 0.02f * (k - 3) * (k - 3), 0.95f); block(b, p, {0.18f, 0.20f, 0.05f}, {0.98f, 0.95f, 0.85f}, M_PLAIN, 1, false); }
    for (int k = 0; k < 13; ++k) {   // feathers
        const float a = (k - 6) * 0.17f;
        const vec3 d(std::sin(a), std::cos(a), -0.15f), p = f + vec3(std::sin(a) * 3.6f, std::cos(a) * 3.9f, -0.2f);
        b.sphere(p + d * 1.3f, {0.36f, 1.35f, 0.10f}, paint(kLane[k % 4], 1.7f), 7, 10);
    }
    // loudspeakers made of hollow logs
    for (int e = -1; e <= 1; e += 2) for (int k = 0; k < 3; ++k) {
        const vec3 p(kC + e * (6.4f + 0.25f * (k & 1)), 0.75f + k * 1.42f, 8.4f - 0.2f * k);
        b.cyl(p - Z * 0.9f, p + Z * 0.55f, 0.72f, 0.75f, 22, Mat(M_WOOD, vec3(0.62f, 0.42f, 0.26f), 0, 1, 1.6f), true);
        b.torus(p + Z * 0.55f, Z, 0.68f, 0.07f, 28, 7, paint(kLane[(k + (e > 0)) % 4], 2.2f));
        b.cbox(p, {0.7f, 0.7f, 0.8f});
    }
    for (int i = 0; i < 26; ++i) {
        const float a = i * 0.2417f, r = g.range(14.5f, 21);
        palm(b, {kC + std::cos(a) * r, 0, kC + std::sin(a) * r}, g.range(6, 13), g.range(0.3f, 2.0f), 900 + i);
    }
    for (int i = 0; i < 90; ++i) {
        const float a = g.range(0, 6.28f), r = g.range(9.5f, 17);
        const vec3 p(kC + std::cos(a) * r, 0.05f, kC + std::sin(a) * r);
        if (p.z < 10.5f && std::fabs(p.x - kC) < 8) continue;
        const float w = g.range(0.25f, 0.8f), h = g.range(0.2f, 0.5f);
        b.sphere(p, {w, h, w}, paint(vec3(0.08f, 0.40f, 0.26f) * g.range(0.6f, 1.3f), 1.5f), 5, 8);
    }
    m.mark("spawn", {kC, 0, 15.2f}, 3.14159f);
    for (int i = 0; i < 4; ++i) m.lampAt({kC + (i % 2 ? 6 : -6), 6, i / 2 ? 17.0f : 9.0f}, {0.9f, 0.75f, 1.0f}, 3.5f, 18);
    m.finish();
}

// ---------------------------------------------------------------------------------------------- playing
void Bongo::enter(Ctx& c, const Map&) {
    *this = Bongo();
    kit = c.head + vec3(0, -0.24f, -0.50f);
    song = std::min(c.save->bongoBeat, songs::kSongs - 1);
    c.banner("BONGO BATTLE", "slap a drum to pick a rival", 5, {1.0f, 0.75f, 0.15f});
    c.tell("Four drums hang in front of you. Slap them!", 7);
}
void Bongo::start(Ctx& c, int which) {
    song = which;
    state = PLAY;
    notes.clear();
    sparks.clear();
    combo = best = hit = perfect = missed = segment = theirNext = stars = 0;
    health = 0.5f;
    miss = overT = wordT = 0;
    const float step = songs::stepLen(song), phrase = songs::phraseLen(song);
    clock = -4 * phrase / songs::kBeats;   // four clicks first
    for (int p = 0; p < songs::kPhrases; ++p)
        for (int i = 0; i < songs::kSteps; ++i)
            for (int l = 0; l < kLanes; ++l)
                if (songs::on(songs::kSong[song].lead[p][i], l)) notes.push_back({(p * 2 + 1) * phrase + i * step, l, p, i, 0});
    c.banner(songs::kSong[song].rival, songs::kSong[song].name, 2.6f, kStar[song].col);
}
void Bongo::burst(Ctx& c, const vec3& at, int lane, int n) {
    for (int i = 0; i < n && sparks.size() < 160; ++i) { const vec3 u = c.rng->unit(); const float v = c.rng->range(0.6f, 1.9f); sparks.push_back({at, u * v + vec3(0, 0.8f, -0.6f), 0.6f, lane}); }
}
void Bongo::strike(Ctx& c, int l, int h) {
    flash[l] = 1;
    c.buzz(h, 0.55f);
    if (state == PICK) {
        if (l >= songs::kSongs) { c.sound(SND_BONGO, 0.6f, 2); return; }
        if (l > c.save->bongoBeat) { c.sound(SND_BUZZ, 0.6f); c.tell("Beat " + std::string(songs::kSong[l - 1].rival) + " first", 2.5f); return; }
        c.sound(SND_CONFIRM, 0.8f);
        start(c, l);
        return;
    }
    if (state != PLAY) return;
    int near = -1;
    for (int i = 0; i < (int)notes.size(); ++i) {
        const Note& n = notes[i];
        if (n.state || n.lane != l || std::fabs(n.at - clock) > kGood) continue;
        if (near < 0 || std::fabs(n.at - clock) < std::fabs(notes[near].at - clock)) near = i;
    }
    if (near < 0) { c.sound(SND_TOCK, 0.35f, 1 + 0.12f * l); return; }   // nothing there: no harm done
    Note& n = notes[near];
    n.state = 1;
    const bool sharp = std::fabs(n.at - clock) < kPerfect;
    ++hit;
    perfect += sharp;
    best = std::max(best, ++combo);
    health = std::min(1.0f, health + (sharp ? 0.024f : 0.015f));
    c.sound(SND_BONGO, sharp ? 1.0f : 0.8f, songs::pitch(song, n.phrase, n.step, l));
    burst(c, drum(l), l, sharp ? 9 : 4);
    word = sharp ? "PERFECT" : "GOOD";
    wordT = 0.5f;
    if (combo % 25 == 0) { c.tell(std::to_string(combo) + " IN A ROW!", 1.8f); c.sound(SND_LEVELUP, 0.35f, 1.5f); }
}
void Bongo::update(Ctx& c, const Map&) {
    const float dt = c.dt;
    for (int l = 0; l < kLanes; ++l) { flash[l] = std::max(0.0f, flash[l] - dt * 5); theirs[l] = std::max(0.0f, theirs[l] - dt * 4); }
    wordT = std::max(0.0f, wordT - dt);
    miss = std::max(0.0f, miss - dt);
    for (size_t i = 0; i < sparks.size();) {
        Spark& p = sparks[i];
        p.vel.y -= 4 * dt;
        p.pos += p.vel * dt;
        if ((p.life -= dt) <= 0) { p = sparks.back(); sparks.pop_back(); } else ++i;
    }
    // the drums stay within reach, whatever height you are
    vec3 want = c.head + vec3(0, -0.24f, -0.50f);
    want.y = std::max(want.y, 0.34f);
    const float off = glm::length(want - kit);
    if (off > 2.5f) kit = want;
    else if (off > (state == PLAY ? 0.30f : 0.12f)) kit += (want - kit) * std::min(1.0f, 2.5f * dt);
    beat = clock * songs::kSong[song].bpm / 60;
    if (state == PLAY) {
        const float old = clock, one = 60 / songs::kSong[song].bpm, phrase = songs::phraseLen(song), step = songs::stepLen(song);
        clock += dt;
        if (clock < 0 && (std::floor(clock / one) != std::floor(old / one) || old <= -4 * one)) c.sound(SND_TOCK, 1.0f, clock > -one ? 1.5f : 1.0f);
        while (segment < songs::kPhrases * 2 && clock >= segment * phrase) { c.sound(SND_BAND0 + song * 2 + ((segment / 2) & 1), 0.62f); ++segment; }
        while (theirNext < songs::kPhrases * 2 * songs::kSteps && clock >= theirNext * step) {
            const int slot = theirNext / songs::kSteps, i = theirNext % songs::kSteps;
            ++theirNext;
            if (slot & 1) continue;
            for (int l = 0; l < kLanes; ++l) if (songs::on(songs::kSong[song].lead[slot / 2][i], l)) { theirs[l] = 1; c.sound(SND_BONGO, 0.5f, songs::pitch(song, slot / 2, i, l)); }
        }
        static const float cost[songs::kSongs] = {0.050f, 0.054f, 0.058f};
        for (Note& n : notes) if (!n.state && clock > n.at + kGood) {
            n.state = 2;
            ++missed;
            if (combo >= 10) c.sound(SND_BACK, 0.4f, 0.7f);
            combo = 0;
            health -= cost[song];
            miss = 0.4f;
            word = "MISS";
            wordT = 0.4f;
        }
        const bool lost = health <= 0;
        if (lost || clock > length() + 0.6f) {
            state = OVER;
            overT = 0;
            won = !lost;
            if (won) {
                stars = accuracy() >= 92 ? 3 : accuracy() >= 78 ? 2 : 1;
                const bool first = c.save->bongoBeat == song;
                const int pay = 25 * stars * (song + 1) + (first ? 100 : 0);
                c.save->bongoBeat = std::max(c.save->bongoBeat, song + 1);
                c.save->bongoBest = std::max(c.save->bongoBest, best);
                ++c.save->bongoWins;
                c.coins(pay);
                c.banner(std::string("YOU OUTPLAYED ") + songs::kSong[song].rival + "!", std::to_string(accuracy()) + "%   best run " + std::to_string(best) + "   +" + std::to_string(pay) + " COINS", 7, {1.0f, 0.85f, 0.2f});
                c.sound(SND_LEVELUP);
                c.sound(SND_QUEST);
                for (int l = 0; l < kLanes; ++l) burst(c, drum(l) + vec3(0, 0.3f, -0.8f), l, 24);
            } else {
                c.banner(std::string(songs::kSong[song].rival) + " WINS", "listen first, then play it back", 6, {1.0f, 0.35f, 0.3f});
                c.sound(SND_BUZZ, 1, 0.6f);
            }
        }
    } else {
        clock += dt;
        if (state == OVER && (overT += dt) > 7) {
            state = PICK;
            c.tell("Slap a drum to play again", 4);
        }
    }
    // hands on drums
    for (int h = 0; h < 2; ++h) {
        const HandIn& g = c.hands[h];
        const vec3 tip = g.pos + glm::normalize(g.rot * vec3(0, -0.35f, -1)) * 0.06f;
        for (int l = 0; l < kLanes; ++l) {
            const float d = std::min(glm::length(tip - drum(l)), glm::length(g.pos - drum(l)));
            if (!g.active || d > kReach + 0.03f) { in[h][l] = false; continue; }
            if (in[h][l] || d > kReach) continue;
            in[h][l] = true;
            if (glm::length(g.vel) > 0.45f) { strike(c, l, h); break; }
        }
    }
}

// ---------------------------------------------------------------------------------------------- the show
static void hanging(Builder& b, const vec3& p, const vec3& face, float r, const vec3& col, float lit, bool dim) {   // a drum: its skin is at p
    const vec3 back = p - face * (r * 1.3f);
    b.cyl(back, p - face * 0.004f, r * 0.72f, r, 20, Mat(M_WOOD, vec3(0.72f, 0.42f, 0.22f) * (dim ? 0.5f : 1.0f), 0, 0.4f, 1.8f), true);
    b.cyl(p - face * 0.004f, p + face * (0.004f + 0.02f * lit), r * 0.93f, r * (0.90f - 0.12f * lit), 20, paint(glm::mix(dim ? vec3(0.4f) : vec3(0.98f, 0.92f, 0.78f), col, 0.25f + 0.75f * lit), 2.4f + 2 * lit), true);
    b.torus(p, face, r * 0.97f, r * 0.10f, 24, 6, paint(dim ? vec3(0.35f) : col, 2.5f + 2.5f * lit));
}
void Bongo::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) {
    s.fog = glm::vec4(0);
    const float t = c.time, bpm = songs::kSong[song].bpm, bt = state == PLAY ? beat : t * bpm / 60, pulse = std::exp(-4.5f * (bt - std::floor(bt)));
    const Star& star = kStar[song];
    daylight(s, {kC, 0, 10}, glm::mix(vec3(1.0f, 0.85f, 0.75f), star.col, 0.35f), 5.5f);
    sky(b, c.head, {0.05f, 0.03f, 0.18f}, {0.55f, 0.18f, 0.48f}, {0.10f, 0.12f, 0.20f}, 1);
    b.sphere(c.head + glm::normalize(vec3(-0.55f, 0.55f, -0.75f)) * 140.0f, vec3(9), Glow({1.0f, 0.92f, 0.75f}, 3), 10, 18);
    // ---- lights
    for (int i = 0; i < 6; ++i) {
        const vec3 from(kC + (i - 2.5f) * 2.6f, 9.0f, 4.0f + 0.7f * (i % 2));
        const vec3 to(kC + (i - 2.5f) * 1.6f + 2.2f * std::sin(t * 0.8f + i * 1.7f), 0.3f, 9.5f + 2.0f * std::cos(t * 0.6f + i * 2.1f));
        const vec3 d = glm::normalize(to - from), side = glm::normalize(glm::cross(d, c.head - from));
        const vec3 q[4] = {to - side * 1.35f, to + side * 1.35f, from + side * 1.35f, from - side * 1.35f};
        b.decalQuad(q, D_CONE, kLane[i % 4], 0.20f + 0.22f * pulse, 1);
        b.sphere(from, vec3(0.16f), Glow(kLane[i % 4], 4), 5, 8);
    }
    for (int i = 0; i < 40; ++i) {   // bulbs round the stage
        const float a = 0.35f + i * (2.44f / 39);
        const bool on = ((int)std::floor(bt * 2) + i) % 4 == 0;
        b.sphere({kC + std::cos(a) * 5.08f, 0.62f, 6.6f + std::sin(a) * 5.08f}, vec3(0.055f), Glow(on ? kLane[(i / 4) % 4] : vec3(0.45f, 0.30f, 0.16f), on ? 5.0f : 1.7f), 4, 7);
    }
    for (int e = -1; e <= 1; e += 2) {   // eyes of the great face, and the speakers' skins
        const vec3 eye(kC + e * 1.45f, 5.1f, 2.95f);
        b.sphere(eye + vec3(0.25f * std::sin(t * 0.7f), 0, 0), {0.34f, 0.34f, 0.12f}, Glow(star.col, 2.4f + 3.0f * pulse), 7, 12);
        for (int k = 0; k < 3; ++k) {
            const vec3 p(kC + e * (6.4f + 0.25f * (k & 1)), 0.75f + k * 1.42f, 8.96f - 0.2f * k);
            b.cyl(p, p + Z * (0.03f + 0.13f * pulse), 0.60f, 0.40f, 22, paint({0.20f, 0.16f, 0.24f}, 2), true);
            b.sphere(p + Z * (0.05f + 0.14f * pulse), {0.20f, 0.20f, 0.09f}, paint(kLane[(k + (e > 0)) % 4], 2.4f), 6, 12);
        }
    }
    b.text("BONGO BATTLE", {kC, 9.6f, 2.6f}, X, Y, 0.95f, {1.0f, 0.82f, 0.25f}, 2.0f + pulse);
    // ---- the rival
    ApeLook r;
    r.pos = rival();
    r.scale = star.scale;
    r.tint = star.tint;
    r.fur = star.fur;
    r.hat = star.hat;
    r.bob = 0.07f * pulse * star.scale - (state == OVER && won ? 0.35f : 0);
    r.turn = 0.18f * std::sin(bt * 1.5708f);
    for (int h = 0; h < 2; ++h) {   // the hand nearest to whichever drum it is playing. Its left is your right.
        int l = h ? 1 : 2;
        for (int k = 0; k < 2; ++k) { const int q = h ? k : 3 - k; if (theirs[q] > theirs[l]) l = q; }
        r.arm[h] = true;
        const float up = 0.75f * (1 - smooth01(theirs[l] * 1.4f));
        r.hand[h] = rivalDrum(l) + vec3(0, 0.20f + up * (0.6f + 0.4f * std::fabs(std::sin(bt * 1.5708f + h))), -0.10f);
    }
    ape(s, b, m, t, r);
    for (int l = 0; l < kLanes; ++l) {
        const vec3 p = rivalDrum(l);
        hanging(b, p, Y, 0.44f, kLane[l], theirs[l], false);
        b.cyl(p - Y * 0.5f, {p.x, kStageY, p.z}, 0.05f, 0.09f, 8, Mat(M_WOOD, {0.5f, 0.3f, 0.17f}, 0, 1, 1.7f), false);
        if (theirs[l] > 0) b.torus(p + Y * (0.05f + 0.5f * (1 - theirs[l])), Y, 0.42f + 0.45f * (1 - theirs[l]), 0.03f * theirs[l], 26, 5, Glow(kLane[l], 4));
    }
    // ---- the crowd: they bounce for whoever is winning
    static const vec3 fur[6] = {{3.2f, 2.2f, 1.2f}, {1.4f, 2.6f, 3.2f}, {3.2f, 1.5f, 1.6f}, {1.6f, 3.0f, 1.5f}, {3.0f, 2.8f, 1.2f}, {2.4f, 1.6f, 3.2f}};
    for (int i = 0; i < 10; ++i) {
        const int e = i % 2 ? 1 : -1, k = i / 2;
        ApeLook q;
        q.pos = {kC + e * (3.75f + 0.8f * k), 0, 12.1f + 0.35f * k + 0.7f * (k % 2)};
        q.yaw = yawOf(glm::normalize(vec3(kC, 0, 15.5f) - q.pos));
        q.scale = 0.85f + 0.09f * ((i * 7) % 4);
        const float joy = state == PLAY ? 0.35f + health : 1.0f, hop = std::fabs(std::sin((bt + (i % 3) * 0.08f) * 3.14159f)) * joy;
        q.pos.y = 0.16f * hop;
        q.tint = fur[i % 6];
        q.fur = i % kFurs;
        q.hat = i % 3 ? 0 : 1 + i % 8;
        if (hop > 0.35f || health > 0.7f) for (int h = 0; h < 2; ++h) { q.arm[h] = true; const vec3 fw = dirOf(q.yaw), lf = glm::cross(Y, fw); q.hand[h] = q.pos + lf * ((h ? -0.38f : 0.38f) * q.scale) + fw * 0.15f + Y * (q.scale * (1.0f + 0.28f * hop)); }
        ape(s, b, m, t, q);
    }
    // ---- your drums
    const vec3 face = glm::normalize(vec3(0, 0.42f, 1));
    for (int l = 0; l < kLanes; ++l) {
        const vec3 p = drum(l);
        const bool locked = state == PICK && l < songs::kSongs && l > c.save->bongoBeat;
        hanging(b, p, face, 0.125f, kLane[l], flash[l], locked || (state == PICK && l >= songs::kSongs));
        if (state == PICK && l < songs::kSongs) {
            b.text(songs::kSong[l].rival, p + vec3(0, 0.215f, 0.0f), X, Y, 0.034f, locked ? vec3(0.6f) : kStar[l].col, 1.4f);
            b.text(locked ? "LOCKED" : l < c.save->bongoBeat ? "BEATEN" : "SLAP ME", p + vec3(0, 0.165f, 0.0f), X, Y, 0.026f, locked ? vec3(0.5f) : vec3(1, 0.95f, 0.8f), 0.9f);
        }
    }
    if (state == PLAY) {
        // four roads of light, and the fruit that comes down them
        for (int l = 0; l < kLanes; ++l) {
            const vec3 a = drum(l), z = rivalDrum(l) + Y * 0.35f;
            const float w = 0.035f, v = 0.16f;
            const vec3 q[4] = {a - X * w, a + X * w, z + X * v, z - X * v};
            b.decalQuad(q, D_PANE, kLane[l], 0.22f + 0.45f * flash[l], 2, 0.6f);
        }
        const float one = 60 / bpm;
        for (float k = std::ceil(beat); k < beat + kAhead / one; k += 1) {   // bars across, on every beat
            const float far = (k - beat) * one / kAhead;
            const vec3 a = glm::mix(drum(0), rivalDrum(0) + Y * 0.35f, far), z = glm::mix(drum(3), rivalDrum(3) + Y * 0.35f, far);
            b.cyl(a, z, 0.004f + 0.008f * far, 0.004f + 0.008f * far, 4, Glow({0.75f, 0.7f, 1.0f}, 1.6f), false);
        }
        for (const Note& n : notes) {
            const float far = (n.at - clock) / kAhead;
            if (n.state == 1 || far > 1 || far < -0.12f) continue;
            const vec3 p = glm::mix(drum(n.lane), rivalDrum(n.lane) + Y * 0.35f, far) + Y * (0.35f * far * (1 - far));
            const float k = glm::mix(0.062f, 0.16f, std::clamp(far, 0.0f, 1.0f));
            const vec3 col = n.state == 2 ? vec3(0.35f) : kLane[n.lane];
            if (n.lane == 0) { for (int e = -1; e <= 1; ++e) banana(b, p + X * (e * k * 0.35f) - Y * (k * 0.3f), k * 2.2f, col, 3.0f, e * 0.6f); }
            else {
                b.sphere(p, vec3(k), paint(col, 3.0f), 8, 12);
                if (n.lane == 1) for (int e = 0; e < 4; ++e) b.tube({p + Y * k * 0.9f, p + Y * (k * 1.5f) + vec3(std::cos(e * 1.57f), 0, std::sin(e * 1.57f)) * (k * 0.7f)}, k * 0.12f, 4, paint({0.2f, 0.7f, 0.2f}, 2.4f), false);
                else if (n.lane == 2) b.torus(p, Y, k * 1.03f, k * 0.10f, 16, 4, paint({0.12f, 0.45f, 0.14f}, 2.4f));
                else for (int e = 0; e < 6; ++e) b.sphere(p + vec3(std::cos(e * 1.047f) * k, std::sin(e * 1.047f) * k, k * 0.35f), vec3(k * 0.30f), paint({1.0f, 0.6f, 0.85f}, 3), 4, 6);
            }
            if (std::fabs(n.at - clock) < 0.25f) b.torus(drum(n.lane) + face * 0.01f, face, 0.13f + 0.5f * std::fabs(n.at - clock), 0.005f, 26, 4, Glow(vec3(1), 3));   // it closes in on the moment
        }
        // whose crowd it is
        const float w = 4.0f, x0 = kC - w / 2, y = 0.62f, z = 11.95f;
        block(b, {kC, y, z}, {w / 2 + 0.07f, 0.17f, 0.03f}, {0.08f, 0.06f, 0.12f}, M_PLAIN, 1, false);
        block(b, {x0 + w * health / 2, y, z + 0.03f}, {std::max(0.001f, w * health / 2), 0.11f, 0.03f}, miss > 0 ? vec3(1.0f, 0.4f, 0.3f) : vec3(1.0f, 0.82f, 0.12f), M_PLAIN, 1, false);
        block(b, {x0 + w * (1 + health) / 2, y, z + 0.03f}, {std::max(0.001f, w * (1 - health) / 2), 0.11f, 0.03f}, star.col * 0.8f, M_PLAIN, 1, false);
        banana(b, {x0 + w * health, y - 0.10f, z + 0.12f}, 0.45f, {1.0f, 0.9f, 0.3f}, 3, 1.2f);
        b.text("YOU", {x0 + 0.02f, y - 0.29f, z}, X, Y, 0.15f, {1.0f, 0.85f, 0.25f}, 1.4f, 1);
        b.text(songs::kSong[song].rival, {x0 + w - 0.02f, y - 0.29f, z}, X, Y, 0.15f, star.col, 1.4f, 2);
        const int slot = clock < 0 ? -1 : (int)(clock / songs::phraseLen(song));
        b.text(slot < 0 ? std::to_string((int)std::ceil(-beat)) : slot & 1 ? "YOUR TURN" : "LISTEN", {kC, y - 0.33f, z}, X, Y, 0.22f, slot & 1 ? vec3(0.4f, 1.0f, 0.5f) : vec3(1, 0.95f, 0.85f), 1.6f);
        if (combo > 3) b.text(std::to_string(combo), drum(1) * 0.5f + drum(2) * 0.5f + vec3(0.70f, 0.30f, -0.4f), X, Y, 0.12f + 0.015f * pulse, {1.0f, 0.85f, 0.3f}, 1.6f);
        if (wordT > 0) b.text(word, drum(1) * 0.5f + drum(2) * 0.5f + vec3(0.70f, 0.20f, -0.4f), X, Y, 0.05f, word == "MISS" ? vec3(1.0f, 0.35f, 0.3f) : word == "GOOD" ? vec3(0.5f, 0.9f, 1.0f) : vec3(0.5f, 1.0f, 0.5f), 1.6f);
    } else if (state == OVER && won) for (int i = 0; i < 3; ++i) {
        const vec3 p = kit + vec3((i - 1) * 0.34f, 0.52f, -0.9f);
        banana(b, p, i < stars ? 0.34f : 0.2f, i < stars ? vec3(1.0f, 0.85f, 0.1f) : vec3(0.3f), 2.8f, t * 2 + i);
    }
    for (const Spark& p : sparks) b.box(p.pos, vec3(0.014f * std::min(1.0f, p.life * 3)), Glow(kLane[p.lane], 4), 0);
}
void Bongo::wrist(std::string& big, std::string& small) const {
    if (state == PICK) { big = "PICK"; small = "SLAP A DRUM"; return; }
    big = std::to_string(combo) + " x";
    small = std::to_string(accuracy()) + "%   CROWD " + std::to_string((int)(std::max(0.0f, health) * 100)) + "%";
}
std::string Bongo::objective() const { return state == PICK ? "Pick a rival" : "Play it back"; }
}  // namespace arcade
