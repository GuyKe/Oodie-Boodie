// THE FORGE, in the sandbox only. Try a hero on the pads. As Polarity (or Regent) break a world and the crust it throws off can be
// taken hold of from afar: put all eight pieces back round the bare core and you are set down on the world you made. The pieces do
// not quite fit. Pour gold into the cracks, and Regent is yours, with three things for the wardrobe.
#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/game.h"
#include "game/rift.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kGold(1.0f, 0.82f, 0.40f), kGreen(0.35f, 1.0f, 0.55f), kGrey(0.66f, 0.72f, 0.80f), kCrim(1.0f, 0.30f, 0.34f);

namespace rift {
static const vec3 kDeckAt(Orbit::kMid, 0, Orbit::kMid);

static vec3 octant(int k) { return glm::normalize(vec3(k & 1 ? 1.0f : -1.0f, k & 2 ? 1.0f : -1.0f, k & 4 ? 1.0f : -1.0f)); }
vec3 Orbit::coreAt() { return kDeckAt + vec3(0, 11, -34); }
vec3 Orbit::newWorld() { return {kNewX, 0, kMid}; }
vec3 Orbit::plateHome(int k) { return coreAt() + octant(k) * kCoreR; }

// the cracks of the new world: five running out from the middle, and a ring that joins them. Each is a row of short stretches
void Orbit::crack(int i, vec3& a, vec3& b) {
    auto at = [](float ang, float r) { return newWorld() + vec3(std::sin(ang) * r, 0.02f, std::cos(ang) * r); };
    auto jag = [](int n) { return std::sin(n * 12.9898f) * 0.55f; };
    if (i < 35) {
        const int arm = i / 7, s = i % 7;
        const float ang = arm * 1.2566f + 0.45f;
        auto p = [&](int n) { return at(ang + (n ? jag(arm * 8 + n) * 0.9f / (1.0f + n) : 0.0f), 0.8f + n * 1.15f); };
        a = p(s);
        b = p(s + 1);
        return;
    }
    const int s = i - 35;
    auto p = [&](int n) { return at((n % 15) * 0.41888f + 0.2f, 4.6f + jag(n % 15 + 60)); };
    a = p(s);
    b = p(s + 1);
}
float Orbit::poured() const { float n = 0; for (float g : gold) n += std::min(1.0f, g); return n / kCracks; }

void Orbit::updateTrial(Ctx& c, const Map& m) {
    int on = -1;
    for (int i = 0; i < 3; ++i) {
        const float d = xzDist(m.marker("trial", i)->pos, c.head);
        if (d < 0.65f && c.head.y < 2.6f && !fly.on) on = i;
        else if (d < 1.0f && onPad == i) on = i;
    }
    if (on == onPad) return;
    onPad = on;
    if (on < 0) return;
    if (on == 2 && !c.save->regent) { c.soundAt(SND_BUZZ, m.marker("trial", 2)->pos, 0.8f); c.tell("Someone nobody can buy. Build a world to meet them", 4); return; }
    hero = hero == on + 1 ? 0 : on + 1;
    held = -1;
    pulling = false;
    c.soundAt(SND_LEVELUP, m.marker("trial", on)->pos, 0.8f, 0.8f);
    c.tell(!hero ? "Yourself again" : hero == 1 ? "THE HERO, to try: A to fly, trigger beam, both grips push" : hero == 2 ? "POLARITY, to try: A to fly. Break a world, then point at its pieces and hold grip" : "REGENT, to try: A to fly, grips move the worlds (B: apart or together), trigger on a world", 7);
}

void Orbit::startForge(Ctx& c) {
    forge = 1;
    forgeT = 0;
    held = -1;
    for (int k = 0; k < kPlates; ++k) {
        const float a = (k + 0.5f) * 0.785398f;
        plates[k].rest = coreAt() + vec3(std::sin(a) * 23.0f, std::cos(a) * 11.5f, 3.0f + (k % 3) * 2.5f);
        plates[k].pos = coreAt() + octant(k) * kCoreR * 0.6f;
        plates[k].spin = 0.8f + k * 0.9f;
        plates[k].home = false;
    }
    c.banner("THE CRUST IS ADRIFT", "point at a piece, HOLD GRIP, and put all eight back round the core", 9, kGold);
    c.sound(SND_SPARKLE, 1, 0.5f);
}

void Orbit::updateForge(Ctx& c, const Map& m) {
    forgeT += c.dt;
    if (forge == 1) {
        const bool power = hero >= 2;
        // ---- take hold, from as far away as you like
        if (held >= 0 && (!power || !c.hands[holdHand].gripping())) {
            Plate& p = plates[held];
            if (power && glm::length(p.pos - coreAt()) < kCoreR + 6.5f) {
                p.home = true;
                c.soundAt(SND_THUD, c.head, 1, 0.5f);
                c.sound(SND_CRACK, 0.8f, 0.5f);
                c.shake = std::max(c.shake, 0.4f);
                int n = 0;
                for (const Plate& q : plates) n += q.home;
                if (n == kPlates) forgeT = 0;
                c.tell(n == kPlates ? "Whole again. Or nearly" : std::to_string(n) + " of " + std::to_string(kPlates) + " back on the core", 3);
            } else p.rest = p.pos;
            held = -1;
        }
        aimed = -1;
        for (int h = 0; h < 2 && power && held < 0; ++h) {
            if (!c.hands[h].active) continue;
            const vec3 from = c.hands[h].pos, dir = c.aim(h);
            float best = 0.20f;
            int k = -1;
            for (int i = 0; i < kPlates; ++i) {
                if (plates[i].home) continue;
                const float off = glm::length(glm::normalize(plates[i].pos - from) - dir);
                if (off < best) { best = off; k = i; }
            }
            if (k < 0) continue;
            aimed = k;
            if (!c.grab[h]) continue;
            held = k;
            holdHand = h;
            holdDist = glm::length(plates[k].pos - from);
            c.soundAt(SND_ZAP, from, 0.9f, 0.6f);
            c.buzz(h, 0.8f);
        }
        if (held >= 0) {
            Plate& p = plates[held];
            const vec3 from = c.hands[holdHand].pos, dir = c.aim(holdHand), to = coreAt() - from;
            const float along = glm::dot(to, dir);
            const bool atCore = along > 0 && glm::length(to - dir * along) < kCoreR + 3.0f;   // pointing at the core: it goes there
            const vec3 want = atCore ? plateHome(held) : from + dir * holdDist;
            p.pos += (want - p.pos) * std::min(1.0f, c.dt * 3.0f);
            c.buzz(holdHand, 0.15f);
        }
        int n = 0;
        for (int k = 0; k < kPlates; ++k) {
            Plate& p = plates[k];
            n += p.home;
            if (p.home) { p.pos += (plateHome(k) - p.pos) * std::min(1.0f, c.dt * 4); p.spin += (0 - p.spin) * std::min(1.0f, c.dt * 3); }
            else if (k != held) p.pos += (p.rest + Y * (0.5f * std::sin(forgeT * 0.6f + k)) - p.pos) * std::min(1.0f, c.dt * 0.7f);
        }
        if (n == kPlates && forgeT > 3.0f) {   // and you are on it
            forge = 2;
            forgeT = 0;
            clear();
            for (float& g : gold) g = 0;
            fly = Flight();
            flash = 1;
            c.back = newWorld() + vec3(0, 0, 8.0f);
            c.sound(SND_SPARKLE, 1, 1.0f);
            c.sound(SND_SWELL, 1, 0.7f);
            c.banner("YOUR NEW WORLD", "the pieces do not quite fit: hold the trigger and pour gold into every crack", 9, kGold);
        }
        return;
    }
    if (forge == 2) {
        if (c.head.y < -5) c.back = newWorld() + vec3(0, 0, 8.0f);
        if (forgeT > 3 && xzDist(c.head, m.marker("newleave")->pos) < 0.7f) { forge = 0; c.back = m.marker("spawn")->pos; c.sound(SND_SPARKLE, 0.9f, 1.2f); return; }
        bool pouring = false;
        for (int h = 0; h < 2; ++h) {
            if (!c.hands[h].active || !c.hands[h].shooting()) continue;
            pouring = true;
            const vec3 land = pourAt(c.hands[h].pos, c.aim(h));
            for (int i = 0; i < kCracks; ++i) {
                vec3 a, b;
                crack(i, a, b);
                if (xzDist((a + b) * 0.5f, land) < 0.95f) gold[i] = std::min(1.0f, gold[i] + c.dt * 2.2f);
            }
            c.buzz(h, 0.12f);
        }
        if (pouring && (hum -= c.dt) < 0) { hum = 0.35f; c.sound(SND_COIN, 0.35f, 0.6f + 0.25f * c.rng->f()); }
        if (poured() >= 0.999f) {
            forge = 3;
            forgeT = 0;
            c.save->regent = 1;
            c.saveWanted = true;
            flash = 1;
            c.sound(SND_LEVELUP, 1, 0.8f);
            c.sound(SND_SPARKLE, 1, 0.6f);
            c.banner("BATTLEWORLD IS WHOLE", "something is waiting for you in the lobby", 7, kGold);
        }
        return;
    }
    if (forge == 3 && forgeT > 6) c.go = Z_NEXUS;
}

vec3 Orbit::pourAt(const vec3& hand, const vec3& aim) { return {hand.x + aim.x * 0.9f, 0.02f, hand.z + aim.z * 0.9f}; }

// a piece of crust: an eighth of a shell, its edges broken, rock above and fire underneath
static void plate(Builder& b, int k, const vec3& at, float spin, float t) {
    const vec3 n = octant(k), a(n.x > 0 ? 1.0f : -1.0f, 0, 0), bb(0, n.y > 0 ? 1.0f : -1.0f, 0), cc(0, 0, n.z > 0 ? 1.0f : -1.0f);
    const bool flip = n.x * n.y * n.z < 0;
    const glm::mat4 rot = glm::rotate(glm::mat4(1), spin, glm::normalize(vec3(std::sin(k * 2.1f), 0.6f, std::cos(k * 1.3f))));
    const int N = 6;
    auto dir = [&](int i, int j) {
        const int l = N - i - j;
        const vec3 d = glm::normalize(a * (float)i + bb * (float)j + cc * (float)l);
        const bool edge = i == 0 || j == 0 || l == 0;
        const float keep = edge ? 0.90f + 0.06f * std::sin((i * 3 + j * 5 + k) * 2.3f) : 0.97f;
        return glm::normalize(glm::mix(n, d, keep));
    };
    auto put = [&](const vec3& d, float r) { return at + vec3(rot * glm::vec4(d * r - n * Orbit::kCoreR, 0)); };
    const Mat rock(M_ROCK, vec3(0.80f, 0.70f, 0.62f), 0, 0.5f, 0.35f), green(M_SOIL, vec3(0.34f, 0.80f, 0.36f), 0, 0.5f, 0.45f);
    const Mat fire = Glow({1.0f, 0.36f, 0.08f}, 1.6f + 0.3f * std::sin(t * 3 + k));
    auto tri = [&](vec3 d0, vec3 d1, vec3 d2, bool land) {
        if (flip) std::swap(d1, d2);
        const vec3 d[3] = {d0, d1, d2};
        for (int under = 0; under < 2; ++under) {
            vec3 p[3], nn[3];
            glm::vec2 uv[3];
            for (int i = 0; i < 3; ++i) {
                const int j = under && i ? 3 - i : i;
                p[i] = put(d[j], under ? Orbit::kCoreR - 0.5f : Orbit::kCoreR + 0.45f);
                nn[i] = vec3(rot * glm::vec4(under ? -d[j] : d[j], 0));
                uv[i] = {d[j].x * 4 + d[j].y * 2, d[j].z * 4 + d[j].y * 2};
            }
            b.tri(p, nn, uv, under ? fire : land ? green : rock);
        }
    };
    for (int i = 0; i < N; ++i) for (int j = 0; i + j < N; ++j) {
        const bool land = std::sin(i * 1.7f + j * 2.9f + k * 4.1f) > 0.25f;
        tri(dir(i, j), dir(i + 1, j), dir(i, j + 1), land);
        if (i + j + 1 < N) tri(dir(i + 1, j), dir(i + 1, j + 1), dir(i, j + 1), land);
    }
    // the broken edge
    for (int e = 0; e < 3; ++e) for (int s = 0; s < N; ++s) {
        auto at2 = [&](int q) { return e == 0 ? dir(q, 0) : e == 1 ? dir(0, q) : dir(q, N - q); };
        const vec3 p0 = put(at2(s), Orbit::kCoreR + 0.45f), p1 = put(at2(s + 1), Orbit::kCoreR + 0.45f), q0 = put(at2(s), Orbit::kCoreR - 0.5f), q1 = put(at2(s + 1), Orbit::kCoreR - 0.5f);
        b.quad(p0, p1, q1, q0, rock);
        b.quad(q0, q1, p1, p0, rock);
    }
}

void Orbit::drawForge(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head;
    // ---- the pads where a hero can be tried
    static const int model[3] = {MODEL_HERO, MODEL_POLARITY, MODEL_REGENT};
    static const char* const name[3] = {"THE HERO", "POLARITY", "REGENT"};
    const vec3 col[3] = {kGold, kGreen, kCrim};
    for (int i = 0; i < 3 && !replay && forge < 2; ++i) {
        const vec3 p = m.marker("trial", i)->pos;
        const bool have = i < 2 || c.save->regent, mine = hero == i + 1;
        b.torus(p + Y * 0.10f, Y, 0.55f, mine ? 0.035f : 0.018f, 32, 5, Glow(col[i], mine ? 4.0f : 2.0f));
        if (glm::length(eye - p) > 30) continue;
        const vec3 q = p + vec3(1.15f, 0.12f, 0);
        if (have && !mine) {
            RigPose pose;
            CharDraw d = cosmos::stand(model[i], i == 0 ? c.save->suit : i == 1 ? c.save->polarSkin : c.save->regentSkin, q, -1.5707963f, 0.9f, c.time + i, pose, &eye);
            d.fuzz = 0;
            s.chars.push_back(d);
        } else if (!have) sign(b, eye, q + Y * 0.8f, "?", 0.55f, kCrim, 2.2f);
        sign(b, eye, q + Y * 1.55f, have ? name[i] : "? ? ?", 0.10f, col[i], 1.6f);
        sign(b, eye, p + Y * 0.45f, mine ? "STEP ON AGAIN TO STOP" : "STEP ON TO TRY", 0.05f, vec3(0.85f), 1.2f);
    }
    // ---- the core, and its crust
    if (forge == 1) {
        const vec3 at = coreAt();
        b.sphere(at, vec3(kCoreR - 0.8f), Glow({1.0f, 0.42f, 0.08f}, 1.7f + 0.3f * std::sin(c.time * 2)), 16, 24);
        b.billboard(at, eye, kCoreR * 3.6f, D_SOFT, {1.0f, 0.45f, 0.10f}, 0.55f, 3);
        for (int k = 0; k < kPlates; ++k) {
            plate(b, k, plates[k].pos, plates[k].spin + (plates[k].home || k == held ? 0.0f : 0.25f * std::sin(c.time * 0.3f + k)), c.time);
            if (!plates[k].home && (k == held || k == aimed)) b.billboard(plates[k].pos, eye, 9.0f, D_HALO, k == held ? kGreen : vec3(1), 0.7f, 3);
        }
        if (held >= 0) cosmos::streak(b, eye, c.hands[holdHand].pos, plates[held].pos, 0.10f, kGreen, 0.8f);
        int n = 0;
        for (const Plate& p : plates) n += p.home;
        sign(b, eye, at + Y * (kCoreR + 4.5f), hero >= 2 ? std::to_string(n) + " OF " + std::to_string(kPlates) : std::string("ONLY POLARITY OR REGENT CAN MOVE THESE"), hero >= 2 ? 1.0f : 0.6f, kGold, 1.8f);
    }
    // ---- the world you made
    if (forge >= 2) {
        const vec3 o = newWorld();
        for (int i = 0; i < kCracks; ++i) {
            vec3 p, q;
            crack(i, p, q);
            const vec3 side = glm::normalize(glm::cross(q - p, Y)), along = glm::normalize(q - p) * 0.08f;
            const vec3 w = side * 0.26f;
            b.quad(p - w - along, p + w - along, q + w + along, q - w + along, Glow({1.0f, 0.24f, 0.04f}, 1.6f + 0.5f * std::sin(c.time * 3 + i)));
            b.quad(p + w - along, p - w - along, q - w + along, q + w + along, Glow({1.0f, 0.24f, 0.04f}, 1.6f + 0.5f * std::sin(c.time * 3 + i)));
            const float g = std::min(1.0f, gold[i]);
            if (g <= 0) continue;
            const vec3 v = side * (0.30f * g) + Y * 0.012f, u = -side * (0.30f * g) + Y * 0.012f;
            const Mat fill(M_GOLD, vec3(1.0f, 0.86f, 0.45f), 0.9f, 0.6f, 0.9f);
            b.quad(p + u - along, p + v - along, q + v + along, q + u + along, fill);
            b.quad(p + v - along, p + u - along, q + u + along, q + v + along, fill);
        }
        for (int h = 0; h < 2 && forge == 2; ++h) {
            if (!c.hands[h].active) continue;
            const vec3 from = c.hands[h].pos, land = pourAt(from, c.aim(h));
            b.torus(land + Y * 0.04f, Y, 0.95f, 0.012f, 28, 4, Glow(kGold, c.hands[h].shooting() ? 3.0f : 1.0f));
            if (!c.hands[h].shooting()) continue;
            for (int i = 0; i < 12; ++i) {
                const float k = std::fmod(c.time * 2.2f + i / 12.0f, 1.0f);
                const vec3 p = glm::mix(from, land, k) + Y * (std::max(0.0f, from.y) * 0.35f * k * (1 - k));
                b.sphere(p, vec3(0.035f + 0.02f * std::sin(i * 3.0f)), Glow({1.0f, 0.75f, 0.20f}, 2.4f), 4, 6);
            }
        }
        const vec3 leave = m.marker("newleave")->pos;
        b.torus(leave + Y * 0.05f, Y, 0.6f, 0.02f, 28, 4, Glow(kGrey, 1.6f));
        sign(b, eye, leave + Y * 0.5f, "STEP ON TO GIVE UP", 0.06f, kGrey, 1.0f);
        sign(b, eye, o + Y * 6.0f, forge == 3 ? std::string("BATTLEWORLD") : "GOLD  " + std::to_string((int)(poured() * 100)) + "%", forge == 3 ? 1.1f : 0.55f, kGold, 2.4f);
        // the sky of a made world
        cosmos::PlanetDraw d;
        d.pos = o + vec3(-60, 38, -100);
        d.r = 26;
        d.look = cosmos::LOOK_DARK;
        d.spin = c.time * 0.02f;
        d.halo = 1;
        cosmos::planet(b, eye, c.time, d, glm::normalize(vec3(0.44f, 0.59f, 0.64f)));
    }
}

// ---- the three things for the wardrobe
void drawBattleHat(Builder& b) {
    const Mat cloth(M_FABRIC, vec3(0.05f, 0.22f, 0.10f), 0, 0.4f), band(M_GOLD, vec3(1), 0.9f, 0.5f);
    b.cyl({0, -0.03f, 0}, {0, 0.12f, 0}, 0.150f, 0.135f, 24, cloth);
    b.cyl({0, -0.035f, 0}, {0, -0.02f, 0}, 0.215f, 0.215f, 24, cloth);
    b.torus({0, -0.012f, 0}, Y, 0.150f, 0.009f, 24, 5, band);
    for (int i = 0; i < 2; ++i) {   // front and back
        const float s = i ? -1.0f : 1.0f;
        b.box({0, 0.045f, 0.146f * s}, {0.130f, 0.032f, 0.010f}, Mat(M_PLAIN, vec3(0.02f)), 0.004f);
        b.text("BATTLEWORLD", {0, 0.045f, 0.1575f * s}, X * s, Y, 0.028f, kGold, 1.8f);
    }
}
void drawRegentShirt(Builder& b) {   // worn over the chest
    const Mat cloth(M_FABRIC, vec3(0.24f, 0.02f, 0.05f), 0, 0.4f), trim(M_GOLD, vec3(1), 0.9f, 0.5f);
    for (int i = 0; i < 2; ++i) {
        const float s = i ? -1.0f : 1.0f;
        b.box({0, -0.01f, 0.175f * s}, {0.165f, 0.150f, 0.014f}, cloth, 0.012f);
        b.box({0, -0.158f, 0.175f * s}, {0.165f, 0.008f, 0.018f}, trim, 0.003f);
        b.text("REGENT", {0, 0.035f, 0.193f * s}, X * s, Y, 0.052f, kGold, 1.5f);
        b.text("4EVER", {0, -0.055f, 0.193f * s}, X * s, Y, 0.052f, vec3(0.95f), 1.3f);
        b.box({0.125f * s, 0.155f, 0}, {0.040f, 0.012f, 0.180f}, cloth, 0.008f);
    }
}
void drawIronMask(Builder& b) {   // our own: a plated iron face with a low crown, held by a strap. From the top of the head
    const Mat iron(M_METAL, vec3(0.42f, 0.44f, 0.48f), 0.85f, 0.5f), dark(M_PLAIN, vec3(0.015f)), trim(M_GOLD, vec3(1), 0.9f, 0.5f);
    b.box({0, -0.125f, 0.155f}, {0.092f, 0.070f, 0.014f}, iron, 0.012f);
    b.box({0, -0.215f, 0.150f}, {0.062f, 0.030f, 0.014f}, iron, 0.012f);
    b.box({0, -0.058f, 0.160f}, {0.098f, 0.010f, 0.016f}, trim, 0.004f);
    for (int e = -1; e <= 1; e += 2) {
        b.box({e * 0.042f, -0.100f, 0.170f}, {0.026f, 0.009f, 0.003f}, dark, 0);
        b.box({e * 0.042f, -0.100f, 0.172f}, {0.016f, 0.003f, 0.002f}, Glow({0.35f, 0.9f, 1.0f}, 3.0f), 0);
        for (int i = 0; i < 3; ++i) b.sphere({e * 0.078f, -0.085f - i * 0.040f, 0.170f}, vec3(0.006f), trim, 4, 6);
    }
    for (int i = -1; i <= 1; ++i) b.gem({i * 0.050f, -0.030f + (i ? 0.0f : 0.014f), 0.160f}, 0.014f, 0.045f, 4, trim);
    b.box({0, -0.150f, 0.172f}, {0.008f, 0.040f, 0.006f}, iron, 0.003f);
    for (int i = -1; i <= 1; ++i) b.box({i * 0.022f, -0.200f, 0.166f}, {0.004f, 0.018f, 0.002f}, dark, 0);
    b.torus({0, -0.095f, 0.0f}, Y, 0.160f, 0.008f, 28, 5, dark);
}
}  // namespace rift
