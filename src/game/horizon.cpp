// EVENT HORIZON: a road of broken worlds, and a black hole that eats it from behind. City, fire, ice, and a gate at the end. Five robots
// run with you. Sparks charge a dash, blue plates throw you over the wide gaps, stones fall from the sky. Whatever the hole reaches is
// torn loose and falls in, piece by piece: every piece of the course is a "room" of the map, which is how it can be taken away.
#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/game.h"
#include "game/rift.h"

using glm::vec3;
static const vec3 Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kBlue(0.35f, 0.78f, 1.0f), kAmber(1.0f, 0.70f, 0.26f), kGreen(0.35f, 1.0f, 0.55f), kRed(1.0f, 0.30f, 0.22f), kGrey(0.66f, 0.72f, 0.80f), kSpark(1.0f, 0.92f, 0.55f), kViolet(0.75f, 0.45f, 1.0f);

namespace rift {
const char* const Horizon::kLevelNames[kLevels] = {"DRIFT", "PULL", "SINGULARITY"};
static const float kPace[Horizon::kLevels] = {1.7f, 2.5f, 3.3f};
static const int kPrize[Horizon::kLevels] = {100, 180, 300};

// ---------------------------------------------------------------------------------------------- the course
vec3 Horizon::Slab::ahead() const { return {std::sin(turn), 0, -std::cos(turn)}; }
vec3 Horizon::Slab::in() const { return c - ahead() * (hz - std::min(0.7f, hz * 0.5f)); }
vec3 Horizon::Slab::out() const { return c + ahead() * (hz - std::min(0.7f, hz * 0.5f)); }
float Horizon::Slab::farEnd() const { return c.z - std::fabs(std::cos(turn)) * hz - std::fabs(std::sin(turn)) * hx; }

const std::vector<Horizon::Slab>& Horizon::course() {
    static const std::vector<Slab> all = [] {
        std::vector<Slab> v;
        vec3 at(30, 0, 0);        // the middle of the edge where the last piece ended
        float turn = 0;
        // a piece `gap` metres on, `dy` higher, heading `to`; `side` shifts it across
        auto put = [&](int kind, float gap, float dy, float to, float len, float wide, float side = 0) {
            turn = to;
            Slab s;
            s.kind = kind;
            s.turn = turn;
            s.hz = len / 2;
            s.hx = wide / 2;
            const vec3 f(std::sin(turn), 0, -std::cos(turn)), r(std::cos(turn), 0, std::sin(turn));
            s.c = at + f * (gap + s.hz) + r * side + Y * dy;
            v.push_back(s);
            at = s.c + f * s.hz;
        };
        auto pad = [&] { v.back().pad = true; };
        put(DECK, 0, 0, 0, 18, 17);
        // the last city
        put(ROAD, 1.2f, 0.0f, 0.00f, 15, 5.6f);
        put(ROAD, 1.5f, 0.3f, 0.35f, 13, 5.0f);
        put(ROOF, 1.2f, 0.9f, 0.35f, 15, 5.6f);
        put(ROAD, 1.9f, -0.8f, 0.05f, 12, 4.6f); pad();
        put(ROOF, 6.5f, 3.4f, -0.45f, 11, 6.4f);
        put(ROOF, 1.8f, -0.7f, -0.45f, 10, 5.0f);
        put(ROAD, 1.3f, -0.5f, -0.30f, 2.8f, 2.8f, 0.7f);
        put(ROAD, 1.2f, -0.3f, -0.20f, 2.6f, 2.8f, -1.0f);
        put(ROAD, 1.3f, -0.2f, -0.10f, 2.8f, 2.6f, 1.0f);
        put(ROAD, 1.2f, -0.3f, 0.00f, 2.6f, 2.8f, -0.6f);
        put(ROAD, 1.4f, 0.0f, 0.00f, 16, 5.6f);
        // fire
        put(STONE, 1.4f, 0.0f, 0.10f, 12, 6.0f);
        for (int i = 0; i < 5; ++i) put(STONE, 1.1f, 0.45f, 0.10f + 0.06f * i, 2.5f, 2.6f, i % 2 ? 0.8f : -0.8f);
        put(STONE, 1.2f, 0.2f, 0.42f, 15, 1.9f);
        put(STONE, 1.0f, 0.0f, 0.30f, 8, 6.6f); pad();
        put(STONE, 9.5f, 1.0f, 0.00f, 11, 5.6f);
        for (int i = 0; i < 4; ++i) put(STONE, 1.2f, -0.55f, -0.15f - 0.05f * i, 2.6f, 2.6f, i % 2 ? -0.9f : 0.9f);
        put(STONE, 1.3f, -0.3f, -0.42f, 16, 5.4f);
        put(STONE, 1.5f, 0.0f, -0.30f, 9, 6.0f);
        // ice
        put(ICE, 1.5f, 0.0f, -0.40f, 13, 5.6f); pad();
        put(ICE, 7.5f, 2.2f, -0.35f, 9, 6.4f);
        for (int i = 0; i < 5; ++i) put(ICE, 1.25f, i % 2 ? 0.25f : -0.45f, -0.25f + 0.06f * i, 2.6f, 2.8f, i % 2 ? 0.9f : -0.9f);
        put(ICE, 1.2f, 0.0f, 0.20f, 16, 1.9f);
        put(ICE, 1.0f, 0.0f, 0.30f, 10, 6.4f); pad();
        put(DECK, 10.0f, 0.4f, 0.00f, 21, 10.5f);
        float low = 1e9f, y0 = 1e9f;
        for (const Slab& s : v) { low = std::min(low, s.farEnd()); y0 = std::min(y0, s.c.y); }
        for (Slab& s : v) { s.c.z = s.c.z - low + 6; s.c.y -= y0; }
        const float lift = v[0].c.y;   // you arrive at height nought
        for (Slab& s : v) s.c.y -= lift;
        return v;
    }();
    return all;
}
int Horizon::biomeOf(int slab) { const std::vector<Slab>& v = course(); int k = 0; for (int i = 0; i <= slab && i < (int)v.size(); ++i) if (v[i].kind == STONE) k = 1; else if (v[i].kind == ICE) k = 2; return k; }
float Horizon::length() { return track().back().s; }
const std::vector<Horizon::Node>& Horizon::track() {   // the line the robots run along
    static const std::vector<Node> all = [] {
        std::vector<Node> v;
        const std::vector<Slab>& q = course();
        for (int i = 0; i < (int)q.size(); ++i) {
            v.push_back({q[i].in(), 0, i, false, false});
            v.push_back({q[i].out(), 0, i, i + 1 < (int)q.size(), q[i].pad});
        }
        for (size_t i = 1; i < v.size(); ++i) v[i].s = v[i - 1].s + glm::length(v[i].p - v[i - 1].p);
        return v;
    }();
    return all;
}
vec3 Horizon::pointAt(float s, float lane, bool* air, int* slab) {
    const std::vector<Node>& v = track();
    s = std::clamp(s, 0.0f, v.back().s);
    size_t i = 0;
    while (i + 2 < v.size() && v[i + 1].s < s) ++i;
    const Node &a = v[i], &b = v[i + 1];
    const float k = (s - a.s) / std::max(1e-3f, b.s - a.s);
    const std::vector<Slab>& q = course();
    auto off = [&](const Node& n) { const Slab& l = q[n.slab]; return vec3(std::cos(l.turn), 0, std::sin(l.turn)) * (lane * std::max(0.0f, l.hx - 0.7f) * (l.kind != DECK && l.hx > 2.4f ? 0.3f : 1.0f)); };   // things stand along the edges
    vec3 p = glm::mix(a.p + off(a), b.p + off(b), k);
    if (a.air) p.y += 4 * k * (1 - k) * (a.pad ? 3.2f : 0.55f);
    if (air) *air = a.air && k > 0.02f && k < 0.98f;
    if (slab) *slab = k > 0.5f ? b.slab : a.slab;
    return p;
}
const std::vector<vec3>& Horizon::sparkSpots() {
    static const std::vector<vec3> all = [] {
        std::vector<vec3> v;
        const std::vector<Slab>& q = course();
        for (int i = 1; i + 1 < (int)q.size(); ++i) {
            const Slab& s = q[i];
            const vec3 r(std::cos(s.turn), 0, std::sin(s.turn));
            if (s.hz > 3) for (int k = 0; k < 3; ++k) v.push_back(s.c + s.ahead() * (s.hz * (k - 1) * 0.55f) + r * (std::max(0.0f, s.hx - 1.1f) * (((i + k) % 3) - 1.0f)) + Y * 0.75f);
            else if (i % 2) v.push_back(s.c + Y * 0.9f);
        }
        return v;
    }();
    return all;
}

// ---------------------------------------------------------------------------------------------- the run
void Horizon::enter(Ctx& c, const Map&) {
    const int keep = level;
    *this = Horizon();
    level = keep;
    c.banner("EVENT HORIZON", "it eats worlds. be faster", 6, kAmber);
}
void Horizon::ready(Ctx& c) {   // everything as it was, and you at the start
    state = READY;
    stateT = 0;
    on = biome = 0;
    bots.clear();
    runners.clear();
    stones.clear();
    bits.clear();
    pieces.clear();
    torn.assign(course().size(), 0);
    got.assign(sparkSpots().size(), 0);
    fly = Flight();
    holeSize = 1;
    c.back = course()[0].c + Z * 3.0f;
}
void Horizon::start(Ctx& c) {
    state = COUNT;
    stateT = 0;
    beeps = 0;
    clock = 0;
    sparks = dashes = charge = place = falls = homes = 0;
    best = false;
    at = furthest = 0;
    front = course()[0].c.z + course()[0].hz + 24;
    torn.assign(course().size(), 0);
    got.assign(sparkSpots().size(), 0);
    pieces.clear();
    stones.clear();
    bits.clear();
    stoneT = 4;
    holeSize = 1;
    nameBots(bots, kRivals, *c.rng);
    runners.assign(kRivals, Runner());
    for (int i = 0; i < kRivals; ++i) {
        Runner& r = runners[i];
        r.lane = -0.9f + 1.8f * i / (kRivals - 1);
        r.s = 11.0f - (i % 2) * 1.5f;
        const float drive = std::clamp((((i * 3 + 1) % kRivals) + c.rng->range(0.0f, 1.0f)) / kRivals, 0.0f, 1.0f);   // some of each
        r.drive = drive;
        r.pace = kPace[level] * (1.08f + 0.42f * drive) + 0.35f;
        r.trip = c.rng->range(9, 26);
        bots[i].place(pointAt(r.s, r.lane, nullptr, nullptr), 3.14159f);
        bots[i].wait = 0;
    }
    c.sound(SND_CONFIRM, 1);
}
vec3 Horizon::holeAt() const {
    if (state == READY) return course()[0].c + vec3(0, 34, 122);   // still far off, but you can see it
    const float z = front + kHoleR + 3;
    // it follows the line of the course
    const std::vector<Slab>& q = course();
    float x = q[0].c.x, y = q[0].c.y;
    for (size_t i = 0; i + 1 < q.size(); ++i) if (front <= q[i].c.z && front > q[i + 1].c.z) { const float k = (q[i].c.z - front) / std::max(0.1f, q[i].c.z - q[i + 1].c.z); x = glm::mix(q[i].c.x, q[i + 1].c.x, k); y = glm::mix(q[i].c.y, q[i + 1].c.y, k); }
    if (front <= q.back().c.z) { x = q.back().c.x; y = q.back().c.y; }
    return {x, y + 11 + 0.8f * std::sin(clock * 0.5f), z};
}
float Horizon::lead(const vec3& head) const { return front - head.z; }
void Horizon::dust(Ctx& c, const vec3& p, int n, const vec3& col, float speed, float life) {
    for (int i = 0; i < n && bits.size() < 420; ++i) {
        Bit d;
        d.pos = p + c.rng->unit() * 0.25f;
        d.vel = c.rng->unit() * (speed * c.rng->range(0.3f, 1.0f)) + Y * (speed * 0.35f);
        d.col = glm::mix(col, vec3(1), c.rng->range(0.0f, 0.35f));
        d.life = life * c.rng->range(0.5f, 1.0f);
        d.size = c.rng->range(0.03f, 0.09f);
        bits.push_back(d);
    }
}
void Horizon::finish(Ctx& c, State how) {
    state = how;
    stateT = 0;
    lastWon = how == WON;
    lastTime = clock;
    lastFar = std::clamp(furthest / length(), 0.0f, 1.0f);
    lastLevel = level;
    ++runs;
    Save& s = *c.save;
    ++s.horizonRuns;
    if (how == WON) {
        place = 1;
        for (const Runner& r : runners) place += r.home;
        earned = kPrize[level] + sparks * 3 + (place == 1 ? kPrize[level] / 2 : place == 2 ? kPrize[level] / 5 : 0);
        ++s.horizonWins;
        float& b = s.horizonBest[level];
        best = b <= 0 || clock < b;
        if (best) b = clock;
        const bool pet = level == kLevels - 1 && !s.petHole;
        if (pet) s.petHole = s.petHoleOn = 1;
        c.banner(place == 1 ? "FIRST THROUGH THE GATE" : "YOU ESCAPED", pet ? "and something small and dark followed you out" : std::string(best ? "a new record: " : "in ") + clockOf(clock) + "   +" + std::to_string(earned) + " spacecoins", 6, kGreen);
        c.sound(SND_LEVELUP, 1);
        c.sound(SND_SPARKLE, 1, 0.8f);
        flash = 1;
    } else {
        earned = (int)(lastFar * 40 * (1 + level * 0.5f)) + sparks * 2;
        fly.on = true;
        fly.vel = vec3(0);
        c.banner("SWALLOWED", std::to_string((int)(lastFar * 100)) + "% of the way   +" + std::to_string(earned) + " spacecoins", 5, kRed);
        c.sound(SND_RUMBLE, 1, 0.4f);
        c.sound(SND_SWELL, 1, 0.5f);
        c.buzz(-1, 1);
    }
    s.coins += earned;
    c.saveWanted = true;
}
void Horizon::updateRunners(Ctx& c, const Map& m) {
    static const char* const bye[6] = {"TELL MY TOASTER I LOVED HER", "I REGRET NOTHING", "OH NO OH NO OH NO", "SEE YOU YESTERDAY", "IT IS SO STRETCHY IN HERE", "WORTH IT"};
    const vec3 hole = holeAt();
    for (int i = 0; i < (int)runners.size(); ++i) {
        Runner& r = runners[i];
        Bot& a = bots[i];
        a.sayT = std::max(0.0f, a.sayT - c.dt);
        if (r.gone) {   // round and round, and in
            r.goneT += c.dt;
            const vec3 to = hole - a.walk.pos;
            r.vel += glm::normalize(to) * (26 * c.dt) + glm::cross(glm::normalize(to), Y) * (9 * c.dt);
            a.walk.pos += r.vel * c.dt;
            a.walk.yaw += 5 * c.dt;
        } else if (!r.home) {
            if (r.downT > 0) {   // missed the edge: back up in a moment
                r.downT -= c.dt;
                r.fall += 9.8f * c.dt;
                a.walk.pos.y -= r.fall * c.dt;
                if (r.downT <= 0) { r.fall = 0; dust(c, pointAt(r.s, r.lane, nullptr, nullptr) + Y * 0.5f, 10, kBlue, 2, 0.5f); }
            } else {
                bool air = false;
                int on = 0;
                float v = r.pace * (1 + 0.12f * std::sin(clock * 0.7f + i * 2));
                if (state == RUN) v *= 1 + std::clamp((at - 7 + 19 * r.drive - r.s) * 0.05f, -0.35f, 0.75f);   // the good ones stay just ahead of you, but there is a limit to what they can do
                const vec3 was = pointAt(r.s, r.lane, &air, &on);
                if (air) v = std::max(v, 4.2f);
                if (state == RUN || state == CAUGHT || state == WON) r.s += v * c.dt;
                const vec3 p = pointAt(r.s, r.lane, &r.air, &on), d = flat(p - was);
                a.walk.pos = p;
                if (glm::length(d) > 1e-4f) { const float k = std::remainder(yawOf(d) - a.walk.yaw, 6.2831853f); a.walk.yaw += std::clamp(k, -6 * c.dt, 6 * c.dt); a.walk.look = {std::sin(a.walk.yaw), 0, std::cos(a.walk.yaw)}; }
                if (state == RUN && (r.trip -= c.dt) < 0 && r.air) { r.trip = c.rng->range(16, 40); r.downT = 1.5f; r.fall = -1; a.speak("WHOOPS", 1.5f); }
                if (r.s >= length() - 6.0f) { r.home = true; ++homes; c.soundAt(SND_SPARKLE, p, 0.8f, 1.1f); if (state == RUN) c.tell(a.name + " is through the gate", 2.5f); }
                if (p.z > front && state != COUNT) {
                    r.gone = true;
                    r.vel = Y * 5.0f;
                    a.speak(bye[c.rng->i(6)], 3.5f);
                    c.soundAt(SND_SHRIEK, p, 0.35f, 1.7f);
                    if (state == RUN) c.tell("It got " + a.name, 2.5f);
                }
            }
        }
        // the body
        const Rig& rig = Rig::get(MODEL_ROBOT);
        RigInput in;
        const float y = a.walk.pos.y;
        a.gait.update(std::max(c.dt, 1e-4f), a.walk.pos, a.walk.yaw, 1, [y](const vec3&) { return y; });
        const vec3 look(std::sin(a.walk.yaw), 0, std::cos(a.walk.yaw)), side(look.z, 0, -look.x);
        a.gait.apply(in, a.walk.pos, a.walk.yaw, look, rig.eyeHeight(), 1);
        if (r.air || r.gone || r.downT > 0) for (int h = 0; h < 2; ++h) in.hand[h] = in.eye + side * (h ? -0.45f : 0.45f) + look * 0.25f + Y * (0.10f + 0.22f * std::sin(clock * 13 + h * 3 + i));
        rig.pose(in, a.pose);
        a.eye = in.eye;
    }
    (void)m;
}
void Horizon::updateStones(Ctx& c) {   // what falls out of the sky
    if (state == RUN && (stoneT -= c.dt) < 0) {
        stoneT = c.rng->range(1.5f, 3.4f) * (level == 0 ? 1.7f : level == 1 ? 1.0f : 0.7f);
        const float s = at + c.rng->range(7, 17), lane = c.rng->range(-1.0f, 1.0f);
        bool air = false;
        int on = 0;
        const vec3 p = pointAt(s, lane, &air, &on);
        if (!air && on + 1 < (int)course().size() && course()[on].hz > 3) { Stone q; q.to = p; q.dir = glm::normalize(vec3(c.rng->range(-0.5f, 0.5f), 1.0f, c.rng->range(-0.7f, -0.1f))); q.seed = c.rng->next(); stones.push_back(q); }
    }
    for (size_t i = 0; i < stones.size();) {
        Stone& q = stones[i];
        const float was = q.t;
        q.t += c.dt;
        if (was < kStoneFall && q.t >= kStoneFall) {
            c.soundAt(SND_BOOM, q.to, 0.9f, 1.1f);
            dust(c, q.to + Y * 0.2f, 26, {1.0f, 0.55f, 0.2f}, 6, 0.9f);
            const float d = glm::length(c.head - q.to);
            if (d < 9) { c.shake = std::max(c.shake, 0.5f * (1 - d / 9)); c.buzz(-1, 0.7f * (1 - d / 9)); }
            if (d < 1.9f && state == RUN) { vec3 away = flat(c.head - q.to); away = glm::length(away) > 0.05f ? glm::normalize(away) : -Z; c.ev->push_back({GameEvent::Launch, 0, away * 3.6f + Y * 3.0f}); red = 0.8f; }
        }
        if (q.t > kStoneFall + 1.2f) { q = stones.back(); stones.pop_back(); } else ++i;
    }
}
void Horizon::update(Ctx& c, const Map& m) {
    t += c.dt;
    stateT += c.dt;
    flash = std::max(0.0f, flash - c.dt * 0.9f);
    red = std::max(0.0f, red - c.dt * 1.4f);
    dashT = std::max(0.0f, dashT - c.dt);
    padT = std::max(0.0f, padT - c.dt);
    fly.delta = vec3(0);
    if (torn.size() != course().size()) { torn.assign(course().size(), 0); got.assign(sparkSpots().size(), 0); }
    const std::vector<Slab>& q = course();
    for (size_t i = 0; i < bits.size();) { Bit& d = bits[i]; d.life -= c.dt; d.vel.y -= 5 * c.dt; d.pos += d.vel * c.dt; if (d.life <= 0) { d = bits.back(); bits.pop_back(); } else ++i; }
    for (size_t i = 0; i < pieces.size();) { pieces[i].t += c.dt; if (pieces[i].t > kTear) { pieces[i] = pieces.back(); pieces.pop_back(); } else ++i; }
    // ---- where you are on the course
    for (int i = 0; i < (int)q.size(); ++i) {
        const vec3 d = c.head - q[i].c, f = q[i].ahead(), r(std::cos(q[i].turn), 0, std::sin(q[i].turn));
        const float along = glm::dot(d, f), across = glm::dot(d, r);
        if (std::fabs(along) > q[i].hz + 0.3f || std::fabs(across) > q[i].hx + 0.3f || d.y < -0.2f || d.y > 3.2f) continue;
        on = i;
        at = track()[i * 2].s + std::clamp(along + q[i].hz - 0.7f, 0.0f, 2 * q[i].hz - 1.4f);
        if (state == RUN) furthest = std::max(furthest, at);
    }
    {   // the weather of the world you are in
        const int k = state == READY || state == COUNT ? 0 : biomeOf(on);
        if (k != biome) { biome = k; flash = std::max(flash, 0.8f); c.sound(SND_SPARKLE, 1, 0.9f); c.banner(k == 1 ? "CINDER" : k == 2 ? "GLACIA" : "TERRA", k == 1 ? "the fire is still burning" : k == 2 ? "the last ice. the gate is near" : "", 3, k == 1 ? vec3(1.0f, 0.5f, 0.2f) : k == 2 ? vec3(0.6f, 0.9f, 1.0f) : kGreen); }
    }
    if (state == READY) {
        panel(c, m);
        if (t > 0.8f && stateT > 0.8f && through(*m.marker("back"), 1.7f, c.head)) { c.sound(SND_SPARKLE, 1, 1.1f); c.go = Z_NEXUS; return; }
        if (stateT > 1 && on > 0) { start(c); state = RUN; c.sound(SND_GO, 1); c.tell("Off you go, then!", 2); }   // nobody makes you use the console
        return;
    }
    if (state == COUNT) {
        updateRunners(c, m);
        const int n = (int)stateT;
        if (n >= beeps && beeps < 3) { c.sound(SND_BEEP, 0.9f, 1.0f); c.banner(std::to_string(3 - beeps), "", 0.9f, kAmber); ++beeps; }
        if (stateT >= 3 || on > 0) {
            state = RUN;
            stateT = 0;
            c.banner("RUN", "", 1.4f, kGreen);
            c.sound(SND_GO, 1);
            c.sound(SND_RUMBLE, 1, 0.5f);
            c.shake = std::max(c.shake, 0.6f);
        }
        return;
    }
    // ---- the hole
    const float ahead = lead(c.head);
    if (state == RUN) {
        clock += c.dt;
        float v = kPace[level] * (1 + 0.30f * std::min(1.0f, at / length()));
        if (ahead > 42) v += (ahead - 42) * 0.22f;   // it does not let you out of its sight
        else if (ahead < 13) v *= 0.80f;             // and it is never quite hopeless
        front -= v * c.dt * std::min(1.0f, stateT / 2);
    } else if (state == CAUGHT) front -= 1.0f * c.dt;
    else if (state == WON) holeSize = std::max(0.0f, 1 - stateT / 2.6f);
    const vec3 hole = holeAt();
    if (state != WON) for (int i = 0; i < (int)q.size(); ++i) if (!torn[i] && q[i].farEnd() > front) {   // this piece is gone
        torn[i] = 1;
        Piece p;
        p.slab = i;
        pieces.push_back(p);
        c.soundAt(SND_CRACK, q[i].c, 1, 0.5f);
        c.soundAt(SND_RUMBLE, q[i].c, 0.9f, 0.7f);
        dust(c, q[i].c, q[i].hz > 3 ? 40 : 14, q[i].kind == STONE ? vec3(1.0f, 0.5f, 0.15f) : q[i].kind == ICE ? vec3(0.7f, 0.9f, 1.0f) : vec3(0.7f, 0.65f, 0.6f), 6, 1.4f);
        if (ahead < 30) c.shake = std::max(c.shake, 0.35f);
    }
    updateRunners(c, m);
    updateStones(c);
    if (state == RUN) {
        // the nearer it is, the louder
        const float near = std::clamp(1 - ahead / 40, 0.0f, 1.0f);
        if ((rumble -= c.dt) < 0) { rumble = 1.5f - 0.9f * near; c.sound(SND_RUMBLE, 0.25f + 0.75f * near, 0.45f + 0.25f * near); if (near > 0.45f) c.buzz(-1, 0.5f * near); }
        if (near > 0.72f) c.shake = std::max(c.shake, (near - 0.72f) * 1.2f);
        // sparks
        const std::vector<vec3>& sp = sparkSpots();
        for (size_t i = 0; i < sp.size(); ++i) {
            if (got[i]) continue;
            float d = glm::length(sp[i] - c.head);
            for (const HandIn& h : c.hands) if (h.active) d = std::min(d, glm::length(sp[i] - h.pos));
            if (d > 0.75f) continue;
            got[i] = 1;
            ++sparks;
            if (++charge >= kPerDash) { charge = 0; if (dashes < 3) { ++dashes; c.tell(dashes == 1 && !told ? "DASH ready: right trigger throws you where you look" : "Dash ready", 3); told = true; c.sound(SND_LEVELUP, 0.6f, 1.4f); } }
            c.soundAt(SND_PICKUP, sp[i], 0.8f, 1.0f + 0.1f * charge);
            c.buzz(-1, 0.3f);
            dust(c, sp[i], 8, kSpark, 2.4f, 0.5f);
        }
        // the dash
        if (c.pull[1] && dashT <= 0 && !c.uiBusy) {
            if (dashes > 0) {
                --dashes;
                dashT = 0.5f;
                vec3 f = c.gaze();
                f.y = std::clamp(f.y, -0.1f, 0.45f);
                c.ev->push_back({GameEvent::Launch, 0, glm::normalize(f) * 9.0f + Y * 2.6f});
                c.sound(SND_LAUNCH, 0.8f, 1.7f);
                c.sound(SND_ZAP, 0.5f, 1.3f);
                c.buzz(-1, 0.9f);
                dust(c, c.head - f * 0.5f, 18, kBlue, 3, 0.6f);
            } else c.sound(SND_EMPTY, 0.5f);
        }
        // plates and hoops
        for (int i = 0; i < m.markerCount("throw") && padT <= 0; ++i) {
            const vec3 p = m.marker("throw", i)->pos, to = m.marker("throwto", i)->pos;
            if (xzDist(p, c.head) > 1.05f || c.head.y - p.y > 1.6f || c.head.y < p.y - 0.2f) continue;
            padT = 1.2f;
            c.ev->push_back({GameEvent::Launch, 0, throwTo(c.head, to)});
            c.sound(SND_LAUNCH, 0.8f, 1.4f);
            c.buzz(-1, 0.9f);
        }
        for (int i = 0; i < m.markerCount("hoop") && padT <= 0; ++i) {
            const Marker& k = *m.marker("hoop", i);
            const vec3 n(std::sin(k.yaw), 0, std::cos(k.yaw)), d = c.head - k.pos;
            if (std::fabs(glm::dot(d, n)) > 0.4f || glm::length(d - n * glm::dot(d, n)) > 1.35f) continue;
            padT = 0.9f;
            c.ev->push_back({GameEvent::Launch, 0, n * 7.5f + Y * 2.4f});
            c.sound(SND_LAUNCH, 0.6f, 2.0f);
            c.buzz(-1, 0.6f);
        }
        // over the edge
        if (c.head.y < q[on].c.y - 4.5f || c.head.y < -8) {
            int k = on;
            while (k + 1 < (int)q.size() && q[k].c.z > front - 7) ++k;
            on = k;
            ++falls;
            c.back = q[k].hz > 3 ? q[k].in() + q[k].ahead() * 0.8f : q[k].c;
            c.sound(SND_SPARKLE, 0.8f, 1.3f);
            c.tell("Caught by the tractor beam. Move!", 2);
        }
        else if (through(*m.marker("gate"), 3.2f, c.head)) finish(c, WON);
        else if (ahead < 0) finish(c, CAUGHT);
        return;
    }
    if (state == CAUGHT) {   // you go where everything goes
        const vec3 to = hole - c.head;
        const float d = glm::length(to);
        fly.vel += (glm::normalize(to) * std::min(20.0f, 4 + stateT * 9) - fly.vel) * std::min(1.0f, c.dt * 2.5f);
        if (d > 3) { fly.delta = fly.vel * c.dt; c.head += fly.delta; for (HandIn& h : c.hands) h.pos += fly.delta; }
        if ((hum -= c.dt) < 0) { hum = 0.3f; c.buzz(-1, 0.8f); c.sound(SND_RUMBLE, 0.8f, 0.9f - stateT * 0.2f); }
        if (stateT > 2.6f) { flash = 1; ready(c); c.sound(SND_SPARKLE, 1, 0.6f); }
    } else if (state == WON) {
        if (stateT > 2.4f && stateT - c.dt <= 2.4f) { flash = std::max(flash, 0.7f); c.sound(SND_BOOM, 1, 0.5f); c.shake = 1; }
        if (stateT > 6) { flash = 1; ready(c); c.sound(SND_SPARKLE, 1, 0.8f); }
    }
}
vec3 Horizon::throwTo(const vec3& head, const vec3& to) {   // the speed that carries a head onto the next piece
    const float g = 9.8f, up = std::max(1.7f, to.y + 0.6f - head.y + 1.9f), vy = std::sqrt(2 * g * up);
    const float land = up - (to.y + 0.45f - head.y), T = vy / g + std::sqrt(2 * std::max(0.05f, land) / g);
    return flat(to - head) / T + Y * vy;
}
void Horizon::panel(Ctx& c, const Map& m) {
    const Marker& k = *m.marker("console");
    if (xzDist(k.pos, c.head) > 9) return;
    Ui& ui = *c.ui;
    Save& s = *c.save;
    ui.begin(*c.panel, k.pos, k.yaw, 2.3f, 1.75f, "EVENT HORIZON", kAmber);
    if (runs > 0) {
        ui.text(0, 0.60f, 0.085f, lastWon ? (place == 1 ? "FIRST! " : place == 2 ? "SECOND  " : place == 3 ? "THIRD  " : "ESCAPED  ") + clockOf(lastTime) : "SWALLOWED AT " + std::to_string((int)(lastFar * 100)) + "%", lastWon ? kGreen : kRed, 0, 1.6f);
        ui.text(0, 0.49f, 0.045f, std::string(lastWon && best ? "NEW RECORD   " : "") + std::to_string(sparks) + " SPARKS   +" + std::to_string(earned) + " SPACECOINS", vec3(1));
    } else {
        ui.text(0, 0.61f, 0.050f, "a black hole is eating the road behind you", vec3(1));
        ui.text(0, 0.53f, 0.050f, "reach the gate at the far end before it reaches you", vec3(1));
        ui.text(0, 0.45f, 0.040f, "4 sparks = one DASH (right trigger)", kSpark);
    }
    for (int i = 0; i < kLevels; ++i) {
        const float x = (i - 1) * 0.74f;
        if (ui.button(x, 0.28f, 0.68f, 0.19f, kLevelNames[i], i == 0 ? kGreen : i == 1 ? kAmber : kRed, true, level == i)) level = i;
        ui.text(x, 0.145f, 0.038f, s.horizonBest[i] > 0 ? "BEST  " + clockOf(s.horizonBest[i]) : std::string("PRIZE  ") + std::to_string(kPrize[i]), s.horizonBest[i] > 0 ? kGreen : kGrey);
    }
    if (ui.button(0, -0.12f, 1.5f, 0.30f, runs ? "RUN AGAIN" : "RUN", kGreen, true)) start(c);
    if (s.petHole) { if (ui.button(0, -0.43f, 1.1f, 0.15f, s.petHoleOn ? "PET BLACK HOLE: ON" : "PET BLACK HOLE: OFF", kViolet, true, s.petHoleOn)) { s.petHoleOn ^= 1; c.saveWanted = true; } }
    else ui.text(0, -0.43f, 0.042f, "escape on SINGULARITY to win a pet", kViolet);
    ui.text(0, -0.63f, 0.042f, std::to_string(s.horizonWins) + " ESCAPES IN " + std::to_string(s.horizonRuns) + " RUNS", kGrey);
    ui.end();
}

// ---------------------------------------------------------------------------------------------- the picture
// A black hole: nothing, a ring of light that went round it, and a disc of what is falling in. The far half of the disc is bent up over the top.
void drawHole(Builder& b, const vec3& eye, const vec3& p, float R, float t, const vec3& up, float power, int fine) {
    if (R < 1e-3f || power < 0.01f) return;
    MeshData& mesh = b.mesh();
    const vec3 to = glm::normalize(eye - p);
    {   // nothing
        const int la = fine > 1 ? 26 : 8, lo = fine > 1 ? 44 : 12;
        const uint32_t base = (uint32_t)mesh.v.size();
        for (int i = 0; i <= la; ++i) for (int j = 0; j <= lo; ++j) {
            const float a = 3.14159265f * i / la, o = 6.2831853f * j / lo;
            Vertex v{};
            v.pos = p + vec3(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o)) * R;
            v.n[1] = 127;
            v.uv = {0.5f, 0.5f};
            v.color[3] = 255;
            v.mat[0] = M_PLAIN;
            v.mat[1] = 64;
            mesh.v.push_back(v);
        }
        for (int i = 0; i < la; ++i) for (int j = 0; j < lo; ++j) { const uint32_t q = base + i * (lo + 1) + j; for (const uint32_t k : {q, q + 1, q + lo + 2, q, q + lo + 2, q + lo + 1}) mesh.solid.push_back(k); }
    }
    const int K = fine > 1 ? 64 : fine > 0 ? 36 : 22;
    // a soft band of light round `n`: width and brightness may change along it
    auto band = [&](const vec3& n, float r, float wide, const vec3& col, float alpha, float churn, float beamed, float overTop) {
        const vec3 s = glm::normalize(glm::cross(std::fabs(n.y) > 0.9f ? Z : Y, n)), u = glm::cross(n, s);
        const vec3 toward = glm::cross(n, to);   // the side that comes towards you is brighter
        vec3 a0, a1;
        for (int i = 0; i <= K; ++i) {
            const float a = 6.2831853f * i / K;
            const vec3 d = s * std::cos(a) + u * std::sin(a);
            const float w = wide * (1 + churn * 0.35f * std::sin(a * 5 - t * 2.3f) + churn * 0.2f * std::sin(a * 11 + t * 3.1f));
            const vec3 b0 = p + d * (R * (r - w * 0.5f)), b1 = p + d * (R * (r + w * 0.5f));
            if (i) {
                float k = 1 + beamed * glm::dot(d, toward) + churn * 0.25f * std::sin(a * 7 - t * 4);
                if (overTop > 0) k *= 0.35f + overTop * std::max(0.0f, glm::dot(d, up));
                const vec3 q4[4] = {a0, b0, b1, a1};
                b.decalQuad(q4, D_SOFT, glm::mix(col, vec3(1, 0.95f, 0.85f), std::clamp((k - 1) * 0.6f, 0.0f, 0.6f)), std::clamp(alpha * k * power, 0.0f, 1.0f), 3, 0, {0.49f, 0, 0.51f, 1});
            }
            a0 = b0;
            a1 = b1;
        }
    };
    const vec3 deep(1.0f, 0.24f, 0.04f), warm(1.0f, 0.50f, 0.14f), hot(1.0f, 0.80f, 0.46f), white(1.0f, 0.96f, 0.88f);
    if (const float far = std::clamp(glm::length(eye - p) / R * 0.5f - 1.2f, 0.0f, 1.0f); far > 0.02f) b.billboard(p, eye, R * (fine == 1 ? 3.6f : 7.5f), D_SOFT, warm, 0.34f * power * far, 3);   // close by it would cover everything you see, for nothing
    band(up, 1.95f, 1.30f, deep, 0.55f, 0.5f, 0.45f, 0);
    band(up, 1.75f, 0.70f, warm, 0.65f, 0.8f, 0.55f, 0);
    band(up, 1.52f, 0.36f, hot, 0.85f, 0.6f, 0.55f, 0);
    if (fine > 0) { band(up, 2.12f, 0.16f, hot, 0.45f, 1.0f, 0.6f, 0); band(up, 1.36f, 0.12f, white, 1.0f, 0.4f, 0.45f, 0); }
    // bent round it, always facing you
    band(to, 1.30f, 0.62f, warm, 0.70f, 0.4f, 0.0f, 0.9f);
    band(to, 1.17f, 0.24f, hot, 0.90f, 0.3f, 0.0f, 0.8f);
    band(to, 1.045f, 0.075f, white, 1.0f, 0, 0, 0.7f);
    if (fine < 1) return;
    const vec3 s = glm::normalize(glm::cross(std::fabs(up.y) > 0.9f ? Z : Y, up)), u = glm::cross(up, s);
    const int n = fine > 1 ? 46 : 14;
    for (int i = 0; i < n; ++i) {   // what is on its way in
        const float k = std::fmod(t * 0.22f + i * 0.6180340f, 1.0f), r = R * (1.3f + 3.4f * (1 - k) * (1 - k)), a = i * 2.4f + 7.0f * k * k + t * 0.3f, da = 0.10f + 0.22f * k;
        const vec3 q0 = p + (s * std::cos(a) + u * std::sin(a)) * r + up * (R * 0.9f * (1 - k) * std::sin(i * 1.7f)), q1 = p + (s * std::cos(a - da) + u * std::sin(a - da)) * (r * 1.04f) + up * (R * 0.9f * (1 - k) * std::sin(i * 1.7f));
        cosmos::streak(b, eye, q1, q0, R * 0.045f, glm::mix(deep, white, k), std::min(1.0f, k * 4) * 0.8f * power);
    }
    for (int e = -1; e <= 1; e += 2) cosmos::streak(b, eye, p + up * (R * 0.8f * e), p + up * (R * 6.0f * e), R * 0.42f, {0.45f, 0.65f, 1.0f}, 0.42f * power);
}
void Horizon::hideTorn(std::vector<uint8_t>& visible) const {
    for (size_t i = 0; i < visible.size(); ++i) visible[i] = i < torn.size() && torn[i] ? 0 : 1;
}
static Mat topOf(int kind) { return kind == Horizon::ROAD ? Mat(M_CONCRETE, vec3(0.24f, 0.24f, 0.27f), 0, 3.5f) : kind == Horizon::ROOF ? Mat(M_CONCRETE, vec3(0.55f, 0.55f, 0.60f), 0, 3) : kind == Horizon::STONE ? Mat(M_ROCK, vec3(0.32f, 0.24f, 0.23f), 0, 3) : kind == Horizon::ICE ? Mat(M_ROCK, vec3(0.78f, 0.90f, 1.0f), 0.1f, 3) : Mat(M_METAL, vec3(0.50f, 0.54f, 0.66f), 0.5f, 2.6f); }

void Horizon::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head;
    const std::vector<Slab>& q = course();
    // ---- the sky of each world
    cosmos::SkyStyle sky;
    if (biome == 0) { sky.gasA = {0.20f, 0.07f, 0.05f}; sky.gasB = {0.03f, 0.06f, 0.14f}; sky.up = {0.006f, 0.006f, 0.016f}; sky.down = {0.030f, 0.014f, 0.012f}; }
    else if (biome == 1) { sky.gasA = {0.42f, 0.10f, 0.02f}; sky.gasB = {0.16f, 0.03f, 0.04f}; sky.up = {0.020f, 0.006f, 0.005f}; sky.down = {0.090f, 0.022f, 0.006f}; sky.galaxy = 0.3f; }
    else { sky.gasA = {0.02f, 0.18f, 0.20f}; sky.gasB = {0.08f, 0.06f, 0.26f}; sky.up = {0.003f, 0.010f, 0.024f}; sky.down = {0.012f, 0.040f, 0.060f}; }
    cosmos::sky(b, eye, c.time, sky);
    auto world = [&](const vec3& p, float r, int look, float hurt, float heat, int detail) { cosmos::PlanetDraw d; d.pos = eye * 0.6f + p; d.r = r; d.look = look; d.hurt = hurt; d.heat = heat; d.detail = detail; d.spin = c.time * 0.008f; cosmos::planet(b, eye, c.time, d, sky.sun); };
    if (biome == 0) { world({-190, 120, -250}, 92, cosmos::LOOK_EARTH, 0.85f, 0.1f, 1); world({230, 60, -120}, 26, cosmos::LOOK_MOON, 0.3f, 0, 3); }
    else if (biome == 1) { world({150, -120, -300}, 170, cosmos::LOOK_LAVA, 1.0f, 0.3f, 1); world({-220, 110, -160}, 30, cosmos::LOOK_DARK, 0.4f, 0, 3); }
    else { world({170, 90, -260}, 88, cosmos::LOOK_ICE, 0.2f, 0, 1); world({-260, 40, -60}, 30, cosmos::LOOK_EARTH, 0.9f, 0.3f, 3);
        for (int k = 0; k < 3; ++k) for (int i = 0; i < 44; ++i) {   // northern lights
            auto at = [&](int n) { const float a = -1.5f + n * 0.07f, w = 0.10f * std::sin(n * 0.35f + c.time * 0.35f + k * 2); return eye + vec3(std::sin(a) * 128, 46 + k * 15 + 7 * std::sin(n * 0.25f + c.time * 0.2f + k), -std::cos(a) * (118 - k * 12) + w * 60); };
            auto tall = [&](int n) { return Y * (26.0f + 9 * std::sin(n * 0.45f + c.time * 0.5f + k)); };
            const vec3 p0 = at(i), p1 = at(i + 1), q4[4] = {p0, p1, p1 + tall(i + 1), p0 + tall(i)};
            b.decalQuad(q4, D_SOFT, glm::mix(vec3(0.10f, 1.0f, 0.55f), vec3(0.45f, 0.30f, 1.0f), k * 0.45f), (0.22f + 0.05f * std::sin(i * 0.4f + c.time * 0.9f)) * std::min(1.0f, std::min(i + 1, 44 - i) / 14.0f), 3, 0, {0.49f, 0, 0.51f, 1});
        }
    }
    // ---- the hole
    const vec3 hole = holeAt();
    const float d = glm::length(hole - eye), near = state == RUN || state == CAUGHT ? std::clamp(1 - lead(eye) / 40, 0.0f, 1.0f) : 0.0f;
    const vec3 tilt = glm::normalize(vec3(0.20f + 0.03f * std::sin(t * 0.3f), 1, 0.30f));   // its near edge is lifted over your head
    if (holeSize > 0.01f) {
        drawHole(b, eye, hole, kHoleR * holeSize * (state == READY ? 0.8f : 1.0f), t, tilt, 1, 2);
        DynLight& l = s.lights[0];
        l = DynLight();
        l.pos = eye + (hole - eye) * std::min(1.0f, 24.0f / d) + Y * 3.0f;
        l.radius = 60;
        l.color = {1.0f, 0.42f, 0.13f};
        l.intensity = (state == READY ? 20.0f : 60.0f + 160 * near) * holeSize * (0.92f + 0.08f * std::sin(t * 19));
    } else if (state == WON) cosmos::blast(b, eye, hole, std::min(1.0f, (stateT - 2.4f) / 2.2f), 34, {0.6f, 0.75f, 1.0f});
    // pieces that have been torn loose
    for (const Piece& p : pieces) {
        const Slab& a = q[p.slab];
        const float k = p.t / kTear, e = k * k * k;
        const vec3 at = glm::mix(a.c, hole, e) + Y * (7 * std::sin(k * 3.14159f)) + vec3(std::sin(p.slab * 2.0f), 0, 0) * (5 * std::sin(k * 3.14159f));
        const float size = 1 - 0.85f * e;
        const glm::mat4 x = glm::translate(glm::mat4(1), at) * glm::rotate(glm::mat4(1), k * k * 3.2f, glm::normalize(vec3(std::sin(p.slab * 1.3f), 0.3f, std::cos(p.slab * 2.1f)))) * glm::rotate(glm::mat4(1), -a.turn, Y) * glm::scale(glm::mat4(1), vec3(size, size, size * (1 + e)));
        auto w = b.with(x);
        const int n = std::max(1, (int)(a.hz / 2.5f));
        for (int i = 0; i < n; ++i) {   // it comes apart as it goes
            const float z = -a.hz + (i + 0.5f) * 2 * a.hz / n, out = k * (i % 2 ? 1.6f : -1.3f);
            b.box({out, -0.6f + out * 0.6f, z * (1 + k * 0.5f)}, {a.hx * 0.98f, 0.6f, a.hz / n * 0.96f}, topOf(a.kind), 0.06f);
            b.rock({out * 0.6f, -1.6f, z * (1 + k * 0.7f)}, {a.hx * 0.75f, 1.0f, a.hz / n}, (uint32_t)(p.slab * 7 + i), a.kind == ICE ? Mat(M_ROCK, vec3(0.6f, 0.8f, 1.0f), 0.1f, 2) : Mat(M_ROCK, vec3(0.34f, 0.30f, 0.30f), 0, 2, a.kind == STONE ? 0.25f : 0.0f), 1);
        }
    }
    // small rubble streaming back past you
    if (state == RUN || state == CAUGHT) for (int i = 0; i < 34; ++i) {
        const float k = std::fmod(t * (0.16f + 0.05f * (i % 3)) + i * 0.618f, 1.0f);
        const vec3 from = eye + vec3(std::sin(i * 2.4f) * (7 + i % 7), -2.0f + (i * 37 % 9), -26.0f + (i * 13 % 20)), p = glm::mix(from, hole, k * k), v = glm::normalize(hole - from);
        if (i % 2) b.rock(p, vec3(0.10f + 0.03f * (i % 5)), (uint32_t)i, topOf(biome == 0 ? ROAD : biome == 1 ? STONE : ICE), 1);
        else cosmos::streak(b, eye, p - v * (0.8f + 2.5f * near), p, 0.05f, biome == 2 ? vec3(0.7f, 0.9f, 1.0f) : vec3(1.0f, 0.7f, 0.4f), 0.5f * std::min(1.0f, k * 5));
    }
    // ---- what helps you
    const std::vector<vec3>& sp = sparkSpots();
    for (size_t i = 0; i < sp.size(); ++i) {
        const float far = glm::length(sp[i] - eye);
        if ((i < got.size() && got[i]) || far > 60 || sp[i].z > front + 4) continue;
        const vec3 p = sp[i] + Y * (0.08f * std::sin(c.time * 2 + i));
        if (far < 30) b.gem(p, 0.075f, 0.22f, 6, Glow({1.0f, 0.78f, 0.25f}, 2.0f));
        b.billboard(p, eye, 0.7f + far * 0.012f, D_SOFT, kSpark, 0.42f + 0.2f * std::sin(c.time * 5 + i * 2), 3);
    }
    for (int i = 0; i < m.markerCount("throw"); ++i) {
        const vec3 p = m.marker("throw", i)->pos, to = m.marker("throwto", i)->pos;
        if (glm::length(p - eye) > 70 || p.z > front) continue;
        for (int k = 0; k < 3; ++k) { const float a = std::fmod(c.time * 0.8f + k / 3.0f, 1.0f); b.torus(p + Y * (0.08f + a * 1.1f), Y, 0.95f * (1 - a * 0.25f), 0.022f * (1 - a), 28, 4, Glow(kBlue, 3.5f * (1 - a))); }
        const vec3 v = throwTo(p + Y * 0.5f, to);   // the way it throws you
        for (int k = 1; k < 16; ++k) { const float u = k * 0.115f + std::fmod(c.time * 0.5f, 1.0f) * 0.115f; const vec3 o = p + Y * 0.5f + v * u - Y * (4.9f * u * u); if (o.y < to.y && v.y - 9.8f * u < 0) break; b.billboard(o, eye, 0.28f, D_SOFT, kBlue, 0.75f, 3); }
    }
    for (int i = 0; i < m.markerCount("hoop"); ++i) {
        const Marker& k = *m.marker("hoop", i);
        if (glm::length(k.pos - eye) > 60 || k.pos.z > front) continue;
        const vec3 n(std::sin(k.yaw), 0, std::cos(k.yaw));
        for (int r = 0; r < 3; ++r) b.torus(k.pos + n * (r * 0.5f - 0.5f), n, 1.35f - r * 0.10f, 0.045f, 32, 5, Glow(kAmber, 1.6f + 2.2f * (0.5f + 0.5f * std::sin(c.time * 9 - r * 1.4f))));
    }
    // ---- the rings between the worlds, and the gate
    for (int i = 0; i < m.markerCount("ring"); ++i) {
        const Marker& k = *m.marker("ring", i);
        if (k.pos.z > front || glm::length(k.pos - eye) > 75) continue;
        cosmos::PortalDraw p;
        p.pos = k.pos;
        p.n = {std::sin(k.yaw), 0, std::cos(k.yaw)};
        p.r = 2.9f;
        p.lift = 2.1f;
        p.sparks = 200;
        p.mirror = false;
        p.open = true;
        if (i) { p.hot = {0.85f, 0.97f, 1.0f}; p.cool = {0.20f, 0.65f, 1.0f}; p.inside = {0.02f, 0.10f, 0.16f}; }
        cosmos::portal(b, eye, c.time, p);
    }
    if (const Marker& k = *m.marker("gate"); glm::length(k.pos - eye) < 110 && state != READY) {
        cosmos::PortalDraw p;
        p.pos = k.pos;
        p.n = {std::sin(k.yaw), 0, std::cos(k.yaw)};
        p.r = 3.3f;
        p.lift = 2.6f;
        p.hot = {0.75f, 1.0f, 0.85f};
        p.cool = {0.10f, 0.95f, 0.50f};
        p.inside = {0.02f, 0.16f, 0.09f};
        p.sparks = 420;
        p.mirror = false;
        cosmos::portal(b, eye, c.time, p);
        cosmos::streak(b, eye, k.pos + Y * 5.0f, k.pos + Y * 60.0f, 2.2f, kGreen, 0.55f);
        sign(b, eye, k.pos + Y * 6.9f, "THE GATE", 0.6f, kGreen, 2.4f);
    }
    if (state == READY) {
        const Marker& k = *m.marker("back");
        cosmos::PortalDraw p;
        p.pos = k.pos;
        p.n = {std::sin(k.yaw), 0, std::cos(k.yaw)};
        p.r = 1.7f;
        p.lift = 1.2f;
        p.hot = {0.7f, 0.92f, 1.0f};
        p.cool = {0.12f, 0.5f, 1.0f};
        p.inside = {0.01f, 0.05f, 0.10f};
        p.sparks = 180;
        cosmos::portal(b, eye, c.time, p);
        sign(b, eye, k.pos + Y * 3.2f, "NEXUS", 0.22f, kBlue, 2.0f);
    }
    // ---- stones out of the sky: first a ring on the ground
    for (const Stone& o : stones) {
        const float k = o.t / kStoneFall;
        if (k < 1) {
            const vec3 p = o.to + o.dir * ((1 - k) * 46);
            b.rock(p, vec3(0.75f), o.seed, Glow({1.0f, 0.34f, 0.06f}, 1.3f), 1);
            cosmos::streak(b, eye, p + o.dir * 11.0f, p, 1.5f, {1.0f, 0.42f, 0.12f}, 0.9f);
            cosmos::streak(b, eye, p + o.dir * 4.5f, p, 0.8f, {1.0f, 0.9f, 0.7f}, 1);
            b.torus(o.to + Y * 0.05f, Y, 1.9f, 0.03f, 32, 4, Glow(kRed, 2 + 2 * std::sin(o.t * 22)));
            b.decal(o.to + Y * 0.04f, Y, Z, 3.8f * k, 3.8f * k, D_SOFT, kRed, 0.7f, 3);
        } else { cosmos::blast(b, eye, o.to + Y * 0.4f, (o.t - kStoneFall) / 1.2f, 2.6f, {1.0f, 0.5f, 0.2f}); b.decal(o.to + Y * 0.02f, Y, Z, 3.4f, 3.4f, D_SCORCH, vec3(0.05f), 0.8f, 0); }
    }
    for (const Bit& e : bits) b.billboard(e.pos, eye, e.size * 2.4f, D_SOFT, e.col, std::min(1.0f, e.life * 3), 3);
    for (size_t i = 0; i < runners.size(); ++i) if (!(runners[i].gone && runners[i].goneT > 2.6f) && !(runners[i].home && state != WON)) drawBot(bots[i], c, s, b, 26);
    // ---- before your eyes
    const vec3 f = c.gaze(), u = c.look * Y, r = glm::cross(f, u);
    if (state == RUN) {
        constexpr float K = 0.45f;   // near enough that it never sinks into the floor
        const vec3 o = eye + f * 0.9f - u * (0.80f * K);
        const vec3 R = r * K, U = u * K;
        const float ahead = std::max(0.0f, lead(eye));
        const vec3 col = ahead < 12 ? kRed : ahead < 25 ? kAmber : kGreen;
        int pos = 1;
        for (const Runner& e : runners) pos += e.home || (!e.gone && e.s > at);
        b.text(std::to_string((int)ahead) + " m", o - R * 0.02f + U * 0.02f, r, u, 0.085f * K * (ahead < 12 ? 1 + 0.08f * std::sin(t * 14) : 1), col, 2.0f);
        b.text("BEHIND YOU", o - U * 0.055f, r, u, 0.026f * K, kGrey, 1);
        b.text(std::to_string(pos) + "/" + std::to_string(kRivals + 1), o + R * 0.42f + U * 0.02f, r, u, 0.060f * K, vec3(1), 1.4f);
        for (int i = 0; i < kPerDash; ++i) b.gem(o - R * (0.53f - i * 0.055f) + U * 0.035f, 0.016f * K, 0.05f * K, 4, i < charge ? Glow(kSpark, 3.5f) : Mat(M_PLAIN, vec3(0.12f)));
        b.text(dashes ? "DASH x" + std::to_string(dashes) : "SPARKS", o - R * 0.45f - U * 0.045f, r, u, 0.030f * K, dashes ? kBlue : kGrey, dashes ? 2.0f : 1);
        // the road, with everybody on it
        const float w = 1.10f * K, L = length();
        const vec3 a = o - r * (w / 2) - U * 0.115f, z = a + r * w;
        b.cyl(a, z, 0.0035f * K, 0.0035f * K, 5, Mat(M_PLAIN, vec3(0.35f), 0, 1, 0.8f));
        float eaten = 0;
        for (const Node& n : track()) if (n.p.z > front) eaten = n.s;
        if (eaten > 0) b.cyl(a, a + r * (w * eaten / L), 0.006f * K, 0.006f * K, 5, Glow({1.0f, 0.3f, 0.08f}, 2.5f));
        for (size_t i = 0; i < runners.size(); ++i) if (!runners[i].gone) b.sphere(a + r * (w * std::min(1.0f, runners[i].s / L)), vec3(0.008f * K), Glow(kGrey, 1.4f), 4, 6);
        b.sphere(a + r * (w * std::min(1.0f, at / L)), vec3(0.014f * K), Glow(kGreen, 3), 5, 8);
        if (near > 0.35f) for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.92f, 0.92f, D_EDGE, {1.0f, 0.28f, 0.04f}, (near - 0.35f) * 0.75f, 2);
    }
    if (dashT > 0) for (int i = 0; i < 16; ++i) { const float a = i * 0.3927f + 0.2f; const vec3 e = (r * std::cos(a) + u * std::sin(a)); cosmos::streak(b, eye, eye + f * 1.6f + e * 1.3f, eye + f * 0.6f + e * 0.9f, 0.02f, kBlue, dashT * 1.6f); }
    if (state == CAUGHT) {   // light bends, and then there is none
        const float k = std::min(1.0f, stateT / 2.4f);
        for (int i = 0; i < 30; ++i) { const float a = i * 0.2094f + stateT * 1.5f; const vec3 e = r * std::cos(a) + u * std::sin(a); cosmos::streak(b, eye, eye + f * 0.5f + e * (0.5f + 0.2f * std::sin(i * 3.0f)), eye + f * 3.0f + e * (0.9f - 0.5f * k), 0.02f, {1.0f, 0.6f, 0.3f}, k); }
        const vec3 o = eye + f * 0.215f, v = u * 3.0f, w = r * 3.0f, q4[4] = {o - w - v, o + w - v, o + w + v, o - w + v};
        if (k > 0.72f) b.decalQuad(q4, D_SOFT, vec3(0), std::min(1.0f, (k - 0.72f) * 4), 2, 0, {0.495f, 0.495f, 0.505f, 0.505f});
    }
    if (red > 0.01f) for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.9f, 0.9f, D_EDGE, {0.9f, 0.05f, 0.02f}, red * 0.6f, 2);
    if (flash > 0.01f) whiteout(b, eye, f, u, biome == 1 ? vec3(1.0f, 0.80f, 0.60f) : vec3(0.88f, 0.95f, 1.0f), flash * flash * 0.85f);
}
}  // namespace rift
