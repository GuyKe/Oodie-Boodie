// What lives in the dormitory of the Monk Games: numbered monkeys, hooded keepers, a pillow fight, hidden golden bananas, a switch
// for all the lamps, and a great glass ball that fills with bananas.
#include "game/monk.h"

#include <algorithm>
#include <cmath>

#include "audio/audio.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

namespace monk {
namespace {
constexpr int kPlayers = 9, kSitters = 8, kKeepers = 5, kPillows = 14, kGold = 12, kPileMax = 170;
constexpr float kPillowR = 0.15f, kGravity = 9.0f;
const vec3 kBib(1.0f, 0.72f, 0.08f), kRobe(0.93f, 0.38f, 0.04f), kWarm(1.0f, 0.80f, 0.30f), kCold(0.70f, 1.0f, 1.0f);
const vec3 kFeather(0.93f, 0.95f, 0.92f);

const char* const kLines[] = {
    "I was told there would be bananas.", "Which bunk is yours?", "Top bunk. Best bunk.", "I have not slept in three days.", "Do not trust 218.",
    "What do you think the first game is?", "They say the ball is full of real ones.", "My number used to be lucky.", "Want to be friends? For now?",
    "The hooded ones never blink.", "I can climb to the very top.", "Somebody hid golden bananas in the beds.", "Is it always this teal?", "Hit me with a pillow. I dare you."};
const char* const kKeeperLines[] = {"Players will rest until the game begins.", "The gate opens when the first game is ready.", "Pillows are allowed. Biting is not.", "Keep your number on at all times."};
const char* const kOuch[] = {"OOF!", "HEY!", "MY FACE!", "FEATHERS!", "OH, IT IS ON."};

vec3 dirOf(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }

// a piece of cloth wrapped round a measured shape. gap: the half angle that stays open at the front, flare: how much wider at the bottom
void wrap(Builder& b, const Rig::Shell& s, float off, float gap, float flare, const Mat& m, float drop = 0) {
    auto at = [&](int i, int j) {
        const float a = 6.2831853f * j / s.segs, k = 1 - (float)i / (s.rings - 1);
        const vec3 d(std::sin(a), 0, std::cos(a));
        return s.mid[i] + d * (s.r[(size_t)i * s.segs + j % s.segs] + off + flare * k * k) - Y * (drop * k * k);
    };
    auto open = [&](int j) { float a = 6.2831853f * (j + 0.5f) / s.segs; if (a > 3.14159265f) a = 6.2831853f - a; return a < gap; };
    for (int j = 0; j < s.segs; ++j) {
        if (open(j)) continue;
        for (int i = 0; i + 1 < s.rings; ++i) {
            const vec3 p00 = at(i, j), p10 = at(i, j + 1), p11 = at(i + 1, j + 1), p01 = at(i + 1, j);
            auto n = [&](int q) { const float a = 6.2831853f * q / s.segs; return glm::normalize(vec3(std::sin(a), 0.12f, std::cos(a))); };
            const vec3 na = n(j), nb = n(j + 1);
            const glm::vec2 u0(p00.x + p00.z, -p00.y), u1(p10.x + p10.z, -p10.y), u2(p11.x + p11.z, -p11.y), u3(p01.x + p01.z, -p01.y);
            { const vec3 p[3] = {p00, p10, p11}, q[3] = {na, nb, nb}; const glm::vec2 u[3] = {u0, u1, u2}; b.tri(p, q, u, m); }
            { const vec3 p[3] = {p00, p11, p01}, q[3] = {na, nb, na}; const glm::vec2 u[3] = {u0, u2, u3}; b.tri(p, q, u, m); }
            if (gap > 0 || i == 0) {   // the inside shows too
                const Mat in = m.dim(0.35f);
                { const vec3 p[3] = {p00, p11, p10}, q[3] = {-na, -nb, -nb}; const glm::vec2 u[3] = {u0, u2, u1}; b.tri(p, q, u, in); }
                { const vec3 p[3] = {p00, p01, p11}, q[3] = {-na, -na, -nb}; const glm::vec2 u[3] = {u0, u3, u2}; b.tri(p, q, u, in); }
            }
        }
    }
}
float frontOf(const Rig::Shell& s, int ring, bool back) { return s.mid[ring].z + (back ? -1 : 1) * s.r[(size_t)ring * s.segs + (back ? s.segs / 2 : 0)]; }

const Rig& apeRig() { return Rig::get(MODEL_PLAYER); }
const Rig::Shell& vest() { static const Rig::Shell s = apeRig().shell(false, -0.17f, 0.13f, 6, 20); return s; }
const Rig::Shell& robe() { static const Rig::Shell s = apeRig().shell(false, -0.30f, 0.17f, 8, 20); return s; }
const Rig::Shell& hood() {   // one even shape over the head and the ears, running up to a soft point
    static const Rig::Shell s = [] {
        Rig::Shell q = apeRig().shell(true, -0.10f, 0.34f, 9, 20);
        float wide = 0, deep = 0, z = 0;
        for (int i = 1; i < 6; ++i) { const float* r = &q.r[(size_t)i * q.segs]; wide = std::max(wide, r[q.segs / 4]); deep = std::max(deep, (r[0] + r[q.segs / 2]) / 2); z += q.mid[i].z / 5; }
        static const float in[9] = {0.92f, 1.0f, 1.02f, 1.0f, 0.95f, 0.84f, 0.64f, 0.36f, 0.05f};
        for (int i = 0; i < 9; ++i) {
            q.mid[i].z = z - 0.05f * (i / 8.0f) * (i / 8.0f);
            for (int j = 0; j < q.segs; ++j) { const float a = 6.2831853f * j / q.segs, x = std::sin(a) / wide, y = std::cos(a) / deep; q.r[(size_t)i * q.segs + j] = in[i] / std::sqrt(x * x + y * y); }
        }
        return q;
    }();
    return s;
}

void sign(Builder& b, const vec3& viewer, const vec3& at, const std::string& s, float height, const vec3& col, float glow) {
    vec3 to = flat(viewer - at);
    to = glm::length(to) > 0.01f ? glm::normalize(to) : Z;
    b.text(s, at, vec3(to.z, 0, -to.x), Y, height, col, glow);
}
void banana(Builder& b, const vec3& at, float size, float yaw, float tip, const Mat& m, int sides) {
    const vec3 f = dirOf(yaw), up = glm::normalize(Y * std::cos(tip) + glm::cross(Y, f) * std::sin(tip));
    std::vector<vec3> p;
    for (int i = 0; i <= 4; ++i) { const float a = -1.0f + i * 0.5f; p.push_back(at + (f * std::sin(a) + up * (0.8f - std::cos(a))) * (size * 0.6f)); }
    b.tube(p, size * 0.13f, sides, m);
}
void cushion(Builder& b, const vec3& h) {   // fat in the middle, thin at the seam, with a teal band near each end
    constexpr int nx = 8, nz = 6;
    auto at = [&](int i, int k, float side) {
        const float x = 2.0f * i / nx - 1, z = 2.0f * k / nz - 1;
        return vec3(x * h.x * (1 - 0.07f * z * z), side * h.y * std::sqrt((1 - x * x * x * x) * (1 - z * z * z * z)), z * h.z * (1 - 0.10f * x * x));
    };
    const Mat white(M_PLAIN, vec3(0.88f, 0.95f, 0.88f)), band(M_PLAIN, vec3(0.06f, 0.55f, 0.56f));
    for (const float side : {1.0f, -1.0f})
        for (int i = 0; i < nx; ++i) for (int k = 0; k < nz; ++k) {
            const vec3 q[4] = {at(i, k + 1, side), at(i + 1, k + 1, side), at(i + 1, k, side), at(i, k, side)};
            vec3 n[4];
            for (int j = 0; j < 4; ++j) n[j] = glm::normalize(q[j] / (h * h) + vec3(0, side * 0.5f / h.y, 0));
            const Mat& m = i == 1 || i == nx - 2 ? band : white;
            const glm::vec2 uv[3] = {{0, 0}, {1, 0}, {0, 1}};
            const int o[6] = {0, 1, 2, 0, 2, 3};
            for (int f = 0; f < 2; ++f) {
                int a = o[f * 3], c = o[f * 3 + 1], d = o[f * 3 + 2];
                if (side < 0) std::swap(c, d);
                const vec3 p[3] = {q[a], q[c], q[d]}, nn[3] = {n[a], n[c], n[d]};
                b.tri(p, nn, uv, m);
            }
        }
}
vec3 lob(const vec3& from, const vec3& to, float speed) {   // a throw that comes down where it should
    const vec3 d = to - from;
    const float t = std::max(0.25f, glm::length(flat(d)) / speed);
    return d / t + Y * (0.5f * kGravity * t);
}
}  // namespace

// ---------------------------------------------------------------------------------------------- arriving
void Hall::enter(Ctx& c, const Map& m) {
    Rng& r = *c.rng;
    *this = Hall();
    const vec3 spawn = m.marker("spawn")->pos;
    auto number = [&] { for (;;) { const int n = 1 + r.i(kBeds); bool taken = n == c.save->monkNo; for (const Ape& a : apes) taken |= a.number == n; if (!taken) return n; } };
    for (int i = 0; i < kPlayers; ++i) {
        Ape a;
        a.number = number();
        a.fur = i % 3;
        for (int k = 0; k < 30; ++k) { a.pos = m.nav.random(r, 0); if (glm::length(a.pos - spawn) > 5) break; }
        a.yaw = r.range(-3.1f, 3.1f);
        a.wait = r.range(0.5f, 4);
        apes.push_back(a);
    }
    const int seats = m.markerCount("sit");
    for (int i = 0; i < kSitters; ++i) {
        Ape a;
        a.kind = SITTER;
        a.number = number();
        a.fur = (i + 1) % 3;
        const Marker* k = m.marker("sit", (i * 7 + 3) % seats);
        a.pos = k->pos;
        a.yaw = k->yaw;
        apes.push_back(a);
    }
    const Marker* clerk = m.marker("clerk");
    const vec3 post[kKeepers] = {clerk->pos, {kMid - 4.6f, 0, kZ0 + 1.6f}, {kMid + 4.6f, 0, kZ0 + 1.6f}, {kMid - 8.5f, 0, 24}, {kMid + 8.5f, 0, 24}};
    for (int i = 0; i < kKeepers; ++i) {
        Ape a;
        a.kind = KEEPER;
        a.fur = 1;
        a.sign = i % 3;
        a.pos = i < 3 ? post[i] : m.nav.nearest(post[i]);
        a.yaw = i == 0 ? clerk->yaw : 0;
        a.wait = i < 3 ? 1e9f : 3.0f + i;
        apes.push_back(a);
    }
    for (Ape& a : apes) { a.walk.pos = a.pos; a.walk.yaw = a.yaw; a.walk.look = dirOf(a.yaw); poseApe(a, 0.02f, dirOf(a.yaw), nullptr); }
    for (int i = 0; i < kPillows; ++i) {
        Pillow p;
        p.pos = i < 4 ? spawn + vec3(-1.5f + i, 0, -2.2f - 0.3f * (i % 2)) : m.nav.random(r, 0);
        p.pos.y = kPillowR * 0.6f;
        p.rot = glm::angleAxis(r.range(0, 6.28f), Y);
        pillows.push_back(p);
    }
    const int spots = m.markerCount("gold");
    for (int i = 0; i < kGold && i < spots; ++i) { Gold g; g.pos = m.marker("gold", i * spots / kGold)->pos; gold.push_back(g); }
    // the heap in the ball: places in the lower part of it, filled from the bottom
    Rng h(5);
    for (int i = 0; i < 4000 && (int)pile.size() < kPileMax; ++i) {
        const float y = -0.92f + 1.0f * pile.size() / kPileMax, wide = std::sqrt(std::max(0.0f, 0.86f - y * y)), a = h.range(0, 6.28f), d = wide * std::sqrt(h.f());
        pile.push_back(vec3(std::cos(a) * d, y, std::sin(a) * d) * kBallR);
    }
    bank = 125;
    c.tell(c.save->monkNo ? "Welcome back, player " + digits(c.save->monkNo) + "." : "Welcome to the Monk Games. Get your number at the teal desk.", 6);
    c.sound(SND_BELL, 0.5f, 0.8f);
}

// ---------------------------------------------------------------------------------------------- every frame
void Hall::burst(Ctx& c, const vec3& at, int n, const vec3& col, float speed) {
    for (int i = 0; i < n && feathers.size() < 260; ++i) {
        const vec3 u = c.rng->unit();
        const float s = c.rng->range(0.3f, 1.0f) * speed, life = c.rng->range(1.6f, 3.2f), spin = c.rng->range(-4, 4);
        feathers.push_back({at + u * 0.1f, u * s + Y * (0.4f * speed), life, spin, col});
    }
}
void Hall::poseApe(Ape& a, float dt, const vec3& look, std::vector<GameEvent>* ev) {
    const Rig& rig = apeRig();
    const float k = a.scale(), sleepy = a.kind == KEEPER ? 0.0f : 1 - lights;
    RigInput in;
    vec3 eyes = look;
    if (a.dazed > 0) eyes = glm::normalize(dirOf(a.yaw + std::sin(t * 9) * 0.7f) - Y * 0.3f);
    else if (sleepy > 0.05f) eyes = glm::normalize(look - Y * (1.3f * sleepy));
    if (a.kind == SITTER) {
        const vec3 f = dirOf(a.yaw), l = glm::cross(Y, f);
        in.scale = k;
        in.yaw = a.yaw;
        in.eye = a.pos + Y * (rig.eyeHeight() * 0.86f + 0.015f * std::sin(t * 1.7f + a.number) - 0.10f * sleepy) + f * 0.16f;
        in.headRot = lookRot(eyes);
        for (int h = 0; h < 2; ++h) {
            in.hand[h] = a.pos + l * (h ? -0.30f : 0.30f) + f * 0.36f + Y * 0.08f;
            in.handBasis[h] = basisFT(f, l * (h ? 1.0f : -1.0f), h);
        }
    } else {
        a.gait.update(std::max(dt, 1e-4f), a.pos, a.yaw, k, [](const vec3&) { return 0.0f; });
        if (ev && a.gait.stepped && ((int)(a.gait.t * 7) & 1)) sfx(*ev, SND_SLAP, a.gait.stepPos, 0.13f, a.kind == KEEPER ? 0.7f : 1.1f);
        a.gait.apply(in, a.pos, a.yaw, eyes, rig.eyeHeight(), k);
        in.eye.y -= 0.16f * sleepy;
        if (a.pillow >= 0) {   // held up behind the head, then over it
            const vec3 f = dirOf(a.yaw), r = glm::cross(f, Y);
            const float w = smooth01(a.aim / 0.9f);
            in.hand[1] = a.pos + r * 0.28f + f * glm::mix(0.34f, -0.05f, w) + Y * glm::mix(0.40f, 0.95f, w);
            in.handBasis[1] = basisFT(glm::normalize(Y + f * 0.4f), -r, 1);
        }
    }
    a.eye = in.eye;
    rig.pose(in, a.pose);
}
void Hall::updateApe(Ctx& c, const Map& m, int i) {
    Ape& a = apes[i];
    const float dt = c.dt, far = glm::length(c.head - a.eye);
    a.sayT = std::max(0.0f, a.sayT - dt);
    a.dazed = std::max(0.0f, a.dazed - dt);
    a.cross = std::max(0.0f, a.cross - dt);
    a.hush = std::max(0.0f, a.hush - dt);
    const bool awake = lights > 0.5f;
    // somebody to talk to
    if (far < 2.6f && a.hush <= 0 && chatT <= 0 && a.dazed <= 0) {
        if (!awake && a.kind != KEEPER) speak(a, "Zzz", 2);
        else if (a.kind == KEEPER) speak(a, kKeeperLines[c.rng->i(4)], 3.5f);
        else speak(a, kLines[c.rng->i((int)(sizeof kLines / sizeof kLines[0]))], 3.5f);
        a.hush = 14;
        chatT = 3;
        c.soundAt(SND_GIGGLE, a.eye, 0.25f, a.kind == KEEPER ? 0.6f : 1.5f);
    }
    vec3 look = a.kind == SITTER ? dirOf(a.yaw + 0.8f * std::sin(t * 0.35f + a.number)) : a.walk.look;
    if (a.kind != SITTER && a.walk.done()) look = dirOf(a.yaw + 0.7f * std::sin(t * 0.6f + a.number + i));
    if (far < 4 && awake) {
        const vec3 d = glm::normalize(c.head - a.eye);
        if (glm::dot(flat(d), dirOf(a.yaw)) > -0.1f) look = d;
    }
    if (a.kind == SITTER) { poseApe(a, dt, look, nullptr); return; }

    const bool still = a.dazed > 0 || (!awake && a.kind == PLAYER);
    if (a.pillow >= 0) {   // it has one: turn, wind up, let go
        Pillow& p = pillows[a.pillow];
        const vec3 to = flatDir(a.pos, c.head);
        a.yaw += std::clamp(std::remainder(yawOf(to) - a.yaw, 6.2831853f), -5 * dt, 5 * dt);
        a.walk.yaw = a.yaw;
        a.walk.look = to;
        if (still || a.cross <= 0) { p.held = -1; p.vel = vec3(0); a.pillow = -1; a.aim = 0; }
        else {
            a.aim += dt;
            const float d = glm::length(c.head - a.eye);
            if (a.aim > 1.0f) {
                if (d < 12) {
                    const float ex = c.rng->range(-0.25f, 0.25f), ey = c.rng->range(-0.15f, 0.15f), ez = c.rng->range(-0.25f, 0.25f);
                    p.vel = lob(p.pos, c.head + vec3(ex, ey, ez), 7.5f);
                    p.by = i;
                    p.air = 0;
                    c.soundAt(SND_WHISTLE, p.pos, 0.25f, 0.6f);
                }
                p.held = -1;
                a.pillow = -1;
                a.aim = 0;
                a.cross = 0;
                a.wait = 1.5f;
            }
        }
    } else if (!still) {
        if (a.cross > 0) {   // off to find a pillow
            if (a.want < 0 || pillows[a.want].held >= 0) {
                a.want = -1;
                float best = 14;
                for (int k = 0; k < (int)pillows.size(); ++k) { const Pillow& p = pillows[k]; const float d = xzDist(p.pos, a.pos); if (p.held < 0 && p.pos.y < 0.5f && glm::length(p.vel) < 0.5f && d < best) { best = d; a.want = k; } }
                if (a.want >= 0 && !a.walk.route(m, pillows[a.want].pos)) a.want = -1;
                if (a.want < 0) a.cross = 0;
            }
            if (a.want >= 0 && xzDist(pillows[a.want].pos, a.pos) < 0.75f) { a.pillow = a.want; pillows[a.want].held = 10 + i; a.want = -1; a.aim = 0; a.walk.path.clear(); a.walk.wp = 0; }
            else if (a.want >= 0 && a.walk.done()) { a.want = -1; a.cross = std::min(a.cross, 0.5f); }
        } else if (a.walk.done()) {
            a.wait -= dt;
            if (a.wait <= 0) {
                a.wait = c.rng->range(1.5f, 7.0f);
                if (a.kind == KEEPER) { const float z = c.rng->range(12, 34); a.walk.route(m, m.nav.nearest({kMid + (i % 2 ? -8.5f : 8.5f), 0, z})); }
                else a.walk.route(m, m.nav.random(*c.rng, 0));
            }
        }
        // round the player, not through them
        const float speed = a.cross > 0 ? 2.8f : a.kind == KEEPER ? 0.8f : 1.15f;
        a.walk.yaw = a.yaw;
        if (!(xzDist(a.pos, c.head) < 0.8f && glm::dot(flatDir(a.pos, c.head), dirOf(a.yaw)) > 0.3f)) a.walk.step(dt, speed, 6);
        a.pos = a.walk.pos;
        a.yaw = a.walk.yaw;
    }
    poseApe(a, dt, look, c.ev);
    if (a.pillow >= 0) pillows[a.pillow].pos = apeRig().point(a.pose, apeRig().hand(1)) + Y * 0.12f;
}
void Hall::updatePillows(Ctx& c, const Map& m) {
    const float dt = c.dt;
    for (int h = 0; h < 2; ++h) {
        const HandIn& in = c.hands[h];
        int mine = -1;
        for (int k = 0; k < (int)pillows.size(); ++k) if (pillows[k].held == h) mine = k;
        if (mine >= 0) {
            Pillow& p = pillows[mine];
            p.pos = in.active ? in.pos : p.pos;
            p.rot = in.rot;
            p.vel += (in.vel - p.vel) * std::min(1.0f, dt * (glm::length(in.vel) > glm::length(p.vel) ? 45.0f : 12.0f));   // the swing of the last moment
            if (!in.gripping()) {
                p.held = -1;
                p.vel *= 1.5f;
                if (const float s = glm::length(p.vel); s > 11) p.vel *= 11 / s;
                p.by = -2;
                p.air = 0;
                if (glm::length(p.vel) > 2) c.sound(SND_WHISTLE, 0.12f, 0.7f);
            }
        } else if (c.grab[h]) {
            float best = 0.42f;
            for (int k = 0; k < (int)pillows.size(); ++k) { const float d = glm::length(pillows[k].pos - in.pos); if (pillows[k].held < 0 && d < best) { best = d; mine = k; } }
            if (mine >= 0) { pillows[mine].held = h; pillows[mine].by = -1; pillows[mine].vel = vec3(0); c.buzz(h, 0.4f); c.sound(SND_PICKUP, 0.5f, 1.2f); }
        }
    }
    for (Pillow& p : pillows) {
        if (p.held >= 0 || (p.pos.y <= kPillowR * 0.61f && glm::length(p.vel) < 0.05f)) { if (p.held < 0) { p.vel = vec3(0); p.by = -1; } continue; }
        p.air += dt;
        p.vel.y -= kGravity * dt;
        const float l = glm::length(p.vel);
        const vec3 d = p.vel / std::max(l, 1e-5f);
        CastHit hit;
        if (l * dt > 1e-5f && m.bakeWorld.raycast(p.pos, d, l * dt + kPillowR, hit)) {
            p.pos += d * std::max(0.0f, hit.distance - kPillowR);
            const float in = glm::dot(p.vel, hit.normal);
            if (in < -2.5f) c.soundAt(SND_THUD, p.pos, 0.25f, 1.6f);
            if (in < 0) p.vel -= hit.normal * (in * 1.25f);
            p.vel *= std::max(0.0f, 1 - 7 * dt) * 0.92f;
            if (hit.normal.y > 0.6f && glm::length(p.vel) < 0.6f) { p.vel = vec3(0); p.pos.y = hit.point.y + kPillowR * 0.6f; p.by = -1; if (p.pos.y > 0.3f) p.vel = vec3(0, -0.01f, 0); }
        } else p.pos += p.vel * dt;
        if (p.pos.y < kPillowR * 0.6f) { p.pos.y = kPillowR * 0.6f; p.vel.y = std::max(0.0f, p.vel.y); p.vel *= std::max(0.0f, 1 - 8 * dt); if (glm::length(p.vel) < 0.2f) { p.vel = vec3(0); p.by = -1; } }
        p.pos.x = std::clamp(p.pos.x, 0.4f, kW - 0.4f);
        p.pos.z = std::clamp(p.pos.z, p.pos.x > kMid - 3.4f && p.pos.x < kMid + 3.4f ? 0.4f : kZ0 + 0.4f, kZ1 - 0.4f);
        p.rot = glm::normalize(glm::angleAxis(std::min(l, 6.0f) * dt * 1.6f, glm::normalize(vec3(d.z, 0.3f, -d.x))) * p.rot);
        if (p.by == -1 || glm::length(p.vel) < 1.5f) continue;
        // whom does it hit?
        if (p.by >= 0 && std::min(glm::length(p.pos - c.head), glm::length(p.pos - c.head + Y * 0.25f)) < 0.42f) {
            burst(c, c.head + dirOf(yawOf(p.pos - c.head)) * 0.5f, 22, kFeather, 1.4f);
            c.sound(SND_THUD, 0.8f, 1.3f);
            c.buzz(-1, 0.7f);
            c.tell("POOF! Player " + digits(apes[p.by].number) + " got you.", 2);
            speak(apes[p.by], "GOT YOU!");
            bump = 0.3f;
            p.vel = -p.vel * 0.2f;
            p.by = -1;
            continue;
        }
        for (int i = 0; i < (int)apes.size(); ++i) {
            Ape& a = apes[i];
            if (i == p.by) continue;
            const float k = a.scale();
            if (std::min(glm::length(p.pos - a.eye), glm::length(p.pos - a.eye + Y * (0.3f * k))) > 0.40f * k) continue;
            burst(c, p.pos, 20, kFeather, 1.6f);
            c.soundAt(SND_THUD, p.pos, 0.9f, 1.4f);
            if (a.kind == KEEPER) speak(a, "That will be noted.");
            else { a.dazed = 1.1f; speak(a, kOuch[c.rng->i(5)], 1.8f); c.soundAt(SND_SQUEAK, a.eye, 0.6f, 1.2f); }
            a.hush = 6;
            if (a.pillow >= 0) { pillows[a.pillow].held = -1; a.pillow = -1; a.aim = 0; }
            if (p.by == -2) {
                ++hits;
                bank += 1;
                c.sound(SND_HITMARK, 0.4f);
                if (a.kind == PLAYER) a.cross = 16;   // it wants its own back
                if (hits == 1) c.tell("A hit! Mind the ones that come back.", 3);
                if (hits % 10 == 0) { c.save->coins += 10; c.saveWanted = true; c.banner("PILLOW MASTER", std::to_string(hits) + " hits  -  10 spacecoins", 3, kWarm); c.sound(SND_LEVELUP, 0.7f); }
            }
            p.vel = p.vel * -0.15f + Y * 1.2f;
            p.by = -1;
            break;
        }
    }
}
void Hall::update(Ctx& c, const Map& m) {
    const float dt = c.dt;
    t += dt;
    bump = std::max(0.0f, bump - dt);
    deskT = std::max(0.0f, deskT - dt);
    gateT = std::max(0.0f, gateT - dt);
    chatT = std::max(0.0f, chatT - dt);
    for (int i = 0; i < (int)apes.size(); ++i) updateApe(c, m, i);
    updatePillows(c, m);
    for (size_t i = 0; i < feathers.size();) {
        Feather& f = feathers[i];
        f.life -= dt;
        f.vel *= std::max(0.0f, 1 - 2.2f * dt);
        f.vel.y -= 1.1f * dt;
        f.pos += f.vel * dt + vec3(std::sin(t * 3 + f.spin * 5), 0, std::cos(t * 2.6f + f.spin * 7)) * (0.18f * dt);
        f.pos.y = std::max(f.pos.y, 0.02f);
        if (f.life <= 0) { f = feathers.back(); feathers.pop_back(); } else ++i;
    }
    // ---- the switch for the lamps
    if (dark > 0) {
        const float was = dark;
        dark -= dt;
        if (was > 0 && dark <= 0) { dark = 0; c.sound(SND_BREAKER, 0.8f); c.sound(SND_BELL, 0.7f); c.tell("Good morning, players.", 3); }
    }
    lights = approach(lights, dark > 0 ? 0.045f : 1.0f, dt * (dark > 0 ? 2.5f : 1.2f));
    const vec3 lever = m.marker("lever")->pos;
    for (int h = 0; h < 2; ++h) if (c.grab[h] && dark <= 0 && glm::length(c.hands[h].pos - lever) < 0.50f) {
        dark = 22;
        c.soundAt(SND_BREAKER, lever, 1);
        c.buzz(h, 0.8f);
        c.tell("Lights out. Sleep tight, players.", 4);
    }
    // ---- your number
    const vec3 plate = m.marker("desk")->pos;
    float near = 9;
    for (const HandIn& h : c.hands) if (h.active) near = std::min(near, glm::length(h.pos - plate));
    if (near > 0.45f) deskArmed = true;
    if (near < 0.24f && deskArmed) {
        deskArmed = false;
        deskT = 3;
        if (!c.save->monkNo) {
            int n = 0;
            for (bool taken = true; taken;) { n = 1 + c.rng->i(kBeds); taken = false; for (const Ape& a : apes) taken |= a.number == n; }
            c.save->monkNo = n;
            c.saveWanted = true;
            burst(c, plate + Y * 0.4f, 40, kWarm, 2);
            c.sound(SND_LEVELUP, 0.8f);
        } else c.sound(SND_CONFIRM, 0.6f);
        c.buzz(-1, 0.5f);
        c.banner("PLAYER " + digits(c.save->monkNo), "that is you now", 3.5f, kWarm);
    }
    // ---- the gate stays shut for now
    if (gateT <= 0 && glm::length(flat(c.head - m.marker("gate")->pos)) < 2.4f) {
        gateT = 15;
        c.tell("The first game is still being built. Rest, player.", 4);
        c.sound(SND_BUZZ, 0.35f, 0.8f);
    }
    // ---- the way out
    const vec3 knob = m.marker("exit")->pos;
    for (int h = 0; h < 2; ++h) if (c.grab[h] && glm::length(c.hands[h].pos - knob) < 0.40f) { c.leave = true; c.soundAt(SND_DOOR, knob, 0.8f); c.buzz(h, 0.6f); }
    // ---- golden bananas in the beds
    for (Gold& g : gold) {
        if (!g.got) {
            float d = glm::length(c.head - g.pos);
            for (const HandIn& h : c.hands) if (h.active) d = std::min(d, glm::length(h.pos - g.pos));
            if (d > 0.36f) continue;
            g.got = true;
            g.fly = 1e-4f;
            g.from = g.pos;
            ++found;
            c.save->coins += 3;
            c.saveWanted = true;
            burst(c, g.pos, 14, kWarm, 1.2f);
            c.sound(SND_COIN, 0.8f, 1.0f + 0.05f * found);
            c.buzz(-1, 0.5f);
            c.tell("Golden banana " + std::to_string(found) + " of " + std::to_string(gold.size()) + "  -  3 spacecoins", 2.5f);
        } else if (g.fly > 0 && g.fly < 1) {
            g.fly += dt / 2.2f;
            const vec3 top = kBall + Y * (kBallR + 0.5f);
            g.pos = glm::mix(g.from, top, smooth01(g.fly)) + Y * (2.0f * std::sin(3.14159f * std::min(1.0f, g.fly)) * (1 - g.fly));
            if (g.fly >= 1) { bank += 7; c.soundAt(SND_GEN, kBall, 0.8f, 1.3f); burst(c, kBall + Y * kBallR, 10, kWarm, 2); }
        }
    }
    if (!allFound && !gold.empty() && found == (int)gold.size()) {
        allFound = true;
        c.save->coins += 60;
        c.saveWanted = true;
        for (int i = 0; i < 4; ++i) burst(c, kBall - Y * (kBallR + 0.4f), 40, i % 2 ? kWarm : kCold, 5);
        c.banner("EVERY GOLDEN BANANA", "60 spacecoins, and a very full ball", 5, kWarm);
        c.sound(SND_QUEST, 0.9f);
    }
    bank = std::min(bank, (float)kPileMax);
}
void Hall::wrist(const Save& s, std::string& big, std::string& small) const {
    big = s.monkNo ? "PLAYER " + digits(s.monkNo) : "NO NUMBER";
    small = "GOLD " + std::to_string(found) + "/" + std::to_string(gold.size()) + "   PILLOW HITS " + std::to_string(hits);
}

// ---------------------------------------------------------------------------------------------- the picture
void Hall::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const Rig& rig = apeRig();
    // ---- the crowd
    for (const Ape& a : apes) {
        const float far = glm::length(a.eye - c.head);
        if (far > 46) continue;
        CharDraw d;
        rig.skin(a.pose, d, PART_ALL);
        d.skin = a.fur;
        d.glow = 0;
        d.room = 0;
        d.radius = 1.7f * a.scale();
        s.chars.push_back(d);
        if (a.kind == KEEPER) {
            const Mat cloth(M_PLAIN, kRobe);
            { auto q = b.with(rig.shellFrame(a.pose, false)); wrap(b, robe(), 0.022f, 0, 0.13f, cloth, 0.14f); b.torus(robe().mid.back(), Y, 0.17f, 0.030f, 18, 6, cloth.dim(0.7f)); }
            {   // the hood, and a white mask with the keeper's sign on it
                auto q = b.with(rig.shellFrame(a.pose, true));
                const Rig::Shell& h = hood();
                wrap(b, h, 0.020f, 0.95f, 0.03f, cloth);
                b.sphere(h.mid[h.rings - 1], vec3(0.050f), cloth, 6, 10);
                const float z = frontOf(h, 3, false) - 0.005f;
                b.sphere({0, h.mid[3].y, z - 0.03f}, {0.125f, 0.165f, 0.05f}, Mat(M_PLAIN, vec3(0.90f, 0.88f, 0.82f), 0.1f), 8, 14);
                emblem(b, a.sign, {0, h.mid[3].y, z + 0.022f}, X, Y, 0.15f, 0.006f, Mat(M_PLAIN, vec3(0.02f)));
            }
        } else {
            auto q = b.with(rig.shellFrame(a.pose, false));
            const Rig::Shell& v = vest();
            wrap(b, v, 0.014f, 0, 0.012f, Mat(M_PLAIN, kBib));
            if (far < 16) {
                const vec3 ink(0.05f, 0.04f, 0.02f);
                const float y = v.mid[3].y;
                b.text(digits(a.number), {0, y, std::max(frontOf(v, 3, false), frontOf(v, 2, false)) + 0.030f}, X, Y, 0.10f, ink, 0, 0, true);
                b.text(digits(a.number), {0, y, std::min(frontOf(v, 3, true), frontOf(v, 2, true)) - 0.030f}, -X, Y, 0.12f, ink, 0, 0, true);
            }
        }
        const vec3 over = a.eye + Y * (0.42f * a.scale());
        if (a.sayT > 0 && far < 14) sign(b, c.head, over, a.words, std::clamp(0.028f * far, 0.045f, 0.12f), a.kind == KEEPER ? kWarm : vec3(1), 1.6f);
        else if (lights < 0.4f && a.kind != KEEPER) { const float k = std::fmod(t * 0.5f + a.number * 0.37f, 1.0f); sign(b, c.head, over + Y * (0.35f * k), "z", 0.05f + 0.07f * k, kCold * (1 - k), 1.2f); }
    }
    // ---- pillows, feathers, golden bananas
    for (const Pillow& p : pillows) {
        auto q = b.with(glm::translate(glm::mat4(1), p.pos) * glm::mat4_cast(p.rot));
        const float squash = p.held < 0 && p.pos.y < 0.2f ? 0.085f : 0.10f;
        cushion(b, {0.29f, squash, 0.20f});
    }
    for (const Feather& f : feathers) {
        const float a = t * f.spin + f.spin * 9, k = std::min(1.0f, f.life) * 0.030f;
        const vec3 u = glm::normalize(vec3(std::cos(a), 0.4f * std::sin(a * 1.3f), std::sin(a))), v = glm::normalize(glm::cross(u, vec3(0.3f, 1, 0.1f))) * 0.4f;
        const Mat q(M_PLAIN, f.col, 0, 1, 0.5f);
        b.quad(f.pos - u * k - v * k, f.pos + u * k - v * k, f.pos + u * k + v * k, f.pos - u * k + v * k, q);
        b.quad(f.pos - u * k + v * k, f.pos + u * k + v * k, f.pos + u * k - v * k, f.pos - u * k - v * k, q);
    }
    const Mat shine(M_GOLD, vec3(1.0f, 0.88f, 0.35f), 0.4f, 0.4f, 0.9f), ripe(M_PLAIN, vec3(1.0f, 0.66f, 0.05f), 0, 1, 0.12f);
    for (const Gold& g : gold) {
        if (g.got && (g.fly <= 0 || g.fly >= 1)) continue;
        const vec3 p = g.pos + Y * (g.got ? 0.0f : 0.03f * std::sin(t * 2.2f + g.pos.x));
        banana(b, p, 0.26f, t * 1.4f, 0.2f, shine, 7);
        b.billboard(p, c.head, 0.55f, D_SOFT, kWarm, 0.35f + 0.12f * std::sin(t * 3 + g.pos.z), 1);
    }
    // ---- the great glass ball
    {
        const float sway = 0.02f * std::sin(t * 0.5f);
        auto q = b.at(kBall, t * 0.03f, sway, 0);
        const int n = std::min((int)bank, (int)pile.size());
        for (int i = 0; i < n; ++i) banana(b, pile[i], 0.62f, i * 2.4f, i * 1.7f, ripe.dim(0.82f + 0.04f * (i % 5)), 4);
        const Mat rib(M_METAL, vec3(0.10f, 0.12f, 0.13f), 0.6f, 0.8f);
        for (int i = 0; i < 4; ++i) b.torus({0, 0, 0}, dirOf(i * 0.785398f), kBallR, 0.020f, 40, 5, rib);
        b.torus({0, 0, 0}, Y, kBallR, 0.045f, 48, 6, rib);
        b.lathe({0, kBallR - 0.10f, 0}, {{0.72f, 0}, {0.66f, 0.16f}, {0.34f, 0.24f}, {0.30f, 0.45f}, {0, 0.45f}}, 24, rib);
        b.lathe({0, -kBallR - 0.10f, 0}, {{0, 0}, {0.30f, 0.02f}, {0.55f, 0.18f}}, 24, rib);
    }
    {   // the glass itself: a bright rim and two long reflections
        const vec3 to = glm::normalize(c.head - kBall), side = glm::normalize(glm::cross(Y, to)), up = glm::cross(to, side);
        b.billboard(kBall, c.head, kBallR * 2.9f, D_SOFT, kWarm, 0.10f + 0.03f * std::sin(t * 1.3f), 1);
        b.billboard(kBall, c.head, kBallR * 2.06f, D_GLASS, kCold, 0.20f, 1);
        for (int e = -1; e <= 1; e += 2) b.decal(kBall + to * (kBallR * 0.8f) + side * (kBallR * 0.52f * e) + up * (kBallR * (e > 0 ? 0.36f : 0.1f)), to, up, 0.34f, e > 0 ? 1.5f : 0.9f, D_SOFT, kCold, 0.38f, 1);
    }
    // ---- the great screen
    {
        const vec3 p = m.marker("screen")->pos;
        const bool off = dark > 0;
        const Mat line = Glow(off ? vec3(0.18f, 0.38f, 0.55f) : kCold, off ? 1.6f : 3.0f), hot = Glow(kWarm, 3.0f);
        const int lit = (int)(t * 0.8f) % 3;
        for (int i = 0; i < 3; ++i) emblem(b, i, p + vec3((i - 1) * 2.0f, 0.12f, 0.02f), X, Y, !off && i == lit ? 1.5f : 1.4f, 0.034f, !off && i == lit ? hot : line);
        b.text(off ? "SLEEP TIGHT" : "MONK GAMES", p + Y * 1.33f, X, Y, 0.42f, off ? vec3(0.3f, 0.5f, 0.7f) : vec3(1), 1.8f);
        const int page = (int)(t / 6) % 4;
        const std::string row = off ? "the lamps come back in " + std::to_string((int)std::ceil(dark)) : page == 0 ? std::string("PLAYERS ") + std::to_string(kBeds) : page == 1 ? c.save->monkNo ? "YOU ARE " + digits(c.save->monkNo) : std::string("YOU HAVE NO NUMBER YET") : page == 2 ? "BANANAS IN THE BALL " + std::to_string((int)bank * 100) : std::string("FIRST GAME: COMING SOON");
        b.text(row, p - Y * 1.28f, X, Y, 0.30f, off ? vec3(0.3f, 0.5f, 0.7f) : kWarm, 1.8f);
        for (int i = 0; i < 9; ++i) { const float y = p.y - 1.7f + std::fmod(t * 0.25f + i * 0.378f, 3.4f); b.decal({p.x, y, p.z + 0.002f}, Z, Y, 8.6f, 0.05f, D_SOFT, kCold, 0.05f, 1); }
    }
    // ---- the lever, the hand plate, the gate's glow
    {
        const vec3 p = m.marker("lever")->pos;
        const float a = glm::mix(-0.75f, 0.75f, smooth01((lights - 0.045f) / 0.955f));
        const vec3 tip = p + vec3(0, std::sin(a) * 0.30f, 0.05f + std::cos(a) * 0.30f);
        b.tube({p, tip}, 0.022f, 7, Mat(M_METAL, vec3(0.7f), 0.8f, 1));
        b.sphere(tip, vec3(0.055f), Mat(M_PLAIN, vec3(0.85f, 0.06f, 0.05f), 0.2f, 1, 0.3f), 8, 12);
        const vec3 plate = m.marker("desk")->pos;
        const vec3 col = deskT > 0 ? vec3(0.4f, 1.0f, 0.5f) : c.save->monkNo ? kCold : kWarm;
        const float beat = c.save->monkNo ? 0.7f : 0.7f + 0.3f * std::sin(t * 4);
        emblem(b, 2, plate, dirOf(0.35f + 1.5707963f), -dirOf(0.35f), 0.27f, 0.006f, Glow(col, 3 * beat));
        if (!c.save->monkNo) { sign(b, c.head, plate + Y * (0.75f + 0.04f * std::sin(t * 2)), "PUT YOUR HAND HERE", 0.07f, kWarm, 1.8f); }
        else if (deskT > 0) sign(b, c.head, plate + Y * 0.7f, "PLAYER " + digits(c.save->monkNo), 0.12f, vec3(0.6f, 1, 0.7f), 2);
        for (int i = 0; i < 26; ++i) {   // dust in the light of the door
            const float k = std::fmod(t * 0.05f + i * 0.137f, 1.0f), y = 1.0f + std::fmod(i * 0.61f, 2.4f) + 0.2f * std::sin(t * 0.5f + i);
            b.billboard({kMid - 2 + std::fmod(i * 1.37f, 4.0f), y, 1.0f + 7.0f * k}, c.head, 0.05f, D_SOFT, kCold, 0.5f * std::sin(3.14159f * k), 1);
        }
    }
    // ---- in the dark the ball still glows
    if (lights < 0.9f) {
        DynLight& l = s.lights[2];
        l.pos = kBall - Y * (kBallR + 0.3f);
        l.dir = -Y;
        l.cosHalf = -1;
        l.radius = 24;
        l.color = vec3(1.0f, 0.62f, 0.22f);
        l.intensity = 5.0f * (1 - lights);
    }
}
}  // namespace monk
