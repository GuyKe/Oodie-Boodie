#include "game_test.h"

#include <chrono>
#include <functional>
#include <cstdio>
#include <cstring>
#include <memory>

#include "audio/audio.h"
#include "audio/songs.h"
#include "game/chess.h"
#include "locomotion/arm_locomotion.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);
static int g_pass, g_fail;
static void check(bool ok, const std::string& what) { std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str()); ++(ok ? g_pass : g_fail); }

void Sim::step(int n, bool follow) {
    for (int i = 0; i < n; ++i) {
        in.look = lookRot(look);
        vec3 held;
        if (g.held(held)) { const vec3 d = held - in.head; in.head = held; if (follow) for (HandIn& h : in.hands) h.pos += d; }
        g.update(in);
        in.head += g.flight();
        for (HandIn& h : in.hands) h.pos += g.flight();
        for (GameEvent& e : g.takeEvents()) {
            if (e.type == GameEvent::Teleport) { in.head = e.pos + vec3(0, 0.75f, 0); restHands(); }
            seen.push_back(e);
        }
    }
}
void Sim::click(const char* name, float x, float y) {
    const Marker* k = g.map().marker(name);
    if (!k) return;
    const vec3 n(std::sin(k->yaw), 0, std::cos(k->yaw)), r(std::cos(k->yaw), 0, -std::sin(k->yaw));
    const vec3 target = k->pos + r * x + Y * y;
    in.head = k->pos + n * 1.6f;
    look = -n;
    restHands();
    // aim: the pointing direction of a hand is rot * (0, -0.35, -1)
    const vec3 from = target + n * 1.0f, d = -n;
    in.hands[1].pos = from;
    in.hands[1].rot = glm::normalize(glm::quat_cast(glm::mat3(lookRot(-d))) * glm::angleAxis(std::atan(0.35f), vec3(1, 0, 0)));
    in.hands[1].trigger = 0;
    step(2);
    in.hands[1].trigger = 1;
    step(1);
    in.hands[1].trigger = 0;
    step(1);
}

void Sim::tapWatch() {
    in.hands[1].pos = g.watchPos() + Y * 0.3f;
    step(2);
    in.hands[1].pos = g.watchPos();
    step(2);
    in.hands[1].pos = g.watchPos() + Y * 0.3f;
    step(2);
}
void Sim::press(float u, float v) {
    const vec3 target = g.hobsPoint(u, v), from = in.head + (target - in.head) * 0.35f - vec3(0, 0.05f, 0);
    const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), d = glm::normalize(target - from);   // a hand points along rot * a
    in.hands[1].pos = from;
    const vec3 axis = glm::cross(a, d);
    in.hands[1].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, d), -1.0f, 1.0f)), glm::length(axis) > 1e-4f ? glm::normalize(axis) : Y);
    in.hands[1].trigger = 0;
    step(2);
    in.hands[1].trigger = 1;
    step(2);
    in.hands[1].trigger = 0;
    step(2);
}

// ------------------------------------------------------------------------------------------------ Planets Collide
static void testPlanets() {
    std::printf("Planets Collide\n");
    using namespace planets;
    for (int k = 0; k < kMissions; ++k) {   // the physics on its own
        const Mission& m = kMission[k];
        Pair p;
        p.start(m, vec3(0, 500, 0));
        float t = 0;
        while (t < m.time * 3 && glm::length(p.b[0].pos - p.b[1].pos) > p.b[0].r + p.b[1].r) { p.step(0.1f); t += 0.1f; }
        check(t > m.time * 0.6f && t < m.time * 1.3f, std::string(m.name) + ": left alone they meet after " + std::to_string((int)t) + " s");
        // the training a player should have by then is enough to move one aside, with a share of the clock to spare
        const int lv = k == 0 ? 0 : std::min(k, kMaxLevel);
        Pair q;
        q.start(m, vec3(0, 500, 0));
        const vec3 side = glm::normalize(glm::cross(q.b[1].pos - q.b[0].pos, vec3(0, 1, 0)));
        float pushed = 0;
        while (pushed < m.time * 0.6f && q.miss(m.time * 4) <= 0.12f * m.radius) { for (int i = 0; i < 25; ++i) { q.b[0].vel += side * pushAccel(m.radius, strength(lv, HERO_NONE)) * 1.3f * 0.02f; q.step(0.02f); } pushed += 0.5f; }
        check(pushed < m.time * 0.6f, std::string(m.name) + ": " + std::to_string((int)pushed) + " s of pushing at strength " + std::to_string(lv) + " makes them miss");
    }
    {
        Save v;
        Sim s(61, v, true);
        s.g.travel(Z_PLANETS);
        s.step(90 * 3);
        check(s.g.zone() == Z_PLANETS && !s.g.flying() && !s.g.danger() && s.g.ambient().bodies().empty(), "you arrive on the rooftop, on your feet");
        s.in.head = vec3(kSize / 2, 0.8f, kSize / 2);
        s.restHands();
        const glm::quat up = glm::angleAxis(1.5708f + 0.3367f, vec3(1, 0, 0));   // the right hand to the sky
        s.in.hands[1].rot = up;
        const float y = s.in.head.y;
        auto clickA = [&] { s.in.a = true; s.step(3); s.in.a = false; };
        clickA();
        s.step(90 * 3);
        check(s.g.flying() && s.in.head.y > y + 40, "one click of A and you are away: " + std::to_string((int)s.in.head.y) + " m up");
        clickA();
        const vec3 at = s.in.head;
        s.step(90 * 3);
        check(s.g.flying() && glm::length(s.g.pc().vel) < 1 && glm::length(s.in.head - at) < 25, "click again and you hang there");
        s.in.hands[1].rot = glm::angleAxis(-1.5708f + 0.3367f, vec3(1, 0, 0));   // down at the roof
        clickA();
        s.step(90 * 8);
        check(!s.g.flying(), "point at the roof and you land");
        s.g.planetsStart(0);
        Game::Pc& p = s.g.pc();
        check(p.state == Game::Pc::RUN && p.miss <= 0 && p.wait > 3, "the tutorial's moons are on a collision course, and wait for you");
        // go to one and shove it sideways, away from the other
        const vec3 across = glm::normalize(p.pair.b[1].pos - p.pair.b[0].pos);
        int frames = 0;
        while (p.state == Game::Pc::RUN && frames < 90 * 100) {
            const bool enough = p.miss > 0.25f * p.pair.b[0].r;
            const vec3 aside = glm::normalize(glm::cross(across, Y));
            const vec3 to = p.pair.b[0].pos - aside * (p.pair.b[0].r + (enough ? 8.0f : 0.6f));
            s.g.pc().flying = true;
            s.in.head = to;
            for (int h = 0; h < 2; ++h) { s.in.hands[h].pos = to + aside * (enough ? 0.0f : 0.45f) + vec3(0, -0.2f, h ? 0.2f : -0.2f); s.in.hands[h].squeeze = enough ? 0.0f : 1.0f; }
            s.step(1);
            ++frames;
        }
        check(p.state == Game::Pc::WON && p.broken < 0 && s.g.save().pcDone == 1 && s.g.save().coins == kMission[0].reward, "pushing wins it: " + std::to_string(frames / 90) + " s, paid");
        s.g.pc().flying = false;
        s.in.head = vec3(kSize / 2 + 10.0f, 0.9f, kSize / 2);
        s.restHands();
        s.step(2);
        check(s.g.flying(), "over the rail you hover instead of walking on air");
        // and breaking one
        s.g.planetsStart(0);
        frames = 0;
        const int coins = s.g.save().coins;
        while (p.state == Game::Pc::RUN && frames < 90 * 60) {
            const vec3 d = glm::normalize(vec3(0, 0, 1)), surf = p.pair.b[1].pos + d * p.pair.b[1].r;
            s.g.pc().flying = true;
            s.in.head = surf + d * 0.7f;
            const float phase = (float)(frames % 30) / 30.0f;
            for (int h = 0; h < 2; ++h) { s.in.hands[h].squeeze = 0; s.in.hands[h].pos = s.in.head - d * (h ? 0.1f : (phase < 0.2f ? phase / 0.2f * 0.6f : 0.6f - (phase - 0.2f) * 0.75f)) + vec3(h ? 0.25f : -0.25f, -0.2f, 0); }
            s.step(1);
            ++frames;
        }
        check(p.state == Game::Pc::WON && p.broken == 1 && s.g.save().coins > coins, "punching it to pieces wins too: " + std::to_string(frames / 90) + " s");
        s.g.planetsStart(1);
        p.wait = 0;
        for (HandIn& h : s.in.hands) h.squeeze = 0;
        s.in.head = vec3(kSize / 2, 200, kSize / 2);
        s.restHands();
        s.step(90 * 130);
        check(p.state == Game::Pc::LOST && s.g.save().pcDone == 1, "leave them and they collide");
        // home again, and down
        s.g.pc().flying = true;
        s.in.head = vec3(kSize / 2, 2.0f, kSize / 2);
        s.restHands();
        s.step(30);
        check(!s.g.flying(), "land on the roof and you are walking again");
        s.tapWatch();
        s.step(90 * 4);
        check(s.g.hobsOpen() && s.g.hobsPage() == Game::HOBS_GAMES, "the watch works there too");
        s.press(-0.94f, 0.095f);
        s.press(-0.19f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_HUB, "and takes you back to the lobby");
        s.tapWatch();
        s.step(90 * 4);
        s.press(-0.47f, 0.095f);
        check(s.g.hobsGame() == 1 && s.g.hobsPage() == Game::HOBS_GAME, "the second card is Planets Collide");
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_PLANETS, "PLAY goes there");
        SceneFrame f;
        MeshData d;
        f.eye[0] = f.eye[1] = s.in.head;
        f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
        s.g.planetsStart(4);
        s.g.picture(f, d);
        check(d.v.size() > 5000 && d.v.size() < 60000 && (int)f.chars.size() <= kMaxChars, "the sky's worlds: " + std::to_string(d.v.size()) + " vertices");
    }
    {
        Save v;
        v.pcDone = 2; v.pcSpeed = 3; v.pcStrength = 4; v.pcPower = 4;
        v.clean();
        check(v.pcPower == 0 && v.pcSpeed == 3, "a power not yet earned is taken off");
        check(topSpeed(3, HERO_COMET) > topSpeed(3, HERO_NONE) && strength(2, HERO_TITAN) > strength(2, HERO_NONE) && strength(5, HERO_NONE) > strength(0, HERO_NONE), "training and heroes make you faster and stronger");
    }
}

// ------------------------------------------------------------------------------------------------ the H.O.B.S. room
static void testHobs() {
    std::printf("H.O.B.S.\n");
    {
        Sim s(60, {}, true);
        check(s.g.zone() == Z_HUB && !s.g.danger() && s.g.items().list.empty(), "a new player arrives in the H.O.B.S. room");
        s.step(90 * 3);
        check(s.g.titleLeft() >= Game::kTitleTime && !s.g.hobsOpen(), "the title waits, and the screen is off");
        SceneFrame f;
        MeshData d;
        f.eye[0] = f.eye[1] = s.in.head;
        f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
        s.g.picture(f, d);
        check(f.chars.size() == 5 && s.g.ambient().bodies().empty() && d.v.size() > 3000 && d.v.size() < 90000, "the room's holograms and suits: " + std::to_string(d.v.size()) + " vertices");
        s.tapWatch();
        check(s.g.hobsOpen() && s.g.hobsBooting(), "a tap on the watch starts H.O.B.S.");
        s.step(90 * 4);
        check(!s.g.hobsBooting() && s.g.hobsPage() == Game::HOBS_GAMES, "it boots into the games");
        s.press(-0.94f, 0.095f);
        check(s.g.hobsPage() == Game::HOBS_GAME, "the facility's picture opens its page");
        s.press(-0.70f, -0.405f);
        check(s.g.hobsPage() == Game::HOBS_GAMES, "and back");
        s.tapWatch();
        check(!s.g.hobsOpen(), "a second tap puts it away");
        s.tapWatch();
        s.step(90);
        check(s.g.hobsOpen() && !s.g.hobsBooting(), "it is quicker the second time");
        s.press(-0.94f, 0.095f);
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_FACILITY && !s.g.hobsOpen() && !s.g.items().list.empty(), "PLAY goes to the facility");
        check(s.g.titleLeft() > 8 && s.g.titleLeft() < Game::kTitleTime, "where the title plays");
        const Map& m = s.g.map(0);
        check(xzDist(s.in.head, m.marker("spawn")->pos) < 0.5f, "at the usual starting place");
        s.tapWatch();
        s.step(90 * 2);
        check(s.g.hobsOpen(), "the watch works in the safe zone");
        s.press(-0.94f, 0.095f);
        s.press(-0.19f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_HUB, "and leads back to the lobby");
    }
    {   // the second and third page: every one of the sixteen, from its card
        Sim s(62, {}, true);
        s.step(30);
        int came = 0, stood = 0, home = 0;
        for (int k = 0; k < arcade::kMore; ++k) {
            s.tapWatch();
            s.step(90 * 4);
            const int leaf = 1 + k / 9, i = k % 9, second = leaf == 1 ? 4 : 2;
            for (int n = 0; n < leaf && s.g.hobsLeaf() != leaf; ++n) { s.press(1.08f, -0.295f); s.step(10); }
            s.press(i < 5 ? -0.94f + 0.47f * i : (i - 5 - (second - 1) / 2.0f) * 0.47f, i < 5 ? 0.095f : -0.30f);
            s.press(0.54f, -0.405f);
            s.step(90 * 3);
            const bool there = s.g.zone() == Z_MORE0 + k;
            came += there;
            if (!there) { std::printf("    card %d led to zone %d\n", k, s.g.zone()); s.g.travel(Z_HUB); s.step(60); continue; }
            stood += s.g.map().nav.walkable(flat(s.in.head)) && s.in.head.y > 0.2f && s.in.head.y < 2.5f;
            s.tapWatch();
            s.step(90 * 2);
            for (int n = 0; n < 3 && s.g.hobsLeaf() != leaf; ++n) { s.press(1.08f, -0.295f); s.step(10); }
            s.press(i < 5 ? -0.94f + 0.47f * i : (i - 5 - (second - 1) / 2.0f) * 0.47f, i < 5 ? 0.095f : -0.30f);
            s.press(-0.19f, -0.405f);
            if (s.g.zone() != Z_HUB) { s.step(90); }
            home += s.g.zone() == Z_HUB;
            if (s.g.zone() != Z_HUB) { std::printf("    no way home from %d\n", k); s.g.travel(Z_HUB); s.step(60); }
        }
        check(came == arcade::kMore, "every new card starts its own game");
        check(stood == arcade::kMore, "with room to stand");
        check(home == arcade::kMore, "and the watch leads home from each");
    }
    {
        Sim s(61, {}, true);
        s.g.travel(Z_FACILITY);
        s.step(90 * 2);
        s.g.setHusk(false);
        s.go({30, 0.6f, 54});
        s.step(5);
        s.tapWatch();
        check(!s.g.hobsOpen(), "not in the danger zone");
    }
    {   // your ape, without going in
        Save v;
        v.coins = 3000;
        Sim s(62, v, true);
        s.tapWatch();
        s.step(90 * 4);
        s.press(-0.20f, 0.34f);
        check(s.g.hobsPage() == Game::HOBS_AVATAR, "the avatar page");
        s.press(0.035f, 0.215f);
        check(s.g.save().hat == 1 && s.g.save().coins == 3000 - kHatShop[1].cost, "a hat is bought and worn");
        s.press(0.19f, -0.085f);
        check(s.g.save().fur == 1, "and fur");
        s.press(0.84f, -0.19f);
        s.press(0.23f, -0.19f);
        check(s.g.save().monster == 1, "and a monster");
        s.press(-0.22f, -0.295f);
        check(s.g.save().buddy && s.g.save().buddyOn, "and the plushie");
        SceneFrame f;
        MeshData d;
        f.eye[0] = f.eye[1] = s.in.head;
        f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
        s.g.picture(f, d);
        check(f.chars.size() >= 2 && d.v.size() > 1000 && d.v.size() < 140000, "you can see yourself while you choose");
        s.press(0.20f, 0.34f);
        s.press(-0.30f, 0.17f);
        check(s.g.save().music < Save().music - 0.05f, "settings change");
        s.press(0.91f, 0.48f);
        check(!s.g.hobsOpen(), "X closes it");
    }
}

// ------------------------------------------------------------------------------------------------ maps
static void testMaps() {
    std::printf("Maps\n");
    const auto t0 = std::chrono::steady_clock::now();
    static Sim s;
    size_t verts = 0, tris = 0;
    for (int z = 0; z < Z_COUNT; ++z) { verts += s.g.map(z).mesh.v.size(); tris += s.g.map(z).triangles(); }
    std::printf("    %d maps in %.1f s: %zu vertices, %zu triangles\n", (int)Z_COUNT, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), verts, tris);
    for (int z = 0; z < Z_COUNT; ++z) {
        const Map& m = s.g.map(z);
        const std::string n = m.name + ": ";
        check(m.lightFits && !m.light.col.empty(), n + "baked light fits the map");
        int bad = 0, cut = 0;
        const vec3 hub = m.nav.nearest(m.marker("spawn") ? m.marker("spawn")->pos : m.rooms[0].r.mid());
        std::string names;
        for (size_t r = 0; r < m.rooms.size(); ++r) {
            Rng g(5);
            const vec3 p = m.nav.random(g, (int)r);
            if (m.roomAt(p + Y * 0.5f) != (int)r) ++bad;
            const bool blast = z == 0 && !m.rooms[r].safe;   // the airlock doors are shut in the static map
            const vec3 from = blast ? m.nav.nearest({50, 0, 54}) : hub;
            if (m.rooms[r].s.ceiling != CEIL_SKY && !m.nav.connected(from, p)) { ++cut; names += " " + m.rooms[r].name; }   // a room under the sky is only looked at
        }
        check(bad == 0, n + "every room has walkable floor");
        const bool outdoors = m.rooms[0].s.ceiling == CEIL_SKY;   // the rooftop: you fly, so there is nothing to seal
        if (!outdoors) check(cut == 0, n + "every room can be reached" + names);
        // every door can be walked through
        int shut = 0;
        std::string where;
        for (const Door& d : m.doors) {
            const vec3 o = d.alongX ? vec3(0, 0, 0.9f) : vec3(0.9f, 0, 0);
            CastHit h;
            if (m.bakeWorld.sphereCast(d.pos + o + Y * 0.6f, 0.15f, -glm::normalize(o), 1.8f, h)) { ++shut; where += " (" + std::to_string((int)d.pos.x) + "," + std::to_string((int)d.pos.z) + ")"; }
        }
        check(shut == 0, n + "nothing stands in a doorway" + where);
        // sealed: rays from the middle of every room, in every direction, end on something
        int leak = 0;
        Rng g(11);
        for (const Room& R : m.rooms) for (int k = 0; k < 90; ++k) { CastHit h; vec3 p = R.r.mid(); p.y = R.h - 0.45f; const vec3 d = g.unit(); if (m.bakeWorld.raycast(p, d, 200, h)) continue; bool sky = false; for (float q = 0; q < 30 && !sky; q += 0.2f) { const int at = m.roomAt(p + d * q); sky = at >= 0 && m.rooms[at].s.ceiling == CEIL_SKY; } leak += !sky; }
        if (!outdoors) check(leak == 0, n + "no holes to fall out of (" + std::to_string(leak) + " rays escaped)");
        std::printf("        %zu triangles, %zu rooms, %zu lamps, %zu loot spots, %zu markers\n", m.triangles(), m.rooms.size(), m.lamps.size(), m.loot.size(), m.markers.size());
    }
    const Map& f = s.g.map(0);
    int inside = 0, high = 0;
    for (const LootSpot& l : f.loot) { if (f.roomAt(l.pos) < 0) ++inside; high += l.tier >= 2; }
    check(inside == 0, "loot lies inside rooms");
    check(f.loot.size() > 120 && high > 15, "plenty of loot (" + std::to_string(f.loot.size()) + " spots, " + std::to_string(high) + " rich)");
    for (const char* k : {"spawn", "hat", "fur", "wardrobe", "monsters", "computer", "sell", "sellboard", "plush", "btm", "husk", "mission", "gear", "power"}) check(f.marker(k) != nullptr, std::string("facility has: ") + k);
    for (const char* k : {"spawn", "vote", "timer", "home", "homepanel"}) check(s.g.map(1).marker(k) != nullptr, std::string("lobby has: ") + k);
    check(s.g.map(1).markerCount("vote") == btm::kMaps, "three vote pads");
    // items settle on something
    s.step(400);
    int fell = 0;
    for (const Item& i : s.g.items().list) fell += i.pos.y < 0 || f.roomAt(i.pos) < 0;
    check(fell == 0, "loot comes to rest in the map");
    // the arms really carry you: pull yourself through the atrium with the real locomotion and the real collision
    CollisionWorld w;
    w.setMesh(f.b.cpos, f.b.cidx);
    ArmLocomotion loco(&w);
    vec3 head(0, 1.2f, 0), hand[2] = {{-0.25f, 0.9f, -0.3f}, {0.25f, 0.9f, -0.3f}};
    loco.reset(head, hand, f.marker("spawn")->pos);
    const vec3 start = loco.headWorld();
    for (int c = 0; c < 6; ++c) for (int i = 0; i < 60; ++i) { const float k = i / 60.0f; for (int h = 0; h < 2; ++h) hand[h] = {h ? 0.25f : -0.25f, 1.2f - (k < 0.5f ? 0.85f : 0.3f), -0.45f + (k < 0.5f ? k * 1.4f : (1 - k) * 1.4f)}; loco.update(1 / 90.0f, head, hand); }
    check(xzDist(loco.headWorld(), start) > 1.0f && loco.headWorld().y > 0.2f, "arm locomotion moves you on the new floor (" + std::to_string(xzDist(loco.headWorld(), start)) + " m)");
}

// ------------------------------------------------------------------------------------------------ the Husk
static void testHusk() {
    std::printf("The Husk\n");
    {
        Sim s(3);
        const Map& m = s.g.map();
        Husk& k = s.g.husk();
        k.walk.pos = {20, 0, 54};
        k.state = Husk::WANDER;
        k.anger = 0;
        check(!k.hear(m, {50, 0.5f, 54}, 10), "a quiet sound far away is not heard");
        check(k.hear(m, {27, 0.5f, 54}, 12), "a loud sound nearby is heard");
        check(k.state == Husk::HUNT, "close and loud: it hunts at once");
        check(!k.hear(m, {50, 0.5f, 66}, 90), "it never hears into the safe zone");
        float close = 99;
        for (int i = 0; i < 90 * 6; ++i) { s.step(); close = std::min(close, xzDist(k.walk.pos, {27, 0, 54})); }
        check(close < 1.2f, "it goes to where the sound was");
        // silence: it loses interest
        for (int i = 0; i < 90 * 20 && k.state != Husk::WANDER; ++i) s.step();
        check(k.state == Husk::WANDER, "in silence it gives up and wanders off");
        const vec3 a = k.walk.pos;
        float far = 0;
        bool safe = false;
        for (int i = 0; i < 90 * 40; ++i) { s.step(); far = std::max(far, xzDist(a, k.walk.pos)); const int r = m.roomAt(k.walk.pos + Y * 0.5f); safe |= r >= 0 && m.rooms[r].safe; }
        check(far > 4, "it wanders");
        check(!safe, "it never enters the safe zone");
    }
    {
        Sim s(4);
        const Map& m = s.g.map();
        Husk& k = s.g.husk();
        // it is blind: standing still in front of it does nothing until it touches
        s.look = {1, 0, 0};
        s.go({24, 0.5f, 54});
        k.walk.pos = {29, 0, 54};
        k.walk.yaw = -1.57f;
        k.walk.path.clear();
        k.state = Husk::SEARCH;
        const Husk::State before = k.state;
        s.step(60);
        check(k.state == before && !s.g.caught(), "it does not see a quiet ape five metres away");
        // a real slap makes noise through the hands
        for (int i = 0; i < 12; ++i) { s.in.hands[0].pos.y -= 0.035f; s.in.touch[0] = false; s.step(); }
        s.in.touch[0] = true;
        s.step();
        check(k.state == Husk::HUNT, "slapping the floor gives you away");
        s.in.touch[0] = false;
        // grab, lift, stare, tilt, throw, dead
        s.g.pack() = {L_GOLD, L_DIAMOND};
        k.walk.pos = {25.0f, 0, 54};
        s.step(3);
        check(s.g.caught(), "touching it is fatal");
        const float y0 = s.in.head.y;
        float top = 0, maxRoll = 0, moved = 0;
        bool saw = false, inside = true;
        vec3 face(0);
        for (int i = 0; i < 90 * 9 && s.g.caught(); ++i) {
            const vec3 b = s.in.head;
            s.step();
            if (!s.g.caught()) break;
            top = std::max(top, s.in.head.y);
            const float T = k.scareT;
            const glm::mat4& hd = k.pose.world[Rig::get(MODEL_HUSK).head()];
            if (T > 2.4f && T < 3.4f) { maxRoll = std::max(maxRoll, std::fabs(hd[0].y) / Husk::kScale); face = vec3(hd[3]); const vec3 to = glm::normalize(s.in.head - face); saw |= glm::dot(to, glm::normalize(vec3(hd[2]))) > 0.9f; }
            if (T > Husk::kWind && T < Husk::kThrow) moved += glm::length(s.in.head - b);
            inside &= m.roomAt(s.in.head) >= 0;
        }
        check(top > y0 + 0.8f, "it lifts you into the air (" + std::to_string(top - y0) + " m)");
        check(saw, "it looks you in the face");
        check(maxRoll > 0.3f, "it tilts its head (" + std::to_string(glm::degrees(std::asin(std::min(1.0f, maxRoll)))) + " degrees)");
        check(moved > 1.0f, "it throws you (" + std::to_string(moved) + " m)");
        check(inside, "you stay inside the building");
        check(!s.g.caught() && !s.g.danger() && s.g.pack().empty() && s.g.save().deaths == 1, "you wake up in the safe zone without your loot");
        check(s.saw(GameEvent::Sfx, SND_SHRIEK) && s.saw(GameEvent::Sfx, SND_THUD), "with sound");
        check(s.g.husk().state != Husk::SCARE && xzDist(s.g.husk().walk.pos, s.in.head) > 15, "the Husk is far away again");
    }
    {   // grabbed everywhere: never through a wall
        Sim s(9);
        const Map& m = s.g.map();
        Rng r(21);
        int out = 0, n = 0;
        for (int i = 0; i < 60; ++i) {
            const vec3 p = m.nav.random(r);
            if (m.rooms[std::max(0, m.roomAt(p + Y * 0.5f))].safe) continue;
            ++n;
            Husk k;
            std::vector<GameEvent> ev;
            const float a = r.range(0, 6.28f);
            k.walk.pos = p;
            k.startScare(m, p + Y * r.range(0.35f, 1.2f), {std::sin(a), 0, std::cos(a)}, ev);
            while (!k.scareDone) { k.updateScare(1 / 45.0f, m, r, {0, 0, 1}, false, ev); if (m.roomAt(k.hold) < 0) { ++out; break; } }
        }
        check(out == 0, "the kill works in " + std::to_string(n) + " random places");
    }
    {   // the body and the loot stay where the player died
        Sim s(14);
        s.look = {1, 0, 0};
        s.go({24, 0.5f, 54});
        s.g.pack() = {L_GOLD, L_RUBY};
        s.g.husk().walk.pos = {24.6f, 0, 54};
        vec3 w(0);
        for (int i = 0; i < 90 * 9; ++i) { s.step(); if (s.g.caught()) w = s.g.husk().wallPoint; else if (i > 20) break; }
        size_t bodies = s.g.gore().pieces.size();
        s.step(200);
        int gold = 0, ruby = 0;
        for (const Item& it : s.g.items().list) if (it.spot == -1 && xzDist(it.pos, w) < 3) { gold += it.type == L_GOLD; ruby += it.type == L_RUBY; }
        check(bodies >= 2 && xzDist(s.g.gore().pieces[0].pos, w) < 2.5f, "your body lies where the Husk threw you");
        check(gold == 1 && ruby == 1, "and what you carried lies next to it");
        check(s.g.gore().stains() > 20, "with blood up the wall");
        for (int i = 0; i < 400; ++i) s.step();
        bool ok = true;
        for (const Piece& q : s.g.gore().pieces) ok &= std::isfinite(q.pos.x) && q.pos.y > -0.1f && q.pos.y < 1.2f && std::fabs(glm::length(q.rot) - 1) < 1e-2f;
        check(ok, "it comes to rest on the floor");
    }
    {   // the alarm clock: wound up in the hand, rings where it lands
        Sim s(15);
        s.go({40, 0.5f, 54});
        s.g.husk().walk.pos = {52, 0, 54};
        s.g.husk().state = Husk::WANDER;
        Item it;
        it.type = L_ALARM;
        it.pos = s.in.hands[1].pos;
        s.g.items().list.push_back(it);
        s.in.hands[1].squeeze = 1;
        s.step(2);
        check(s.g.handItem(1) >= 0, "an alarm clock can be picked up");
        s.in.hands[1].trigger = 1;
        s.step(2);
        s.in.hands[1].trigger = 0;
        int k = s.g.handItem(1);
        check(k >= 0 && s.g.items().list[k].ring > kRing, "the trigger winds it up");
        s.in.hands[1].squeeze = 0;
        s.step(2);
        for (Item& q : s.g.items().list) if (q.type == L_ALARM && q.ring > 0) { q.pos = {58, 1.0f, 54}; q.vel = vec3(0); q.rest = false; }
        s.step((int)(kFuse * 90) + 60);
        check(s.g.husk().state != Husk::WANDER && s.saw(GameEvent::Sfx, SND_BELL), "it rings and the Husk comes for it");
        for (int i = 0; i < 90 * 11 && !s.g.caught(); ++i) s.step();
        int left = 0;
        for (const Item& q : s.g.items().list) left += q.ring > 0;
        check(left == 0, "then it is broken");
    }
    {   // the heart in the nest is worth a lot and will not be quiet
        Sim s(16);
        const Marker* n = s.g.map().marker("heart");
        int k = -1;
        for (size_t i = 0; i < s.g.items().list.size(); ++i) if (s.g.items().list[i].type == L_HEART) k = (int)i;
        check(n && k >= 0 && glm::length(s.g.items().list[k].pos - n->pos) < 0.5f, "a beating heart lies in the nest");
        s.go({40, 0.5f, 54});
        s.g.pack() = {L_HEART};
        s.g.husk().walk.pos = {45, 0, 54};
        s.g.husk().walk.path.clear();
        s.g.husk().state = Husk::WANDER;
        s.seen.clear();
        for (int i = 0; i < 100 && s.g.husk().state == Husk::WANDER; ++i) s.step();
        check(s.g.husk().state != Husk::WANDER, "its beat gives you away when the Husk is near");
    }
    {   // thrown rocks are a decoy
        Sim s(5);
        const Map& m = s.g.map();
        s.go({40, 0.5f, 54});
        s.g.husk().walk.pos = {52, 0, 54};
        s.g.husk().state = Husk::WANDER;
        Item it;
        it.type = L_ROCK;
        it.pos = {58, 1.5f, 54};
        it.vel = {4, 0, 0};
        it.rest = false;
        it.thrown = true;
        s.g.items().list.push_back(it);
        for (int i = 0; i < 100 && s.g.husk().state == Husk::WANDER; ++i) s.step();
        const vec3 h = s.g.husk().walk.pos;
        s.step(200);
        check(s.g.husk().state != Husk::WANDER && s.g.husk().walk.pos.x > h.x + 1, "a thrown rock lures it away");
        (void)m;
    }
}

// ------------------------------------------------------------------------------------------------ Be the Monster
static void lobby(Sim& s) { s.click("btm", 0, -0.08f); for (int i = 0; i < 200 && s.g.zone() != Z_LOBBY; ++i) s.step(); }
static void toRound(Sim& s, int monster) {
    lobby(s);
    Match& m = s.g.match();
    m.timer = 0.01f;
    s.step(2);
    m.monster = monster;
    m.timer = 0.01f;
    for (int i = 0; i < 300 && s.g.zone() == Z_LOBBY; ++i) s.step();
    for (int i = 0; i < 90 && s.g.travelling(); ++i) s.step();
}
static void testDens() {
    Sim s(15);
    lobby(s);
    const Map& m = s.g.map();
    check(m.markerCount("beast") == btm::kDens && m.markerCount("beastpanel") == btm::kDens, "each monster has a statue and a panel");
    s.g.save().coins = 1000;
    const vec3 spawn = m.marker("spawn")->pos;
    bool rooms = true, walk = true;
    for (int i = 0; i < btm::kDens; ++i) {
        const vec3 at = m.marker("beast", i)->pos;
        const int room = m.roomAt({at.x, 0.5f, at.z});
        rooms &= room >= 0 && m.rooms[room].name == btm::kDenNames[i];
        walk &= m.nav.connected(spawn, m.nav.nearest({at.x, 0, at.z - 1.8f}));
    }
    check(rooms, "each in its own room");
    check(walk, "that you can walk into");
    auto grab = [&](int i) {
        const vec3 at = s.g.map().marker("beast", i)->pos;
        s.go({at.x, 0.6f, at.z - 1.5f});
        s.step(2);
        s.in.hands[1].pos = at + vec3(0, 0.7f, -0.5f);
        s.in.hands[1].squeeze = 1;
        s.step(3);
        s.in.hands[1].squeeze = 0;
        s.step(2);
    };
    grab(1);
    check(s.g.save().monster == 0 && s.g.save().coins == 1000, "grabbing one you do not own buys nothing");
    grab(2);
    check(s.g.save().monster == kNeedle && s.g.wearingMonster(), "grab a statue to equip it, and try it on in its room");
    s.go({spawn.x, 0.6f, spawn.z});
    s.step(2);
    check(!s.g.wearingMonster(), "back in the hall you are an ape again");
    s.go({3.5f, 0.6f, 19.2f});
    s.click("beastpanel", 0, 0.30f);
    check(s.g.save().monster == 0, "and the panels equip too");
}
static void testSandbox() {
    Sim s(17);
    s.g.save().coins = 7;
    s.click("btm", 0, -0.37f);
    for (int i = 0; i < 300 && s.g.zone() != Z_SANDBOX; ++i) s.step();
    for (int i = 0; i < 90 && s.g.travelling(); ++i) s.step();
    Match& m = s.g.match();
    check(s.g.zone() == Z_SANDBOX && m.sandbox && m.playerMonster() && s.g.wearingMonster(), "SANDBOX takes you to the test hall as a monster");
    check((int)m.apes.size() == kSeats && m.alive() == kSeats - 1, "with dummies to kill");
    bool free = true;
    for (int i = 0; i < kMonsters; ++i) {
        s.click("sandpanel", (i / 3 - 1) * 0.77f, 0.42f - (i % 3) * 0.25f);
        free &= m.sandPick == i && m.beast == monsterModel(i);
    }
    check(free && s.g.save().coins == 7 && s.g.save().monster == 0 && s.g.save().monsters == (1u | 1u << kNeedle), "every monster is free, and nothing is bought");
    s.click("sandpanel", -0.55f, -0.40f);
    check(!m.dummiesWalk, "the dummies can be told to stand still");
    // stab one with the needle
    const Rig& rig = Rig::get(MODEL_PLAYER);
    Ape& a = m.apes[1];
    const vec3 p = a.walk.pos;
    s.go(p + vec3(0, 0.9f, 1.0f));
    s.step(3);
    const vec3 chest = rig.point(a.pose, rig.chest());
    s.in.hands[1].pos = chest + vec3(0, 0, 0.5f);
    s.step(3);
    for (int i = 0; i < 9 && a.alive; ++i) { s.in.hands[1].pos.z -= 0.07f; s.step(); }
    check(!a.alive && m.apes[0].kills == 1, "a dummy dies like anyone else");
    s.step(90 * 6);
    check(a.alive && a.parts == PART_ALL && glm::length(flat(a.walk.pos - p)) < 0.3f, "and is stood up again");
    check(m.state == Match::ROUND && s.g.save().coins == 7 && s.g.save().kills == 0 && s.g.save().rounds == 0, "it never ends, and counts for nothing");
    s.click("homepanel", 0, -0.08f);
    for (int i = 0; i < 300 && s.g.zone() != Z_FACILITY; ++i) s.step();
    check(s.g.zone() == Z_FACILITY && !m.active && !m.sandbox && !s.g.wearingMonster(), "REGULAR leads back");
    for (int i = 0; i < 90 && s.g.travelling(); ++i) s.step();
    lobby(s);
    check(m.active && !m.sandbox && m.state == Match::LOBBY, "and Be the Monster starts clean afterwards");
}
static void testNeedle() {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    check(Rig::get(MODEL_NEEDLE).needle() > 0.2f && Rig::get(MODEL_NEEDLE).needle() < 0.9f, "the needle arm has its point (" + std::to_string(Rig::get(MODEL_NEEDLE).needle()) + " m)");
    {   // yours: stab with the right hand
        Sim s(12);
        s.g.save().monsters |= 1u << kNeedle;
        s.g.save().monster = kNeedle;
        toRound(s, 0);
        Match& m = s.g.match();
        check(m.beast == MODEL_NEEDLE, "you can be the needle monster");
        m.timer = 0.01f;
        s.step(3);
        Ape& a = m.apes[1];
        const vec3 p = s.g.map().nav.nearest(s.g.map().rooms[0].r.mid());
        s.go(p + Y * 0.9f);
        a.walk.pos = p + vec3(0, 0, -0.9f);
        a.walk.path.clear();
        s.step(2);
        const vec3 chest = rig.point(a.pose, rig.chest());
        s.in.hands[1].pos = chest + vec3(0, 0, 0.5f);
        s.step(3);
        check(a.alive, "a needle held out of reach does nothing");
        for (int i = 0; i < 8 && a.alive; ++i) { a.walk.pos = p + vec3(0, 0, -0.9f); s.in.hands[1].pos.z -= 0.07f; s.step(); }
        check(!a.alive && m.apes[0].kills == 1, "a stab runs them through");
        s.in.hands[1].pos = p + vec3(0.3f, 1.1f, -0.4f);
        s.step(30);
        bool on = false;
        for (const Piece& q : s.g.gore().pieces) if (q.heldBy == 20) on = glm::length(q.pos - s.in.hands[1].pos) < 0.45f;
        check(on, "the body stays on the needle");
        s.step(30);
        for (int i = 0; i < 6; ++i) { s.in.hands[1].pos.x += 0.08f; s.step(); }
        bool off = true;
        for (const Piece& q : s.g.gore().pieces) off &= q.heldBy != 20;
        check(off, "and a flick throws it off");
    }
    {   // a bot's: it impales you too
        Sim s(13);
        toRound(s, 2);
        Match& m = s.g.match();
        m.beast = MODEL_NEEDLE;
        m.timer = 0.01f;
        s.step(3);
        Ape& mon = m.apes[2];
        mon.walk.pos = flat(s.in.head) + vec3(0, 0, 0.8f);
        mon.walk.path.clear();
        bool speared = false;
        for (int i = 0; i < 90 * 4; ++i) { s.step(); for (const Piece& q : s.g.gore().pieces) speared |= q.heldBy == 21; }
        check(speared && !m.apes[0].alive, "a bot needle monster impales its victim");
        bool left = false;
        for (const Piece& q : s.g.gore().pieces) left |= q.heldBy >= 20;
        check(!left, "and then lets the body fall");
    }
    {   // which monster a bot turns out to be is luck
        Sim s(14);
        lobby(s);
        int n[MODEL_COUNT] = {};
        for (int k = 0; k < 60; ++k) {
            Match& m = s.g.match();
            m.state = Match::PICK;
            m.monster = 3;
            m.timer = 0;
            s.step();
            ++n[m.beast];
            s.g.travel(Z_LOBBY);
            s.step(100);
        }
        check(n[MODEL_PLUSH] > 5 && n[MODEL_HUSK] > 5 && n[MODEL_NEEDLE] > 5, "bot monsters are random (" + std::to_string(n[MODEL_PLUSH]) + " plush, " + std::to_string(n[MODEL_HUSK]) + " husk, " + std::to_string(n[MODEL_NEEDLE]) + " needle)");
    }
}
static void testMatch() {
    std::printf("Be the Monster\n");
    testNeedle();
    testDens();
    testSandbox();
    {   // your chance grows until you are picked
        Sim s(9);
        lobby(s);
        bool right = true;
        for (int k = 0; k < 30; ++k) {
            Match& m = s.g.match();
            const float was = m.chance();
            m.state = Match::LOBBY;
            m.timer = 0;
            s.step();
            right &= m.monster == 0 ? m.chance() < 0.35f : m.chance() > was;
        }
        check(right, "the chance to be the monster rises every time you are not");
    }
    {
        Sim s(6);
        lobby(s);
        Match& m = s.g.match();
        check(s.g.zone() == Z_LOBBY && m.active, "the statue's PLAY button opens the lobby");
        check((int)m.apes.size() == kSeats, "bots fill the empty places");
        s.go(s.g.map().marker("vote", 2)->pos + Y * 0.75f);
        check(m.apes[0].vote == 2, "standing on a pad votes for that map");
        for (int i = 0; i < 90 * 28 && m.state == Match::LOBBY; ++i) s.step();
        check(m.state == Match::PICK, "the countdown runs out by itself");
        int v[3] = {m.votes(0), m.votes(1), m.votes(2)};
        check(v[0] + v[1] + v[2] >= 5 && v[m.map] == std::max({v[0], v[1], v[2]}), "the map with the most votes wins (" + std::to_string(v[0]) + "/" + std::to_string(v[1]) + "/" + std::to_string(v[2]) + ")");
        check(m.monster >= 0 && m.monster < kSeats, "a monster is picked");
        const int want = Z_ARENA0 + m.map;
        for (int i = 0; i < 90 * 8 && s.g.zone() == Z_LOBBY; ++i) s.step();
        check(s.g.zone() == want, "everybody is sent to that map");
        s.g.travel(Z_LOBBY);
        s.step(120);
        s.click("homepanel", 0, -0.08f);
        for (int i = 0; i < 200 && s.g.zone() != Z_FACILITY; ++i) s.step();
        check(s.g.zone() == Z_FACILITY && !m.active, "the REGULAR statue leads back to the facility");
    }
    int mine = 0, others = 0;
    {   // the pick is random but the player gets a turn
        Sim s(8);
        lobby(s);
        int gap = 0, worst = 0;
        for (int k = 0; k < 40; ++k) { Match& m = s.g.match(); m.state = Match::LOBBY; m.timer = 0; s.step(); if (m.monster == 0) { ++mine; gap = 0; } else { ++others; worst = std::max(worst, ++gap); } }
        check(mine > 5 && others > 5 && worst <= 2, "the monster is random, and you are it at least every third round (" + std::to_string(mine) + " of 40)");
    }
    {   // the player as the monster: every way of tearing
        const struct { int partA, partB; RipKind kind; const char* name; } ways[4] = {{PART_UPPER, PART_ARM_L, RIP_ARM_L, "arm"}, {PART_UPPER, PART_HEAD, RIP_HEAD, "head"}, {PART_UPPER, PART_LOWER, RIP_HALF, "half"}, {PART_UPPER, PART_ARM_R, RIP_ARM_R, "other arm"}};
        Sim s(10);
        toRound(s, 0);
        Match& m = s.g.match();
        check(m.playerMonster() && m.state == Match::HIDE, "you are the monster; the others get time to hide");
        m.timer = 0.01f;
        s.step(3);
        check(m.state == Match::ROUND && !m.holding, "then you are let loose");
        const Rig& rig = Rig::get(MODEL_PLAYER);
        for (int w = 0; w < 4; ++w) {
            const int v = 1 + w;
            Ape& a = m.apes[v];
            const vec3 p = s.g.map().nav.nearest(s.g.map().rooms[0].r.mid());
            s.go(p + Y * 0.9f);
            a.walk.pos = p + vec3(0, 0, -0.7f);
            a.walk.path.clear();
            a.walk.yaw = 0;
            a.gait = Gait();
            for (HandIn& h : s.in.hands) h.squeeze = 0;
            s.step(2);
            auto at = [&](int part) { return part == PART_HEAD ? rig.point(a.pose, rig.head()) + Y * 0.12f : part == PART_ARM_L ? glm::mix(rig.point(a.pose, rig.hand(0)), rig.wound(a.pose, PART_ARM_L), 0.35f) : part == PART_ARM_R ? glm::mix(rig.point(a.pose, rig.hand(1)), rig.wound(a.pose, PART_ARM_R), 0.35f) : part == PART_LOWER ? rig.point(a.pose, rig.hips()) : rig.point(a.pose, rig.chest()) + Y * 0.05f; };
            s.in.hands[0].pos = at(ways[w].partA);
            s.in.hands[1].pos = at(ways[w].partB);
            s.in.hands[0].squeeze = s.in.hands[1].squeeze = 1;
            s.step(2);
            check(a.holder == 0 && m.grabs[0].seat == v, std::string("grip holds the victim (") + ways[w].name + ")");
            const vec3 d = glm::normalize(s.in.hands[1].pos - s.in.hands[0].pos);
            for (int i = 0; i < 60 && a.alive && (a.parts == PART_ALL); ++i) { s.in.hands[0].pos -= d * 0.006f; s.in.hands[1].pos += d * 0.006f; s.step(); }
            const int gone = ways[w].kind == RIP_ARM_L ? PART_ARM_L : ways[w].kind == RIP_ARM_R ? PART_ARM_R : ways[w].kind == RIP_HEAD ? PART_HEAD : PART_LOWER;
            check(!(a.parts & gone), std::string("pulling the hands apart rips: ") + ways[w].name);
            check(a.alive == (gone == PART_ARM_L || gone == PART_ARM_R), std::string(gone == PART_HEAD || gone == PART_LOWER ? "that kills" : "one arm less is survivable"));
            bool inHand = false;
            for (const Piece& q : s.g.gore().pieces) inHand |= q.heldBy >= 0;
            check(inHand && s.g.gore().drops() > 0, "the torn part stays in your hand, with blood");
            for (HandIn& h : s.in.hands) h.squeeze = 0;
            s.step(3);
        }
        const int c = s.g.save().coins;
        for (int i = 1; i < kSeats; ++i) m.apes[i].alive = false;
        s.step();
        check(m.state == Match::RESULT && s.g.save().coins > c, "killing everybody ends the round and pays (" + std::to_string(s.g.save().coins - c) + " coins)");
        m.timer = 0.01f;
        for (int i = 0; i < 200 && s.g.zone() != Z_LOBBY; ++i) s.step();
        check(s.g.zone() == Z_LOBBY && m.state == Match::LOBBY, "and everybody returns to the vote");
    }
    {   // the player as the monster: smashing, biting, throwing
        Sim s(11);
        toRound(s, 0);
        Match& m = s.g.match();
        m.timer = 0.01f;
        s.step(3);
        const Rig& rig = Rig::get(MODEL_PLAYER);
        const vec3 p = s.g.map().nav.nearest(s.g.map().rooms[0].r.mid());
        auto take = [&](int v) {
            Ape& a = m.apes[v];
            s.look = {0, 0, -1};
            s.go(p + Y * 1.1f);
            a.walk.pos = p + vec3(0, 0, -0.7f);
            a.walk.path.clear();
            a.walk.yaw = 0;
            a.gait = Gait();
            for (HandIn& h : s.in.hands) h.squeeze = h.trigger = 0;
            s.step(2);
            s.in.hands[0].pos = rig.point(a.pose, rig.chest()) + Y * 0.05f;
            s.in.hands[0].squeeze = 1;
            s.step(40);
            return a.holder == 0;
        };
        check(take(1), "one hand is enough to hold somebody");
        for (int i = 0; i < 40 && m.apes[1].alive; ++i) { s.in.hands[0].pos.y -= 0.075f; s.step(); }
        check(!m.apes[1].alive && m.apes[0].kills == 1, "slammed on the floor, a body bursts");
        check(s.g.gore().pieces.size() >= 5 && s.g.gore().bits() > 10 && s.g.gore().ropes() >= 3, "into five pieces, chunks and guts");
        check(take(2), "the next one");
        s.in.hands[0].pos = s.in.head + vec3(0, -0.42f, -0.24f);
        s.step(30);
        check(m.apes[2].alive, "close to the mouth nothing happens yet");
        s.in.hands[1].trigger = 1;
        s.step(3);
        check(!m.apes[2].alive && !(m.apes[2].parts & PART_HEAD), "the trigger shuts the jaw: the head is gone");
        check(s.saw(GameEvent::Sfx, SND_CRUNCH), "with a crunch");
        // a torn arm bleeds and leaves a trail
        Ape& w = m.apes[3];
        m.rip(3, RIP_ARM_L, {1, 0, 0}, s.g.gore(), *std::make_unique<Rng>(4), *std::make_unique<std::vector<GameEvent>>(), 0);
        const size_t before = s.g.gore().stains();
        w.walk.pos = p + vec3(0, 0, 6);
        s.step(200);
        check(w.alive && s.g.gore().stains() > before, "who loses an arm leaves a trail of blood");
        // hit by a flying limb
        Ape& t = m.apes[4];
        t.stun = 0;
        s.step(1);
        Piece q;
        q.keep = PART_ARM_L;
        q.pose = t.pose;
        q.limbs = t.in;
        q.origin = q.wound = q.pos = t.eye - Y * 0.25f;
        q.vel = {5, 0, 0};
        q.age = 0.2f;
        s.g.gore().add(q);
        s.step(1);
        check(t.stun > 1, "a thrown limb knocks somebody down");
        for (int i = 0; i < 90 * 20; ++i) s.step();
        bool ok = true;
        for (const Piece& a : s.g.gore().pieces) ok &= std::isfinite(a.pos.x + a.pos.y + a.pos.z) && a.pos.y > -0.2f && s.g.map().roomAt({a.pos.x, 0.5f, a.pos.z}) >= 0;
        check(ok, "the pieces stay in the map");
    }
    {   // a bot monster plays a whole round on every map
        for (int k = 0; k < btm::kMaps; ++k) {
            Sim s(20 + k);
            lobby(s);
            Match& m = s.g.match();
            m.timer = 0.01f;
            s.step(2);
            m.monster = 3;
            m.map = k;
            m.timer = 0.01f;
            for (int i = 0; i < 300 && s.g.zone() != Z_ARENA0 + k; ++i) s.step();
            m.timer = 0.01f;
            s.step(2);
            bool torn = false, out = false;
            int n = 0;
            for (; n < 90 * 200 && m.state == Match::ROUND; ++n) {
                s.step();
                for (const Ape& a : m.apes) { torn |= a.parts != PART_ALL || !a.alive; if (a.alive) out |= s.g.map().roomAt({a.walk.pos.x, 0.5f, a.walk.pos.z}) < 0; }
            }
            check(m.state == Match::RESULT, s.g.map().name + ": a bot monster plays a full round (" + std::to_string(n / 90) + " s, " + std::to_string(m.alive()) + " survivors: " + m.result + ")");
            check(torn && !out, s.g.map().name + ": it catches and kills apes, nobody leaves the map");
        }
    }
    {   // the player is caught by the bot
        int arms = 0, kills = 0;
        bool lifted = true, back = true;
        for (int seed = 0; seed < 8; ++seed) {
            Sim s(40 + seed);
            toRound(s, 2);
            Match& m = s.g.match();
            m.beast = MODEL_PLUSH;   // the one that tears
            m.timer = 0.01f;
            s.step(2);
            const vec3 p = s.g.map().nav.nearest(s.g.map().rooms[0].r.mid());
            s.go(p + Y * 0.4f);
            for (int i = 1; i < kSeats; ++i) if (i != 2) { m.apes[i].stun = 100; m.apes[i].walk.pos = p + vec3(0, 0, 60); }
            m.apes[2].walk.pos = p + vec3(0.4f, 0, 0.5f);
            m.apes[2].stun = 0;
            float top = 0;
            for (int i = 0; i < 90 * 5 && m.playerAlive() && m.playerParts() == PART_ALL; ++i) { s.step(); top = std::max(top, s.in.head.y); }
            lifted &= top > 1.0f;
            if (m.playerAlive()) { ++arms; check(s.g.handMissing(0) || s.g.handMissing(1), "you lose an arm but live"); }
            else ++kills;
            s.step(200);
            back &= !m.holding && m.black < 0.01f;
        }
        check(lifted, "the monster lifts you");
        check(arms > 0 && kills > 0, "it tears off arms, heads and halves (" + std::to_string(arms) + " arms, " + std::to_string(kills) + " kills)");
        check(back, "afterwards you can move and see again");
    }
}

// ------------------------------------------------------------------------------------------------ everything else
static void testMisc() {
    std::printf("Loot, shops, computer, save file\n");
    {
        Sim s(12);
        check(s.g.zone() == Z_FACILITY && !s.g.danger(), "you start in the safe zone");
        check(s.saw(GameEvent::Music, MUS_HUB), "with music");
        // pick up, stash, take out, sell
        Item it;
        it.type = L_GOLD;
        it.pos = s.in.hands[1].pos;
        s.g.items().list.push_back(it);
        s.in.hands[1].squeeze = 1;
        s.step(2);
        check(s.g.handItem(1) >= 0, "grip picks things up");
        s.in.hands[1].pos = s.in.head + vec3(0.2f, 0.0f, 0.15f);   // over the shoulder (looking at -z)
        s.step(2);
        s.in.hands[1].squeeze = 0;
        s.step(2);
        check(s.g.pack().size() == 1 && s.g.handItem(1) < 0, "letting go over the shoulder puts it in the pack");
        s.in.hands[1].squeeze = 1;
        s.step(2);
        check(s.g.pack().empty() && s.g.handItem(1) >= 0, "and reaching back takes it out");
        const int c = s.g.save().coins;
        const Marker* bowl = s.g.map().marker("sell");
        s.in.head = bowl->pos + vec3(0, 0.2f, 0.8f);
        s.in.hands[1].pos = bowl->pos + Y * 0.2f;
        s.step(2);
        s.in.hands[1].squeeze = 0;
        s.step(40);
        check(s.g.save().coins == c + kLoot[L_GOLD].value, "the bowl in the trade depot pays");
        s.g.pack() = {L_DIAMOND, L_ROCK};
        s.click("sellboard", 0, -0.40f);
        check(s.g.pack().empty() && s.g.save().coins == c + 40 + 121, "SELL EVERYTHING empties the pack");
        check(s.g.takeSave(), "coins are saved");
        // shops
        s.g.save().coins = 100;
        s.click("wardrobe", -0.53f, 0.42f);
        check(s.g.save().hat == 1 && s.g.save().coins == 60, "a hat costs coins and is worn at once");
        s.click("wardrobe", 0.22f, 0.42f - 0.34f);
        check(s.g.save().hat == 1 && s.g.save().coins == 60, "too expensive: nothing happens");
        s.click("wardrobe", -1.10f, 0.42f);
        s.click("wardrobe", -0.66f, 0.42f);
        check(s.g.save().hat == 1 && s.g.save().coins == 60, "things you own are free to change");
        s.g.save().coins = 1000;
        s.click("wardrobe", 0.8f, -0.43f);
        check(s.g.save().fur == 2, "fur can be bought");
        s.click("monsters", 0.0f, 0.28f);
        check(s.g.save().monster == 3 && s.g.save().coins == 250, "The Husk can be bought as your monster");
        s.click("computer", -0.33f, 0.50f);
        s.click("computer", -1.0f, 0.10f);
        check(s.g.save().name == "Q", "the computer takes a name");
        s.click("computer", 0.33f, 0.50f);
        const float mv = s.g.save().music;
        s.click("computer", -0.42f, 0.25f);
        check(s.g.save().music < mv, "and changes the volume");
        // hats on the stands
        const Marker* hat = s.g.map().marker("hat", 1);
        s.g.save().coins = 500;
        s.in.head = hat->pos + vec3(0, 0.3f, 0.8f);
        s.restHands();
        s.in.hands[0].pos = hat->pos + Y * 0.1f;
        s.step();
        s.in.hands[0].squeeze = 1;
        s.step(2);
        check(s.g.save().hat == 5, "grabbing a hat from its stand buys it");
    }
    {   // the airlock
        Sim s(13);
        bool both = false;
        float inner = 0, outer = 0;
        for (float z = 66; z > 51; z -= 0.02f) {
            s.in.head = {50, 0.6f, z};
            s.restHands();
            s.step();
            float a = 0, b = 0;
            for (const Door& d : s.g.map().doors) if (d.kind == DOOR_BLAST) (d.pos.z > 60 ? a : b) = d.open;
            both |= a > 0.05f && b > 0.05f;
            inner = std::max(inner, a);
            outer = std::max(outer, b);
        }
        check(inner > 0.95f && outer > 0.95f && !both, "the airlock opens one door at a time");
        check(s.g.danger(), "and behind it is the danger zone");
        check(s.g.restHeight() < 0.5f, "where you are back on your knuckles");
    }
    {
        const char* f = "/tmp/oodie_test.sav";
        Save a;
        a.coins = 777; a.hats = 0b1001; a.hat = 3; a.name = "TESTER"; a.comfort = true; a.soldValue = 9;
        Save b;
        check(storeSave(f, a) && loadSave(f, b) && b.coins == 777 && b.hat == 3 && b.name == "TESTER" && b.comfort && b.soldValue == 9, "the save file round-trips");
        FILE* o = std::fopen(f, "w");
        std::fputs("FACILITY1\ncoins -5\nhat 99\nmusic 7\nname <<<\nmonster 4\n", o);
        std::fclose(o);
        Save c;
        check(loadSave(f, c) && c.coins == 0 && c.hat == 0 && c.monster == 0 && c.music <= 1 && c.name == "APE", "a damaged save file is repaired");
        std::remove(f);
        check(!loadSave(f, c), "no save file is no problem");
    }
    {   // the lights fail and come back; somebody stands there until you look
        Sim s(19);
        s.go({30, 0.35f, 54});
        s.g.husk().walk.pos = {100, 0, 40};
        s.g.setHusk(true);
        s.step(30);
        std::vector<GameEvent> ev;
        s.g.fright().startBlackout(ev);
        s.step(90 * 3);
        check(s.g.fright().light() < 0.1f, "the lamps go out");
        s.step(90 * 8);
        check(s.g.fright().light() > 0.9f && !s.g.fright().blackout(), "and come back");
        const Map& m = s.g.map(0);
        const bool there = s.g.fright().summon(m, s.in.head, {1, 0, 0});
        const vec3 w = s.g.fright().watcherPos();
        check(there && m.roomAt(w + Y) >= 0 && !m.rooms[m.roomAt(w + Y)].safe && xzDist(w, s.in.head) >= 8, "somebody is standing down the hall");
        s.look = glm::normalize(w + Y * 1.4f - s.in.head);
        s.step(90 * 2);
        check(!s.g.fright().watching(), "look at it and it is gone");
    }
    {   // torn pages and glow sticks
        Sim s(20);
        const Map& m = s.g.map(0);
        bool placed = true;
        for (int k = 0; k < kNoteCount; ++k) { const vec3 p = s.g.noteAt(k); const int r = m.roomAt(p + Y * 0.5f); placed &= r >= 0 && !m.rooms[r].safe; for (int j = 0; j < k; ++j) placed &= xzDist(p, s.g.noteAt(j)) > 1; }
        check(placed, "ten pages lie in the danger zone");
        s.g.setHusk(false);
        const int before = s.g.save().coins;
        auto grab = [&](const vec3& at) {
            s.go({at.x, 0.35f, at.z + 0.4f});
            s.in.hands[1].pos = at;
            s.in.hands[1].squeeze = 0;
            s.step(3);
            s.in.hands[1].squeeze = 1;
            s.step(3);
        };
        grab(s.g.noteAt(0) + Y * 0.05f);
        check(s.g.reading() == 0 && s.g.save().coins == before + 25 && s.g.save().notes == 1, "a page can be read and pays once");
        grab(s.g.noteAt(0) + Y * 0.05f);
        check(s.g.save().coins == before + 25, "reading it again pays nothing");
        Save b;
        check(storeSave("note_test.txt", s.g.save()) && loadSave("note_test.txt", b) && b.notes == 1, "pages found are kept");
        std::remove("note_test.txt");
        int k = -1;
        for (size_t i = 0; i < s.g.items().list.size(); ++i) if (s.g.items().list[i].type == L_GLOW) k = (int)i;
        check(k >= 0, "glow sticks wait by the airlock");
        s.in.hands[1].squeeze = 0;
        s.step(200);
        grab(s.g.items().list[(size_t)k].pos);
        s.in.hands[1].trigger = 1;
        s.step(3);
        const int held = s.g.handItem(1);
        check(held >= 0 && s.g.items().list[(size_t)held].type == L_GLOW && s.g.items().list[(size_t)held].spent, "the trigger cracks it alight");
    }
    {   // the monster plushie: bought, follows, picked up and thrown, not in Be the Monster
        Sim s(21);
        s.g.setHusk(false);
        s.g.save().buddy = s.g.save().buddyOn = 1;
        s.go({50, 0.5f, 72});
        s.g.pet().place(s.in.head);
        float high = 0, moved = 0;
        vec3 was = s.g.pet().pos;
        for (int i = 0; i < 90 * 8; ++i) { s.step(); high = std::max(high, s.g.pet().pos.y); moved += xzDist(was, s.g.pet().pos); was = s.g.pet().pos; }
        check(high > kPetRadius + 0.12f && moved > 2 && xzDist(was, s.in.head) < 2.5f, "it bounces around you");
        s.go({50, 0.5f, 67});
        s.step(90 * 8);
        check(xzDist(s.g.pet().pos, s.in.head) < 2.5f, "and follows where you go");
        s.in.hands[1].squeeze = 0;
        s.step(2);
        s.in.hands[1].pos = s.g.pet().pos;
        s.in.hands[1].squeeze = 1;
        s.step(3);
        s.in.hands[1].pos = s.in.head + vec3(0.2f, 0.2f, 0);
        s.step(10);
        check(s.g.pet().held == 1 && glm::length(s.g.pet().pos - s.in.hands[1].pos) < 0.15f, "it can be picked up");
        for (int i = 0; i < 8; ++i) { s.in.hands[1].pos.z += 0.05f; s.step(); }
        s.in.hands[1].squeeze = 0;
        s.in.hands[1].pos.z += 0.05f;   // the hand is still moving as it opens
        s.step();
        check(s.g.pet().held < 0 && s.g.pet().vel.z > 2, "and thrown");
        s.step(90 * 6);
        check(s.g.pet().pos.y > 0 && s.g.pet().pos.y < 1.5f && xzDist(s.g.pet().pos, s.in.head) < 3, "it lands and comes back");
        Save b;
        check(storeSave("pet_test.txt", s.g.save()) && loadSave("pet_test.txt", b) && b.buddy == 1 && b.buddyOn == 1, "it stays bought");
        std::remove("pet_test.txt");
        check(s.g.petOut(), "out in the facility");
        toRound(s, 0);
        check(!s.g.petOut(), "but not in Be the Monster");
    }
    {   // the early access pack
        Sim s(23);
        s.g.setHusk(false);
        s.go({33, 0.5f, 73});
        s.click("wardrobe", 1.10f, 0.08f);
        check(s.g.save().hat != kEarlyHat && s.g.save().hats == 1u, "the early cap cannot be had without the pack");
        s.click("wardrobe", 0, -0.93f);
        const Save& v = s.g.save();
        check(v.early == 1 && v.badge == 1 && v.hat == kEarlyHat && (v.hats >> kEarlyHat & 1u) && v.buddy == 1 && v.buddyOn == 1 && v.coins == 0, "the pack gives the badge, the cap and the plushie for nothing");
        s.click("wardrobe", 0, -0.93f);
        check(v.badge == 0 && v.early == 1, "the badge can be taken off");
        Save b;
        check(storeSave("early_test.txt", v) && loadSave("early_test.txt", b) && b.early == 1 && b.hat == kEarlyHat && b.badge == 0, "and it is remembered");
        std::remove("early_test.txt");
    }
    {   // contracts
        Sim s(17);
        const vec3 bowl = s.g.map(0).marker("sell")->pos;
        const Contract c = kContract[0];
        const int before = s.g.save().coins;
        s.g.pack().assign((size_t)c.count, c.loot);
        s.g.sellPack();
        check(s.g.save().contracts == 1 && s.g.save().contract == 1 && s.g.save().coins == before + c.count * kLoot[c.loot].value + c.reward, "a filled contract pays its bonus");
        const char* f = "contract_test.txt";
        Save b;
        s.g.save().progress = 2;
        check(storeSave(f, s.g.save()) && loadSave(f, b) && b.contract == 1 && b.contracts == 1 && b.progress == 2, "contracts are kept in the save file");
        std::remove(f);
        (void)bowl;
    }
    {   // the dead, the vermin, the drips: no trouble in any map
        static Sim s(18);
        for (int z = 0; z < Z_COUNT; ++z) {
            const Map& m = s.g.map(z);
            Ambient a;
            a.build(m, 9);
            std::vector<GameEvent> ev;
            const vec3 eye = m.rooms[m.rooms.size() / 2].r.mid() + Y;
            for (int i = 0; i < 90 * 20; ++i) a.update(1 / 90.0f, m, eye, false, ev);
            if (z == Z_LOBBY || z == Z_SANDBOX || z == Z_HUB || z == Z_PLANETS || arcadeZone(z)) { check(a.bodies().empty() && a.rats() == 0, m.name + " is clean"); continue; }
            int out = 0;
            for (const auto& q : a.bodies()) { if (q.room < 0) ++out; for (const glm::mat4& w : q.pose.world) (void)w; }
            check(a.bodies().size() >= 4 && out == 0 && ev.size() < 400, m.name + ": " + std::to_string(a.bodies().size()) + " bodies, " + std::to_string(a.rats()) + " rats");
        }
    }
    {   // rigs
        for (int k = 0; k < kRigged; ++k) {
            const Rig& r = Rig::get(k);
            RigInput in;
            in.eye = {3, 1.0f, 2};
            in.hand[0] = {3.4f, 0.6f, 2.4f};
            in.hand[1] = {2.0f, 1.9f, 3.0f};
            RigPose p;
            r.pose(in, p);
            check(glm::length(r.tip(p, 0) - in.hand[0]) < 1e-3f && glm::length(r.tip(p, 1) - in.hand[1]) < 1e-3f, std::string(kModelNames[k]) + ": the hands are exactly where they should be");
            CharDraw d;
            r.skin(p, d, PART_ALL & ~PART_HEAD);
            bool ok = true;
            for (const glm::mat4& m : d.joints) for (int c = 0; c < 4; ++c) for (int e = 0; e < 4; ++e) ok &= std::isfinite(m[c][e]);
            check(ok, std::string(kModelNames[k]) + ": the pose is sound");
        }
    }
    {   // sound
        for (int i = 0; i < SND_BAND0; ++i) if (makeSfx(i).pcm.empty()) check(false, "sound " + std::to_string(i) + " is empty");
        check(true, "every sound can be made");
        static Audio a;
        a.init();
        a.setEcho(1);
        std::vector<float> out(4800 * 2);
        float loud[60] = {}, peak = 0;
        bool ok = true;
        for (int i = 0; i < 60; ++i) {   // tenths of a second
            if (i == 5) a.playSound(SND_SLAP, 1);
            a.mix(out.data(), 4800, 48000);
            for (float v : out) { ok &= std::isfinite(v); peak = std::max(peak, std::fabs(v)); loud[i] += v * v; }
        }
        check(ok && peak <= 1 && loud[5] > 0.1f && loud[13] > 1e-5f && loud[59] < loud[13] * 0.02f, "the halls echo, and fall silent again");
        a.shutdown();
    }
}

// ------------------------------------------------------------------------------------------------ the nights
static void testNights() {
    std::printf("The nights\n");
    {   // the title: stays while you stand there, goes when you walk off
        Sim s(39);
        s.step(90 * 5);
        check(s.g.titleLeft() > 8, "the title hangs there at the start");
        s.go(s.g.map(0).marker("spawn")->pos + vec3(0, 0.7f, 6));
        s.step(90 * 2);
        check(s.g.titleLeft() <= 0, "and nobody has to wait for it");
    }
    {   // where the fuses lie
        Sim s(40);
        const Map& m = s.g.map(0);
        const vec3 door(50, 0, 54), board = flat(m.marker("power")->pos) + vec3(0, 0, 0.8f);
        check(m.nav.connected(door, board), "the switchboard can be reached");
        int bad = 0, n = 0;
        s.g.save().best = 9;
        for (int k = 0; k < 40; ++k) {
            s.g.setNight(1 + k % 6);
            std::vector<int> rooms;
            int c = 0;
            for (const Item& it : s.g.items().list) if (it.type == L_FUSE) {
                ++c;
                const int r = m.roomAt(it.pos + Y * 0.3f);
                bad += r < 0 || m.rooms[r].safe || !m.nav.connected(door, it.pos);
                for (int o : rooms) bad += o == r;
                rooms.push_back(r);
            }
            bad += c != Game::kFuses;
            n += c;
        }
        check(bad == 0, std::to_string(n) + " fuses: each in a room of its own, all within reach");
    }
    {   // a whole night
        Sim s(41);
        s.g.setHusk(false);
        const Map& m = s.g.map(0);
        const Marker* k = m.marker("power");
        const int coins = s.g.save().coins;
        s.step(30);
        check(s.g.phase() == Game::N_REST, "it is quiet until you go out");
        s.go({50, 0.6f, 54});
        s.step(10);
        check(s.g.phase() == Game::N_FIND && s.g.objective().rfind("FUSE: ", 0) == 0, "the night starts behind the airlock: " + s.g.objective());
        auto lever = [&] {
            s.go(k->pos + vec3(0.78f, 0.9f, 1.0f));
            s.in.hands[1].squeeze = 0;
            s.in.hands[1].pos = k->pos + vec3(0.78f, 1.02f, 0.16f);
            s.step(2);
            s.in.hands[1].squeeze = 1;
            for (int i = 0; i < 60; ++i) { s.in.hands[1].pos.y -= 0.009f; s.step(); }
            s.in.hands[1].squeeze = 0;
            s.step(60);
        };
        lever();
        check(s.g.phase() == Game::N_FIND, "the lever does nothing without fuses");
        auto carry = [&](bool viaPack) {
            int at = -1;
            for (size_t i = 0; i < s.g.items().list.size(); ++i) if (s.g.items().list[i].type == L_FUSE) at = (int)i;
            if (at < 0) return;
            s.go(s.g.items().list[(size_t)at].pos + vec3(0, 0.5f, 0.3f));
            s.in.hands[1].squeeze = 0;
            s.step(2);
            s.in.hands[1].pos = s.g.items().list[(size_t)at].pos;
            s.in.hands[1].squeeze = 1;
            s.step(2);
            if (viaPack) { s.g.pack().push_back(L_GOLD); s.g.sellPack(); }
            s.go(k->pos + vec3(-0.3f, 0.8f, 1.0f));
            for (int i = 0; i < Game::kFuses; ++i) { s.in.hands[1].pos = k->pos + vec3(-0.72f + 0.42f * i, 0.72f, 0.05f); s.step(2); }
            s.in.hands[1].squeeze = 0;
            s.step(3);
        };
        carry(false);
        check(s.g.fuses() == 1, "a fuse goes in");
        carry(false);
        carry(false);
        check(s.g.fuses() == 3 && s.g.objective() == "PULL THE LEVER", "and the other two");
        lever();
        check(s.g.phase() == Game::N_ESCAPE, "the lever brings the power back");
        s.g.save().sfx = 1;
        s.go({50, 0.6f, 59});
        s.step(10);
        check(s.g.save().best == 2 && s.g.save().night == 2 && s.g.phase() == Game::N_REST && s.g.save().coins == coins + 160 + 50, "back in the airlock the night is won, and paid (" + std::to_string(s.g.save().coins - coins) + ")");
    }
    {   // dying keeps the fuses that are in; a fuse in the pack lies by the body; fuses are not for sale
        Sim s(42);
        s.look = {1, 0, 0};
        s.go({24, 0.5f, 54});
        s.step(3);
        s.g.pack() = {L_FUSE, L_GOLD};
        for (size_t i = 0; i < s.g.items().list.size(); ++i) if (s.g.items().list[i].type == L_FUSE) { s.g.items().list.erase(s.g.items().list.begin() + (long)i); break; }
        s.g.sellPack();
        check(s.g.pack().size() == 1 && s.g.pack()[0] == L_FUSE, "the depot does not buy fuses");
        s.g.husk().walk.pos = {24.6f, 0, 54};
        for (int i = 0; i < 90 * 9; ++i) { s.step(); if (!s.g.caught() && i > 20) break; }
        int all = 0, body = 0;
        for (const Item& it : s.g.items().list) if (it.type == L_FUSE) { ++all; body += it.spot == -1; }
        check(s.g.phase() == Game::N_REST && all == 3 && body == 1, "after a death there are still three, one of them by the body");
        check(s.g.save().night == 1 && s.g.save().best == 1, "and the night has to be done again");
    }
    {   // the Plush: moves only when it is not seen
        Sim s(43);
        s.g.save().best = 2;
        s.g.setNight(2);
        Stalker& k = s.g.stalker();
        const Map& m = s.g.map(0);
        s.go({30, 0.6f, 54});
        s.look = {-1, 0, 0};
        s.step(3);
        s.g.husk().walk.pos = {104, 0, 40};
        k.place(m, {41, 0, 54}, s.in.head);
        s.step(90);
        const float d1 = xzDist(k.walk.pos, s.in.head);
        check(d1 < 10.0f && d1 > 5, "behind your back it comes closer (" + std::to_string(d1) + " m)");
        s.look = glm::normalize(k.walk.pos + Y * 1.3f - s.in.head);
        const vec3 at = k.walk.pos;
        s.step(80);
        check(k.seen && glm::length(k.walk.pos - at) < 0.01f, "look at it and it stands still");
        for (int i = 0; i < 90 * 6 && k.here; ++i) { s.look = glm::normalize(k.walk.pos + Y * 1.3f - s.in.head); s.step(); }
        check(!k.here && !s.g.caught(), "stare it down and it goes");
        s.look = {-1, 0, 0};
        s.g.husk().walk.pos = {104, 0, 40};
        k.place(m, {36, 0, 54}, s.in.head);
        s.g.save().charms = 1;
        for (int i = 0; i < 90 * 6 && s.g.save().charms; ++i) s.step();
        check(s.g.save().charms == 0 && !s.g.caught() && !k.here, "a lucky charm breaks instead of you");
        s.g.husk().walk.pos = {104, 0, 40};
        k.place(m, {36, 0, 54}, s.in.head);
        for (int i = 0; i < 90 * 6 && !s.g.caught(); ++i) s.step();
        check(k.scare, "never look, and it gets you");
        bool inside = true;
        for (int i = 0; i < 90 * 5 && s.g.caught(); ++i) { s.step(); inside &= m.roomAt(s.in.head) >= 0; }
        check(!s.g.caught() && !s.g.danger() && s.g.save().deaths == 1 && inside, "you wake up in the safe zone");
        bool safe = true;
        s.go({50, 0.6f, 68});
        for (int i = 0; i < 90 * 30; ++i) { s.step(); safe &= !k.here; }
        check(safe, "it never comes in there");
    }
    {   // the kill works anywhere
        Sim s(44);
        const Map& m = s.g.map(0);
        Rng r(5);
        int out = 0;
        for (int i = 0; i < 60; ++i) {
            const vec3 p = m.nav.random(r);
            const float a = r.range(0, 6.28f), h = r.range(0.3f, 1.4f);
            Stalker k;
            std::vector<GameEvent> ev;
            k.startScare(m, p + Y * h, {std::sin(a), 0, std::cos(a)}, ev);
            out += m.roomAt(k.hold) < 0 || !std::isfinite(k.hold.y);
            while (!k.scareDone) k.updateScare(1 / 60.0f, ev);
            for (const glm::mat4& w : k.pose.world) out += !std::isfinite(w[3].x);
        }
        check(out == 0, "its kill works in 60 places");
    }
    {   // fear and the lamp
        Sim s(45);
        s.g.setHusk(false);
        s.go({30, 0.6f, 54});
        s.step(30);
        const float full = s.g.charge();
        s.step(90 * 10);
        check(s.g.charge() < full && s.g.charge() > 0.9f, "the lamp drains slowly");
        s.g.setCharge(0.1f);
        Item it;
        it.type = L_BATTERY;
        it.pos = s.in.hands[1].pos;
        s.g.items().list.push_back(it);
        s.in.hands[1].squeeze = 1;
        s.step(2);
        const size_t had = s.g.items().list.size();
        s.in.hands[1].trigger = 1;
        s.step(2);
        s.in.hands[1].trigger = s.in.hands[1].squeeze = 0;
        check(s.g.charge() > 0.55f && s.g.items().list.size() == had - 1 && s.g.handItem(1) < 0, "a battery fills it");
        s.g.setHusk(true);
        s.g.husk().walk.pos = {38, 0, 54};
        s.g.husk().state = Husk::LISTEN;
        const float f0 = s.g.fear();
        for (int i = 0; i < 90 * 6; ++i) { s.g.husk().walk.pos = {38, 0, 54}; s.g.husk().state = Husk::SEARCH; s.step(); }
        check(s.g.fear() > f0 + 0.05f, "the Husk close by makes you afraid");
        s.g.husk().walk.pos = {34, 0, 54};
        s.g.husk().walk.path.clear();
        s.g.husk().state = Husk::WANDER;
        s.g.setFear(1);
        for (int i = 0; i < 90 * 4 && s.g.husk().state == Husk::WANDER; ++i) { s.g.setFear(1); s.step(); }
        check(s.g.husk().state != Husk::WANDER, "in a panic it can hear you breathe");
        s.go({50, 0.6f, 68});
        s.step(90 * 9);
        check(s.g.fear() < 0.05f && s.g.charge() > 0.99f, "the safe zone calms you down and charges the lamp");
    }
    {   // the frights
        Sim s(46);
        const Map& m = s.g.map(0);
        Rng r(3);
        int sneaks = 0, words = 0, dashes = 0, bad = 0;
        for (int i = 0; i < 120; ++i) {
            const vec3 p = m.nav.random(r);
            const int room = m.roomAt(p + Y * 0.5f);
            if (room < 0 || m.rooms[room].safe) continue;
            const float a = r.range(0, 6.28f);
            const vec3 head = p + Y * 0.7f, f(std::sin(a), 0, std::cos(a));
            Fright q;
            q.reset(r.next());
            q.name = "TESTER";
            std::vector<GameEvent> ev;
            if (q.sneak(m, head, f)) { ++sneaks; bad += glm::dot(q.watcherPos() - head, f) > 0; for (int k = 0; k < 60 && q.figure(); ++k) q.update(1 / 60.0f, m, head, -f, true, ev); bad += q.figure(); bad += q.takeJolt() < 0.3f; }
            if (q.write(m, head, f)) { ++words; bad += glm::dot(glm::normalize(q.writingAt() - head), f) > 0.5f || m.roomAt(q.writingAt()) == -2; }
            if (q.dash(m, head, f)) { ++dashes; for (int k = 0; k < 60 * 7 && q.figure() && q.kind() == Fright::RUN; ++k) q.update(1 / 60.0f, m, head, f, true, ev); }
        }
        check(sneaks > 20 && words > 20 && dashes > 5 && bad == 0, "somebody behind you " + std::to_string(sneaks) + ", words on walls " + std::to_string(words) + ", runners " + std::to_string(dashes));
        Fright q;
        q.reset(4);
        std::vector<GameEvent> ev;
        const vec3 head(30, 0.7f, 54);
        q.startClosing(head, ev);
        const float r0 = q.closing().w;
        int steps = 0;
        for (int i = 0; i < 90 * 6; ++i) q.update(1 / 90.0f, m, head, {1, 0, 0}, true, ev);
        const float r1 = q.closing().w;
        for (const GameEvent& e : ev) steps += e.type == GameEvent::Sfx && e.id == SND_BREAKER;
        for (int i = 0; i < 90 * 5; ++i) q.update(1 / 90.0f, m, head, {1, 0, 0}, true, ev);
        check(r0 > 20 && r1 > 1 && r1 < 6 && steps == 7 && q.closing().w == 0, "the lamps die one after the other and come back");
    }
    {   // gear, and what is saved
        Save v;
        v.coins = 2000;
        Sim s(47, v);
        s.click("gear", 0, 0.34f);
        s.click("gear", 0, 0.34f);
        s.click("gear", 0, -0.16f);
        for (int i = 0; i < 5; ++i) s.click("gear", 0, -0.41f);
        Save& q = s.g.save();
        check(q.gear == (GEAR_SCANNER | GEAR_GLOVES) && q.charms == kMaxCharms && q.coins == 2000 - 300 - 450 - 3 * 120, "gear is bought once, charms up to three");
        q.best = 6;
        s.g.setNight(4);
        s.click("mission", 0.55f, -0.43f);
        check(q.night == 5, "the board picks the night");
        s.click("mission", -0.55f, -0.43f);
        Save b;
        check(storeSave("night_test.txt", q) && loadSave("night_test.txt", b) && b.night == 4 && b.best == 6 && b.gear == q.gear && b.charms == 3 && (b.hats >> kMaskHat & 1u), "nights and gear are kept, and whoever lived through five has the mask");
        std::remove("night_test.txt");
        Save c;
        c.hats = 0xffffffffu;
        c.night = 50;
        c.clean();
        check(c.night == 1 && !(c.hats >> kMaskHat & 1u), "nobody gets it any other way");
    }
    {   // a long evening by itself: nothing breaks
        Sim s(48);
        s.g.save().best = 7;
        s.g.setNight(7);
        Rng r(8);
        const Map& m = s.g.map(0);
        bool ok = true;
        int deaths = 0;
        for (int i = 0; i < 60 * 40; ++i) {
            s.in.dt = 1 / 30.0f;
            if (i % 60 == 0) { vec3 p = m.nav.random(r); s.go(p + Y * 0.6f); const float a = r.range(0, 6.28f); s.look = {std::sin(a), 0, std::cos(a)}; }
            s.step();
            if (i % 30 == 0) { SceneFrame f; MeshData d; f.eye[0] = f.eye[1] = s.in.head; f.viewProj[0] = f.viewProj[1] = glm::mat4(1); s.g.picture(f, d); ok &= f.chars.size() <= (size_t)kMaxChars && d.v.size() < 140000; for (const CharDraw& c : f.chars) ok &= std::isfinite(c.joints[0][3].x); }
            ok &= std::isfinite(s.g.fear());
        }
        deaths = s.g.save().deaths;
        check(ok, "80 seconds of night seven at random places (" + std::to_string(deaths) + " deaths)");
    }
}

// ------------------------------------------------------------------------------------------------ the monkey games
static void testArcade() {
    std::printf("monkey games\n");
    auto finite = [](Sim& s) {
        SceneFrame f;
        MeshData d;
        f.eye[0] = f.eye[1] = s.in.head;
        f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
        s.g.picture(f, d);
        for (const CharDraw& c : f.chars) if (!std::isfinite(c.joints[0][3].x)) return false;
        for (const Vertex& v : d.v) if (!std::isfinite(v.pos.x + v.pos.y + v.pos.z)) return false;
        return (int)f.chars.size() <= kMaxChars && d.v.size() < 140000 && d.solid.size() + d.blend.size() < 360000 && d.v.size() > 1000;
    };
    auto put = [](Sim& s, const vec3& head, const vec3& hand, float grip) {
        s.in.head = head;
        s.restHands();
        s.in.hands[1].pos = hand;
        s.in.hands[1].squeeze = grip;
    };
    {   // Vine Tower
        using arcade::Tower;
        Sim s(70, {}, true);
        s.g.travel(Z_TOWER);
        s.step(90 * 3);
        check(s.g.zone() == Z_TOWER && finite(s), "you arrive at the foot of the great tree");
        bool gaps = true;
        for (int i = 1; i < Tower::kSteps; ++i) {
            const Tower::Step a = Tower::step(i - 1), b = Tower::step(i);
            const float flat = glm::length(vec3(b.top.x - a.top.x, 0, b.top.z - a.top.z)) - a.half - b.half;
            gaps &= flat < 0.9f && b.top.y - a.top.y < 0.7f;
        }
        check(gaps, "no jump on the way up is too far or too high");
        Tower& t = s.g.tower();
        auto stand = [&](const vec3& floor) { s.in.head = floor + Y * 0.5f; s.restHands(); for (HandIn& h : s.in.hands) h.pos.y = floor.y + 0.4f; s.step(2); };
        stand(Tower::step(8).top);
        check(t.checkpoint == 8 && s.g.save().coins == 15, "the first banana flag is yours, and pays");
        s.in.head = vec3(5, 0.5f, 5);
        s.restHands();
        s.step(3);
        check(s.saw(GameEvent::Teleport, 0), "falling puts you back on your flag");
        stand(Tower::step(8).top);
        s.step(90 * 2);
        t.nuts.clear();
        for (int i : {17, 26, 35}) stand(Tower::step(i).top);
        check(t.checkpoint == 35 && t.won && s.g.save().towerWins == 1 && s.g.save().towerBest > 0 && s.g.save().coins == 60 + 300, "the golden banana: won, timed and paid");
        check(finite(s), "the tower draws");
    }
    {   // Banana Heist
        using arcade::Heist;
        Sim s(71, {}, true);
        s.g.travel(Z_HEIST);
        s.step(90 * 3);
        Heist& h = s.g.heist();
        check(s.g.zone() == Z_HEIST && h.idols.size() >= 5 && finite(s), "the market is open, with idols on the belt");
        const vec3 home = Heist::base(0) + vec3(0, 0.5f, -0.6f);
        auto quiet = [&] { for (Heist::Rival& r : h.rival) { r.job = 0; r.think = 1e9f; r.bananas = 0; r.body.walk.path.clear(); } };
        auto grab = [&](int i, const vec3& head) {
            put(s, head, h.idols[i].pos, 0);
            s.step(1);
            put(s, head, h.idols[i].pos, 1);
            s.step(1);
        };
        quiet();
        h.bananas = 100;
        int cheap = -1;
        for (int i = 0; i < (int)h.idols.size(); ++i) if (h.idols[i].kind == 0 && cheap < 0) cheap = i;
        check(cheap >= 0, "there is something cheap to start with");
        grab(cheap, h.idols[cheap].pos + vec3(0, 0.3f, 0.6f));
        check(h.held >= 0 && h.bananas < 60, "gripping one on the belt buys it");
        put(s, home, home + vec3(0.2f, -0.1f, -0.2f), 1);
        s.step(3);
        check(h.held < 0 && h.income(0) > 2, "carried home, it earns");
        // one of theirs
        h.idols.push_back({2, 1, 0, -1, Heist::pedestal(1, 0) + Y * 0.72f, true});
        quiet();
        h.rival[0].body.place(vec3(25, 0, 25), 0, 0, 0);
        const int theirs = (int)h.idols.size() - 1, had = h.income(0);
        grab(theirs, Heist::pedestal(1, 0) + vec3(0.6f, 0.6f, 0));
        check(h.held >= 0 && h.idols[h.held].base == 1, "you can lift a neighbour's idol");
        quiet();
        put(s, home, home + vec3(0.2f, -0.1f, -0.2f), 1);
        s.step(3);
        check(h.income(0) == had + Heist::kind[2].rate, "and keep it once you are home");
        while (h.freeSlot(0) >= 0) h.idols.push_back({0, 0, h.freeSlot(0), -1, Heist::pedestal(0, h.freeSlot(0)) + Y * 0.72f, true});
        h.idols.push_back({3, 1, 1, -1, Heist::pedestal(1, 1) + Y * 0.72f, true});
        quiet();
        h.rival[0].body.place(vec3(25, 0, 25), 0, 0, 0);
        const size_t n = h.idols.size();
        grab((int)h.idols.size() - 1, Heist::pedestal(1, 1) + vec3(0.6f, 0.6f, 0));
        check(h.held < 0 && h.idols.size() >= n, "with a full den there is nothing to steal into, and nothing is lost");
        quiet();
        // a thief, and a slap
        h.idols.erase(h.idols.begin(), h.idols.end());
        h.idols.push_back({1, 0, 0, 1, Heist::pedestal(0, 0), true});
        Heist::Rival& v = h.rival[0];
        v.body.place(vec3(15, 0, 20), 0, 0, 0);
        v.stun = 0;
        put(s, v.body.walk.pos + vec3(0, 0.6f, 0.9f), v.body.walk.pos + Y * 0.55f, 0);
        s.in.hands[1].vel = vec3(3, 0, 0);
        s.step(1);
        s.in.hands[1].vel = vec3(0);
        check(!h.idols.empty() && h.idols[0].carrier < 0 && h.idols[0].base == 0 && v.stun > 0, "a slap makes a thief drop your idol");
        h.bananas = Heist::kGoal;
        s.step(2);
        check(h.winner == 0 && s.g.save().heistWins == 1, "ten thousand bananas wins");
        s.step(90 * 12);
        check(h.winner < 0 && h.bananas < 1000, "and a new market opens");
    }
    {   // Banana Heist left to itself: the neighbours play without anything going wrong
        Sim s(72, {}, true);
        s.g.travel(Z_HEIST);
        s.step(90 * 3);
        bool ok = true;
        for (int i = 0; i < 30 * 240; ++i) {
            s.in.dt = 1 / 30.0f;
            s.step();
            for (const auto& d : s.g.heist().idols) ok &= d.base >= -1 && d.base < 4 && d.carrier >= -1 && d.carrier < 4 && d.slot < 6;
            if (i % 300 == 0) ok &= finite(s);
        }
        int theirs = 0;
        for (const auto& d : s.g.heist().idols) theirs += d.base > 0;
        check(ok && (theirs > 0 || s.g.heist().winner > 0), "four minutes of the neighbours shopping and robbing (" + std::to_string(theirs) + " idols in their dens)");
    }
    {   // Jungle Nights
        using arcade::Jungle;
        Sim s(73, {}, true);
        s.g.travel(Z_JUNGLE);
        s.step(90 * 3);
        Jungle& j = s.g.jungle();
        check(s.g.zone() == Z_JUNGLE && j.state == 0 && j.night == 1 && finite(s), "you arrive by the fire, by day");
        auto carry = [&](const vec3& from, const vec3& to) {
            put(s, from + vec3(0, 0.6f, 0.4f), from, 0);
            s.step(1);
            put(s, from + vec3(0, 0.6f, 0.4f), from, 1);
            s.step(1);
            put(s, to + vec3(0, 0.6f, 0.4f), to, 1);
            s.step(1);
        };
        const float fuel = j.fuel;
        carry(j.logs[0].pos, Jungle::fire() + Y * 0.5f);
        check(j.fuel > fuel + 15 && j.logs[0].back > 0, "a log on the fire feeds it");
        carry(j.babies[0].pos + Y * 0.45f, Jungle::fire() + vec3(2.0f, 0.5f, 0));
        check(j.babies[0].saved && s.g.save().coins == 80, "a lost baby carried home is saved");
        // night, and caught in the dark with the other one in your arms
        j.left = 0.01f;
        s.step(2);
        check(j.state == 1, "the sun goes down");
        const vec3 far(34, 0.5f, 34);
        const vec3 where = j.babies[1].pos + Y * 0.45f;
        put(s, where + vec3(0, 0.3f, 0.4f), where, 0);
        s.step(1);
        put(s, where + vec3(0, 0.3f, 0.4f), where, 1);
        s.step(1);
        put(s, far, far + vec3(0.2f, -0.1f, -0.3f), 1);
        j.away = 0;
        j.beast.pos = vec3(far.x + 0.6f, 0, far.z);
        j.beast.path.clear();
        s.step(2);
        check(j.hearts == 2 && !j.babies[1].saved && j.babies[1].hand < 0, "it catches you, and the baby stays out there");
        // safe by the fire
        j.fuel = 100;
        put(s, Jungle::fire() + vec3(0, 0.5f, 1.8f), Jungle::fire() + vec3(0.3f, 0.3f, 1.5f), 0);
        bool out = true;
        for (int i = 0; i < 90 * 30; ++i) { s.step(1); j.fuel = 100; out &= glm::length(glm::vec2(j.beast.pos.x - 22, j.beast.pos.z - 22)) >= j.light() - 0.05f; }
        check(out && j.hearts == 2, "it will not come into the light");
        for (int night = 1; night <= Jungle::kNights && j.state < 2; ++night) {
            j.fuel = 100;
            if (j.state == 0) { j.left = 0.01f; s.step(2); }
            j.left = 0.01f;
            s.step(2);
        }
        check(j.state == 2 && s.g.save().jungleWins == 1 && s.g.save().jungleBest == Jungle::kNights && finite(s), "five mornings and you have made it");
        s.step(90 * 12);
        check(j.state == 0 && j.night == 1 && j.hearts == Jungle::kHearts, "and it starts again");
        j.left = 0.01f;
        s.step(2);
        j.fuel = 0;
        for (int i = 0; i < 3; ++i) {
            put(s, far, far + vec3(0.2f, -0.1f, -0.3f), 0);
            j.away = 0;
            j.beast.pos = vec3(far.x + 0.6f, 0, far.z);
            j.beast.path.clear();
            s.step(2);
        }
        check(j.state == 3 && j.hearts == 0, "three times caught and it is over");
    }
    {   // Banana Bandit
        using arcade::Bandit;
        Sim s(74, {}, true);
        s.g.travel(Z_BANDIT);
        s.step(90 * 3);
        Bandit& q = s.g.bandit();
        check(s.g.zone() == Z_BANDIT && finite(s), "you arrive in the village");
        int bad = 0, rangers = 0;
        for (const Bandit::One& o : q.who) { bad += o.role == Bandit::BANDIT; rangers += o.role == Bandit::RANGER; }
        check(bad == 1 && rangers == 1, "one bandit, one ranger");
        // bots on their own, many rounds: how long they last and who wins
        int rounds = 0, byBandit = 0, state = q.state;
        float t = 0, shortest = 1e9f, total = 0;
        for (int i = 0; i < 30 * 60 * 45 && rounds < 20; ++i) {
            s.in.dt = 1 / 30.0f;
            s.in.head = vec3(14, 40, 14);   // out of everybody's way
            s.restHands();
            if (q.state != Bandit::OVER) q.who[0].out = true;   // you sit this one out
            s.step();
            if (q.state == Bandit::PLAY) t += 1 / 30.0f;
            if (q.state == Bandit::OVER && state != Bandit::OVER) { ++rounds; byBandit += q.winner == Bandit::BANDIT; shortest = std::min(shortest, t); total += t; t = 0; }
            state = q.state;
        }
        check(rounds == 20 && shortest > 12 && total / 20 > 30 && byBandit >= 3 && byBandit <= 15, "twenty rounds: " + std::to_string((int)(total / std::max(1, rounds))) + " s each on average, shortest " + std::to_string((int)shortest) + " s, bandit won " + std::to_string(byBandit));
        s.in.dt = 1 / 90.0f;
        // you as ranger, and the wrong monkey
        arcade::Ctx c;
        std::vector<GameEvent> ev;
        Rng rng(5);
        Save sv;
        c.rng = &rng;
        c.save = &sv;
        c.ev = &ev;
        const Map& m = s.g.map(Z_BANDIT);
        q.deal(c, m, Bandit::RANGER);
        q.state = Bandit::PLAY;
        q.left = 100;
        int wrong = q.bandit == 1 ? 2 : 1;
        const vec3 from(14, 0.8f, 16);
        c.head = from;
        q.who[wrong].body.place(vec3(14, 0, 18), 0, 0, 0);
        for (int i = 1; i < Bandit::kMonkeys; ++i) if (i != wrong) q.who[i].body.place(vec3(3, 0, 3 + i), 0, 0, 0);
        const int hit = q.shoot(c, m, 0, from, glm::normalize(vec3(14, 0.6f, 18) - from));
        check(hit == wrong && q.who[wrong].out && !q.who[0].sling && q.slingDown, "sling the wrong monkey and you drop the sling");
        q.cool = 0;
        for (Bandit::One& o : q.who) o.cool = 100;
        c.hands[1].active = true;
        c.hands[1].pos = q.slingAt;
        q.update(c, m);
        check(!q.who[0].sling && q.slingDown, "and you cannot snatch it straight back");
        q.deal(c, m, Bandit::RANGER);
        q.state = Bandit::PLAY;
        q.left = 100;
        q.who[q.bandit].body.place(vec3(14, 0, 18), 0, 0, 0);
        for (int i = 1; i < Bandit::kMonkeys; ++i) if (i != q.bandit) q.who[i].body.place(vec3(3, 0, 3 + i), 0, 0, 0);
        q.shoot(c, m, 0, from, glm::normalize(vec3(14, 0.6f, 18) - from));
        check(q.state == Bandit::OVER && q.winner == Bandit::VILLAGER && sv.banditWins == 1, "sling the bandit and the village wins");
        q.deal(c, m, Bandit::BANDIT);
        q.state = Bandit::PLAY;
        q.left = 100;
        for (int i = 1; i < Bandit::kMonkeys; ++i) {
            q.cool = 0;
            c.hands[1].pos = q.who[i].body.walk.pos + Y * 0.6f;
            for (Bandit::One& o : q.who) o.cool = 100;
            q.update(c, m);
        }
        check(q.state == Bandit::OVER && q.winner == Bandit::BANDIT && sv.banditWins == 2, "as the bandit, splat everyone and you win");
        s.tapWatch();
        s.step(90 * 4);
        check(s.g.hobsOpen(), "the watch works in the village");
    }
    // one of the newer games on its own: a hand can be put anywhere
    struct Solo {
        arcade::Ctx c;
        std::vector<GameEvent> ev;
        Rng rng{77};
        Save save;
        Solo(const vec3& head) { c.ev = &ev; c.rng = &rng; c.save = &save; c.head = head; for (HandIn& h : c.hands) { h.active = true; h.pos = head - Y * 0.4f; } }
        void step(arcade::Mini& g, const Map& m, float seconds) { for (float t = 0; t < seconds; t += c.dt) { ev.clear(); g.update(c, m); c.time += c.dt; c.grab[0] = c.grab[1] = false; } }
        bool saw(GameEvent::Type t) const { for (const GameEvent& e : ev) if (e.type == t) return true; return false; }
    };
    for (int zone : {Z_SCRIBBLE, Z_BONGO, Z_CANOPY}) {
        Sim s(80 + zone, {}, true);
        s.g.travel(zone);
        s.step(90 * 3);
        check(s.g.zone() == zone && finite(s), std::string("you arrive, and it draws: ") + s.g.map().name);
    }
    {   // Scribble Beast
        using arcade::Scribble;
        Map m;
        Scribble::build(m);
        std::vector<int> open, seen(Scribble::kCells * Scribble::kCells, 0);
        open.push_back(0);
        seen[0] = 1;
        for (size_t i = 0; i < open.size(); ++i) for (int d = 0; d < 4; ++d) {
            const int x = open[i] % Scribble::kCells + (d == 0) - (d == 1), z = open[i] / Scribble::kCells + (d == 2) - (d == 3);
            if (!Scribble::wall(x, z) && !seen[z * Scribble::kCells + x]) { seen[z * Scribble::kCells + x] = 1; open.push_back(z * Scribble::kCells + x); }
        }
        int cells = 0, ends = 0;
        for (int z = 0; z < Scribble::kCells; ++z) for (int x = 0; x < Scribble::kCells; ++x) if (!Scribble::wall(x, z)) { ++cells; ends += Scribble::wall(x + 1, z) + Scribble::wall(x - 1, z) + Scribble::wall(x, z + 1) + Scribble::wall(x, z - 1) == 3; }
        check((int)open.size() == cells, "every corner of the notebook can be reached");
        check(ends <= 4, "and there is hardly a dead end: " + std::to_string(ends));
        Solo q(Scribble::board() + vec3(0, -0.4f, 1.1f));
        Scribble g;
        g.enter(q.c, m);
        const vec3 dir = glm::normalize(vec3(0, -0.35f, -1));
        auto point = [&](float x, float y, float trigger) { q.c.hands[1].pos = Scribble::board() + vec3(x, y, 0) - dir * 0.5f; q.c.hands[1].trigger = trigger; q.step(g, m, 0.01f); };
        q.c.hands[0].active = false;
        point(1.10f, 0.22f, 0); point(1.10f, 0.22f, 1); point(1.10f, 0.22f, 0);
        check(g.state == Scribble::DRAW, "an empty page does not come alive");
        point(-1.02f, 0.20f, 0); point(-1.02f, 0.20f, 1); point(-1.02f, 0.20f, 0);
        check(g.ink == 1, "the red crayon is picked by pointing at it");
        point(-0.3f, -0.4f, 0);
        for (int i = 0; i <= 60; ++i) { const float a = i * 0.105f; point(std::cos(a) * 0.3f, std::sin(a) * 0.4f, 1); }
        point(0, 0, 0);
        const int drawn = (int)g.segs.size();
        check(drawn > 30 && g.segs[0].ink == 1, "holding the trigger draws a line");
        for (int i = 0; i < 4000; ++i) g.line({0, 0}, {0.1f, 0});
        check((int)g.segs.size() == Scribble::kMaxSegs, "the crayon runs out");
        g.segs.resize(drawn);
        point(1.10f, 0.22f, 1); point(1.10f, 0.22f, 0);
        float low = 9, high = -9, wide = 0;
        for (const auto& s : g.segs) { low = std::min(low, s.a.y); high = std::max(high, s.a.y); wide = std::max(wide, std::fabs(s.a.x)); }
        check(g.state == Scribble::BIRTH && g.has(1) && !g.has(2) && g.hull.size() > 6 && low > -0.05f && high < 1.05f && high > 0.9f && wide < 0.7f, "DONE cuts it out, stands it up, and makes a red one fast");
        q.c.hands[1].pos = q.c.head;
        bool sent = false;
        for (int i = 0; i < 90 * 4 && g.state == Scribble::BIRTH; ++i) { q.step(g, m, 0.01f); sent |= q.saw(GameEvent::Teleport); }
        check(g.state == Scribble::RUN && sent, "you get a head start");
        bool fair = true;
        for (const auto& r : g.rubber) fair &= r.state == 0 && !Scribble::wall((int)(r.pos.x / Scribble::kCell), (int)(r.pos.z / Scribble::kCell));
        check(fair, "three rubbers lie where you can walk");
        // standing still
        q.c.head = Scribble::cell(6, 0) + Y * 0.5f;
        float took = 0;
        while (took < 60 && g.hearts == 3) { q.step(g, m, 0.1f); took += 0.1f; }
        check(g.hearts == 2 && took > 7 && took < 40, "stand still and it finds you, after " + std::to_string((int)took) + " s");
        // on top of the walls
        g.stun = 0;
        g.beast.pos = Scribble::cell(3, 0);
        q.c.head = Scribble::cell(2, 1) + Y * (Scribble::kWallH + 0.5f);
        took = 0;
        while (took < 60 && g.hearts == 2) { q.step(g, m, 0.1f); took += 0.1f; }
        check(g.hearts == 1, "climbing on the blocks does not save you");
        // grab one, throw it
        g.beast.pos = Scribble::cell(3, 0);
        g.beast.path.clear();
        g.stun = 0.39f;
        q.c.head = Scribble::cell(0, 0) + Y * 0.5f;
        g.rubber[0].pos = q.c.head + vec3(0.2f, 0, 0);
        g.rubber[0].state = 0;
        q.c.hands[1].pos = g.rubber[0].pos;
        q.c.hands[1].squeeze = 1;
        q.c.grab[1] = true;
        q.step(g, m, 0.01f);
        check(g.rubber[0].state == 1, "a rubber is picked up");
        q.c.hands[1].vel = vec3(5, 1.2f, 0);
        q.c.hands[1].squeeze = 0;
        const int whole = (int)g.segs.size();
        for (int i = 0; i < 120 && !g.hits; ++i) { q.step(g, m, 0.01f); q.c.hands[1].vel = vec3(0); }
        int left = 0;
        for (const auto& s : g.segs) left += s.alive;
        check(g.hits == 1 && left < whole && left > whole / 2 && g.stun > 1, "thrown at it, it rubs out a piece and dazes it");
        for (int i = 0; i < 4; ++i) { g.stun = 0; g.rubber[1] = {g.beast.pos + Y * 1.0f, vec3(0), 2, -1, 0}; q.step(g, m, 0.01f); }
        check(g.state == Scribble::WON && q.save.scribbleWins == 1 && q.save.scribbleBest == 1 && q.save.coins == 90, "five and it is gone, and you are paid");
        q.step(g, m, 7);
        check(g.state == Scribble::DRAW && g.level == 2 && g.segs.empty(), "then a clean page, one level up");
        // every colour runs for a while without trouble
        bool good = true;
        for (int ink = 0; ink < Scribble::kInks; ++ink) {
            g.ink = ink;
            g.segs.clear();
            for (int i = 0; i < 40; ++i) g.line({i * 0.01f, 0}, {i * 0.01f + 0.01f, 0.3f * (i & 1)});
            g.finishDrawing(q.c);
            for (int k = 0; k < 40; ++k) { q.c.head = Scribble::cell((k * 5) % 2 ? 0 : 12, (k / 2) % 2 ? 0 : 12) + Y * 0.5f; g.hearts = 3; q.step(g, m, 1); good &= std::isfinite(g.beast.pos.x + g.beastY) && g.beast.pos.x > 0 && g.beast.pos.x < Scribble::kSize && g.beast.pos.z > 0 && g.beast.pos.z < Scribble::kSize; }
            good &= g.state == Scribble::RUN;
            g.toBoard(q.c);
        }
        check(good, "every colour of beast keeps to the page");
        g.segs.clear();
        g.ink = 0;
        for (int i = 0; i < 20; ++i) g.line({0, i * 0.01f}, {0, i * 0.01f + 0.01f});
        g.finishDrawing(q.c);
        q.step(g, m, 4);
        for (int k = 0; k < 3; ++k) { g.stun = 0; g.beastY = 0; q.c.head = g.beast.pos + Y * 0.5f; for (auto& r : g.rubber) r = {vec3(0), vec3(0), 3, -1, 99}; q.step(g, m, 0.01f); }
        check(g.state == Scribble::LOST, "three catches and you lose");
        q.step(g, m, 8);
        check(g.state == Scribble::DRAW && g.level == 1, "and start again");
    }
    {   // Bongo Battle
        using arcade::Bongo;
        Map m;
        Bongo::build(m);
        for (int s = 0; s < songs::kSongs; ++s) {
            bool charted = true;
            for (const char* p : songs::kSong[s].lead) charted &= std::string(p).size() == (size_t)songs::kSteps;
            const SoundData band = makeBand(s, s & 1);
            float top = 0;
            bool fine = true;
            for (int16_t v : band.pcm) top = std::max(top, std::fabs((float)v));
            fine = top > 3000 && std::fabs((float)band.pcm.size() / band.rate - songs::phraseLen(s) - 0.35f) < 0.05f;
            check(charted && fine, std::string(songs::kSong[s].name) + ": whole phrases, and a band as long as each");
        }
        Solo q(vec3(13, 0.5f, 15.2f));
        Bongo g;
        g.enter(q.c, m);
        auto slap = [&](int h, int l) { q.c.hands[h].pos = g.drum(l) - glm::normalize(vec3(0, -0.35f, -1)) * 0.06f; q.c.hands[h].vel = vec3(0, -2, 0); };
        auto away = [&] { for (HandIn& h : q.c.hands) { h.pos = q.c.head + Y * 0.4f; h.vel = vec3(0); } };
        slap(1, 1);
        q.step(g, m, 0.01f);
        away();
        check(g.state == Bongo::PICK, "the second rival waits until you beat the first");
        q.c.dt = 1 / 72.0f;
        // the whole of a song: spot on, sloppy, or not at all
        auto play = [&](int song, int every) {
            g.state = Bongo::PICK;
            away();
            q.step(g, m, 0.01f);
            slap(1, song);
            q.step(g, m, 0.01f);
            away();
            int bands = 0;
            for (int i = 0; i < 72 * 120 && g.state == Bongo::PLAY; ++i) {
                away();
                int h = 0, count = 0;
                for (const auto& n : g.notes) if (++count % every == 0 && !n.state && n.at <= g.clock + q.c.dt && h < 2) slap(h++, n.lane);
                q.step(g, m, 0.001f);
                for (const GameEvent& e : q.ev) if (e.type == GameEvent::Sfx) bands += e.id >= SND_BAND0;
            }
            away();
            return bands;
        };
        const int bands = play(0, 1);
        check(g.state == Bongo::OVER && g.won && g.stars == 3 && g.missed == 0 && g.perfect == g.hit && g.hit > 40, "played back right, every note counts: " + std::to_string(g.hit));
        check(bands == songs::kPhrases * 2, "the band plays every phrase once");
        check(q.save.bongoBeat == 1 && q.save.bongoBest == g.hit && q.save.bongoWins == 1 && q.save.coins == 175, "the win is saved and paid");
        q.step(g, m, 8);
        check(g.state == Bongo::PICK, "then you pick again");
        play(1, 1);
        check(g.won && g.missed == 0 && q.save.bongoBeat == 2, "the second song can be played whole");
        play(2, 1);
        check(g.won && g.missed == 0 && q.save.bongoBeat == 3, "and the third, " + std::to_string(g.hit) + " notes");
        play(0, 2);
        check(!g.won && g.state == Bongo::OVER, "half the notes is not enough");
        const float held = g.clock;
        play(0, 9999);
        check(!g.won && g.clock > 15 && g.clock < held + 0.01f, "and doing nothing loses, but not at once: " + std::to_string((int)g.clock) + " s");
    }
    {   // Canopy Defense
        using arcade::Canopy;
        Map m;
        Canopy::build(m);
        Solo q(vec3(7.25f, 0.5f, 8.5f));
        Canopy g;
        g.enter(q.c, m);
        auto carry = [&](const vec3& from, const vec3& to) {
            HandIn& h = q.c.hands[1];
            h.vel = vec3(0);
            h.pos = from;
            h.squeeze = 1;
            q.c.grab[1] = true;
            q.step(g, m, 0.01f);
            const bool got = g.held[1].on;
            h.pos = to + Y * 0.4f;
            q.step(g, m, 0.01f);
            h.squeeze = 0;
            q.step(g, m, 0.01f);
            h.pos = q.c.head;
            return got;
        };
        auto shelf = [&](int k) { return Canopy::shelf(k) + Y * 0.55f; };
        const vec3 spot(9.0f, 0, 3.3f);
        check(carry(shelf(3), spot) && g.money == 0, "the dearest monkey costs all you have");
        g.enter(q.c, m);
        g.money = 90;
        check(!carry(shelf(0), spot) && g.towers.empty(), "no money, no monkey");
        g.money = 300;
        check(carry(shelf(0), spot) && g.towers.size() == 1 && g.money == 200, "a thrower is carried out and paid for");
        carry(shelf(0), vec3(9.0f, 0, 2.4f));
        check(g.towers.size() == 1 && g.money == 200, "not on the trail, and nothing is paid");
        carry(shelf(0), spot + vec3(0.1f, 0, 0));
        check(g.towers.size() == 1 && g.towers[0].level == 2 && g.money == 100, "two of a kind join");
        carry(spot + Y * 0.32f, vec3(5.0f, 0, 3.4f));
        check(g.towers.size() == 1 && xzDist(g.towers[0].pos, vec3(5.0f, 0, 3.4f)) < 0.01f && g.money == 100, "a monkey can be moved for nothing");
        carry(g.towers[0].pos + Y * 0.32f, Canopy::basket());
        check(g.towers.empty() && g.money == 220, "or sold");
        HandIn& h = q.c.hands[1];
        h.pos = Canopy::gong();
        h.vel = vec3(0, 0, -2);
        q.step(g, m, 0.01f);
        h.pos = q.c.head;
        h.vel = vec3(0);
        check(g.state == Canopy::WAVE && g.wave == 1, "the gong starts a wave");
        q.step(g, m, 3);
        check(!g.bugs.empty(), "bugs come out of the log");
        const float hp = g.bugs[0].hp;
        const size_t many = g.bugs.size();
        h.pos = Canopy::along(g.bugs[0].d) + Y * 0.1f;
        h.vel = vec3(2, 0, 0);
        q.step(g, m, 0.01f);
        h.pos = q.c.head;
        h.vel = vec3(0);
        check(g.bugs.size() < many || g.bugs[0].hp < hp, "and can be slapped");
        // the whole game, for somebody who buys sensibly, and for somebody who does nothing
        auto game = [&](bool buys) {
            Solo w(vec3(7.25f, 0.5f, 8.5f));
            w.c.dt = 1 / 45.0f;
            Canopy k;
            k.enter(w.c, m);
            static const float at[10][2] = {{9.0f, 3.3f}, {10.7f, 5.0f}, {7.0f, 3.3f}, {10.7f, 7.5f}, {8.0f, 10.7f}, {3.3f, 8.0f}, {5.4f, 3.3f}, {3.3f, 6.3f}, {5.5f, 10.7f}, {10.7f, 10.0f}};
            static const int what[10] = {0, 0, 2, 1, 0, 1, 3, 0, 2, 3};
            for (int i = 0; i < 1300 && k.state < Canopy::WON; ++i) {
                if (buys) for (int n = 0; n < 10; ++n) {
                    const vec3 p(at[n][0], 0, at[n][1]);
                    Canopy::Tower* here = nullptr;
                    for (auto& t : k.towers) if (xzDist(t.pos, p) < 0.1f) here = &t;
                    if (here && (here->level > 2 || (int)k.towers.size() < 6 || (here->level > 1 && k.wave < 7))) continue;
                    const int cost = Canopy::kind[what[n]].cost * (here ? here->level : 1);
                    if (k.money < cost) break;
                    k.money -= cost;
                    if (here) ++here->level; else k.towers.push_back({what[n], 1, p, 0, 0, 0});
                    break;
                }
                w.step(k, m, 1);
            }
            std::printf("    canopy, %s: %s at wave %d, %d lives, %d towers, %d bucks\n", buys ? "buying" : "idle", k.state == Canopy::WON ? "won" : k.state == Canopy::LOST ? "lost" : "still going", k.wave, k.lives, (int)k.towers.size(), k.money);
            return std::pair<int, int>(k.state, k.wave);
        };
        const auto good = game(true), idle = game(false);
        check(good.first == Canopy::WON, "sensible buying can hold all ten waves");
        check(idle.first == Canopy::LOST && idle.second >= 2 && idle.second <= 4, "doing nothing loses early");
    }
    {   // what you have won is kept
        Save a;
        a.towerBest = 91; a.towerWins = 2; a.heistWins = 3; a.jungleBest = 4; a.jungleWins = 5; a.banditWins = 6; a.scribbleBest = 7; a.scribbleWins = 8; a.bongoBeat = 2; a.bongoWins = 9; a.bongoBest = 77; a.canopyBest = 10; a.canopyWins = 11;
        storeSave("arcade_test.sav", a);
        Save b;
        check(loadSave("arcade_test.sav", b), "the save file reads back");
        std::remove("arcade_test.sav");
        check(b.towerBest == 91 && b.towerWins == 2 && b.heistWins == 3 && b.jungleBest == 4 && b.jungleWins == 5 && b.banditWins == 6 && b.scribbleBest == 7 && b.scribbleWins == 8 && b.bongoBeat == 2 && b.bongoWins == 9 && b.bongoBest == 77 && b.canopyBest == 10 && b.canopyWins == 11, "records and wins survive the save file");
    }
}

// The sixteen of party.h: each is left alone, played by somebody who knows how, won, and started again.
static void testParty(int only) {
    if (only < 0 || only == 0) {   // the rules of chess
        std::function<long(const chess::State&, int)> perft = [&](const chess::State& s, int d) -> long { long n = 0; const auto l = chess::legal(s); for (const chess::Move& m : l) { if (m.promo) n += 3 * (d == 1 ? 1 : perft(chess::after(s, m), d - 1)); n += d == 1 ? 1 : perft(chess::after(s, m), d - 1); } return n; };
        check(perft(chess::start(), 3) == 8902 && perft(chess::start(), 4) == 197281, "chess: every opening of four half moves is there, and no other");
        chess::State k{};   // castling, pins and taking in passing: the well-known test position, up to where it matters which piece a pawn becomes
        static const char* const rows[8] = {"r...k..r", "p.ppqpb.", "bn..pnp.", "...PN...", ".p..P...", "..N..Q.p", "PPPBBPPP", "R...K..R"};
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) { static const std::string who = ".PNBRQK"; const char q = rows[7 - y][x]; const size_t w = who.find((char)std::toupper(q)); k.b[y * 8 + x] = (int8_t)(std::islower(q) ? -(int)w : (int)w); }
        k.white = true; k.castle = 15; k.ep = -1;
        check(perft(k, 1) == 48 && perft(k, 2) == 2039 && perft(k, 3) == 97862, "chess: castling, pins and taking in passing");
        double worst = 0;   // Kong thinks about one move a frame
        for (const chess::Move& m : chess::legal(k)) { const auto t0 = std::chrono::steady_clock::now(); chess::search(chess::after(k, m), 2, -32000, 32000); worst = std::max(worst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
        std::printf("    the longest Kong thinks about one move in a crowded position: %.1f ms\n", worst);
    }
    for (int g = 0; g < arcade::kMore; ++g) {
        if (only >= 0 && only != g) continue;
        Map m;
        arcade::kMoreGame[g].build(m);
        const Marker* spawn = m.marker("spawn");
        check(spawn && m.nav.walkable(spawn->pos), m.name + ": there is somewhere to stand");
        if (!spawn) continue;
        std::unique_ptr<arcade::More> q(arcade::kMoreGame[g].make());
        q->id = g;
        std::vector<GameEvent> ev;
        Rng rng(77 + g);
        Save save;
        arcade::Ctx c;
        c.ev = &ev; c.rng = &rng; c.save = &save; c.dt = 1 / 60.0f;
        size_t most = 0, folk = 0;
        double slow = 0;
        bool sound = true, words = true;
        auto put = [&](const vec3& floor) { c.head = floor + Y * 0.75f; c.look = glm::angleAxis(3.14159f, Y); for (int h = 0; h < 2; ++h) { c.hands[h] = HandIn(); c.hands[h].active = true; c.hands[h].pos = c.head + vec3(h ? 0.3f : -0.3f, -0.4f, -0.2f); } };
        auto look = [&] {
            SceneFrame f;
            MeshData d;
            Builder b(&d);
            q->draw(c, m, f, b);
            for (const auto& v : d.v) sound &= std::isfinite(v.pos.x) && std::isfinite(v.pos.y) && std::isfinite(v.pos.z);
            most = std::max(most, d.v.size());
            folk = std::max(folk, f.chars.size());
            std::string big, small;
            q->wrist(big, small);
            words &= !big.empty() && !small.empty() && big.size() <= 14 && small.size() <= 40 && !q->objective().empty();
        };
        auto run = [&](float seconds, bool plays) {
            int n = 0;
            for (float t = 0; t < seconds; t += c.dt, ++n) {
                ev.clear();
                c.grab[0] = c.grab[1] = false;
                if (plays) q->bot(c, m);
                const auto t0 = std::chrono::steady_clock::now();
                q->update(c, m);
                slow = std::max(slow, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
                c.time += c.dt;
                for (const GameEvent& e : ev) if (e.type == GameEvent::Teleport) put(e.pos);
                if (n % 60 == 0) look();
                if (plays && q->phase == 1) return true;
            }
            return false;
        };
        put(spawn->pos);
        q->enter(c, m);
        run(45, false);
        check(sound, m.name + ": left alone for a while, it stays in one piece");
        put(spawn->pos);
        q->enter(c, m);
        check(q->phase == 0, m.name + ": it starts again");
        const float from = c.time;
        bool won = false;
        int lost = 0;
        for (int tries = 0; tries < 3 && !won; ++tries) {
            const float t0 = c.time;
            int was = 0;
            while (c.time - t0 < (g == 0 ? 1500 : 600) && !won) { won = run(1, true); if (std::getenv("PARTY_LOG") && (int)(c.time - from) % 20 == 0) { std::string x, y; q->wrist(x, y); std::printf("%.0f %s | %s | %s  head %.1f %.1f %.1f hand %.1f %.1f %.1f\n", c.time - from, x.c_str(), y.c_str(), q->objective().c_str(), c.head.x, c.head.y, c.head.z, c.hands[1].pos.x, c.hands[1].pos.y, c.hands[1].pos.z); } lost += q->phase == 2 && was != 2; was = q->phase; }
        }
        std::printf("    %-18s won after %.0f s, %d lost; up to %zu vertices, %zu apes; slowest step %.1f ms\n", m.name.c_str(), won ? c.time - from : -1.0f, lost, most, folk, slow);
        check(won, m.name + ": it can be won");
        check(save.moreWins[g] == 1 && save.moreBest[g] > 0 && save.coins > 0, m.name + ": the win, the record and the coins are kept");
        run(13, false);
        check(q->phase == 0, m.name + ": and then there is another round");
        check(sound && words, m.name + ": nothing drawn or written is broken");
        check(most < 130000 && folk <= 36, m.name + ": the headset can draw it");
        for (int w : {0, 1, 2, 9}) { put(spawn->pos); q->enter(c, m); vec3 h = c.head, a = h; q->shot(c, m, w, h, a); check(glm::length(a - h) > 0.1f, "a picture"); --g_pass; }
    }
    if (only >= 0) return;
    Save a, b;
    for (int i = 0; i < arcade::kMore; ++i) { a.moreBest[i] = 10 + i; a.moreWins[i] = i + 1; }
    storeSave("party_test.sav", a);
    check(loadSave("party_test.sav", b), "the save file reads back");
    std::remove("party_test.sav");
    bool same = true;
    for (int i = 0; i < arcade::kMore; ++i) same &= b.moreBest[i] == a.moreBest[i] && b.moreWins[i] == a.moreWins[i];
    check(same, "all sixteen records survive the save file");
}

int runGameTest(const char* group) {
    const std::string g = group;
    if (g.empty() || g == "maps") testMaps();
    if (g.empty() || g == "husk") testHusk();
    if (g.empty() || g == "match") testMatch();
    if (g.empty() || g == "misc") testMisc();
    if (g.empty() || g == "nights") testNights();
    if (g.empty() || g == "hobs") testHobs();
    if (g.empty() || g == "planets") testPlanets();
    if (g.empty() || g == "arcade") testArcade();
    if (g.empty() || g.rfind("party", 0) == 0) testParty(g.size() > 5 ? std::atoi(g.c_str() + 5) : -1);
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
