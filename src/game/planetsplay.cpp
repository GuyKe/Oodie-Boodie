// PLANETS COLLIDE as it is played: flying, shoving and punching worlds, the boards on the rooftop, and the sky.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "audio/audio.h"
#include "game/game.h"

using glm::vec3;
using namespace planets;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static constexpr float kC = planets::kSize / 2;
static const vec3 kHome(kC, 0, kC);
static constexpr float kGlobeR = 110;
static const vec3 kGlobe(kC, -45 - kGlobeR, kC);       // your own earth, under the town
static const vec3 kSun = glm::normalize(vec3(0.45f, 0.6f, 0.65f));
static const vec3 cyan(0.35f, 0.85f, 1.0f), amber(1.0f, 0.75f, 0.28f), green(0.35f, 1.0f, 0.55f), red(1.0f, 0.3f, 0.22f), white(0.95f, 0.98f, 1.0f), grey(0.65f, 0.72f, 0.8f);

static std::string clockOf(float s) {
    char z[16];
    const int n = std::max(0, (int)std::ceil(s));
    std::snprintf(z, sizeof z, "%d:%02d", n / 60, n % 60);
    return z;
}
static bool onDeck(const vec3& p) { return std::fabs(p.x - kC) < 8.6f && std::fabs(p.z - kC) < 8.6f; }

void Game::planetsEnter() {
    pc_ = Pc();
    pc_.sel = std::min(save_.pcDone, kMissions - 1);
    say(save_.pcDone == 0 ? "You can FLY: click A. First pick TWIN MOONS on the board ahead." : "Welcome home, hero. Click A to fly.", 7);
}
void Game::planetsStart(int k) {
    const Mission& m = kMission[k];
    pc_.mission = k;
    pc_.pair.start(m, kHome + glm::normalize(m.dir) * m.dist);
    pc_.state = Pc::RUN;
    pc_.broken = pc_.beam = -1;
    pc_.pushing = pc_.hitT = pc_.punchT = pc_.cool = 0;
    pc_.safeT = pc_.endT = pc_.frozen = 0;
    pc_.debris.clear();
    pc_.miss = pc_.pair.miss(m.time * 4);
    // the clock starts counting down with the time it takes to get there
    pc_.left = m.time;
    pc_.predictT = 0;
    card(m.name, k == 0 ? "PUSH ONE AWAY, OR BREAK ONE" : "THEY WILL HIT IN " + clockOf(m.time + m.dist / topSpeed(0, HERO_NONE)), 5, amber);
    ev_.push_back({GameEvent::Sfx, SND_SIREN, {}, 0.7f, 1.0f});
    // the worlds do not start falling until you are on your way: that is what the extra time is for
    pc_.wait = m.dist / topSpeed(0, HERO_NONE);
}
void Game::planetsBreak(int i) {
    Body& q = pc_.pair.b[i];
    for (int k = 0; k < 90; ++k) {
        const vec3 d = rng_.unit();
        const float out = rng_.range(2, 9), size = q.r * rng_.range(0.03f, 0.13f);
        pc_.debris.push_back({q.pos + d * q.r * rng_.range(0.2f, 1.0f), q.vel + d * out * (q.r / 12), size, rng_.range(0, 6.28f), 9 + rng_.range(0, 5)});
    }
    pc_.broken = i;
    pc_.flash = 1;
    shake_ = 1.2f;
    ev_.push_back({GameEvent::Sfx, SND_SHOTGUN, {}, 1.6f, 0.35f});
    ev_.push_back({GameEvent::Sfx, SND_RUMBLE, {}, 1.4f, 1.3f});
    ev_.push_back({GameEvent::Haptic, -1, {}, 1.0f});
}
void Game::planetsWin(const char* how) {
    const Mission& m = kMission[pc_.mission];
    const bool first = pc_.mission >= save_.pcDone;
    const int pay = first ? m.reward : m.reward / 3;
    pc_.state = Pc::WON;
    pc_.endT = 0;
    save_.coins += pay;
    if (first) save_.pcDone = pc_.mission + 1;
    saveWanted_ = true;
    card(how, "+" + std::to_string(pay) + " COINS   -   FLY HOME TO SPEND THEM", 7, green);
    ev_.push_back({GameEvent::Sfx, SND_LEVELUP, {}, 1.0f, 1.0f});
    if (first) {
        pc_.sel = std::min(save_.pcDone, kMissions - 1);
        for (int h = 1; h < kHeroes; ++h) if (kHero[h].needs == save_.pcDone) say(std::string(kHero[h].name) + " wants to lend you a power. Visit the heroes.", 9);
    }
}
void Game::planetsFail() {
    pc_.state = Pc::LOST;
    pc_.endT = 0;
    pc_.flash = 1;
    planetsBreak(0);
    planetsBreak(1);
    pc_.broken = 2;
    card("THEY COLLIDED", "PICK IT ON THE BOARD AT HOME AND TRY AGAIN", 7, red);
    ev_.push_back({GameEvent::Sfx, SND_ROAR, {}, 1.0f, 0.4f});
}

// ---------------------------------------------------------------------------------------------- one frame
void Game::planetsUpdate(float dt) {
    if (zone_ != Z_PLANETS) { pc_.flying = false; pc_.delta = vec3(0); return; }
    pc_.delta = vec3(0);
    pc_.flash = std::max(0.0f, pc_.flash - dt * 0.7f);
    pc_.cool = std::max(0.0f, pc_.cool - dt);
    pc_.punchT = std::max(0.0f, pc_.punchT - dt);
    const HandIn &l = in_.hands[0], &r = in_.hands[1];
    const int hero = save_.pcPower;
    const bool running = pc_.state == Pc::RUN;

    // ---- flying: click A, and you go where your right hand points; click again to stop
    const bool click = in_.a && !pc_.wasA;
    pc_.wasA = in_.a;
    const vec3 aim = r.active ? glm::normalize(r.rot * vec3(0, -0.35f, -1)) : in_.look * Z;
    if (click && travel_ < 0 && !hobs_.open) {
        if (!pc_.flying) {
            pc_.flying = pc_.cruise = true;
            pc_.vel = Y * 6.0f;
            pc_.flyT = 0;
            sayT_ = 0;
            ev_.push_back({GameEvent::Sfx, SND_GRAPPLE, {}, 0.9f, 0.55f});
        } else pc_.cruise = !pc_.cruise;
        ev_.push_back({GameEvent::Sfx, SND_SELECT, {}, 0.6f, pc_.cruise ? 1.4f : 0.8f});
        ev_.push_back({GameEvent::Haptic, 1, {}, 0.7f});
    }
    if (!pc_.flying && !onDeck(in_.head) && travel_ < 0) { pc_.flying = true; pc_.cruise = false; pc_.vel = vec3(0); }   // over the rail: a hero does not fall
    float nearest = 1e9f;
    for (int i = 0; i < 2 && pc_.state != Pc::NONE; ++i) if (pc_.broken != i && pc_.broken != 2) nearest = std::min(nearest, glm::length(pc_.pair.b[i].pos - in_.head) - pc_.pair.b[i].r);
    if (pc_.flying) {
        pc_.flyT += dt;
        float top = topSpeed(save_.pcSpeed, hero);
        const bool open = nearest > 90 && glm::length(in_.head - kHome) > 60;
        if (open && r.active && r.trigger > 0.6f) top *= 2.2f;       // right trigger in open space: warp
        if (nearest < 25) top = std::min(top, 5.0f + std::max(0.0f, nearest) * 1.4f);   // and gently near a world
        for (int i = 0; i < 2 && pc_.cruise && pc_.state != Pc::NONE; ++i) {   // arriving at a world stops you beside it
            const Body& q = pc_.pair.b[i];
            if (pc_.broken != i && pc_.broken != 2 && glm::length(q.pos - in_.head) - q.r < 1.6f && glm::dot(aim, glm::normalize(q.pos - in_.head)) > 0.3f) pc_.cruise = false;
        }
        const vec3 want = pc_.cruise ? aim * top : vec3(0);
        pc_.vel += (want - pc_.vel) * std::min(1.0f, dt * (pc_.cruise ? 1.8f : 3.0f));
        vec3 head = in_.head + pc_.vel * dt;
        // carried along by a world you are beside
        for (int i = 0; i < 2 && running; ++i) {
            const Body& q = pc_.pair.b[i];
            if (pc_.broken != i && glm::length(head - q.pos) < q.r + 3.0f) head += q.vel * dt;
        }
        for (int i = 0; i < 2 && pc_.state != Pc::NONE; ++i) {   // you cannot go inside one
            const Body& q = pc_.pair.b[i];
            if (pc_.broken == i || pc_.broken == 2) continue;
            const vec3 d = head - q.pos;
            const float len = glm::length(d);
            if (len < q.r + 0.55f) { head = q.pos + (len > 1e-3f ? d / len : Y) * (q.r + 0.55f); pc_.vel -= d / std::max(len, 1e-3f) * std::min(0.0f, glm::dot(pc_.vel, d / std::max(len, 1e-3f))); }
        }
        if (onDeck(head) && head.y < 1.15f && head.y > -2) { head.y = 1.15f; pc_.vel.y = std::max(0.0f, pc_.vel.y); }
        else if (!onDeck(head) && head.y < -12 && glm::length(head - kHome) < 140) { head.y = -12; pc_.vel.y = std::max(0.0f, pc_.vel.y); }
        {   // your own earth is solid too
            const vec3 d = head - kGlobe;
            if (glm::length(d) < kGlobeR + 2) head = kGlobe + glm::normalize(d) * (kGlobeR + 2);
        }
        pc_.delta = head - in_.head;
        if (pc_.cruise && pc_.flyT > 1.0f && onDeck(head) && head.y < 1.3f && aim.y < -0.25f) pc_.cruise = false;   // pointing at the roof: land
        if (!pc_.cruise && pc_.flyT > 0.3f && onDeck(head) && head.y < 2.2f) { pc_.flying = false; pc_.vel = vec3(0); ev_.push_back({GameEvent::Sfx, SND_THUD, {}, 0.8f, 0.8f}); }
        in_.head += pc_.delta;
        for (int h = 0; h < 2; ++h) { in_.hands[h].pos += pc_.delta; prevHand_[h] += pc_.delta; }
        if ((pc_.windT -= dt) < 0 && glm::length(pc_.vel) > 12) { pc_.windT = 0.5f; ev_.push_back({GameEvent::Sfx, SND_BREATH, {}, 0.35f, 0.5f + glm::length(pc_.vel) / 160}); }
    } else { pc_.vel = vec3(0); pc_.cruise = false; }

    // ---- the worlds
    for (size_t i = 0; i < pc_.debris.size();) {
        auto& d = pc_.debris[i];
        d.pos += d.vel * dt;
        d.spin += dt;
        if ((d.life -= dt) <= 0) { d = pc_.debris.back(); pc_.debris.pop_back(); } else ++i;
    }
    pc_.pushing = 0;
    if (pc_.state == Pc::WON || pc_.state == Pc::LOST) {
        pc_.endT += dt;
        if (pc_.state == Pc::WON) for (int i = 0; i < 2; ++i) if (pc_.broken != i) pc_.pair.b[i].pos += pc_.pair.b[i].vel * dt * 3.0f;
        return;
    }
    if (!running) return;
    const bool near = glm::length(in_.head - kHome) > 0.7f * kMission[pc_.mission].dist || nearest < 60;
    if (pc_.wait > 0) { pc_.wait -= near ? 1e9f : dt; if (pc_.wait > 0) return; pc_.wait = 0; }
    const bool frozen = pc_.frozen > 0;
    pc_.frozen = std::max(0.0f, pc_.frozen - dt);
    const float might = strength(save_.pcSpeed * 0 + save_.pcStrength, hero);
    // abilities on B / Y
    if (in_.lamp && hero == HERO_FROST && pc_.cool <= 0) { pc_.frozen = 8; pc_.cool = 30; ev_.push_back({GameEvent::Sfx, SND_STUN, {}, 1.0f, 0.5f}); say("FROZEN", 2); }
    pc_.beam = -1;
    for (int i = 0; i < 2; ++i) {
        Body& q = pc_.pair.b[i];
        const vec3 to = q.pos - in_.head;
        const float gapMe = glm::length(to) - q.r;
        // shove: a hand on it, both grips held, and all your might
        bool touch = false;
        float reach = 0;
        for (int h = 0; h < 2; ++h) {
            const HandIn& g = in_.hands[h];
            if (!g.active) continue;
            const float d = glm::length(g.pos - q.pos) - q.r;
            touch |= d < 0.9f;
            reach = std::max(reach, glm::length(g.pos - in_.head));
            // punch: fast, and into it
            const vec3 rel = g.pos - in_.head;
            const vec3 v = (rel - pc_.rel[h]) / std::max(dt, 1e-4f);
            const float into = glm::dot(v, glm::normalize(q.pos - g.pos));
            if (d < 0.7f && into > 1.6f && pc_.punchT <= 0) {
                pc_.punchT = 0.22f;
                q.hp -= punchDamage(might, into);
                q.vel += glm::normalize(to) * pushAccel(q.r, might) * 0.06f;
                pc_.hitAt = q.pos + glm::normalize(g.pos - q.pos) * (q.r + 0.05f);
                pc_.hitT = 0.4f;
                shake_ = std::max(shake_, 0.35f);
                ev_.push_back({GameEvent::Sfx, SND_THUD, {}, 1.2f, 0.6f + 0.3f * rng_.f()});
                ev_.push_back({GameEvent::Sfx, SND_CRACK, {}, 0.6f, 0.5f});
                ev_.push_back({GameEvent::Haptic, h, {}, 1.0f});
            }
        }
        if (touch && gapMe < 2.5f && l.gripping() && r.gripping()) {
            const float effort = 1.0f + 0.5f * std::clamp((reach - 0.3f) / 0.35f, 0.0f, 1.0f);
            q.vel += glm::normalize(to) * pushAccel(q.r, might) * effort * dt;
            pc_.pushing = effort;
            pc_.pushed = i;
            shake_ = std::max(shake_, 0.18f);
            if ((pc_.rumbleT -= dt) < 0) { pc_.rumbleT = 0.25f; ev_.push_back({GameEvent::Haptic, -1, {}, 0.45f}); ev_.push_back({GameEvent::Sfx, SND_RUMBLE, {}, 0.45f, 1.7f}); }
        }
        // Nova's beam: whatever your right hand points at
        if (hero == HERO_NOVA && in_.lamp && r.active && pc_.beam < 0) {
            const vec3 dir = glm::normalize(r.rot * vec3(0, -0.35f, -1)), o = q.pos - r.pos;
            const float t = glm::dot(o, dir);
            if (t > 0 && t < 260 && glm::length(o - dir * t) < q.r) { pc_.beam = i; pc_.beamEnd = r.pos + dir * std::max(0.0f, t - std::sqrt(std::max(0.0f, q.r * q.r - glm::dot(o - dir * t, o - dir * t)))); q.hp -= 14.0f * strength(save_.pcStrength, HERO_NONE) * dt; }
        }
    }
    for (int h = 0; h < 2; ++h) pc_.rel[h] = in_.hands[h].pos - in_.head;
    pc_.hitT = std::max(0.0f, pc_.hitT - dt);
    for (int i = 0; i < 2; ++i) if (pc_.pair.b[i].hp <= 0) {
        planetsBreak(i);
        planetsWin("WORLD DESTROYED - THE OTHER IS SAFE");
        return;
    }
    if (!frozen) {
        pc_.pair.step(dt);
        pc_.left -= dt;
    }
    if ((pc_.predictT -= dt) < 0) {
        pc_.predictT = 0.25f;
        float when = 0;
        pc_.miss = pc_.pair.miss(kMission[pc_.mission].time * 4, &when);
        pc_.when = when;
    }
    const float touch = pc_.pair.b[0].r + pc_.pair.b[1].r;
    if (glm::length(pc_.pair.b[0].pos - pc_.pair.b[1].pos) <= touch) { planetsFail(); return; }
    // they must be going to miss, with room to spare, and stay that way after you let go
    const bool clear = pc_.miss > 0.12f * pc_.pair.b[0].r;
    pc_.safeT = clear && pc_.pushing == 0 ? pc_.safeT + dt : 0;
    if (pc_.safeT > 2.0f) planetsWin("COURSE CHANGED - BOTH WORLDS SAVED");
}

// ---------------------------------------------------------------------------------------------- the rooftop's boards
void Game::planetsPanels() {
    if (zone_ != Z_PLANETS || pc_.flying) return;
    Builder b(&uiMesh_);
    const Map& m = maps_[Z_PLANETS];
    auto near = [&](const char* n) -> const Marker* { const Marker* k = m.marker(n); return k && glm::length(k->pos - in_.head) < 9 ? k : nullptr; };
    if (const Marker* k = near("missions")) {
        ui_.begin(b, k->pos, k->yaw, 2.6f, 1.9f, "MISSIONS", amber);
        for (int i = 0; i < kMissions; ++i) {
            const Mission& q = kMission[i];
            const bool open = i <= save_.pcDone;
            const std::string label = open ? std::string(q.name) + (i < save_.pcDone ? "  (SAVED)" : "") + "   " + std::to_string((int)q.dist) + " m" : "LOCKED: deeper space";
            if (ui_.button(0, 0.55f - i * 0.17f, 2.3f, 0.15f, label, i < save_.pcDone ? green : cyan, open, pc_.sel == i)) pc_.sel = i;
        }
        const bool busy = pc_.state == Pc::RUN;
        if (ui_.button(0, -0.55f, 1.5f, 0.2f, busy ? "ABANDON THIS MISSION" : "LAUNCH:  " + std::string(kMission[pc_.sel].name), busy ? red : green, true, !busy)) {
            if (busy) { pc_.state = Pc::NONE; say("Mission abandoned", 2); }
            else planetsStart(pc_.sel);
        }
        ui_.text(0, -0.74f, 0.042f, "click A to fly where your right hand points, A again to stop", white);
        ui_.text(0, -0.83f, 0.036f, "right trigger: warp.  at a world: BOTH GRIPS push, or punch it", grey);
        ui_.end();
    }
    if (const Marker* k = near("upgrades")) {
        ui_.begin(b, k->pos, k->yaw, 2.4f, 1.5f, "HERO TRAINING", cyan);
        ui_.text(0, 0.42f, 0.055f, std::to_string(save_.coins) + " COINS", amber, 0, 1.2f);
        auto row = [&](float y, const char* name, const char* what, int& lv) {
            ui_.text(-1.05f, y + 0.09f, 0.05f, std::string(name) + "   " + std::to_string(lv) + " / " + std::to_string(kMaxLevel), white, 1);
            ui_.text(-1.05f, y - 0.01f, 0.033f, what, grey, 1);
            ui_.bar(-0.3f, y - 0.11f, 1.5f, 0.04f, (float)lv / kMaxLevel, cyan);
            const bool max = lv >= kMaxLevel;
            if (ui_.button(0.82f, y, 0.55f, 0.2f, max ? "MAX" : std::to_string(upgradeCost(lv)), max ? green : amber, !max)) {
                if (save_.coins < upgradeCost(lv)) { sfx(ev_, SND_BUZZ, k->pos, 0.8f); say("You need " + std::to_string(upgradeCost(lv) - save_.coins) + " more coins", 2); }
                else { save_.coins -= upgradeCost(lv); ++lv; saveWanted_ = true; sfx(ev_, SND_LEVELUP, k->pos, 0.8f); }
            }
        };
        row(0.13f, "SPEED", "reach the far worlds in time", save_.pcSpeed);
        row(-0.33f, "STRENGTH", "move and break bigger worlds", save_.pcStrength);
        ui_.end();
    }
    if (const Marker* k = near("heroes")) {
        ui_.begin(b, k->pos, k->yaw, 2.6f, 1.6f, "BORROW A POWER", vec3(0.75f, 0.5f, 1.0f));
        for (int i = 0; i < kHeroes; ++i) {
            const Hero& h = kHero[i];
            const bool open = save_.pcDone >= h.needs;
            const float y = 0.42f - i * 0.24f;
            if (ui_.button(-0.62f, y, 1.05f, 0.18f, h.name, h.col, open, save_.pcPower == i)) { save_.pcPower = i; saveWanted_ = true; sfx(ev_, SND_CONFIRM, k->pos, 0.8f, 1.2f); }
            ui_.text(0.02f, y, 0.036f, open ? std::string(h.power) + (i ? ": " : "") + h.text : "save " + std::to_string(h.needs) + (h.needs == 1 ? " pair of worlds first" : " pairs of worlds first"), open ? white : grey, 1);
        }
        ui_.end();
    }
}

// ---------------------------------------------------------------------------------------------- the sky
namespace {
float hashf(int x, int y, int z) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 1442695041u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f; }
float noise(const vec3& p) {
    const vec3 f = glm::floor(p), t = p - f, s = t * t * (vec3(3) - 2.0f * t);
    const int x = (int)f.x, y = (int)f.y, z = (int)f.z;
    auto at = [&](int i, int j, int k) { return hashf(x + i, y + j, z + k); };
    return glm::mix(glm::mix(glm::mix(at(0, 0, 0), at(1, 0, 0), s.x), glm::mix(at(0, 1, 0), at(1, 1, 0), s.x), s.y), glm::mix(glm::mix(at(0, 0, 1), at(1, 0, 1), s.x), glm::mix(at(0, 1, 1), at(1, 1, 1), s.x), s.y), s.z);
}
// each layer is turned against the last, so the grid the noise sits on never shows
float fbm(vec3 p) {
    const glm::mat3 turn(0.36f, 0.48f, -0.8f, -0.8f, 0.6f, 0.0f, 0.48f, 0.64f, 0.6f);
    const vec3 a = turn * p, b = turn * a;
    return 0.55f * noise(a) + 0.3f * noise(b * 2.3f) + 0.15f * noise(turn * b * 5.1f);
}
constexpr int kLat = 96, kLon = 144;   // a far world is drawn with every other line
float ridge(const vec3& p) { return 1 - std::fabs(fbm(p) - 0.5f) * 2; }   // thin lines where this is near 1
// a field of craters: how deep (negative) or how high (the rim) this direction is
float craters(const vec3& n, float cells, int seed) {
    const vec3 p = n * cells, f = glm::floor(p);
    float h = 0;
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; ++j)
            for (int k = -1; k <= 1; ++k) {
                const int x = (int)f.x + i, y = (int)f.y + j, z = (int)f.z + k;
                if (hashf(x + seed, y, z) > 0.34f) continue;
                const vec3 c(x + hashf(x, y + seed, z), y + hashf(x, y, z + seed), z + hashf(x + seed, y + seed, z));
                const float r = 0.25f + 0.55f * hashf(x + 7, y + seed, z + 3), d = glm::length(p - c) / r;
                if (d < 0.85f) h -= (1 - d * d / 0.72f) * r;
                else if (d < 1.2f) h += (1 - std::fabs(d - 1.0f) / 0.2f) * r * 0.55f;
            }
    return h;
}
// every point of a world, worked out once: colour, height, what shines by itself, where it will crack
struct Skin { std::vector<vec3> n, col; std::vector<float> high, crack, glow, lights; };
const Skin& skinOf(int look, int which) {
    static Skin skins[6][2];
    Skin& s = skins[look][which];
    if (!s.col.empty()) return s;
    for (int la = 0; la <= kLat; ++la)
        for (int lo = 0; lo <= kLon; ++lo) {
            const float a = 3.14159265f * la / kLat, o = 6.2831853f * (lo % kLon) / kLon;
            const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o)), p = n * 2.4f + vec3(look * 7.3f + which * 13.1f);
            const float v = fbm(p) + (noise(p * 7.0f) - 0.5f) * 0.08f, w = fbm(p * 1.9f + vec3(11)), grain = 0.5f + (noise(p * 9.0f) - 0.5f) * 0.5f;
            vec3 c;
            float glow = 0, high = 0, lights = 0;
            if (look == LOOK_MOON) {
                const float big = craters(n, 3.2f, 5 + which), small = craters(n, 8.0f, 40 + which);
                c = glm::mix(vec3(0.34f, 0.33f, 0.35f), vec3(0.70f, 0.68f, 0.66f), v) * (0.85f + 0.3f * grain);
                c *= glm::mix(0.62f, 1.0f, std::clamp((v - 0.38f) * 12, 0.0f, 1.0f));      //                                  // the dark seas
                c *= 1.0f + 0.55f * std::clamp(big, -0.7f, 0.7f) + 0.35f * std::clamp(small, -0.6f, 0.6f);
                high = 0.028f * big + 0.010f * small;
            } else if (look == LOOK_EARTH) {
                if (v > 0.505f) {
                    const float m = std::max(0.0f, ridge(p * 2.6f) - 0.72f) * std::clamp((v - 0.54f) * 9, 0.0f, 1.0f);   // mountain chains
                    c = glm::mix(vec3(0.08f, 0.36f, 0.10f), vec3(0.62f, 0.50f, 0.24f), std::clamp((w - 0.42f) * 3.5f, 0.0f, 1.0f)) * (0.8f + 0.4f * grain);
                    c = glm::mix(vec3(0.78f, 0.68f, 0.42f), c, std::clamp((v - 0.53f) * 45, 0.0f, 1.0f));   // beaches
                    c = glm::mix(vec3(0.08f, 0.42f, 0.66f), c, std::clamp((v - 0.505f) * 36, 0.0f, 1.0f));  // shallows
                    if (m > 0.05f) c = glm::mix(vec3(0.38f, 0.30f, 0.24f), vec3(0.95f), std::clamp((m - 0.14f) * 8, 0.0f, 1.0f));
                    high = 0.004f + m * 0.10f;
                    lights = noise(p * 11.0f) > 0.70f && noise(p * 4.0f) > 0.55f ? 1.0f : 0.0f;
                } else c = glm::mix(vec3(0.01f, 0.07f, 0.26f), vec3(0.05f, 0.36f, 0.62f), std::clamp((v - 0.30f) * 4.5f, 0.0f, 1.0f));
                if (std::fabs(n.y) > 0.84f + (w - 0.5f) * 0.14f) c = vec3(0.90f, 0.94f, 0.97f) * (0.9f + 0.2f * grain);
            } else if (look == LOOK_ICE) {
                c = glm::mix(vec3(0.30f, 0.58f, 0.78f), vec3(0.94f, 0.97f, 1.0f), std::clamp((v - 0.3f) * 1.8f, 0.0f, 1.0f)) * (0.92f + 0.16f * grain);
                const float cr = ridge(p * 2.2f + vec3(3)), fine = ridge(p * 5.0f);
                const float deep = std::clamp((cr - 0.88f) * 14, 0.0f, 1.0f);
                c = glm::mix(c * glm::mix(vec3(1), vec3(0.65f, 0.82f, 0.94f), std::clamp((fine - 0.90f) * 12, 0.0f, 1.0f)), vec3(0.04f, 0.25f, 0.50f), deep);
                high = std::max(0.0f, v - 0.55f) * 0.09f * (1 - deep) - 0.014f * deep;
            } else if (look == LOOK_LAVA) {
                const float k = std::clamp((ridge(p * 1.7f) - 0.90f) * 12, 0.0f, 1.0f), fine = std::clamp((ridge(p * 4.6f) - 0.93f) * 14, 0.0f, 1.0f), sea = std::clamp((0.38f - v) * 12, 0.0f, 1.0f);
                c = vec3(0.13f, 0.08f, 0.07f) * (0.45f + v + grain * 0.5f);
                const float hot = std::max(std::max(k, fine * 0.7f), sea);
                c = glm::mix(c, glm::mix(vec3(0.85f, 0.14f, 0.01f), vec3(1.0f, 0.78f, 0.15f), std::clamp(hot * grain * 1.6f, 0.0f, 1.0f)), hot);
                glow = hot;
                high = (1 - hot) * std::max(0.0f, v - 0.45f) * 0.07f;
            } else if (look == LOOK_GIANT) {
                const float swirl = (fbm(p * 1.6f) - 0.5f) * 0.55f, band = std::sin((n.y + swirl * 0.35f) * 24 + which * 2), thin = std::sin((n.y + swirl * 0.6f) * 61);
                c = glm::mix(which ? vec3(0.70f, 0.38f, 0.16f) : vec3(0.26f, 0.22f, 0.55f), which ? vec3(0.97f, 0.88f, 0.64f) : vec3(0.74f, 0.73f, 0.97f), 0.5f + 0.5f * band) * (1.0f + 0.16f * thin);
                const vec3 eye = glm::normalize(vec3(which ? 0.6f : -0.5f, -0.3f, 0.7f));   // a storm that never stops
                const float d = glm::length((n - eye) * vec3(1, 2.0f, 1));
                if (d < 0.34f) c = glm::mix(c, which ? vec3(0.75f, 0.16f, 0.08f) : vec3(0.92f, 0.92f, 1.0f), std::clamp((0.34f - d) * 6, 0.0f, 1.0f) * (0.6f + 0.4f * std::sin(d * 70)));
            } else {
                const float k = std::clamp((ridge(p * 1.8f) - 0.91f) * 13, 0.0f, 1.0f), fine = std::clamp((ridge(p * 5.0f) - 0.94f) * 18, 0.0f, 1.0f), hole = craters(n, 4.0f, 90 + which);
                c = vec3(0.09f, 0.05f, 0.13f) * (0.5f + v + grain * 0.4f) * (1.0f + 0.4f * std::clamp(hole, -0.6f, 0.6f));
                c = glm::mix(c, vec3(0.80f, 0.12f, 1.0f), std::max(k, fine * 0.6f));
                glow = std::max(k, fine * 0.6f);
                high = 0.024f * hole;
            }
            s.n.push_back(n);
            s.col.push_back(c);
            s.high.push_back(std::clamp(high, -0.03f, 0.035f));
            s.glow.push_back(glow);
            s.lights.push_back(lights);
            s.crack.push_back(ridge(p * 2.2f + vec3(31)));
        }
    return s;
}
vec3 airOf(int look) { return look == LOOK_EARTH ? vec3(0.30f, 0.60f, 1.0f) : look == LOOK_LAVA ? vec3(1.0f, 0.36f, 0.06f) : look == LOOK_DARK ? vec3(0.65f, 0.12f, 1.0f) : look == LOOK_ICE ? vec3(0.55f, 0.85f, 1.0f) : look == LOOK_GIANT ? vec3(0.9f, 0.75f, 0.6f) : vec3(0.45f, 0.45f, 0.5f); }
uint8_t layerOf(int look, int which) {
    return look == LOOK_MOON ? M_P_MOON : look == LOOK_EARTH ? M_P_EARTH : look == LOOK_ICE ? M_P_ICE : look == LOOK_LAVA ? M_P_LAVA : look == LOOK_GIANT ? (which ? M_P_GIANT2 : M_P_GIANT) : M_P_DARK;
}
// a sphere straight into the mesh: its shape and its sunlight here, its face from the texture, the rest in the shader
void globe(MeshData& m, const vec3& c, float R, const Skin& s, int look, int which, float damage, float spin, float relief, const vec3& tint = vec3(1), const vec3& sun = kSun, int stride = 1) {
    const uint32_t base = (uint32_t)m.v.size();
    const float cs = std::cos(spin), sn = std::sin(spin);
    const int rows = kLat / stride, cols = kLon / stride;
    for (int la = 0; la <= rows; ++la)
      for (int lo = 0; lo <= cols; ++lo) {
        const size_t i = (size_t)(la * stride) * (kLon + 1) + lo * stride;
        const vec3& u = s.n[i];
        const vec3 n(u.x * cs - u.z * sn, u.y, u.x * sn + u.z * cs), p = c + n * (R * (1 + s.high[i] * relief));
        const float day = std::clamp(glm::dot(n, sun) * 0.9f + 0.3f, 0.0f, 1.0f), lit = 0.16f + day * 0.9f;
        Vertex v{};
        v.pos = p;
        for (int k = 0; k < 3; ++k) v.n[k] = (int8_t)std::lround(std::clamp(n[k], -1.0f, 1.0f) * 127.0f);
        v.uv = {(float)lo / cols + which * 0.37f, (float)la / rows};
        for (int k = 0; k < 3; ++k) v.color[k] = (uint8_t)std::clamp(lit * tint[k] * 0.75f * 255.0f, 0.0f, 255.0f);
        const float crack = damage > 0.02f ? std::clamp((s.crack[i] - (1 - damage * 0.30f)) * 14 + 0.5f, 0.0f, 1.0f) : 0.0f;
        v.color[3] = (uint8_t)(crack * 0.72f * 255.0f);
        v.mat[0] = layerOf(look, which);
        v.mat[1] = 64;
        m.v.push_back(v);
      }
    for (int la = 0; la < rows; ++la)
        for (int lo = 0; lo < cols; ++lo) {
            const uint32_t i = base + la * (cols + 1) + lo;
            for (const uint32_t k : {i, i + 1, i + cols + 2, i, i + cols + 2, i + cols + 1}) m.solid.push_back(k);
        }
}
// the weather: a second, thinner shell that turns on its own
void clouds(MeshData& m, const vec3& c, float R, const vec3& eye, float spin, const vec3& sun, float amount) {
    constexpr int rows = 24, cols = 48;
    const uint32_t base = (uint32_t)m.v.size();
    float facing[(rows + 1) * (cols + 1)];
    for (int la = 0; la <= rows; ++la)
        for (int lo = 0; lo <= cols; ++lo) {
            const float a = 3.14159265f * la / rows, o = 6.2831853f * lo / cols + spin;
            const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o)), p = c + n * (R * 1.035f);
            const float day = std::clamp(glm::dot(n, sun) * 0.9f + 0.35f, 0.0f, 1.0f), face = glm::dot(n, glm::normalize(eye - p));
            facing[la * (cols + 1) + lo] = face;
            Vertex v{};
            v.pos = p;
            for (int k = 0; k < 3; ++k) v.n[k] = (int8_t)std::lround(std::clamp(n[k], -1.0f, 1.0f) * 127.0f);
            v.uv = {(float)lo / cols, (float)la / rows};
            const uint8_t shade = (uint8_t)((0.10f + 0.90f * day) * 255.0f);
            v.color[0] = v.color[1] = v.color[2] = shade;
            v.color[3] = (uint8_t)(amount * std::clamp(face * 2.2f, 0.0f, 1.0f) * 255.0f);
            v.mat[0] = D_CLOUDS;
            v.mat[1] = 2;    // unlit
            m.v.push_back(v);
        }
    for (int la = 0; la < rows; ++la)
        for (int lo = 0; lo < cols; ++lo) {
            const int q = la * (cols + 1) + lo;
            if (facing[q] < -0.05f && facing[q + cols + 2] < -0.05f) continue;
            const uint32_t i = base + q;
            for (const uint32_t k : {i, i + 1, i + cols + 2, i, i + cols + 2, i + cols + 1}) m.blend.push_back(k);
        }
}
// trees, boulders, shards: each has its own place on the world, so they stay put as you pass over
void scenery(Builder& b, const vec3& c, float R, const vec3& under, int look, const vec3& sun) {
    constexpr float step = 1.5f;
    const vec3 at = glm::normalize(under) * R, cell = glm::floor(at / step);
    for (int i = -5; i <= 5; ++i)
        for (int j = -5; j <= 5; ++j)
            for (int k = -5; k <= 5; ++k) {
                const int x = (int)cell.x + i, y = (int)cell.y + j, z = (int)cell.z + k;
                const vec3 q = (vec3((float)x, (float)y, (float)z) + 0.5f) * step;
                if (std::fabs(glm::length(q) - R) > step * 0.5f) continue;
                const float h = hashf(x, y, z), size = hashf(y, z, x);
                if (h > 0.6f || glm::length(q - at) > 7.5f) continue;
                const vec3 n = glm::normalize(q), foot = c + n * R;
                const float lit = 0.3f + 0.7f * std::clamp(glm::dot(n, sun) * 0.9f + 0.3f, 0.0f, 1.0f);
                const vec3 side = glm::normalize(glm::cross(n, std::fabs(n.y) > 0.9f ? X : Y)), fwd = glm::cross(side, n);
                if (look == LOOK_EARTH) {
                    if (fbm(n * 2.4f + vec3((float)LOOK_EARTH * 7.3f)) <= 0.53f) continue;   // nothing grows on the sea
                    const float tall = 0.25f + size * 0.35f;
                    b.cyl(foot, foot + n * tall * 0.4f, 0.03f, 0.02f, 4, Glow(vec3(0.30f, 0.18f, 0.08f) * lit, 1.6f), false);
                    b.cyl(foot + n * tall * 0.3f, foot + n * tall, 0.13f + size * 0.05f, 0.0f, 6, Glow(vec3(0.07f, 0.34f + size * 0.15f, 0.10f) * lit, 1.6f), false);
                } else if (look == LOOK_ICE || look == LOOK_DARK) {
                    const vec3 lean = glm::normalize(n + side * (size - 0.5f) + fwd * (h - 0.3f));
                    b.cyl(foot - n * 0.05f, foot + lean * (0.2f + size * 0.6f), 0.05f + h * 0.08f, 0.0f, 5, Glow(look == LOOK_ICE ? vec3(0.6f, 0.85f, 1.0f) * lit : vec3(0.7f, 0.15f, 1.0f), look == LOOK_ICE ? 1.6f : 2.4f), false);
                } else {
                    const float r = 0.05f + size * size * 0.28f;
                    const vec3 rock = look == LOOK_LAVA ? vec3(0.16f, 0.09f, 0.07f) : look == LOOK_GIANT ? vec3(0.8f, 0.7f, 0.75f) : vec3(0.52f, 0.50f, 0.50f);
                    b.sphere(foot + n * r * 0.3f, {r, r * (0.6f + h), r * 0.9f}, Glow(rock * lit * (0.8f + h * 0.6f), 1.6f), 3, 5);
                    if (look == LOOK_LAVA && h < 0.08f) b.cyl(foot, foot + n * (0.5f + size), 0.03f, 0.0f, 4, Glow({1.0f, 0.5f, 0.05f}, 3.5f), false);   // fire spurting
                }
            }
}
// the ground right under you, much finer than the whole world can be: a cap that follows you about
void ground(MeshData& m, const vec3& c, float R, const vec3& under, int look, const vec3& sun) {
    const vec3 up = glm::normalize(under), a = glm::normalize(glm::cross(up, std::fabs(up.y) > 0.9f ? X : Y)), b = glm::cross(up, a);
    const uint32_t base = (uint32_t)m.v.size();
    constexpr int N = 56;
    const float half = std::min(8.0f, R * 0.5f);
    for (int j = 0; j <= N; ++j)
        for (int i = 0; i <= N; ++i) {
            const float u = (i / (float)N * 2 - 1) * half, v = (j / (float)N * 2 - 1) * half, edge = std::max(std::fabs(u), std::fabs(v)) / half;
            const vec3 n = glm::normalize(up * R + a * u + b * v);
            const vec3 q = n * R;
            const float fine = fbm(q * 0.45f + vec3(3)), big = fbm(n * 2.4f + vec3(look * 7.3f));
            vec3 col;
            if (look == LOOK_MOON) col = glm::mix(vec3(0.24f, 0.23f, 0.25f), vec3(0.75f, 0.73f, 0.70f), fine);
            else if (look == LOOK_EARTH) col = big > 0.52f ? glm::mix(vec3(0.08f, 0.30f, 0.08f), vec3(0.55f, 0.48f, 0.25f), std::clamp((fine - 0.4f) * 3, 0.0f, 1.0f)) : glm::mix(vec3(0.02f, 0.12f, 0.36f), vec3(0.10f, 0.45f, 0.72f), fine);
            else if (look == LOOK_ICE) col = glm::mix(vec3(0.30f, 0.60f, 0.80f), vec3(0.97f), std::clamp((fine - 0.3f) * 2, 0.0f, 1.0f));
            else if (look == LOOK_LAVA) col = glm::mix(vec3(0.12f, 0.07f, 0.05f) * (0.4f + fine * 1.4f), vec3(1.0f, 0.45f, 0.05f), std::clamp(1 - std::fabs(fine - 0.5f) * 12, 0.0f, 1.0f));
            else if (look == LOOK_GIANT) col = glm::mix(vec3(0.45f, 0.36f, 0.55f), vec3(0.92f, 0.82f, 0.68f), 0.5f + 0.5f * std::sin(n.y * 60 + fine * 7));
            else col = glm::mix(vec3(0.08f, 0.04f, 0.11f) * (0.4f + fine), vec3(0.75f, 0.1f, 1.0f), std::clamp(1 - std::fabs(fine - 0.5f) * 14, 0.0f, 1.0f));
            col *= 0.25f + 0.85f * std::clamp(glm::dot(n, sun) * 0.9f + 0.3f, 0.0f, 1.0f);
            Vertex vx{};
            vx.pos = c + n * (R + 0.02f + (1 - edge * edge) * (fine - 0.35f) * 0.45f);
            vx.n[1] = 127;
            vx.uv = {u * 0.55f, v * 0.55f};
            for (int k = 0; k < 3; ++k) vx.color[k] = (uint8_t)std::clamp(col[k] * 0.5f * 2.1f * 255.0f, 0.0f, 255.0f);
            vx.color[3] = 255;
            vx.mat[0] = M_ROCK;
            vx.mat[1] = 64;
            m.v.push_back(vx);
        }
    for (int j = 0; j < N; ++j)
        for (int i = 0; i < N; ++i) {
            const uint32_t q = base + j * (N + 1) + i;
            for (const uint32_t k : {q, q + 1, q + N + 2, q, q + N + 2, q + N + 1}) m.solid.push_back(k);
        }
}
vec3 to_(const vec3& eye, const vec3& p) { return glm::normalize(eye - p); }
// the sky is only drawn as far as the far plane, so what is farther off is brought nearer and made smaller to match
float squeeze(float d) { return d < 80 ? d : 80 + 65 * (1 - std::exp(-(d - 80) / 500)); }
struct Seen { vec3 pos; float k; };
Seen seen(const vec3& eye, const vec3& p) {
    const vec3 d = p - eye;
    const float len = glm::length(d), k = len > 1e-3f ? squeeze(len) / len : 1.0f;
    return {eye + d * k, k};
}
}  // namespace

void Game::planetsPicture(SceneFrame& s, Builder& b) {
    if (zone_ != Z_PLANETS) return;
    const float t = time_;
    const vec3 eye = in_.head;
    MeshData& mesh = b.mesh();
    const float alt = std::max(0.0f, glm::length(eye - kHome) - 14), space = smooth01(alt / 130);
    s.fog = glm::vec4(0);
    s.exposure *= 1 + pc_.flash * 0.6f;
    // ---- the sky: blue at home, black out there
    {
        const uint32_t base = (uint32_t)mesh.v.size();
        const int la = 14, lo = 24;
        for (int i = 0; i <= la; ++i)
            for (int j = 0; j <= lo; ++j) {
                const float a = 3.14159265f * i / la, o = 6.2831853f * j / lo;
                const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o));
                const vec3 day = n.y > 0 ? glm::mix(vec3(0.55f, 0.70f, 0.90f), vec3(0.08f, 0.22f, 0.55f), std::sqrt(n.y)) : vec3(0.45f, 0.55f, 0.66f);
                const float neb = fbm(n * 3.0f + vec3(5)), neb2 = fbm(n * 2.0f + vec3(19));
                const vec3 night = vec3(0.004f, 0.005f, 0.012f) + vec3(0.09f, 0.02f, 0.13f) * std::clamp((neb - 0.55f) * 3, 0.0f, 1.0f) + vec3(0.01f, 0.07f, 0.10f) * std::clamp((neb2 - 0.58f) * 3, 0.0f, 1.0f);
                const vec3 col = glm::mix(day, night, space);
                Vertex v{};
                v.pos = eye + n * 156.0f;
                v.n[1] = 127;
                v.uv = {0.5f, 0.5f};
                for (int k = 0; k < 3; ++k) v.color[k] = (uint8_t)std::clamp(col[k] * 0.5f * 255.0f, 0.0f, 255.0f);
                v.color[3] = 255;
                v.mat[0] = M_PLAIN;
                v.mat[1] = 64;
                mesh.v.push_back(v);
            }
        for (int i = 0; i < la; ++i)
            for (int j = 0; j < lo; ++j) {
                const uint32_t q = base + i * (lo + 1) + j;
                for (const uint32_t k : {q, q + lo + 2, q + 1, q, q + lo + 1, q + lo + 2}) mesh.solid.push_back(k);
            }
    }
    // stars, and the sun
    if (space > 0.15f) {
        Rng st(77);
        for (int i = 0; i < 320; ++i) {
            const vec3 n = st.unit();
            const float size = st.range(0.12f, 0.45f);
            const float bright = st.range(1.2f, 4.0f);
            const vec3 tint = st.chance(0.15f) ? vec3(1.0f, 0.8f, 0.6f) : st.chance(0.2f) ? vec3(0.7f, 0.82f, 1.0f) : vec3(1);
            b.box(eye + n * 153.0f, vec3(size * 0.5f), Glow(tint, bright * space), 0);
        }
    }
    if (space > 0.15f) {
        struct Gas { vec3 dir; float size; vec3 col; };
        static const Gas gas[9] = {{{-0.7f, 0.2f, -0.7f}, 120, {0.45f, 0.12f, 0.65f}}, {{-0.5f, 0.35f, -0.8f}, 70, {0.9f, 0.25f, 0.45f}}, {{0.8f, -0.1f, -0.55f}, 100, {0.08f, 0.45f, 0.60f}},
            {{0.9f, 0.1f, -0.3f}, 60, {0.2f, 0.75f, 0.7f}}, {{0.3f, 0.8f, 0.5f}, 130, {0.14f, 0.18f, 0.60f}}, {{-0.9f, -0.3f, 0.3f}, 90, {0.55f, 0.20f, 0.10f}},
            {{0.1f, -0.85f, -0.5f}, 110, {0.20f, 0.10f, 0.45f}}, {{0.2f, 0.15f, 1.0f}, 110, {0.10f, 0.30f, 0.55f}}, {{-0.15f, 0.5f, -0.85f}, 50, {0.95f, 0.6f, 0.3f}}};
        for (int i = 0; i < 9; ++i) {   // the corners stay inside the far plane
            const float k = gas[i].size / 298.0f, far = 150.0f / std::sqrt(1 + 2 * k * k);
            b.billboard(eye + glm::normalize(gas[i].dir) * far, eye, 2 * k * far, D_NEBULA, gas[i].col, 0.34f * space, 3);
        }
    }
    b.sphere(eye + kSun * 150.0f, vec3(5.5f), Glow({1.0f, 0.93f, 0.72f}, 4.0f), 8, 14);
    b.decal(eye + kSun * 143.0f, -kSun, Y, 42, 42, D_SOFT, {1.0f, 0.75f, 0.4f}, 0.7f, 3, 2);
    // ---- your own earth
    if (alt > 30) {
        const Seen g = seen(eye, kGlobe);
        b.billboard(g.pos, eye, kGlobeR * g.k * 2.5f, D_HALO, {0.3f, 0.6f, 1.0f}, 0.75f, 3);
        globe(mesh, g.pos, kGlobeR * g.k, skinOf(LOOK_EARTH, 1), LOOK_EARTH, 1, 0, t * 0.004f, 0, vec3(1), kSun, 2);
        clouds(mesh, g.pos, kGlobeR * g.k, eye, t * 0.006f, kSun, 0.9f);
    }
    // ---- the two worlds of the mission
    if (pc_.state != Pc::NONE) {
        const Mission& m = kMission[pc_.mission];
        for (int i = 0; i < 2; ++i) {
            if (pc_.broken == i || pc_.broken == 2) continue;
            const Body& q = pc_.pair.b[i];
            const Seen at = seen(eye, q.pos);
            const float R = q.r * at.k, hurt = 1 - std::max(0.0f, q.hp) / q.maxHp;
            const vec3 sun = glm::normalize(kSun * 0.6f + glm::normalize(kHome - q.pos));
            const float spin = t * (i ? -0.03f : 0.025f), above = glm::length(eye - q.pos) - q.r;
            // mountains and craters flatten as you come down; where you stand the whole world sits a little low, under the finer ground
            const float relief = smooth01((above - 4) / 20);
            if (above >= 4) b.billboard(at.pos, eye, R * 2.5f, D_HALO, airOf(m.look), m.look == LOOK_MOON ? 0.14f : 0.6f, 3);
            globe(mesh, at.pos, above < 4 ? R - 0.35f : R, skinOf(m.look, i), m.look, i, hurt, spin, relief, pc_.frozen > 0 ? vec3(0.6f, 0.85f, 1.2f) : vec3(1), sun, above > q.r * 2.5f || above > 140 ? 2 : 1);
            if (above < 4) { ground(mesh, q.pos, q.r, eye - q.pos, m.look, sun); scenery(b, q.pos, q.r, eye - q.pos, m.look, sun); }
            else if (m.look == LOOK_EARTH || m.look == LOOK_ICE) clouds(mesh, at.pos, R, eye, t * 0.012f + i * 2, sun, m.look == LOOK_ICE ? 0.55f : 0.9f);
            if (m.look == LOOK_LAVA && above >= 4) for (int c = 0; c < 6; ++c) {   // eruptions
                const vec3 n = glm::normalize(vec3(std::sin(c * 2.1f + i), std::cos(c * 1.3f), std::sin(c * 3.7f)));
                const float k = std::fmod(t * 0.35f + c * 0.31f, 1.0f);
                b.decal(at.pos + n * (R * (1.02f + k * 0.16f)), to_(eye, at.pos), Y, R * 0.14f * (0.4f + k), R * 0.14f * (0.4f + k), D_SOFT, {1.0f, 0.45f, 0.05f}, (1 - k) * 0.9f, 3, 2.5f);
            }
            if ((m.look == LOOK_DARK || m.look == LOOK_MOON) && above >= 4) for (int c = 0; c < 46; ++c) {   // rubble in orbit
                const float o = c * 2.39996f + t * (0.06f + 0.02f * (c % 3)) * (i ? -1 : 1), far = R * (1.35f + 0.3f * ((c * 7) % 11) / 11.0f);
                const vec3 n(std::cos(o), 0.22f * std::sin(o + i * 2) + 0.05f * ((c % 5) - 2), std::sin(o));
                const vec3 rock = m.look == LOOK_DARK ? vec3(0.35f, 0.2f, 0.45f) : vec3(0.55f);
                b.sphere(at.pos + n * far, vec3(R * (0.008f + 0.018f * ((c * 5) % 7) / 7.0f)), Glow(rock, 1.2f), 3, 5);
            }
            const vec3 to = to_(eye, at.pos);
            const vec3 halo = airOf(m.look);
            if (glm::length(eye - q.pos) > q.r * 1.6f) b.decal(at.pos - to * (R * 0.2f), to, Y, R * 3.0f, R * 3.0f, D_SOFT, halo, 0.28f, 3, 1.2f);
            if (m.look == LOOK_GIANT) for (int k = 0; k < 5; ++k) b.torus(at.pos, glm::normalize(vec3(0.25f, 1, i ? -0.2f : 0.2f)), R * (1.35f + k * 0.11f), R * (k == 2 ? 0.008f : 0.025f), 56, 3, Glow(glm::mix(vec3(0.6f, 0.5f, 0.4f), vec3(0.95f, 0.85f, 0.65f), k / 5.0f), 0.8f));
        }
        // where they are heading, and how close they will come
        if (pc_.state == Pc::RUN && pc_.broken < 0) {
            Pair p = pc_.pair;
            const float step = std::max(1.0f, m.time / 24);
            for (int n = 0; n < 40; ++n) {
                for (int k = 0; k < 4; ++k) p.step(step / 4);
                const bool hit = glm::length(p.b[0].pos - p.b[1].pos) <= p.b[0].r + p.b[1].r;
                for (int i = 0; i < 2; ++i) {
                    const Seen at = seen(eye, p.b[i].pos);
                    if (glm::length(p.b[i].pos - eye) > 2.5f) b.sphere(at.pos, vec3(p.b[i].r * 0.025f * at.k), Glow(hit || pc_.miss <= 0 ? red : green, 2.5f), 3, 5);
                }
                if (hit) break;
            }
        }
    }
    for (const auto& d : pc_.debris) {
        const Seen at = seen(eye, d.pos);
        auto q = b.at(at.pos, d.spin, d.spin * 1.7f);
        b.box({0, 0, 0}, vec3(d.size * at.k), Glow(d.life > 7 ? vec3(1.0f, 0.55f, 0.1f) : vec3(0.45f, 0.3f, 0.25f), d.life > 7 ? 2.6f : 0.8f), 0);
    }
    if (pc_.hitT > 0) b.decal(pc_.hitAt, glm::normalize(eye - pc_.hitAt), Y, 2.2f * (1.2f - pc_.hitT), 2.2f * (1.2f - pc_.hitT), D_SOFT, {1.0f, 0.7f, 0.3f}, pc_.hitT * 2.5f, 3, 3);
    if (pc_.beam >= 0 && in_.hands[1].active) {
        const Seen at = seen(eye, pc_.beamEnd);
        b.cyl(in_.hands[1].pos, at.pos, 0.03f, 0.22f * at.k, 8, Glow({0.8f, 0.5f, 1.0f}, 5), false);
        b.decal(at.pos, glm::normalize(eye - at.pos), Y, 9 * at.k, 9 * at.k, D_SOFT, {0.8f, 0.45f, 1.0f}, 0.9f, 3, 2);
    }
    // ---- speed: streaks past your eyes, and a narrower view if comfort is on
    const float speed = glm::length(pc_.vel);
    if (pc_.flying && speed > 14) {
        const vec3 dir = pc_.vel / speed, a = glm::normalize(glm::cross(dir, std::fabs(dir.y) > 0.9f ? X : Y)), c = glm::cross(dir, a);
        const float k = std::min(1.0f, (speed - 14) / 60);
        for (int i = 0; i < 26; ++i) {
            const float ang = i * 2.39996f, rad = 2.5f + (i % 7) * 0.9f, z = 22 - std::fmod(t * speed * 0.6f + i * 7.3f, 30.0f);
            const vec3 p = eye + (a * std::cos(ang) + c * std::sin(ang)) * rad + dir * z;
            b.cyl(p, p + dir * (0.4f + 2.4f * k), 0.006f, 0.001f, 3, Glow(white, 1.6f), false);
        }
    }
    if (pc_.flying && save_.comfort && speed > 5) {
        const vec3 f = in_.look * Z, u = in_.look * Y;
        for (int i = -1; i <= 1; i += 2) b.decal(eye + f * 0.2f, -f, u * (float)i, 0.8f, 0.8f, D_EDGE, vec3(0), std::min(0.95f, speed / 40), 2);
    }
    // ---- your cape
    {
        const vec3 f(std::sin(meYaw_), 0, std::cos(meYaw_)), side(f.z, 0, -f.x), neck = eye - f * 0.2f - Y * 0.16f;
        const vec3 trail = glm::normalize(-Y * 1.0f - f * 0.45f - pc_.vel * 0.06f);
        vec3 prev[2] = {neck - side * 0.13f, neck + side * 0.13f};
        for (int i = 1; i <= 6; ++i) {
            const float k = i / 6.0f, wave = std::sin(t * (5 + speed * 0.15f) - i * 0.9f) * 0.035f * k * (1 + speed * 0.03f);
            const vec3 mid = neck + trail * (0.62f * k) - f * (wave + 0.04f * k);
            const vec3 next[2] = {mid - side * (0.13f + 0.12f * k), mid + side * (0.13f + 0.12f * k)};
            b.quad(prev[0], prev[1], next[1], next[0], Glow({0.85f, 0.07f, 0.09f}, 0.75f - k * 0.2f));
            b.quad(prev[1], prev[0], next[0], next[1], Glow({0.85f, 0.07f, 0.09f}, 0.75f - k * 0.2f));
            prev[0] = next[0];
            prev[1] = next[1];
        }
    }
    // ---- the heroes on the roof
    if (alt < 60) {
        static const int fur[4] = {0, 1, 2, 1}, hat[4] = {2, 8, 7, 6};
        const Rig& rig = Rig::get(MODEL_PLAYER);
        for (int i = 0; i < 4; ++i) {
            const vec3 at(kC - 3.75f + i * 2.5f, 0.3f, kC + 6.8f);
            const float yaw = 3.14159265f, S = 1.0f;
            const vec3 f(0, 0, -1), side(-1, 0, 0);
            RigInput r;
            r.scale = S;
            r.yaw = yaw;
            r.lean = 0.06f;
            r.eye = at + f * 0.2f + Y * (rig.eyeHeight() + 0.01f * std::sin(t * 1.3f + i));
            r.headRot = lookRot(glm::normalize(eye - r.eye));
            for (int h = 0; h < 2; ++h) { r.hand[h] = at + side * (h ? -0.34f : 0.34f) + f * 0.25f + Y * 0.11f; r.handBasis[h] = basisFT(f, side * (h ? 1.0f : -1.0f), h); }
            RigPose p;
            rig.pose(r, p);
            CharDraw c;
            rig.skin(p, c, PART_ALL);
            c.skin = fur[i];
            c.glow = 1;
            c.room = -1;
            c.inMirror = false;
            const bool locked = save_.pcDone < kHero[i + 1].needs;
            if (locked) c.tint = vec3(0.25f);
            s.chars.push_back(c);
            { auto q = b.with(rig.hatFrame(p)); drawHat(b, hat[i], t); }
            b.quad(at + vec3(-0.3f, 1.05f, 0.22f), at + vec3(0.3f, 1.05f, 0.22f), at + vec3(0.42f, 0.02f, 0.45f), at + vec3(-0.42f, 0.02f, 0.45f), Glow(kHero[i + 1].col, locked ? 0.15f : 0.75f));
            b.text(kHero[i + 1].name, at + vec3(0, 1.55f, 0), -X, Y, 0.11f, locked ? grey * 0.6f : kHero[i + 1].col, 1.5f);
        }
    }
    // ---- signs that point the way, and the figures that matter
    const vec3 look = in_.look * Z, up = in_.look * Y, right = glm::normalize(glm::cross(look, up));
    auto marker = [&](const vec3& target, const std::string& name, const vec3& col) {
        const vec3 d = target - eye;
        const float len = glm::length(d);
        if (len < 12 || pc_.bare) return;
        vec3 n = d / len;
        const bool off = glm::dot(n, look) < 0.8f;
        if (off) {   // out of sight: wait at the edge of the view, on its side
            vec3 side = n - look * glm::dot(n, look);
            side = glm::length(side) > 0.05f ? glm::normalize(side) : right;
            n = glm::normalize(look * 0.86f + side * 0.5f);
        }
        const vec3 p = eye + n * 2.5f, r = glm::normalize(glm::cross(n, up)), u = glm::cross(r, n);
        b.torus(p, n, 0.05f, 0.006f, 4, 4, Glow(col, 3));
        b.text((off ? "< " : "") + name + "  " + std::to_string((int)len) + " m" + (off ? " >" : ""), p - u * 0.11f, r, u, 0.045f, col, 1.4f);
    };
    if (pc_.state == Pc::RUN) {
        const vec3 mid = (pc_.pair.b[0].pos + pc_.pair.b[1].pos) * 0.5f;
        if (glm::length(mid - eye) > pc_.pair.b[0].r * 3) marker(mid, kMission[pc_.mission].name, amber);
    }
    if (glm::length(eye - kHome) > 40) marker(kHome - Y * (glm::length(eye - kHome) * 0.09f), "HOME", cyan);
    if (pc_.state == Pc::RUN && cardT_ <= 0) {
        const vec3 p = eye + look * 1.5f + up * 0.36f;
        const bool safe = pc_.miss > 0.12f * pc_.pair.b[0].r;
        const std::string when = pc_.wait > 0 ? "GET THERE!" : safe ? "THEY WILL MISS  -  LET GO" : "IMPACT IN " + clockOf(pc_.when);
        for (int k = 0; k < 2; ++k) b.decal(p - up * 0.035f + look * (0.01f + 0.002f * k), -look, up, 1.15f, 0.34f, D_SOFT, vec3(0), 0.9f, 2);   // readable over a bright world
        b.text(when, p, right, up, 0.055f, safe ? green : red, 1.6f);
        if (!safe && pc_.wait <= 0) b.text(pc_.miss <= 0 ? std::string("ON COURSE TO HIT") : "NEARLY CLEAR: " + std::to_string((int)std::lround(pc_.miss)) + " m", p - up * 0.075f, right, up, 0.034f, amber, 1.4f);
        float worst = 1e9f;
        int near = 0;
        for (int i = 0; i < 2; ++i) { const float d = glm::length(pc_.pair.b[i].pos - eye) - pc_.pair.b[i].r; if (d < worst) { worst = d; near = i; } }
        if (worst < 6) {
            const Body& q = pc_.pair.b[near];
            const vec3 h = eye + look * 1.3f - up * 0.34f;
            b.text(pc_.pushing > 0 ? (pc_.pushing > 1.35f ? "PUSHING WITH ALL YOUR MIGHT" : "PUSHING - stretch your arms out!") : "BOTH GRIPS: push    PUNCH: break it", h, right, up, 0.032f, pc_.pushing > 0 ? green : white, 1.4f);
            const float hp = std::max(0.0f, q.hp) / q.maxHp;
            b.text("CORE " + std::to_string((int)std::ceil(hp * 100)) + "%", h - up * 0.06f, right, up, 0.028f, hp < 0.4f ? red : amber, 1.4f);
        }
        if (save_.pcPower == HERO_FROST && pc_.cool > 0) b.text("FREEZE " + std::to_string((int)std::ceil(pc_.cool)), eye + look * 1.3f - up * 0.46f, right, up, 0.024f, cyan, 1.2f);
    }
    if (pc_.flying && speed > 1) b.text(std::to_string((int)std::lround(speed)) + (pc_.cruise ? " m/s   A: stop" : " m/s"), eye + look * 1.4f - up * 0.62f - right * 0.42f, right, up, 0.026f, grey, 1.2f);
    // a light in your hands while you push or burn
    DynLight& l = s.lights[1];
    l.pos = eye + up * 0.45f + right * 0.3f - look * 0.1f;
    l.dir = -Y;
    l.cosHalf = -1;
    l.radius = 5;
    l.color = pc_.beam >= 0 ? vec3(0.75f, 0.45f, 1.0f) : vec3(1.0f, 0.92f, 0.82f);
    l.intensity = 2.2f;
}
