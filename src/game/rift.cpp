// The lobby in space and the voting deck: robots who chat and wander, portals, the wardrobe, the countdown.
#include "game/rift.h"

#include <cstdio>

#include "audio/audio.h"
#include "game/game.h"
#include "game/things.h"

using glm::vec2;
using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const vec3 kBlue(0.35f, 0.78f, 1.0f), kAmber(1.0f, 0.70f, 0.26f), kGreen(0.35f, 1.0f, 0.55f), kRed(1.0f, 0.30f, 0.22f), kGrey(0.66f, 0.72f, 0.80f), kViolet(0.75f, 0.45f, 1.0f);

namespace rift {
std::string clockOf(float s) { char q[16]; const int n = std::max(0, (int)std::ceil(s)); std::snprintf(q, sizeof q, "%d:%02d", n / 60, n % 60); return q; }
void robotLook(const Save& s, int& skin) { skin = std::clamp(s.paint, 0, kPaints - 1); }
void whiteout(Builder& b, const vec3& eye, const vec3& f, const vec3& u, const vec3& col, float alpha) {   // light in front of your eyes: the even middle of a soft spot, stretched
    const vec3 r = glm::cross(f, u) * 1.6f, v = u * 1.6f, o = eye + f * 0.21f, q[4] = {o - r - v, o + r - v, o + r + v, o - r + v};
    b.decalQuad(q, D_SOFT, col, std::min(1.0f, alpha), 2, 1, {0.495f, 0.495f, 0.505f, 0.505f});
}
void sign(Builder& b, const vec3& viewer, const vec3& at, const std::string& s, float height, const vec3& col, float glow) {
    vec3 to = flat(viewer - at);
    to = glm::length(to) > 0.01f ? glm::normalize(to) : Z;
    b.text(s, at, vec3(to.z, 0, -to.x), Y, height, col, glow);
}
int Rift::fieldFor(Rng& r, int pair, int& foe) const {
    const Pair& p = kPairs[std::clamp(pair, 0, kVotes - 1)];
    const bool other = p.b != cosmos::LOOK_DARK && r.chance(0.5f);   // nobody starts on the dark one by vote
    foe = other ? p.a : p.b;
    return other ? p.b : p.a;
}

// ---------------------------------------------------------------------------------------------- robots without a player
void nameBots(std::vector<Bot>& bots, int n, Rng& r) {
    static const char* const names[24] = {"BOLTY", "RUST BUCKET", "CAPTAIN GEAR", "SPROCKET", "MISS WIRE", "OILY", "TIN TIM", "NUTS", "VOLTA", "COGSWORTH", "BEEP", "STEELA", "ZAPPER", "CLANK", "DYNAMO", "RIVET", "PISTON", "FUSEBOX", "SIR SOCKET", "GIZMO", "AXLE", "TURBO", "WIDGET", "MAGNA"};
    bots.assign(n, Bot());
    const int first = r.i(24);
    for (int i = 0; i < n; ++i) {
        Bot& b = bots[i];
        b.name = names[(first + i * 7) % 24];
        b.paint = r.i(kPaints);
        b.cape = r.chance(0.55f) ? 1 + r.i(kCapes - 1) : 0;
        b.hat = r.chance(0.3f) ? 1 + r.i(5) : 0;
        b.wait = r.range(0.2f, 3.0f);
        b.speed = r.range(1.6f, 2.3f);
    }
}
void Bot::step(Ctx& c, const Map&, const vec3& look) {
    sayT = std::max(0.0f, sayT - c.dt);
    if (!walk.done()) { walk.step(c.dt, speed, 5.0f); walk.pos.y = 0; }
    else {   // turns to what it looks at
        const vec3 d = flat(look - walk.pos);
        if (glm::length(d) > 0.3f) { const float want = yawOf(d), k = std::remainder(want - walk.yaw, 6.2831853f); walk.yaw += std::clamp(k, -2.5f * c.dt, 2.5f * c.dt); walk.look = {std::sin(walk.yaw), 0, std::cos(walk.yaw)}; }
    }
    const Rig& rig = Rig::get(MODEL_ROBOT);
    vec3 eyes = walk.done() ? glm::normalize(look - (walk.pos + Y * 0.75f)) : walk.look;
    if (glm::dot(eyes, walk.look) < 0.1f) eyes = walk.look;
    RigInput in;
    gait.update(std::max(c.dt, 1e-4f), walk.pos, walk.yaw, 1, [](const vec3&) { return 0.0f; });
    if (gait.stepped && xzDist(walk.pos, c.head) < 9) c.soundAt(SND_CLANG, gait.stepPos, 0.035f, 1.9f);
    gait.apply(in, walk.pos, walk.yaw, eyes, rig.eyeHeight(), 1);
    if (down > 0) { in.eye.y -= 0.32f * smooth01(down * 2); in.lean = 1.2f; }
    rig.pose(in, pose);
    eye = in.eye;
}
void drawBot(const Bot& a, const Ctx& c, SceneFrame& s, Builder& b, float nameDist) {
    const float far = glm::length(a.eye - c.head);
    if (far > 110) return;
    const Rig& rig = Rig::get(MODEL_ROBOT);
    CharDraw d;
    d.model = MODEL_ROBOT;
    rig.skin(a.pose, d, PART_ALL);
    d.skin = a.paint;
    d.glow = a.down > 0 ? 0.15f : 1.0f;
    d.fuzz = 0;
    d.radius = 1.6f;
    d.inMirror = false;
    s.chars.push_back(d);
    if (far < 32) cosmos::cape(b, a.pose, rig, a.walk.yaw, a.gait.vel, a.cape, c.time, a.walk.pos.x);
    if (a.hat && far < 24) { auto q = b.with(rig.hatFrame(a.pose)); drawHat(b, a.hat, c.time); }
    if (far > 14) return;
    const vec3 over = a.eye + Y * 0.50f;
    if (a.sayT > 0) sign(b, c.head, over, a.words, std::clamp(0.026f * far, 0.04f, 0.12f), vec3(1), 1.6f);
    else if (far < nameDist) sign(b, c.head, over, a.name, std::clamp(0.018f * far, 0.03f, 0.08f), kBlue, 1.0f);
}
static vec3 openSpot(const Map& m, Rng& r) {
    for (int k = 0; k < 12; ++k) { const vec3 p = m.nav.random(r, 0); if (xzDist(p, {kDeckMid, 0, kDeckMid}) < kDeck - 1.6f || xzDist(p, kWardrobeAt) < kWardrobe - 1.6f) return p; }
    return {kDeckMid, 0, kDeckMid + 6};
}

// ---------------------------------------------------------------------------------------------- the lobby
static void pay(Ctx& c, uint32_t& owned, int& worn, int k, const ShopItem& it, const vec3& p) {
    Save& s = *c.save;
    if (!(owned >> k & 1u)) {
        if (s.coins < it.cost) { c.soundAt(SND_BUZZ, p, 0.8f); c.tell("You need " + std::to_string(it.cost - s.coins) + " more spacecoins", 2); return; }
        s.coins -= it.cost;
        owned |= 1u << k;
        c.soundAt(SND_LEVELUP, p, 0.8f);
        c.tell(std::string(it.name) + " is yours", 2.5f);
    } else c.soundAt(SND_CONFIRM, p, 0.7f);
    worn = k;
    c.saveWanted = true;
}
static std::string price(uint32_t owned, int worn, int k, const ShopItem& it) { return worn == k ? std::string("WORN") : owned >> k & 1u ? std::string("WEAR") : std::to_string(it.cost); }

void Nexus::enter(Ctx& c, const Map& m) {
    *this = Nexus();
    nameBots(bots, 7, *c.rng);
    for (Bot& a : bots) { vec3 p = openSpot(m, *c.rng); if (xzDist(p, m.marker("spawn")->pos) < 3) p = {kDeckMid + 6, 0, kDeckMid - 4}; a.place(p, c.rng->range(0, 6.28f)); }
}
bool through(const Marker& k, float r, const vec3& head) {   // the head goes through the ring
    const vec3 n(std::sin(k.yaw), 0, std::cos(k.yaw)), d = head - k.pos;
    return std::fabs(glm::dot(d, n)) < 0.34f && glm::length(d - n * glm::dot(d, n) - Y * (r * 0.7f)) < r * 0.95f;
}
void Nexus::update(Ctx& c, const Map& m) {
    static const char* const lines[14] = {"Two Earths, one sky. What could go wrong?", "I voted for ice. I always vote for ice.", "Nice paint.", "I was a hero once. For nine seconds.", "Push, do not punch. Trust me.", "The portal tickles.", "Do not look down. There is no down.", "Who left the rift open again?", "Got a cape. Still cannot fly.", "My cousin works on Umbra. Sends no letters.", "Six shards! Who loses six shards?", "Race you to the wardrobe!", "Beep. That means hello.", "Did you see the sky split?"};
    t += c.dt;
    enterT += c.dt;
    for (size_t i = 0; i < bots.size(); ++i) {
        Bot& a = bots[i];
        if (a.walk.done()) {
            if (a.job == 1) {   // it goes through, and somebody else comes out of the old one
                const Marker& in = *m.marker("incursion");
                c.soundAt(SND_SPARKLE, in.pos + Y, 0.6f, 1.2f);
                std::vector<Bot> one;
                nameBots(one, 1, *c.rng);
                const Marker& out = *m.marker("archive");
                a = one[0];
                a.place(m.nav.nearest(out.pos + vec3(std::sin(out.yaw), 0, std::cos(out.yaw)) * 1.0f), out.yaw);
                a.speak("Phew. Made it.", 3);
                a.wait = 1;
            } else if ((a.wait -= c.dt) < 0) {
                a.wait = c.rng->range(1.5f, 7.0f);
                if (c.rng->chance(0.12f)) { a.job = a.walk.route(m, m.marker("incursion")->pos) ? 1 : 0; if (a.job) a.speak("Wish me luck!"); }
                else a.walk.route(m, openSpot(m, *c.rng));
            }
        }
        const vec3 look = xzDist(c.head, a.walk.pos) < 5 ? c.head : a.walk.pos + vec3(std::sin(a.walk.yaw + 0.4f * std::sin(t * 0.5f + i)), 0.75f, std::cos(a.walk.yaw + 0.4f * std::sin(t * 0.5f + i))) * 3.0f;
        a.step(c, m, look);
    }
    if ((chatT -= c.dt) < 0) { chatT = c.rng->range(2.5f, 6); const int k = c.rng->i((int)bots.size()), l = c.rng->i(14); if (bots[k].sayT <= 0) bots[k].speak(lines[l], 4); }
    if (enterT > 0.8f) {
        if (through(*m.marker("incursion"), 2.9f, c.head)) { c.sound(SND_SPARKLE, 1, 0.8f); c.go = Z_STAGE; }
        else if (through(*m.marker("laststand"), 2.3f, c.head)) { c.sound(SND_SPARKLE, 1, 0.7f); c.go = Z_CITY; }
        else if (through(*m.marker("archive"), 1.5f, c.head)) { c.sound(SND_SPARKLE, 1, 1.2f); c.go = Z_HUB; }
        else if (through(*m.marker("sandbox"), 2.0f, c.head)) { c.sound(SND_SPARKLE, 1, 0.9f); c.go = Z_ORBIT; }
        else if (through(*m.marker("horizon"), 2.3f, c.head)) { c.sound(SND_SPARKLE, 1, 0.6f); c.sound(SND_RUMBLE, 1, 0.6f); c.go = Z_HORIZON; }
    }
    // ---- panels
    Ui& ui = *c.ui;
    Builder& b = *c.panel;
    Save& s = *c.save;
    if (const Marker* k = m.marker("news"); xzDist(k->pos, c.head) < 11) {
        ui.begin(b, k->pos, k->yaw, 2.3f, 1.25f, "YOUR RECORD", kAmber);
        ui.text(0, 0.36f, 0.075f, "HELLO, " + s.name, vec3(1), 0, 0.9f);
        const std::pair<const char*, int> rows[6] = {{"INCURSIONS FOUGHT", s.incursions}, {"BOTH WORLDS SAVED", s.incSaved}, {"LAST STANDS WON", s.lastStands}, {"FURTHEST WAVE", s.bestWave}, {"BLACK HOLES ESCAPED", s.horizonWins}, {"SPACECOINS", s.coins}};
        for (int i = 0; i < 6; ++i) { ui.text(-0.95f, 0.21f - i * 0.125f, 0.06f, rows[i].first, kGrey, 1); ui.text(0.80f, 0.21f - i * 0.125f, 0.065f, std::to_string(rows[i].second), kAmber, 0, 1.0f); }
        ui.end();
    }
    if (xzDist(c.head, kWardrobeAt) > kWardrobe + 2) return;
    {
        const Marker& k = *m.marker("shopA");
        ui.begin(b, k.pos, k.yaw, 2.5f, 1.75f, "ROBOT WARDROBE", kBlue);
        ui.text(0.86f, 0.79f, 0.05f, std::to_string(s.coins) + " SPACECOINS", kAmber, 0, 1.1f);
        ui.text(0, 0.60f, 0.055f, "PAINT", kAmber);
        for (int i = 0; i < kPaints; ++i) {
            const float x = -0.78f + (i % 3) * 0.78f, y = 0.44f - (i / 3) * 0.30f;
            if (ui.button(x, y, 0.72f, 0.16f, kPaintShop[i].name, s.paint == i ? kGreen : s.paints >> i & 1u ? kBlue : kAmber, true, s.paint == i)) pay(c, s.paints, s.paint, i, kPaintShop[i], k.pos);
            ui.text(x, y - 0.115f, 0.036f, price(s.paints, s.paint, i, kPaintShop[i]), kGrey);
        }
        ui.text(0, -0.13f, 0.055f, "CAPES", kAmber);
        for (int i = 0; i < kCapes; ++i) {
            const float x = -0.78f + (i % 3) * 0.78f, y = -0.29f - (i / 3) * 0.30f;
            if (ui.button(x, y, 0.72f, 0.16f, kCapeShop[i].name, s.cape == i ? kGreen : s.capes >> i & 1u ? kBlue : kAmber, true, s.cape == i)) pay(c, s.capes, s.cape, i, kCapeShop[i], k.pos);
            ui.text(x, y - 0.115f, 0.036f, price(s.capes, s.cape, i, kCapeShop[i]), kGrey);
        }
        ui.end();
    }
    {
        const Marker& k = *m.marker("shopB");
        ui.begin(b, k.pos, k.yaw, 2.5f, s.regent ? 2.15f : 1.75f, "HATS AND HERO ARMOUR", kViolet);
        ui.text(0, 0.66f, 0.055f, "HERO ARMOUR  (worn when you become the hero)", kAmber);
        for (int i = 0; i < kSuits; ++i) {
            const float x = -0.78f + i * 0.78f;
            if (ui.button(x, 0.49f, 0.72f, 0.16f, kSuitShop[i].name, s.suit == i ? kGreen : s.suits >> i & 1u ? kBlue : kAmber, true, s.suit == i)) pay(c, s.suits, s.suit, i, kSuitShop[i], k.pos);
            ui.text(x, 0.375f, 0.036f, price(s.suits, s.suit, i, kSuitShop[i]), kGrey);
        }
        ui.text(0, 0.24f, 0.055f, "HATS", kAmber);
        for (int i = 0; i < kHats; ++i) {
            const float x = -0.90f + (i % 4) * 0.60f, y = 0.09f - (i / 4) * 0.27f;
            const bool mask = i == kMaskHat && s.best <= kNights, locked = (i == kEarlyHat && !s.early) || mask;
            if (ui.button(x, y, 0.56f, 0.15f, kHatShop[i].name, s.hat == i ? kGreen : s.hats >> i & 1u ? kBlue : kAmber, true, s.hat == i)) {
                if (locked) { c.soundAt(SND_BUZZ, k.pos, 0.8f); c.tell(mask ? "Survive night 5 in Sector 9 to earn it" : "It comes in the early access pack, in the Old Games room", 3); }
                else pay(c, s.hats, s.hat, i, kHatShop[i], k.pos);
            }
            ui.text(x, y - 0.108f, 0.034f, mask ? std::string("NIGHT 5") : locked ? std::string("IN THE PACK") : price(s.hats, s.hat, i, kHatShop[i]), kGrey);
        }
        if (s.regent) {   // won by making a world
            ui.text(0, -0.69f, 0.055f, "BATTLEWORLD", kAmber);
            const std::pair<const char*, int*> things[3] = {{"BATTLEWORLD HAT", &s.battleHat}, {"REGENT 4EVER SHIRT", &s.regentShirt}, {"IRON MASK", &s.ironMask}};
            for (int i = 0; i < 3; ++i) {
                const float x = -0.78f + i * 0.78f;
                if (ui.button(x, -0.86f, 0.72f, 0.16f, things[i].first, *things[i].second ? kGreen : kBlue, true, *things[i].second)) { *things[i].second ^= 1; c.saveWanted = true; c.soundAt(SND_PICKUP, k.pos, 0.8f); }
                ui.text(x, -0.985f, 0.034f, *things[i].second ? "ON" : "OFF", kGrey);
            }
        }
        ui.end();
    }
}
static void ringSign(Builder& b, const Ctx& c, const Marker& k, float y, const char* name, const char* sub, float h, const vec3& col) {
    const vec3 n(std::sin(k.yaw), 0, std::cos(k.yaw)), side = glm::dot(c.head - k.pos, n) >= 0 ? vec3(n.z, 0, -n.x) : vec3(-n.z, 0, n.x);
    b.text(name, k.pos + Y * y, side, Y, h, col, 2.6f);
    b.text(sub, k.pos + Y * (y - h * 0.95f), side, Y, h * 0.36f, vec3(1), 1.3f);
}
void Nexus::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head;
    cosmos::SkyStyle sky;
    cosmos::sky(b, eye, c.time, sky);
    const vec3 mid(kDeckMid, 0, kDeckMid);
    // the neighbourhood: a great blue world below, and others far away
    auto world = [&](const vec3& p, float r, int look, int which, int detail, float spin) { cosmos::PlanetDraw d; d.pos = mid + p; d.r = r; d.look = look; d.which = which; d.detail = detail; d.spin = spin; cosmos::planet(b, eye, c.time, d, sky.sun); };
    world({-60, -330, -330}, 210, cosmos::LOOK_EARTH, 0, 1, c.time * 0.004f);
    world({-250, 120, -210}, 58, cosmos::LOOK_LAVA, 0, 2, c.time * 0.01f);
    world({300, 90, -160}, 46, cosmos::LOOK_ICE, 0, 2, c.time * 0.01f);
    world({150, 40, 330}, 52, cosmos::LOOK_DARK, 0, 2, c.time * 0.008f);
    world({-300, 60, 220}, 34, cosmos::LOOK_MOON, 0, 3, c.time * 0.01f);
    // ---- portals
    const float power = smooth01(enterT / 1.6f + 0.35f), fl = 0.9f + 0.1f * std::sin(c.time * 17) * std::sin(c.time * 7.3f);
    auto ring = [&](const char* name, float r, const vec3& hot, const vec3& cool, const vec3& in, int sparks, int light, float glow) {
        const Marker& k = *m.marker(name);
        cosmos::PortalDraw p;
        p.pos = k.pos;
        p.n = {std::sin(k.yaw), 0, std::cos(k.yaw)};
        p.r = r;
        p.lift = r * 0.80f;
        p.hot = hot;
        p.cool = cool;
        p.inside = in;
        p.power = power;
        const float far = glm::length(eye - k.pos);
        p.sparks = far > 26 ? sparks / 3 : sparks;
        p.mirror = far < 22;
        cosmos::portal(b, eye, c.time, p);
        if (light >= 0) { s.lights[light] = DynLight(); s.lights[light].pos = k.pos + p.n * 1.4f + Y * r * 0.7f; s.lights[light].intensity = 1; s.lights[light].radius = 13; s.lights[light].color = cool * (glow * fl * power); }
        return k;
    };
    const Marker inc = ring("incursion", 2.9f, {1.0f, 0.80f, 0.42f}, {1.0f, 0.36f, 0.06f}, {0.16f, 0.07f, 0.015f}, 720, 0, 5.0f);
    const Marker lst = ring("laststand", 2.3f, {0.88f, 0.66f, 1.0f}, {0.55f, 0.12f, 1.0f}, {0.07f, 0.02f, 0.14f}, 300, 1, 3.6f);
    const Marker old = ring("archive", 1.5f, {0.65f, 1.0f, 0.8f}, {0.08f, 0.8f, 0.4f}, {0.01f, 0.08f, 0.05f}, 140, 2, 1.6f);
    const Marker box = ring("sandbox", 2.0f, {1.0f, 0.72f, 0.80f}, {1.0f, 0.14f, 0.36f}, {0.12f, 0.02f, 0.05f}, 240, 3, 2.6f);
    const Marker hor = ring("horizon", 2.3f, {0.88f, 0.96f, 1.0f}, {0.22f, 0.50f, 1.0f}, {0.004f, 0.008f, 0.03f}, 260, -1, 0);
    if (glm::length(eye - hor.pos) < 45) { const vec3 pn(std::sin(hor.yaw), 0, std::cos(hor.yaw)); drawHole(b, eye, hor.pos + Y * 1.95f + pn * 0.42f, 0.50f, c.time, glm::normalize(pn * 0.30f + Y + vec3(pn.z, 0, -pn.x) * 0.25f), power, 1); }
    {   // a world in there that keeps falling apart
        const vec3 pn(std::sin(box.yaw), 0, std::cos(box.yaw)), at = box.pos + Y * 1.75f + pn * 0.05f;
        const float k = std::fmod(c.time, 11.0f);
        if (glm::length(eye - at) < 26 && glm::dot(at - eye, c.gaze()) > 0) {
            if (k < 3) { cosmos::PlanetDraw d; d.pos = at; d.r = 0.55f; d.look = cosmos::LOOK_EARTH; d.spin = c.time * 0.15f; d.detail = 3; d.halo = 0; d.hurt = k / 3; cosmos::planet(b, eye, c.time, d, glm::normalize(vec3(0.4f, 0.7f, 0.5f))); }
            else { cosmos::Breaking d; d.small = true; d.pos = at; d.r = 0.55f * (1 - smooth01((k - 9.5f) / 1.5f)); d.look = cosmos::LOOK_EARTH; d.spin = c.time * 0.15f; d.age = (k - 3) * 0.8f; d.hit = glm::normalize(pn + Y * 0.4f); d.k = 1; if (d.r > 0.01f) cosmos::breaking(b, eye, c.time, d, glm::normalize(vec3(0.4f, 0.7f, 0.5f))); }
        }
    }
    for (int e = -1; e <= 1; e += 2) {   // behind the ring: the two worlds, closing in
        cosmos::PlanetDraw d;
        const float gap = 0.62f + 0.10f * std::sin(c.time * 0.5f);
        d.pos = inc.pos + vec3(e * gap * 1.45f, 2.45f, 0.04f);
        d.r = 0.62f;
        d.look = cosmos::LOOK_EARTH;
        d.which = e > 0;
        d.spin = c.time * 0.12f * e;
        d.detail = 3;
        d.halo = 0;
        const vec3 pn(std::sin(inc.yaw), 0, std::cos(inc.yaw));
        b.decal(d.pos - pn * 0.02f, glm::dot(eye - inc.pos, pn) > 0 ? pn : -pn, Y, 1.05f, 1.05f, D_SOFT, {0.25f, 0.5f, 1.0f}, 0.8f, 3);
        if (glm::length(eye - inc.pos) < 40) cosmos::planet(b, eye, c.time, d, glm::normalize(vec3(-e, 0.3f, 0.5f)));
    }
    b.billboard(inc.pos + vec3(0, 2.45f, 0.06f), eye, 1.6f, D_SOFT, {1.0f, 0.6f, 0.25f}, 0.5f + 0.2f * std::sin(c.time * 3), 3);
    for (int i = 0; i < 6; ++i) { const float a = c.time * 0.5f + i * 1.0472f; const vec3 side(std::cos(lst.yaw), 0, -std::sin(lst.yaw)), n(std::sin(lst.yaw), 0, std::cos(lst.yaw)); cosmos::shard(b, eye, lst.pos + Y * 1.95f + (side * std::cos(a) + Y * std::sin(a)) * 0.95f + n * 0.05f, 0.15f, i, c.time); }
    ringSign(b, c, inc, 5.75f, "INCURSION", "TWO WORLDS. TWO TEAMS. ONE COLLISION.", 0.62f, {1.0f, 0.75f, 0.35f});
    ringSign(b, c, lst, 4.70f, "LAST STAND", "THE SKY IS OPEN. HOLD THE CITY.", 0.46f, {0.80f, 0.55f, 1.0f});
    ringSign(b, c, hor, 4.70f, "EVENT HORIZON", "RUN. IT EATS THE ROAD BEHIND YOU.", 0.42f, {0.62f, 0.84f, 1.0f});
    ringSign(b, c, box, 4.15f, "SANDBOX", "MAKE YOUR OWN INCURSIONS", 0.38f, {1.0f, 0.50f, 0.62f});
    ringSign(b, c, old, 3.15f, "OLD GAMES", "SECTOR 9 AND MONK GAMES", 0.26f, {0.45f, 1.0f, 0.70f});
    // ---- the well: this is what an incursion is
    {
        const vec3 h = m.marker("holo")->pos;
        b.decal({h.x, 0.26f, h.z}, Y, Z, 2.9f, 2.9f, D_SOFT, kBlue, 0.8f, 3);
        for (int i = 0; i < 3; ++i) b.torus(h, glm::normalize(vec3(std::sin(c.time * 0.3f + i * 2.1f) * 0.5f, 1, std::cos(c.time * 0.25f + i * 2.1f) * 0.5f)), 1.45f + i * 0.09f, 0.008f, 48, 4, Glow(i == 1 ? kAmber : kBlue, 2.2f));
        const float k = std::fmod(c.time, 12.0f), gap = k < 9 ? 1.15f - k * 0.075f : 0.475f + (k - 9) * 0.225f;
        for (int e = -1; e <= 1; e += 2) { cosmos::PlanetDraw d; const float a = c.time * 0.2f; d.pos = h + vec3(std::cos(a), 0.12f * e, std::sin(a)) * (gap * e); d.r = 0.42f; d.look = e > 0 ? cosmos::LOOK_EARTH : cosmos::LOOK_LAVA; d.spin = c.time * 0.3f * e; d.detail = 3; d.halo = 0.8f; if (glm::length(eye - h) < 26) cosmos::planet(b, eye, c.time, d, glm::normalize(vec3(0.3f, 0.8f, 0.4f))); }
        if (k > 7.5f && k < 10) b.billboard(h, eye, 1.2f * smooth01((k - 7.5f) / 1.5f), D_SOFT, kAmber, 1 - (k - 7.5f) / 2.5f, 3);
    }
    for (const Bot& a : bots) drawBot(a, c, s, b);
    // ---- the wardrobe
    const Marker& sg = *m.marker("sign");
    { const vec3 side(0, 0, sg.yaw < 0 ? 1.0f : -1.0f); b.text("COSMETICS", sg.pos, side, Y, 0.52f, {0.80f, 0.55f, 1.0f}, 2.6f); b.torus(sg.pos - Y * 0.42f, X, 0.03f, 0.03f, 6, 4, Glow(kViolet, 3)); }
    if (glm::length(eye - kWardrobeAt) < 42) {
        const Save& v = *c.save;
        for (int i = 0; i < kPaints; ++i) {
            const Marker& k = *m.marker("paint", i);
            RigPose p;
            CharDraw d = cosmos::stand(MODEL_ROBOT, i, k.pos, k.yaw, 1.0f, c.time + i, p, &eye);
            d.fuzz = 0;
            d.glow = v.paints >> i & 1u ? 1.0f : 0.5f;
            s.chars.push_back(d);
            if (i) cosmos::cape(b, p, Rig::get(MODEL_ROBOT), k.yaw, vec3(0), i, c.time, (float)i);
            sign(b, eye, k.pos + Y * 1.35f, std::string(kPaintShop[i].name) + (v.paint == i ? "" : v.paints >> i & 1u ? "" : "  " + std::to_string(kPaintShop[i].cost)), 0.10f, v.paint == i ? kGreen : vec3(1), 1.4f);
        }
        const Marker& k = *m.marker("you");
        const float yaw = k.yaw + c.time * 0.45f;
        const bool hero = std::fmod(c.time, 16.0f) > 10;   // the armour is shown in turn with you
        RigPose p;
        CharDraw d = cosmos::stand(hero ? MODEL_HERO : MODEL_ROBOT, hero ? v.suit : v.paint, k.pos, yaw, 1.25f, c.time, p);
        d.fuzz = 0;
        s.chars.push_back(d);
        const Rig& rig = Rig::get(d.model);
        if (!hero) cosmos::cape(b, p, rig, yaw, vec3(0), v.cape, c.time, 3);
        if (!hero && v.hat && !v.battleHat) { auto q = b.with(rig.hatFrame(p)); drawHat(b, v.hat, c.time); }
        if (!hero && v.battleHat) { auto q = b.with(rig.hatFrame(p)); drawBattleHat(b); }
        if (!hero && v.ironMask) { auto q = b.with(rig.hatFrame(p)); drawIronMask(b); }
        if (!hero && v.regentShirt) { auto q = b.with(p.world[rig.chest()]); drawRegentShirt(b); }
        sign(b, eye, k.pos + Y * 1.72f, hero ? "YOUR HERO ARMOUR" : v.name, 0.12f, kAmber, 1.8f);
        b.torus(k.pos + Y * (0.2f + 0.9f * (0.5f + 0.5f * std::sin(c.time))), Y, 0.95f, 0.010f, 40, 4, Glow(kBlue, 2.4f));
    }
}

// ---------------------------------------------------------------------------------------------- the vote
void Stage::enter(Ctx& c, const Map& m) {
    *this = Stage();
    nameBots(bots, 8, *c.rng);
    for (size_t i = 0; i < bots.size(); ++i) { const float a = 0.9f + i * 0.62f; bots[i].place(m.nav.nearest(vec3(kDeckMid + std::sin(a) * 8.5f, 0, kDeckMid + std::cos(a) * 8.5f)), a + 3.14f); bots[i].wait = c.rng->range(2, 16); }
    for (int& v : vote) v = -1;
    shown = c.rng->i(kVotes);
    ending = c.rng->i(3);
    c.banner("INCURSION", "stand on a pad to vote for the next one", 5, kAmber);
}
int Stage::votes(int k) const { int n = 0; for (size_t i = 0; i <= bots.size(); ++i) n += vote[i] == k; return n; }
void Stage::update(Ctx& c, const Map& m) {
    static const char* const lines[10] = {"Fire and ice! Fire and ice!", "Go on, vote.", "Anyone seen my other arm?", "I call the turret.", "Save up for the hero. Trust me.", "If we both push, everybody lives.", "Not Umbra. Please not Umbra.", "Look at them drift...", "Shields first, then missiles.", "My mum lives on that one."};
    static const char* const over[3] = {"They pushed them apart!", "One world left...", "Both gone. Both of them."};
    const float before = left;
    t += c.dt;
    left -= c.dt;
    flash = std::max(0.0f, flash - c.dt * 0.6f);
    // your vote: stand on it
    for (int k = 0; k < kVotes && left > 0; ++k) {
        const Marker& p = *m.marker("vote", k);
        if (xzDist(p.pos, c.head) > 1.35f || vote[0] == k) continue;
        vote[0] = k;
        c.soundAt(SND_CONFIRM, p.pos, 0.9f, 1.0f + 0.12f * k);
        c.buzz(-1, 0.5f);
        c.tell(std::string("You voted for ") + kPairs[k].name, 2.5f);
    }
    for (size_t i = 0; i < bots.size(); ++i) {
        Bot& a = bots[i];
        if (left < 0) {   // everybody gathers round the ring
            if (a.job != 9) { a.job = 9; const float q = 6.2831853f * i / bots.size(); a.walk.route(m, m.nav.nearest(vec3(kDeckMid + std::sin(q) * 4.2f, 0, kDeckMid + std::cos(q) * 4.2f))); }
        } else if (a.walk.done()) {
            if (a.job > 0 && a.job < 9) { vote[i + 1] = a.job - 1; a.job = 0; a.wait = c.rng->range(4, 14); c.soundAt(SND_SELECT, a.walk.pos, 0.5f, 1.1f); }
            else if ((a.wait -= c.dt) < 0) {
                a.wait = c.rng->range(3, 9);
                const int k = c.rng->i(kVotes);
                const float off = c.rng->range(0, 6.28f), r = c.rng->range(0.3f, 1.0f);
                if (vote[i + 1] < 0 || c.rng->chance(0.25f)) { if (a.walk.route(m, m.marker("vote", k)->pos + vec3(std::sin(off) * r, 0, std::cos(off) * r))) a.job = k + 1; }
                else a.walk.route(m, openSpot(m, *c.rng));
            }
        }
        const vec3 look = xzDist(c.head, a.walk.pos) < 3.5f ? c.head : left < 6 ? m.marker("screen")->pos + Y * 9.0f : m.marker("screen")->pos;
        a.step(c, m, look);
    }
    if ((chatT -= c.dt) < 0) { chatT = c.rng->range(2.5f, 6); const int k = c.rng->i((int)bots.size()), l = c.rng->i(10); if (bots[k].sayT <= 0) bots[k].speak(lines[l], 3.5f); }
    for (int k = 10; k > 0; --k) if (before > k && left <= k && k <= 5) c.sound(SND_BEEP, 0.7f, 1.0f);
    if (before > 0 && left <= 0) {
        int best = 0;
        for (int k = 1; k < kVotes; ++k) if (votes(k) > votes(best) || (votes(k) == votes(best) && vote[0] == k)) best = k;
        chosen = best;
        flash = 1;
        c.shake = ending ? 0.8f : 0.2f;
        c.sound(SND_BOOM, ending ? 1.0f : 0.5f, ending == 2 ? 0.7f : 1.0f);
        for (size_t i = 0; i < 2; ++i) bots[i * 3].speak(over[ending], 4);
        c.banner(kPairs[chosen].name, kPairs[chosen].about, 5, kAmber);
    }
    if (left < -7.5f) { c.sound(SND_SPARKLE, 1, 0.7f); c.go = Z_WORLD0; }   // the game picks which of the two worlds is yours
    else if (t > 0.8f && through(*m.marker("back"), 1.7f, c.head)) { c.sound(SND_SPARKLE, 1, 1.1f); c.go = Z_NEXUS; }
}
void Stage::draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b) const {
    const vec3 eye = c.head, mid(kDeckMid, 0, kDeckMid);
    cosmos::SkyStyle sky;
    sky.gasA = {0.20f, 0.05f, 0.05f};
    sky.gasB = {0.06f, 0.05f, 0.16f};
    cosmos::sky(b, eye, c.time, sky);
    // ---- the match that is being decided up there
    const Pair& q = kPairs[shown];
    const float R = 62, gone = std::max(0.0f, -left), k = std::clamp(left / kWait, 0.0f, 1.0f);
    const float gap = left > 0 ? 6 + 105 * k : ending == 0 ? 6 + gone * gone * 4.0f : ending == 2 ? 0.0f : 6.0f;
    const vec3 c0 = mid + vec3(0, 172, -255);
    for (int e = -1; e <= 1; e += 2) {
        const vec3 p = c0 + vec3(e * (R + gap / 2), e * 9.0f, 0);
        if (left < 0 && (ending == 2 || (ending == 1 && e > 0))) {
            for (int i = 0; i < 26; ++i) {   // what is left of it
                Rng r((uint32_t)(i * 77 + e + 5));
                const vec3 d = r.unit();
                const float far = R * (0.4f + 0.7f * r.f()) * (0.3f + 1.2f * smooth01(gone / 5)), size = R * r.range(0.05f, 0.18f);
                const cosmos::Seen v = cosmos::seen(eye, p + d * far);
                b.rock(v.pos, vec3(size * v.k), r.next(), Mat(M_ROCK, vec3(0.45f, 0.3f, 0.25f), 0, 1, 0.35f * std::exp(-gone * 0.4f)), 1);
                if (i % 2) b.billboard(v.pos, eye, size * v.k * 4, D_SOFT, {1.0f, 0.4f, 0.1f}, 0.6f * std::exp(-gone * 0.4f), 3);
            }
            const cosmos::Seen v = cosmos::seen(eye, p);
            cosmos::blast(b, eye, v.pos, std::min(1.0f, gone / 4), R * 1.3f * v.k, {1.0f, 0.5f, 0.15f});
            continue;
        }
        cosmos::PlanetDraw d;
        d.pos = p;
        d.r = R;
        d.look = e < 0 ? q.a : q.b;
        d.which = e > 0;
        d.hurt = std::clamp((1 - k) * (ending == 0 ? 0.35f : 0.9f), 0.0f, 1.0f);
        d.spin = e * c.time * 0.01f;
        cosmos::planet(b, eye, c.time, d, sky.sun);
        if (left > 0) for (int i = 0; i < 3; ++i) {   // shots going over
            const float life = std::fmod(c.time * 0.22f + i * 0.37f + (e > 0 ? 0.2f : 0), 1.0f);
            const vec3 a0 = p - vec3(e * R * 0.92f, (i - 1) * R * 0.3f, -R * 0.3f), a1 = c0 + vec3(-e * (gap / 2 + R * 0.08f), (1 - i) * R * 0.3f, R * 0.3f);
            const vec3 w = glm::mix(a0, a1, life) + vec3(0, std::sin(life * 3.14f) * R * 0.25f, 0), w2 = glm::mix(a0, a1, std::max(0.0f, life - 0.09f)) + vec3(0, std::sin(std::max(0.0f, life - 0.09f) * 3.14f) * R * 0.25f, 0);
            const cosmos::Seen v = cosmos::seen(eye, w), v2 = cosmos::seen(eye, w2);
            cosmos::streak(b, eye, v2.pos, v.pos, 0.9f, e < 0 ? kBlue : kRed, 0.9f);
            if (life > 0.93f) b.billboard(v.pos, eye, 7 * (life - 0.9f) * 10, D_SOFT, kAmber, (1 - life) * 12, 3);
        }
    }
    if (left > 0 && k < 0.6f) { const cosmos::Seen v = cosmos::seen(eye, c0); b.billboard(v.pos, eye, 40 * (0.6f - k) * v.k * 6, D_SOFT, {1.0f, 0.42f, 0.12f}, 0.8f * (0.6f - k) * 1.6f, 3); }
    if (flash > 0.01f) { const cosmos::Seen v = cosmos::seen(eye, c0); b.billboard(v.pos, eye, 260 * flash, D_SOFT, ending ? vec3(1.0f, 0.75f, 0.5f) : vec3(0.6f, 0.85f, 1.0f), std::min(1.0f, flash * 1.2f), 3); }
    // ---- the screen
    {
        const Marker& w = *m.marker("screen");
        const vec3 p = w.pos + Z * 0.02f;
        const bool hot = left < 10 && left > 0;
        if (left > 0) {
            b.text("CURRENT INCURSION ENDS IN", p + Y * 1.58f, X, Y, 0.20f, kGrey, 1.2f);
            b.text(clockOf(left), p + Y * 1.02f, X, Y, 0.66f, hot && std::fmod(left, 1.0f) < 0.5f ? kRed : kAmber, 2.6f);
            b.text(std::string(q.name) + "   -   LIVE", p + Y * 0.44f, X, Y, 0.15f, vec3(1), 1.0f);
        } else {
            static const char* const ends[3] = {"BOTH WORLDS SAVED", "ONE WORLD LEFT", "BOTH WORLDS LOST"};
            b.text(ends[ending], p + Y * 1.42f, X, Y, 0.34f, ending == 0 ? kGreen : kRed, 2.2f);
            b.text("NEXT", p + Y * 0.98f, X, Y, 0.17f, kGrey, 1.0f);
            b.text(chosen >= 0 ? kPairs[chosen].name : "", p + Y * 0.60f, X, Y, 0.42f, kAmber, 2.4f);
        }
        b.box(p + Y * 0.20f, {4.2f, 0.012f, 0.004f}, Glow(kAmber, 2), 0);
        const int all = std::max(1, votes(0) + votes(1) + votes(2));
        for (int i = 0; i < kVotes; ++i) {
            const float y = -0.24f - i * 0.56f;
            const vec3 col = i == chosen ? kGreen : i == 0 ? kBlue : i == 1 ? vec3(1.0f, 0.5f, 0.3f) : kViolet;
            b.text(kPairs[i].name, p + vec3(-4.05f, y + 0.06f, 0), X, Y, 0.21f, col, 1.6f, 1);
            b.box(p + vec3(1.7f, y + 0.06f, 0), {2.0f, 0.15f, 0.003f}, Mat(M_PLAIN, col * 0.18f, 0, 1, 1.6f), 0);
            const float v = (float)votes(i) / all;
            if (v > 0) b.box(p + vec3(-0.3f + 2.0f * v, y + 0.06f, 0.004f), {2.0f * v, 0.15f, 0.003f}, Glow(col, 2.0f), 0);
            b.text(std::to_string(votes(i)), p + vec3(3.95f, y + 0.06f, 0), X, Y, 0.21f, vec3(1), 1.4f);
            if (vote[0] == i) b.text("YOU", p + vec3(1.7f, y + 0.06f, 0.012f), X, Y, 0.15f, vec3(1), 1.8f);
        }
        s.lights[0] = DynLight();
        s.lights[0].pos = p + vec3(0, -1.2f, 2.6f);
        s.lights[0].intensity = 1;
        s.lights[0].radius = 12;
        s.lights[0].color = (hot ? kRed : kAmber) * 2.4f;
    }
    // ---- the pads
    for (int i = 0; i < kVotes; ++i) {
        const vec3 p = m.marker("vote", i)->pos;
        const vec3 col = i == 0 ? kBlue : i == 1 ? vec3(1.0f, 0.5f, 0.3f) : kViolet;
        const bool mine = vote[0] == i;
        b.torus(p + Y * 0.03f, Y, 1.30f, mine ? 0.05f : 0.025f, 44, 5, Glow(col, mine ? 4.0f : 2.2f));
        b.decal(p + Y * 0.012f, Y, Z, 2.6f, 2.6f, D_SOFT, col, mine ? 0.9f : 0.45f, 3);
        for (int e = -1; e <= 1; e += 2) {
            cosmos::PlanetDraw d;
            const float a = c.time * 0.35f + i;
            d.pos = p + Y * (2.0f + 0.05f * std::sin(c.time + i)) + vec3(std::cos(a), 0.1f * e, std::sin(a)) * (0.42f * e);
            d.r = 0.32f;
            d.look = e < 0 ? kPairs[i].a : kPairs[i].b;
            d.which = e > 0;
            d.spin = c.time * 0.3f * e;
            d.detail = 3;
            d.halo = 0.9f;
            cosmos::planet(b, eye, c.time, d, glm::normalize(vec3(0.2f, 0.7f, 0.7f)));
        }
        sign(b, eye, p + Y * 2.62f, kPairs[i].name, 0.20f, col, 2.2f);
        sign(b, eye, p + Y * 2.45f, votes(i) == 1 ? "1 VOTE" : std::to_string(votes(i)) + " VOTES", 0.11f, vec3(1), 1.2f);
    }
    // ---- the way there and the way back
    if (left < 0) {
        cosmos::PortalDraw p;   // it opens in the middle of everybody
        p.pos = mid;
        p.r = 2.9f;
        p.lift = 2.3f;
        p.power = std::clamp((-left - 0.6f) / 1.8f, 0.0f, 1.0f);
        cosmos::portal(b, eye, c.time, p);
        s.lights[1] = DynLight();
        s.lights[1].pos = mid + Y * 2.2f;
        s.lights[1].intensity = 1;
        s.lights[1].radius = 14;
        s.lights[1].color = vec3(1.0f, 0.4f, 0.08f) * (6.0f * p.power);
    }
    {
        const Marker& k2 = *m.marker("back");
        cosmos::PortalDraw p;
        p.pos = k2.pos;
        p.n = -Z;
        p.r = 1.7f;
        p.lift = 1.36f;
        p.hot = {0.65f, 0.88f, 1.0f};
        p.cool = {0.08f, 0.42f, 1.0f};
        p.inside = {0.01f, 0.05f, 0.14f};
        p.sparks = 160;
        cosmos::portal(b, eye, c.time, p);
        ringSign(b, c, k2, 3.45f, "LOBBY", "back to Nexus Station", 0.28f, kBlue);
    }
    for (const Bot& a : bots) drawBot(a, c, s, b);
}
}  // namespace rift
