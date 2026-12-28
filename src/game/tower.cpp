// VINE TOWER: climb a giant tree round and round. Thorns, swinging vines and falling coconuts send you back to your last banana flag.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/dress.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);

namespace arcade {
static constexpr float kC = Tower::kSize / 2;

Tower::Step Tower::step(int i) {
    const float a = 1.5707963f - 0.6f - i * 0.40f;   // the first one is beside where you start
    const int stage = i / kStage;
    Step s;
    s.stage = stage;
    s.checkpoint = i % kStage == kStage - 1;
    s.half = s.checkpoint ? 1.0f : 0.68f - 0.07f * stage;
    s.top = vec3(kC + std::cos(a) * 4.3f, kRise * (i + 1), kC + std::sin(a) * 4.3f);
    s.thorns = !s.checkpoint && stage >= 1 && i % 4 == 2;
    s.spinner = !s.checkpoint && i % kStage == 5 && stage >= 1;
    s.nuts = !s.checkpoint && stage >= 2 && i % 3 == 1;
    return s;
}
vec3 Tower::goal() { return step(kSteps - 1).top + vec3(0, 0.9f, 0); }

void Tower::build(Map& m) {
    m.name = "Vine Tower";
    m.lightFile = "tower.olv";
    m.rng = Rng(8181);
    m.fog = {0, 0, 0, 0};
    m.exposure = 1.0f;
    Style s = safeStyle();
    s.floor = Mat(M_SOIL, vec3(0.35f, 0.55f, 0.25f), 0, 3);
    s.lamp = LAMP_NONE;
    s.ceiling = CEIL_SKY;
    s.ribs = 0;
    s.dirt = 0;
    m.room("JUNGLE FLOOR", 0, 0, kSize, kSize, 26, s, true);
    m.shell();
    Builder& b = m.b;
    boundary(b, 0, 0, kSize, kSize, 30);
    ground(b, 0, 0, kSize, kSize, {0.42f, 0.66f, 0.30f}, M_SOIL, 4);
    const float top = kRise * kSteps;
    // the great tree in the middle
    b.cyl({kC, 0, kC}, {kC, top + 3, kC}, 2.3f, 1.7f, 18, Mat(M_WOOD, {0.50f, 0.34f, 0.20f}, 0, 3, 1.25f));
    b.cbox({kC, (top + 3) / 2, kC}, {1.55f, (top + 3) / 2, 1.55f});
    Rng& g = m.rng;
    for (int i = 0; i < 26; ++i) {   // roots and bark ridges
        const float a = i * 0.2417f * 6.2831853f, h = g.range(1, top);
        const vec3 d(std::cos(a), 0, std::sin(a));
        b.tube({vec3(kC, h, kC) + d * 1.9f, vec3(kC, h + 1.6f, kC) + d * 2.2f, vec3(kC, h + 3.0f, kC) + d * 1.8f}, 0.12f, 6, Mat(M_WOOD, {0.40f, 0.27f, 0.15f}, 0, 1, 1.2f));
    }
    for (int i = 0; i < 40; ++i) {   // the crown
        const float a = g.range(0, 6.28f), r = g.range(1.0f, 6.5f), h = top + 3.4f + g.range(-0.6f, 2.2f);
        b.sphere({kC + std::cos(a) * r, h, kC + std::sin(a) * r}, {g.range(1.2f, 2.4f), g.range(0.6f, 1.1f), g.range(1.2f, 2.4f)}, Mat(M_PLAIN, vec3(0.08f, 0.34f, 0.12f) * g.range(0.7f, 1.5f), 0, 1, 1.3f), 6, 9);
    }
    static const vec3 wood[4] = {{0.80f, 0.56f, 0.30f}, {0.45f, 0.70f, 0.32f}, {0.55f, 0.62f, 0.85f}, {0.85f, 0.45f, 0.62f}};
    for (int i = 0; i < kSteps; ++i) {
        const Step q = step(i);
        block(b, q.top - vec3(0, 0.15f, 0), {q.half, 0.15f, q.half}, wood[q.stage % 4], M_WOOD, 1.2f, true);
        const vec3 in = glm::normalize(vec3(kC - q.top.x, 0, kC - q.top.z));
        b.tube({q.top - vec3(0, 0.28f, 0), q.top + in * 1.4f - vec3(0, 0.9f, 0), vec3(kC, q.top.y - 1.3f, kC) - in * 1.8f}, 0.07f, 5, Mat(M_PLAIN, {0.20f, 0.40f, 0.12f}, 0, 1, 1.2f));   // the vine that holds it
        if (q.thorns) {
            const vec3 c = q.top - in * (q.half * 0.55f);
            block(b, c + vec3(0, 0.02f, 0), {q.half * 0.32f, 0.02f, q.half * 0.32f}, {0.75f, 0.08f, 0.10f}, M_PLAIN, 1, false);
            for (int k = 0; k < 9; ++k) b.cyl(c + vec3((k % 3 - 1) * q.half * 0.2f, 0, (k / 3 - 1) * q.half * 0.2f), c + vec3((k % 3 - 1) * q.half * 0.2f, 0.16f, (k / 3 - 1) * q.half * 0.2f), 0.035f, 0.0f, 5, Glow({1.0f, 0.2f, 0.15f}, 1.9f), false);
        }
    }
    for (int i = 0; i < 18; ++i) {
        const float a = i * 0.349f + 0.1f, r = g.range(10.5f, 13.5f);
        const vec3 p(kC + std::cos(a) * r, 0, kC + std::sin(a) * r);
        palm(b, p, g.range(4, 11), g.range(0.3f, 1.4f), 100 + i);
    }
    for (int i = 0; i < 70; ++i) {   // ferns
        const float a = g.range(0, 6.28f), r = g.range(6.5f, 14);
        b.sphere({kC + std::cos(a) * r, 0.05f, kC + std::sin(a) * r}, {g.range(0.2f, 0.6f), g.range(0.1f, 0.35f), g.range(0.2f, 0.6f)}, Mat(M_PLAIN, vec3(0.10f, 0.42f, 0.14f) * g.range(0.7f, 1.4f), 0, 1, 1.3f), 4, 7);
    }
    m.mark("spawn", {kC, 0, kC + 6.6f}, 3.14159f);
    for (int i = 0; i < 6; ++i) { const float a = i * 1.047f; m.lampAt({kC + std::cos(a) * 7, 4.0f + i * 3.6f, kC + std::sin(a) * 7}, {1.0f, 0.95f, 0.8f}, 3.5f, 16); }
    m.finish();
}

void Tower::reset() {
    checkpoint = -1;
    clock = wonT = stun = 0;
    running = won = false;
    nuts.clear();
}
void Tower::enter(Ctx& c, const Map&) {
    reset();
    c.banner("VINE TOWER", "CLIMB TO THE GOLDEN BANANA", 5, {0.55f, 1.0f, 0.4f});
    c.tell("Push off with your hands and climb. Red thorns and swinging vines send you back.", 7);
}
void Tower::back(Ctx& c, const char* why) {
    c.tell(why, 2.5f);
    c.sound(SND_BUZZ, 0.8f, 0.8f);
    c.buzz(-1, 0.8f);
    stun = 1.0f;
    nuts.clear();
    if (checkpoint >= 0) c.teleport(step(checkpoint).top);
    else c.teleport(vec3(kC, 0, kC + 6.6f));
}
void Tower::update(Ctx& c, const Map&) {
    stun = std::max(0.0f, stun - c.dt);
    if (won) {
        if ((wonT += c.dt) > 12) { reset(); c.teleport(vec3(kC, 0, kC + 6.6f)); }
        return;
    }
    if (!running && c.head.y > 1.0f) running = true;
    if (running) clock += c.dt;
    if (stun > 0) return;
    const vec3 feet = c.head - vec3(0, 0.45f, 0);
    int under = -1;   // the coconut platform nearest your height: only that one drops them
    for (int i = 0; i < kSteps; ++i) if (step(i).nuts && std::fabs(c.head.y - step(i).top.y) < 2.5f && (under < 0 || std::fabs(c.head.y - step(i).top.y) < std::fabs(c.head.y - step(under).top.y))) under = i;
    if (under >= 0 && (nutT -= c.dt) < 0) {
        const Step q = step(under);
        nutT = 1.7f - 0.2f * q.stage;
        const float ox = c.rng->range(-0.4f, 0.4f), oz = c.rng->range(-0.4f, 0.4f);
        nuts.push_back({q.top + vec3(ox, 5.0f, oz), 0});
        c.soundAt(SND_WHISTLE, q.top + vec3(0, 4, 0), 0.5f, 0.8f);
    }
    for (int i = 0; i < kSteps; ++i) {
        const Step q = step(i);
        const bool on = std::fabs(c.head.x - q.top.x) < q.half + 0.15f && std::fabs(c.head.z - q.top.z) < q.half + 0.15f && c.head.y > q.top.y && c.head.y < q.top.y + 1.3f;
        if (q.checkpoint && on && i > checkpoint) {
            checkpoint = i;
            c.coins(15);
            c.sound(SND_LEVELUP, 0.8f, 1.2f);
            c.buzz(-1, 0.5f);
            c.banner("BANANA FLAG " + std::to_string((i + 1) / kStage) + " OF 4", "+15 COINS", 2.5f, {1.0f, 0.85f, 0.2f});
        }
        if (q.thorns) {
            const vec3 in = glm::normalize(vec3(kC - q.top.x, 0, kC - q.top.z)), t = q.top - in * (q.half * 0.55f);
            bool touch = std::fabs(feet.x - t.x) < q.half * 0.32f && std::fabs(feet.z - t.z) < q.half * 0.32f && std::fabs(feet.y - t.y) < 0.35f;
            for (int h = 0; h < 2; ++h) touch |= c.hands[h].active && std::fabs(c.hands[h].pos.x - t.x) < q.half * 0.32f && std::fabs(c.hands[h].pos.z - t.z) < q.half * 0.32f && std::fabs(c.hands[h].pos.y - t.y - 0.08f) < 0.14f;
            if (touch) return back(c, "Thorns!");
        }
        if (q.spinner) {   // a vine that swings round the platform at chest height
            const float a = spin(i, c.time);
            const vec3 d(std::cos(a), 0, std::sin(a)), at = q.top + vec3(0, 0.42f, 0);
            const vec3 rel = c.head - at;
            const float along = glm::dot(rel, d), across = glm::length(vec3(rel.x, 0, rel.z) - d * along);
            if (std::fabs(rel.y) < 0.28f && along > 0.1f && along < 1.35f && across < 0.18f) return back(c, "Swept off by a vine!");
        }
    }
    for (size_t i = 0; i < nuts.size();) {
        Nut& n = nuts[i];
        n.speed += 5.0f * c.dt;
        n.pos.y -= n.speed * c.dt;
        if (glm::length(n.pos - c.head) < 0.3f) return back(c, "Bonked by a coconut!");
        bool gone = n.pos.y < 0;
        for (int h = 0; h < 2; ++h) if (c.hands[h].active && glm::length(n.pos - c.hands[h].pos) < 0.22f) { gone = true; c.soundAt(SND_THUD, n.pos, 0.8f, 1.4f); c.buzz(h, 0.6f); }   // or swat it away
        if (gone) { n = nuts.back(); nuts.pop_back(); } else ++i;
    }
    if (checkpoint >= 0 && c.head.y < step(checkpoint).top.y - 2.2f) return back(c, "You fell. Back to your flag.");
    bool touch = glm::length(c.head - goal()) < 0.8f;
    for (int h = 0; h < 2; ++h) touch |= c.hands[h].active && glm::length(c.hands[h].pos - goal()) < 0.4f;
    if (touch && checkpoint >= kSteps - 1 - 1) {
        won = true;
        running = false;
        const int secs = (int)std::ceil(clock), pay = c.save->towerWins == 0 ? 300 : 100;
        const bool record = c.save->towerBest == 0 || secs < c.save->towerBest;
        if (record) c.save->towerBest = secs;
        ++c.save->towerWins;
        c.coins(pay);
        c.banner(record ? "NEW BEST TIME!" : "YOU REACHED THE TOP!", std::to_string(secs / 60) + ":" + (secs % 60 < 10 ? "0" : "") + std::to_string(secs % 60) + "   +" + std::to_string(pay) + " COINS", 8, {1.0f, 0.85f, 0.2f});
        c.sound(SND_LEVELUP, 1.0f, 0.9f);
        c.sound(SND_QUEST, 1.0f, 1.0f);
    }
}
void Tower::draw(const Ctx& c, const Map&, SceneFrame& s, Builder& b) {
    s.fog = glm::vec4(0);
    sky(b, c.head, {0.12f, 0.35f, 0.75f}, {0.72f, 0.85f, 0.95f}, {0.18f, 0.35f, 0.18f}, 0);
    b.sphere(c.head + glm::normalize(vec3(0.4f, 0.55f, 0.3f)) * 140.0f, vec3(6), Glow({1.0f, 0.92f, 0.65f}, 4), 8, 14);
    const float t = c.time;
    for (int i = 0; i < kSteps; ++i) {
        const Step q = step(i);
        if (q.checkpoint) {
            const bool got = i <= checkpoint;
            const vec3 pole = q.top + glm::normalize(vec3(q.top.x - kC, 0, q.top.z - kC)) * (q.half - 0.1f);
            b.cyl(pole, pole + Y * 1.1f, 0.03f, 0.03f, 8, Mat(M_PLAIN, {0.9f, 0.9f, 0.95f}, 0, 1, 1.4f));
            banana(b, pole + Y * (1.25f + 0.05f * std::sin(t * 3 + i)), 0.34f, got ? vec3(0.3f, 1.0f, 0.4f) : vec3(1.0f, 0.82f, 0.1f), 2.0f, t);
        }
        if (q.spinner) {
            const float a = spin(i, t);
            const vec3 d(std::cos(a), 0, std::sin(a)), at = q.top + vec3(0, 0.42f, 0);
            b.cyl(q.top, at, 0.06f, 0.06f, 8, Mat(M_WOOD, {0.5f, 0.35f, 0.2f}, 0, 1, 1.3f));
            b.tube({at, at + d * 0.7f, at + d * 1.35f}, 0.055f, 8, Mat(M_PLAIN, {0.25f, 0.55f, 0.12f}, 0, 1, 1.5f), false);
            for (int k = 1; k <= 4; ++k) b.sphere(at + d * (k * 0.3f), vec3(0.09f), Mat(M_PLAIN, {0.85f, 0.25f, 0.12f}, 0, 1, 1.7f), 5, 7);
        }
    }
    for (const Nut& n : nuts) {
        b.sphere(n.pos, vec3(0.15f), Mat(M_PLAIN, {0.42f, 0.26f, 0.10f}, 0, 1, 1.5f), 7, 9);
        b.decal({n.pos.x, step(std::max(0, checkpoint)).top.y + 0.02f, n.pos.z}, Y, Z, 0.3f, 0.3f, D_SHADOW, vec3(0), 0.3f, 2);
    }
    // the golden banana
    const vec3 g = goal();
    banana(b, g + Y * (0.12f * std::sin(t * 2)), 0.8f, {1.0f, 0.78f, 0.05f}, 2.6f, t * 1.5f);
    b.torus(g - Y * 0.2f, Y, 0.6f, 0.02f, 40, 5, Glow({1.0f, 0.85f, 0.3f}, 3));
    for (int k = 0; k < 10; ++k) { const float a = t * 0.8f + k * 0.628f; b.box(g + vec3(std::cos(a) * 0.75f, 0.3f * std::sin(t * 2 + k), std::sin(a) * 0.75f), vec3(0.025f), Glow({1.0f, 0.9f, 0.5f}, 4), 0); }
    sign(b, c.head, vec3(kC, 2.6f, kC + 3.0f), "VINE TOWER", 0.36f, {0.6f, 1.0f, 0.45f}, 2);
    if (c.save->towerBest) sign(b, c.head, vec3(kC, 2.15f, kC + 3.0f), "best " + std::to_string(c.save->towerBest) + " seconds", 0.16f, {1.0f, 0.9f, 0.6f});
}
void Tower::wrist(std::string& big, std::string& small) const {
    char z[16];
    const int s = (int)clock;
    std::snprintf(z, sizeof z, "%d:%02d", s / 60, s % 60);
    big = z;
    small = "FLAG " + std::to_string((checkpoint + 1) / kStage) + " OF 4";
}
std::string Tower::objective() const { return won ? "You did it" : "Climb to the golden banana"; }
}  // namespace arcade
