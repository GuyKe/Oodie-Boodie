#include "game_test.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>

#include "audio/audio.h"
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
        if (g.flying()) { const vec3 d = g.flight(); in.head += d; for (HandIn& h : in.hands) h.pos += d; }   // the app does this with the whole play space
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
        s.press(-0.32f, -0.235f);
        check(s.g.hobsPage() == Game::HOBS_GAME, "the facility's picture opens its page");
        s.press(-0.70f, -0.405f);
        check(s.g.hobsPage() == Game::HOBS_GAMES, "and back");
        s.tapWatch();
        check(!s.g.hobsOpen(), "a second tap puts it away");
        s.tapWatch();
        s.step(90);
        check(s.g.hobsOpen() && !s.g.hobsBooting(), "it is quicker the second time");
        s.press(-0.32f, -0.235f);
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_FACILITY && !s.g.hobsOpen() && !s.g.items().list.empty(), "PLAY goes to the facility");
        check(s.g.titleLeft() > 8 && s.g.titleLeft() < Game::kTitleTime, "where the title plays");
        const Map& m = s.g.map(0);
        check(xzDist(s.in.head, m.marker("spawn")->pos) < 0.5f, "at the usual starting place");
        s.tapWatch();
        s.step(90 * 2);
        check(s.g.hobsOpen(), "the watch works in the safe zone");
        s.press(-0.32f, -0.235f);
        s.press(-0.19f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_NEXUS, "and leads back to the station");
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

// ------------------------------------------------------------------------------------------------ Monk Games
static void testMonk() {
    std::printf("Monk Games\n");
    auto said = [](Sim& s, int id) { for (const GameEvent& e : s.seen) if (e.type == GameEvent::Sfx && e.id == id) return true; return false; };
    auto grip = [](Sim& s, int h, const vec3& at) { s.in.hands[h].squeeze = 0; s.in.hands[h].pos = at; s.step(2); s.in.hands[h].squeeze = 1; s.step(2); s.in.hands[h].squeeze = 0; s.step(1); };
    {   // from the menu and home again
        Sim s(71, {}, true);
        s.step(30);
        s.tapWatch();
        s.step(90 * 4);
        s.press(0.32f, -0.235f);
        check(s.g.hobsPage() == Game::HOBS_GAME, "its picture opens its page");
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_MONK && !s.g.hobsOpen(), "PLAY goes to the dormitory");
        check(s.g.map().nav.walkable(flat(s.in.head)), "there is floor under your feet");
        bool music = false;
        for (const GameEvent& e : s.seen) music |= e.type == GameEvent::Music && e.id == MUS_MONK;
        check(music, "it has its own music");
        s.tapWatch();
        s.step(90 * 2);
        s.press(-0.32f, -0.235f);
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        check(s.g.zone() == Z_FACILITY && flat(s.in.head - s.g.map(0).marker("spawn")->pos) == vec3(0), "the watch leads on to the facility, at its front door");
        s.tapWatch();
        s.step(90 * 2);
        s.press(0.32f, -0.235f);
        s.press(0.54f, -0.405f);
        s.step(90 * 2);
        grip(s, 1, s.g.map().marker("exit")->pos);
        s.step(90 * 2);
        check(s.g.zone() == Z_HUB, "the little teal door is the way out");
    }
    Sim s(72);
    s.g.setHusk(false);
    s.g.travel(Z_MONK);
    s.step(90 * 2);
    const Map& m = s.g.map(Z_MONK);
    monk::Hall& q = s.g.hall();
    const Marker* beds = m.marker("beds");
    check(beds && (int)beds->pos.x == monk::kBeds, "as many beds as the screen says");
    {
        std::vector<int> n;
        for (const auto& a : q.apes) if (a.number) n.push_back(a.number);
        std::sort(n.begin(), n.end());
        check(n.size() == 17 && std::unique(n.begin(), n.end()) == n.end(), "every monkey has a number of its own");
        bool free = true;
        for (const auto& g : q.gold) { vec3 push; free &= !m.bakeWorld.depenetrate(g.pos, 0.10f, push) && g.pos.y > 0.3f && g.pos.y < 8; }
        check(free && q.gold.size() == 12, "twelve golden bananas, none inside a mattress");
        bool air = true;
        for (const auto& a : q.apes) if (a.kind == monk::Hall::SITTER) { CastHit h; air &= m.bakeWorld.raycast(a.pos + Y * 0.3f, -Y, 2, h) && h.distance < 0.45f; }
        check(air, "whoever sits, sits on a bed");
    }
    {   // the beds and stairs carry you
        int steps = 0, good = 0;
        for (float x = 1.0f; x < 11.2f; x += 0.3f) {   // up a stair on the left, seen from above
            CastHit h;
            const float z = 10.4f + 3 * 7.1f + 0.8f;
            if (!m.bakeWorld.raycast({x, 9, z}, -Y, 12, h)) continue;
            ++steps;
            const float y = 9 - h.distance;
            CastHit h2;
            const bool ok = m.bakeWorld.raycast({x + 0.3f, 9, z}, -Y, 12, h2) && y - (9 - h2.distance) < 0.45f && y >= 9 - h2.distance - 0.02f;
            good += ok;
        }
        check(steps > 30 && good == steps, "a stair climbs evenly to the top row");
        CastHit h;
        check(m.bakeWorld.raycast({1.4f, 9, 14.5f}, -Y, 9, h) && 9 - h.distance > 5.8f, "the top beds hold you up");
        CollisionWorld w;
        w.setMesh(m.b.cpos, m.b.cidx);
        ArmLocomotion a(&w);
        const vec3 hands[2] = {vec3(-0.25f, 0.6f, -0.2f), vec3(0.25f, 0.6f, -0.2f)};
        a.reset(vec3(0, 0.75f, 0), hands, {7.6f, 3.9f, 14.5f});
        for (int i = 0; i < 300; ++i) { a.update(1 / 90.0f, vec3(0, 0.75f, 0), hands); }
        check(a.headWorld().y > 3.0f && a.headWorld().y < 5.0f, "and you do not sink through one");
    }
    {   // a number at the desk
        s.in.hands[0].pos = m.marker("desk")->pos + Y;
        s.step(5);
        const int before = s.g.save().monkNo;
        s.in.hands[0].pos = m.marker("desk")->pos;
        s.step(5);
        const int mine = s.g.save().monkNo;
        bool twin = false;
        for (const auto& a : q.apes) twin |= a.number == mine;
        check(before == 0 && mine > 0 && mine <= monk::kBeds && !twin, "a hand on the plate gives you a number nobody else has");
        s.in.hands[0].pos += Y;
        s.step(5);
        s.in.hands[0].pos -= Y;
        s.step(5);
        check(s.g.save().monkNo == mine, "and you keep it");
        std::string big, small;
        q.wrist(s.g.save(), big, small);
        check(big == "PLAYER " + monk::digits(mine), "the watch says so");
        s.restHands();
    }
    {   // the pillow fight
        s.in.head = {monk::kMid, 0.75f, 34};
        s.restHands();
        q.pillows[0].pos = s.in.hands[1].pos;
        q.pillows[0].vel = vec3(0);
        s.in.hands[1].squeeze = 1;
        s.step(3);
        check(q.pillows[0].held == 1, "grip picks a pillow up");
        auto& a = q.apes[0];
        a.pos = a.walk.pos = {monk::kMid, 0, 31.5f};
        a.walk.path.clear();
        a.walk.wp = 0;
        a.wait = 99;
        s.step(5);
        const vec3 to = a.eye - s.in.hands[1].pos;
        for (int i = 0; i < 9; ++i) { s.in.hands[1].pos += glm::normalize(to + Y * 0.12f) * (6.5f / 90); s.step(1, false); }
        s.in.hands[1].squeeze = 0;
        s.step(60);
        check(q.hits == 1 && a.cross > 0, "a thrown pillow hits, and it wants to pay you back");
        check(!q.feathers.empty(), "feathers fly");
        bool back = false;
        for (int i = 0; i < 90 * 16 && !back; ++i) { s.step(1); for (const auto& p : q.pillows) back |= p.by == 0; }
        check(back, "it finds a pillow and throws it back");
        int got = 0;
        for (int k = 0; k < 6; ++k) { q.bump = 0; q.pillows[1].held = -1; q.pillows[1].pos = s.in.head + vec3(0, 0.1f, -2); q.pillows[1].vel = {0, 1, 7}; q.pillows[1].by = 0; for (int i = 0; i < 60; ++i) { s.step(1); if (q.bump > 0) { ++got; break; } } }
        check(got == 6, "and one can hit you");
        bool in = true;
        Rng r(8);
        for (auto& p : q.pillows) if (p.held < 0) { p.pos = {r.range(12, 32), 1.2f, 0}; p.pos.z = r.range(8, 40); const float vx = r.range(-11, 11), vy = r.range(0, 8), vz = r.range(-11, 11); p.vel = {vx, vy, vz}; }
        s.step(90 * 8);
        for (const auto& p : q.pillows) in &= p.pos.x > 0.2f && p.pos.x < monk::kW - 0.2f && p.pos.z > 0.2f && p.pos.z < monk::kZ1 - 0.2f && p.pos.y > 0.05f && p.pos.y < 9;
        check(in, "no pillow leaves the hall");
    }
    {   // lights out
        s.in.hands[0].pos = m.marker("lever")->pos + Y;
        s.in.head = m.marker("lever")->pos + vec3(0, -0.3f, 0.8f);
        s.seen.clear();
        grip(s, 0, m.marker("lever")->pos + vec3(0, 0, 0.2f));
        s.step(90);
        check(q.lights < 0.1f && said(s, SND_BREAKER), "the switch puts the lamps out");
        s.step(90 * 24);
        check(q.lights > 0.95f && q.dark == 0, "and they come back by themselves");
    }
    {   // the golden bananas
        const int coins = s.g.save().coins;
        s.seen.clear();
        for (size_t i = 0; i < q.gold.size(); ++i) { s.in.head = q.gold[i].pos + vec3(0, 0.3f, 0); s.in.hands[0].pos = q.gold[i].pos; s.step(8); }
        check(q.found == 12 && q.allFound && s.g.save().coins == coins + 12 * 3 + 60, "all twelve can be found, and pay");
        s.step(90 * 4);
        check(q.bank > 100 && said(s, SND_GEN), "they fly into the great ball");
    }
    {   // nothing strange in two minutes, and it stays inside the budget
        bool ok = true;
        size_t verts = 0;
        double ms = 0;
        int n = 0;
        Rng r(9);
        for (int i = 0; i < 90 * 120; ++i) {
            if (i % 200 == 0) { s.in.head = m.nav.random(r, 0) + Y * 0.75f; s.restHands(); }
            if (i % 700 == 0 && !q.apes.empty()) { q.pillows[2].held = -1; q.pillows[2].pos = q.apes[i / 700 % 9].eye + vec3(0, 0.1f, 1.2f); q.pillows[2].vel = {0, 0.5f, -7}; q.pillows[2].by = -2; }
            s.step(1);
            if (i % 45) continue;
            SceneFrame f;
            MeshData d;
            f.eye[0] = f.eye[1] = s.in.head;
            f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
            const auto t0 = std::chrono::steady_clock::now();
            s.g.picture(f, d);
            ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            ++n;
            verts = std::max(verts, d.v.size());
            ok &= f.chars.size() <= (size_t)kMaxChars && d.v.size() < 140000 && d.solid.size() + d.blend.size() < 360000;
            for (const Vertex& v : d.v) ok &= std::isfinite(v.pos.x + v.pos.y + v.pos.z);
            for (const CharDraw& c : f.chars) ok &= std::isfinite(c.joints[0][3].x);
            for (const auto& a : q.apes) ok &= a.kind == monk::Hall::SITTER || m.roomAt(a.pos + Y * 0.5f) >= 0;
        }
        check(ok, "two minutes of it: nothing breaks, nobody walks through a wall");
        std::printf("        %.2f ms a picture, at most %zu vertices, %zu triangles in the hall\n", ms / n, verts, m.triangles());
        check(ms / n < 12, "quick enough");
    }
    {   // an old save file, with games in it that are gone
        const char* file = "monk_test_save.txt";
        if (std::FILE* f = std::fopen(file, "w")) { std::fputs("FACILITY1\ncoins 777\nhats 5\npcdone 3\ntowerbest 90\nmore 4 12 1\nbongobeat 2\nnight 3\nbest 4\n", f); std::fclose(f); }
        Save a, b;
        check(loadSave(file, a) && a.coins == 777 && a.hats == 5 && a.night == 3 && a.best == 4 && a.monkNo == 0, "an old save still opens, coins and nights and all");
        a.monkNo = 456;
        check(storeSave(file, a) && loadSave(file, b) && b.monkNo == 456, "your number is kept");
        std::remove(file);
    }
}

// ------------------------------------------------------------------------------------------------ Nexus Station, Incursion and the Last Stand
struct Budget {   // draws now and then and remembers the worst
    size_t verts = 0, chars = 0;
    double ms = 0;
    int n = 0;
    bool ok = true;
    void look(Sim& s) {
        SceneFrame f;
        MeshData d;
        f.eye[0] = f.eye[1] = s.in.head;
        f.viewProj[0] = f.viewProj[1] = glm::mat4(1);
        const auto t0 = std::chrono::steady_clock::now();
        s.g.picture(f, d);
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ++n;
        verts = std::max(verts, d.v.size());
        chars = std::max(chars, f.chars.size());
        ok &= f.chars.size() <= (size_t)kMaxChars && d.v.size() < 140000 && d.solid.size() + d.blend.size() < 360000;
        for (const Vertex& v : d.v) ok &= std::isfinite(v.pos.x + v.pos.y + v.pos.z);
        for (const CharDraw& c : f.chars) ok &= std::isfinite(c.joints[0][3].x);
        for (const DynLight& l : f.lights) ok &= std::isfinite(l.pos.x + l.color.x + l.intensity);
    }
    void report(const char* what) const { check(ok && ms / std::max(1, n) < 12, std::string(what) + ": inside the budget"); std::printf("        %.2f ms a picture, at most %zu vertices and %zu characters\n", ms / std::max(1, n), verts, chars); }
};
static void walkThrough(Sim& s, const char* name, int index = 0) {
    const Marker* k = s.g.map().marker(name, index);
    const vec3 n(std::sin(k->yaw), 0, std::cos(k->yaw)), p = flat(k->pos) + Y * 0.8f;
    const int zone = s.g.zone();
    for (int i = 0; i <= 60 && s.g.zone() == zone; ++i) { s.in.head = p + n * (1.5f - i * 0.05f); s.restHands(); s.step(1); }
    s.step(90 * 2);
}
static void testRift() {
    std::printf("Nexus Station\n");
    Budget lobby;
    {
        Sim s(81);
        s.g.init({}, 81, Z_NEXUS);
        s.step(30);
        check(s.g.zone() == Z_NEXUS && !s.g.danger(), "the game starts on the station");
        bool music = false;
        for (const GameEvent& e : s.seen) music |= e.type == GameEvent::Music && e.id == MUS_NEXUS;
        check(music, "it has its own music");
        check(s.g.rift().nexus.bots.size() >= 6, "robots keep you company");
        for (int i = 0; i < 90 * 40; ++i) { s.step(1); if (i % 90 == 0) lobby.look(s); }
        bool on = true;
        for (const auto& a : s.g.rift().nexus.bots) on &= std::fabs(a.walk.pos.y) < 0.3f && s.g.map().nav.walkable(flat(a.walk.pos));
        check(on, "and none of them walks off the edge");
        const std::pair<const char*, int> gates[5] = {{"horizon", Z_HORIZON}, {"incursion", Z_STAGE}, {"laststand", Z_CITY}, {"archive", Z_HUB}, {"sandbox", Z_ORBIT}};
        for (const auto& [name, zone] : gates) {
            s.g.travel(Z_NEXUS);
            s.step(90 * 2);
            walkThrough(s, name);
            check(s.g.zone() == zone, std::string("the ") + name + " portal leads where it says");
        }
        s.g.travel(Z_NEXUS);
        s.step(90 * 2);
        s.in.head = {-4, -9.5f, 3};
        s.restHands();
        s.step(3);
        check(xzDist(s.in.head, s.g.map().marker("spawn")->pos) < 1 && s.in.head.y > 0.3f, "whoever falls into space is brought back");
        s.tapWatch();
        s.step(90 * 4);
        check(!s.g.hobsOpen() && !s.g.watchUsable(), "there is no watch out here");
    }
    {   // the cosmetics platform
        Save v;
        v.coins = 2000;
        Sim s(82, v);
        s.g.travel(Z_NEXUS);
        s.step(90 * 2);
        s.click("shopA", 0, 0.44f);
        check(s.g.save().paint == 1 && s.g.save().coins == 2000 - kPaintShop[1].cost, "paint is bought and worn");
        s.click("shopA", -0.78f, 0.44f);
        check(s.g.save().paint == 0 && s.g.save().coins == 2000 - kPaintShop[1].cost, "the old colour costs nothing");
        s.click("shopA", 0, -0.29f);
        const int c1 = s.g.save().coins;
        check(s.g.save().cape == 1 && c1 == 2000 - kPaintShop[1].cost - kCapeShop[1].cost, "a cape");
        s.click("shopB", 0, 0.49f);
        check(s.g.save().suit == 1 && s.g.save().coins == c1 - kSuitShop[1].cost, "and armour for the hero");
        s.g.save().coins = 5;
        s.click("shopB", 0.78f, 0.49f);
        check(s.g.save().suit == 1 && s.g.save().coins == 5, "nothing is sold on credit");
        lobby.look(s);
        Save& w = s.g.save();
        w.incursions = 4; w.incSaved = 2; w.incWon = 1; w.lastStands = 3; w.bestWave = 6;
        const char* f = "rift_test_save.txt";
        Save b;
        check(storeSave(f, w) && loadSave(f, b) && b.paint == w.paint && b.paints == w.paints && b.cape == 1 && b.capes == w.capes && b.suit == 1 && b.suits == w.suits && b.incursions == 4 && b.incSaved == 2 && b.incWon == 1 && b.lastStands == 3 && b.bestWave == 6, "all of it is kept in the save file");
        if (std::FILE* q = std::fopen(f, "w")) { std::fputs("FACILITY1\ncoins 50\npaint 77\ncape -3\nsuit 9\n", q); std::fclose(q); }
        Save d;
        check(loadSave(f, d) && d.paint >= 0 && d.paint < kPaints && d.cape >= 0 && d.cape < kCapes && d.suit >= 0 && d.suit < kSuits, "and a damaged one is mended");
        std::remove(f);
    }
    std::printf("Incursion\n");
    {   // the vote
        Sim s(83);
        s.g.travel(Z_STAGE);
        s.step(90 * 2);
        rift::Stage& q = s.g.rift().stage;
        s.go(s.g.map().marker("vote", 2)->pos + Y * 0.8f);
        s.step(20);
        check(q.vote[0] == 2, "standing on a pad is a vote");
        const float before = q.left;
        s.step(90 * 5);
        check(q.left < before - 4.5f, "the clock runs");
        s.step(90 * 24);
        int all = 0;
        for (int k = 0; k < rift::kVotes; ++k) all += q.votes(k);
        check(all == (int)q.bots.size() + 1, "every robot votes too (" + std::to_string(all) + ")");
        for (int i = 0; i < 90 * 12; ++i) { s.step(1); if (i % 60 == 0) lobby.look(s); }
        const int best = std::max({q.votes(0), q.votes(1), q.votes(2)});
        for (int i = 0; i < 90 * 14 && s.g.zone() == Z_STAGE; ++i) { s.step(1); if (i % 60 == 0) lobby.look(s); }
        check(q.chosen >= 0 && q.votes(q.chosen) == best, "the most wanted match is played");
        check(worldZone(s.g.zone()), "and the portal takes everybody there");
        s.step(90);
        check(s.g.rift().war.home == s.g.zone() - Z_WORLD0 && s.g.rift().war.bots.size() == 4, "with four robots on your side");
        s.g.travel(Z_STAGE);
        s.step(90 * 2);
        walkThrough(s, "back");
        check(s.g.zone() == Z_NEXUS, "there is a way back to the station");
    }
    lobby.report("station and stage");
    using W = rift::War;
    auto start = [](Sim& s, int pair, int home, int foe) { s.g.rift().war.begin(pair, home, foe); s.g.travel(Z_WORLD0 + home); s.step(90 * 2); for (int i = 0; i < 90 * 14 && s.g.rift().war.state == W::INTRO; ++i) s.step(1); };
    Budget war;
    {   // eight matches in which you do nothing at all
        int ends[5] = {}, home = 0;
        float shortest = 999, longest = 0;
        bool on = true;
        int shots[2] = {};
        for (int k = 0; k < 8; ++k) {
            Sim s(90 + k);
            const int homes[4] = {0, 1, 2, 3}, foes[4] = {0, 2, 1, 0};
            start(s, k % 3, homes[k % 4], foes[k % 4]);
            s.in.dt = 1 / 30.0f;
            W& w = s.g.rift().war;
            int i = 0;
            for (; i < 30 * 420 && w.state != W::END; ++i) { s.step(1); if (i % 300 == 0) { war.look(s); for (const auto& a : w.bots) on &= std::isfinite(a.walk.pos.x) && s.g.map().nav.walkable(flat(a.walk.pos)); } }
            ++ends[w.how];
            shortest = std::min(shortest, i / 30.0f);
            longest = std::max(longest, i / 30.0f);
            for (int e = 0; e < 2; ++e) shots[e] += w.fired[e];
            for (int j = 0; j < 30 * 26 && s.g.zone() != Z_STAGE; ++j) { s.step(1); if (j % 40 == 0) war.look(s); }
            home += s.g.zone() == Z_STAGE;
        }
        check(ends[W::NONE] == 0 && home == 8, "every match ends, and everybody goes back to the stage");
        check(on, "no robot leaves the base");
        check(shortest > 60 && longest < 400, "a match lasts between one and seven minutes (" + std::to_string((int)shortest) + " to " + std::to_string((int)longest) + " s)");
        std::printf("        without you: both saved %d, yours only %d, theirs only %d, both lost %d\n", ends[W::STOPPED], ends[W::WE_WON], ends[W::WE_LOST], ends[W::BOTH_LOST]);
        check(ends[W::STOPPED] + ends[W::WE_WON] < 8, "you are needed");
        check(shots[1] > shots[0] * 0.8f && shots[1] < shots[0] * 1.6f && shots[1] > 8 * 8, "their silos are as busy as yours (" + std::to_string(shots[0]) + " missiles from you, " + std::to_string(shots[1]) + " from them)");
    }
    {   // the city: roofs, guns, plates that throw you
        Sim s(91);
        for (int z = Z_WORLD0; z < Z_WORLD0 + 4; ++z) {
            const Map& m = s.g.map(z);
            const vec3 mid(rift::kBaseMid, 0, rift::kBaseMid);
            CollisionWorld w;
            w.setMesh(m.b.cpos, m.b.cidx);
            CastHit h;
            const vec3 from = m.marker("spawn")->pos;
            check(xzDist(from, mid) > rift::kBase + 8 && m.markerCount("gun") >= 6 && m.markerCount("turret") == 2, std::string(m.name) + ": you arrive among the buildings, with " + std::to_string(m.markerCount("gun")) + " guns on roofs");
            bool high = true;
            for (int i = 0; i < m.markerCount("gun"); ++i) { const vec3 p = m.marker("gun", i)->pos; high &= p.y > 2.5f && w.raycast(p, -Y, 1.2f, h) && xzDist(p, mid) > rift::kBase - 1; }
            check(high, "  every one of them on a roof");
            // every ramp: no step too high, room for your head, from the street to the roof
            int bad = 0;
            for (int i = 0; i < m.markerCount("roof"); ++i) {
                const Marker& k = *m.marker("roof", i);
                const int sides = (int)std::lround(k.yaw);
                const float half = 3.2f, path = half + 0.62f;
                bool ok = false;
                for (int turn = 0; turn < 4 && !ok; ++turn) {
                    float last = 0;
                    ok = true;
                    for (int e = 0; e < sides && ok; ++e) for (int q = 0; q <= 40 && ok; ++q) {
                        const float a = (e + turn) * 1.5707963f, x = -path + 2 * path * q / 40;
                        const vec3 at = flat(k.pos) + vec3(x * std::cos(a) + path * std::sin(a), 0, -x * std::sin(a) + path * std::cos(a));
                        const bool hit = w.raycast(at + Y * (last + 0.9f), -Y, last + 1.2f, h);
                        const float y = hit ? last + 0.9f - h.distance : -9;
                        ok = hit && std::fabs(y - last) < 0.32f && !w.raycast(at + Y * (y + 0.05f), Y, 1.1f, h);
                        last = y;
                    }
                    ok = ok && std::fabs(last - k.pos.y) < 0.35f;
                }
                bad += !ok;
            }
            check(bad == 0, "  " + std::to_string(m.markerCount("roof")) + " ramps lead from the street to a roof");
            int up = 0;
            for (int i = 0; i < m.markerCount("pad"); ++i) {   // with the real locomotion and the real walls
                ArmLocomotion loco(&w);
                const vec3 head(0, 0.75f, 0), hand[2] = {{-0.25f, 0.55f, -0.25f}, {0.25f, 0.55f, -0.25f}}, to = m.marker("padto", i)->pos;
                loco.reset(head, hand, m.marker("pad", i)->pos + Y * 0.08f);
                for (int q = 0; q < 10; ++q) loco.update(1 / 90.0f, head, hand);
                loco.launch(W::padThrow(loco.headWorld(), to));
                for (int q = 0; q < 90 * 4; ++q) loco.update(1 / 90.0f, head, hand);
                up += loco.headWorld().y > to.y + 0.2f && xzDist(loco.headWorld(), to) < 3.5f;
            }
            check(m.markerCount("pad") > 0 && up == m.markerCount("pad"), "  " + std::to_string(up) + " of " + std::to_string(m.markerCount("pad")) + " plates throw you onto theirs");
        }
        start(s, 0, 0, 0);
        W& w = s.g.rift().war;
        for (auto& a : w.bots) a.purse = -9999;
        w.side[0].purse = -9999;
        w.side[1].nextShot = w.side[1].nextHero = 1e9f;
        w.energy = 200;
        int kinds = 0;
        for (const W::Gun& g : w.guns) kinds |= 1 << g.kind;
        check(kinds == 7 && w.guns.size() >= 6, "rifles, rail cannons and launchers");
        auto aim = [&](const vec3& at) { s.look = glm::normalize(at - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) { s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); s.in.hands[h].pos = s.in.head + s.look * 0.45f + vec3(h ? 0.2f : -0.2f, -0.1f, 0); } };
        auto grip = [&] { s.in.hands[1].squeeze = 1; s.step(2, false); s.in.hands[1].squeeze = 0; s.step(2, false); };
        for (int kind = 0; kind < W::GUNS; ++kind) {
            W::Gun* g = nullptr;
            for (W::Gun& q : w.guns) if (q.kind == kind && !g) g = &q;
            s.go(g->pos + vec3(0.6f, 0.4f, 0));
            s.in.hands[1].pos = g->pos;
            grip();
            const bool held = g->hand == 1;
            const vec3 base(rift::kBaseMid, 26, rift::kBaseMid);
            s.go(base);
            if (kind == W::ROCKETS) {
                const float e = w.energy;
                const size_t n = w.rockets.size();
                aim(w.foePos());
                s.in.hands[1].trigger = 1;
                s.step(3, false);
                s.in.hands[1].trigger = 0;
                check(held && w.rockets.size() == n + 1 && w.energy < e - 10 && w.rockets.back().team == 0, "a launcher fires at their world");
                w.rockets.clear();
            } else {
                w.stopped = 0;
                for (int i = 0; i < 90 * 8 && w.stopped == 0; ++i) {
                    if (w.rockets.empty()) { W::Rocket r; r.team = 1; r.from = w.foeBase() - w.foePos(); r.to = {rift::kBaseMid, 0, rift::kBaseMid}; r.from = vec3(0); r.t = 3; r.life = 11; r.pos = w.foeBase(); w.rockets.push_back(r); s.step(1, false); }
                    if (!w.rockets.empty()) aim(w.rockets[0].pos);
                    s.in.hands[1].trigger = i % 4 < 3 ? 1.0f : 0.0f;
                    s.step(1, false);
                }
                s.in.hands[1].trigger = 0;
                check(held && w.stopped == 1, kind == W::RIFLE ? "a rifle from a roof shoots missiles down" : "so does a rail cannon");
                w.rockets.clear();
            }
            grip();
            check(g->hand < 0, "  and it is put down again");
        }
        war.look(s);
    }
    {   // missiles and the shop
        Sim s(84);
        start(s, 0, 0, 0);
        W& w = s.g.rift().war;
        w.energy = 60;
        w.side[1].shield = 0;
        s.click("silopanel", -0.31f, -0.02f);
        check(w.shots == 1 && w.energy < 20 && !w.rockets.empty() && w.rockets.back().team == 0, "a missile is bought and launched");
        const float hp = w.side[1].hp;
        for (auto& a : w.bots) a.purse = -999;
        w.flak = 0;
        for (int i = 0; i < 90 * 16 && w.side[1].hp >= hp; ++i) { s.step(1); if (i % 60 == 0) war.look(s); }
        check(w.side[1].hp < hp, "and hurts the other world");
        w.flak = 1;
        w.rockets.clear();
        w.energy = 60;
        w.silo[0] = 0;
        w.side[1].shield = 0;
        w.side[1].nextShot = 1e9f;
        const float whole = w.side[1].hp;
        s.click("silopanel", -0.31f, -0.02f);
        bool fired = false;
        for (int i = 0; i < 90 * 16 && !w.rockets.empty(); ++i) { s.step(1); fired |= !w.tracers.empty(); if (i % 30 == 0) war.look(s); }
        check(fired && w.theyStopped >= 1 && w.side[1].hp >= whole, "their guns can shoot yours down");
        w.energy = 0;
        const int n = w.shots;
        s.click("silopanel", -0.31f, -0.02f);
        check(w.shots == n, "no energy, no missile");
        w.energy = 150;
        s.click("shop", -0.2f, 0.19f);
        check(w.side[0].shield > 2.5f, "a shield");
        w.energy = 120;
        s.click("shop", -0.2f, -0.14f);
        check(w.gens == 1, "a generator");
        // a gun against a missile
        w.rockets.clear();
        W::Rocket r;
        r.team = 1;
        r.from = w.foeBase();
        r.to = {rift::kBaseMid, 0, rift::kBaseMid};
        r.pos = r.from;
        w.rockets.push_back(r);
        const Marker& t = *s.g.map().marker("turret", 0);
        w.side[0].shield = 0;
        const float mine = w.side[0].hp;
        s.go(t.pos + Y * 0.3f);
        s.in.hands[1].trigger = 1;
        for (int i = 0; i < 90 * 9 && w.stopped == 0; ++i) {
            for (const auto& q : w.rockets) if (q.team == 1) { s.look = glm::normalize(q.pos - s.in.head); break; }
            const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look);
            for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::length(ax) > 1e-4f ? glm::normalize(ax) : Y);
            s.step(1);
        }
        s.in.hands[1].trigger = 0;
        check(w.stopped == 1 && w.side[0].hp == mine, "a gun shoots a missile down");
    }
    {   // the opening
        Sim s(87);
        W& w = s.g.rift().war;
        w.begin(1, 1, 2);
        s.g.travel(Z_WORLD0 + 1);
        s.step(90 * 3);
        const float far = w.gap;
        const bool shut = w.state == W::INTRO && w.portal() > 0.3f && far > rift::kGap + 200;
        float last = far;
        bool nearer = true;
        int i = 0;
        for (; i < 90 * 14 && w.state == W::INTRO; ++i) { s.step(1); nearer &= w.gap <= last + 1e-3f; last = w.gap; if (i % 20 == 0) war.look(s); }
        check(shut && nearer && w.state == W::FIGHT && w.portal() == 0 && std::fabs(w.gap - rift::kGap) < 1, "the other world comes out of a portal, and only then does the match begin");
    }
    {   // the hero
        Sim s(85);
        start(s, 0, 0, 0);
        W& w = s.g.rift().war;
        s.g.save().coins = 1499;
        w.energy = 999;
        s.click("shop", -0.2f, 0.52f);
        check(!w.hero && s.g.save().hero == 0 && s.g.save().coins == 1499, "1499 spacecoins are not enough for the hero, and energy does not help");
        s.g.save().coins = 1510;
        s.click("shop", -0.2f, 0.52f);
        check(w.hero && s.g.save().hero == 1 && s.g.save().coins == 10, "1500 spacecoins make you the hero");
        w.hero = false;
        w.armour = 5;
        s.click("shop", -0.2f, 0.52f);
        check(!w.hero, "armour that is being mended cannot be worn");
        w.armour = 0;
        s.click("shop", -0.2f, 0.52f);
        check(w.hero && s.g.save().coins == 10, "and then it costs nothing: it is yours");
        w.side[1].nextHero = 1e9f;
        w.heroes.clear();
        for (auto& a : w.bots) a.purse = -9999;
        w.side[0].purse = -9999;
        w.side[1].nextShot = 1e9f;
        s.go({rift::kBaseMid, 0.9f, rift::kBaseMid});
        s.in.a = true;
        s.step(2);
        s.in.a = false;
        check(s.g.flying(), "A takes off");
        s.look = {0, 1, -0.05f};
        for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(1.9f, vec3(1, 0, 0));
        for (int i = 0; i < 90 * 8 && s.in.head.y < 30; ++i) { s.step(1); if (i % 40 == 0) war.look(s); }
        check(s.in.head.y > 16, "and climbs (" + std::to_string((int)s.in.head.y) + " m)");
        auto face = [&] { s.look = glm::normalize(w.foePos() - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) { s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); s.in.hands[h].pos = s.in.head + s.look * 0.5f + vec3(h ? 0.25f : -0.25f, 0, 0); } };
        face();
        const float hp = w.side[1].hp;
        s.in.hands[1].trigger = 1;
        for (int i = 0; i < 90 * 3; ++i) { face(); s.step(1); if (i % 60 == 0) war.look(s); }
        s.in.hands[1].trigger = 0;
        check(w.side[1].hp < hp - 1, "the beam burns the other world (" + std::to_string(hp - w.side[1].hp) + " in three seconds)");
        const float gap = w.gap;
        for (HandIn& h : s.in.hands) h.squeeze = 1;
        int i = 0;
        for (; i < 90 * 300 && w.state == W::FIGHT; ++i) { face(); s.step(1); if (i % 200 == 0) war.look(s); }
        check(w.gap > gap && w.how == W::STOPPED, "both hands push the worlds apart until both are safe (" + std::to_string(i / 90) + " s)");
        check(s.g.save().incSaved == 1 && s.g.save().incursions == 1 && s.g.save().coins > 0, "and that is remembered, and paid");
        for (HandIn& h : s.in.hands) h.squeeze = 0;
        s.step(90 * 14);
        check(s.g.zone() == Z_STAGE && !s.g.flying(), "after which you walk again");
    }
    {   // each side's end
        Sim s(86);
        start(s, 1, 1, 2);
        W& w = s.g.rift().war;
        w.hurt0(1);
        s.step(3);
        check(w.how == W::WE_WON && s.g.save().incWon == 1, "their world breaks: yours lives");
        for (int i = 0; i < 90 * 8; ++i) { s.step(1); if (i % 30 == 0) war.look(s); }
        start(s, 2, 3, 0);
        w.hurt0(0);
        s.step(3);
        check(w.how == W::WE_LOST, "your world breaks");
        for (int i = 0; i < 90 * 8; ++i) { s.step(1); if (i % 30 == 0) war.look(s); }
        start(s, 0, 0, 0);
        w.gap = 0.05f;
        w.side[1].nextHero = 1e9f;
        s.step(90);
        check(w.how == W::BOTH_LOST, "they touch: nobody is left");
        for (int i = 0; i < 90 * 8 && s.g.zone() != Z_ORBIT; ++i) { s.step(1); if (i % 30 == 0) war.look(s); }
        const rift::Orbit& q = s.g.rift().orbit;
        check(s.g.zone() == Z_ORBIT && q.replay == W::BOTH_LOST && q.w[0].look == 0, "and then you see it from outside");
        bool both = false;
        for (int i = 0; i < 90 * 30 && s.g.zone() == Z_ORBIT; ++i) { s.step(1); both |= q.w[0].age > cosmos::kBurst && q.w[1].age > cosmos::kBurst; if (i % 30 == 0) war.look(s); }
        check(both, "both worlds burst, not just one");
        check(s.g.zone() == Z_STAGE, "after that it is back to the stage");
        bool song = false, none = false;
        for (const GameEvent& e : s.seen) { song |= e.type == GameEvent::Music && e.id == MUS_INCURSION; none |= e.type == GameEvent::Music && e.id == MUS_NONE; }
        check(song && !none, "your song plays through all of it");
    }
    war.report("the match");
    std::printf("Sandbox\n");
    Budget box;
    {
        Sim s(92);
        s.g.travel(Z_ORBIT);
        s.step(90 * 2);
        rift::Orbit& q = s.g.rift().orbit;
        auto run = [&](int n) { for (int i = 0; i < n; ++i) { s.step(1); if (i % 30 == 0) box.look(s); } };
        check(q.w[0].on && q.w[1].on && q.crash < 0 && !q.replay, "two worlds hang in front of you");
        run(90 * 5);
        check(q.gap == rift::Orbit::kFarGap, "and nothing happens until you say so");
        s.click("console", 0.98f, 0.62f);
        check(q.pick[0] == 3 && q.w[0].look == 3, "you choose which worlds");
        s.click("console", -0.94f, 0.15f);
        check(q.rate > 0 && q.w[0].out < 0.1f, "START: they come out of their portals");
        run(90 * 9);
        check(q.gap < rift::Orbit::kFarGap - 10, "and fall towards each other");
        s.click("console", 0.94f, 0.15f);
        run(90 * 4);
        check(q.rate < 0 && q.crash < 0, "PULL APART saves them");
        s.click("console", -0.94f, -0.09f);
        run(90 * 5);
        check(q.crash >= 0 && q.w[0].age >= 0 && q.w[1].age >= 0, "CRASH NOW breaks both");
        run(90 * 32);
        check(!q.w[0].on && !q.w[1].on && q.crash < 0, "the sky clears");
        s.click("console", 0, 0.15f);
        check(q.w[2].on, "SEND ONE AT ME: here it comes");
        float near = 1e9f;
        for (int i = 0; i < 90 * 25 && q.w[2].age < 0 && q.w[2].on; ++i) { s.step(1); near = std::min(near, glm::length(q.w[2].pos - s.in.head)); if (i % 30 == 0) box.look(s); }
        check(q.w[2].age >= 0 && near < rift::Orbit::kR + 30, "it breaks on the shield, " + std::to_string((int)(near - rift::Orbit::kR)) + " m from your nose");
        run(90 * 30);
        check(s.g.zone() == Z_ORBIT && !q.w[2].on, "and you are still there");
        s.click("console", -0.94f, 0.15f);
        run(90 * 5);
        for (float x : {-0.94f, 0.0f, 0.94f}) s.click("console", x, -0.33f);
        check(q.missiles && q.heroes && q.meteors, "missiles, heroes and meteors on top");
        s.click("console", 0, -0.09f);
        run(90 * 4);
        check(q.w[0].age > 0 && q.w[1].age < 0, "BREAK LEFT breaks only that one");
        s.click("console", 0, -0.57f);
        check(q.speed > 1.5f, "time goes faster");
        s.click("console", 0, -0.57f);
        check(q.speed < 0.5f, "and slower");
        s.click("console", 0, -0.57f);
        s.click("console", 0.94f, -0.57f);
        check(!q.w[0].on && !q.w[1].on && q.shots.empty(), "CLEAR");
        s.click("console", -0.94f, 0.15f);
        run(90 * 5);
        q.rate = 0;
        s.go(s.g.map().marker("trial", 0)->pos + vec3(0, 0.9f, 0));
        s.step(5);
        s.go({30, 0.9f, 28});
        s.in.a = true;
        s.step(2);
        s.in.a = false;
        check(q.hero && s.g.flying(), "you may be the hero out there too");
        auto face = [&](const vec3& at) { s.look = glm::normalize(at - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) { s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); s.in.hands[h].pos = s.in.head + s.look * 0.5f + vec3(h ? 0.25f : -0.25f, 0, 0); } };
        for (int i = 0; i < 90 * 3; ++i) { face(q.mid()); s.step(1); }
        s.in.hands[1].trigger = 1;
        for (int i = 0; i < 90 * 14 && q.w[1].age < 0; ++i) { face(q.w[1].pos); s.step(1); if (i % 30 == 0) box.look(s); }
        s.in.hands[1].trigger = 0;
        check(q.w[1].age >= 0 && q.w[0].age < 0, "and burn a world to pieces");
        s.g.travel(Z_ORBIT);
        s.step(90 * 2);
        check(!s.g.flying(), "a new visit starts on your feet");
        walkThrough(s, "back");
        check(s.g.zone() == Z_NEXUS, "the blue ring leads home");
    }
    box.report("the sandbox");
    {   // the song itself
        const SoundData d = loadSong("music/incursion.mp3");
        const double secs = d.rate ? (double)d.pcm.size() / std::max(1, d.channels) / d.rate : 0;
        double e = 0;
        for (size_t i = 0; i < d.pcm.size(); i += 97) e += std::fabs((double)d.pcm[i]);
        if (d.pcm.empty()) check(!makeMusic(MUS_INCURSION).pcm.empty(), "the song is not here: another piece plays instead");
        else check(d.channels == 2 && secs > 99 && secs < 102 && e > 0, "the song is in the game, " + std::to_string((int)secs) + " seconds in stereo");
    }
    std::printf("The forge\n");
    {
        Sim s(94);
        s.g.save().regent = 0;
        s.g.travel(Z_ORBIT);
        s.step(90 * 2);
        rift::Orbit& q = s.g.rift().orbit;
        int skin = -1;
        auto pad = [&](int i) { s.go({30, 0.9f, 30}); s.step(5); s.go(s.g.map().marker("trial", i)->pos + vec3(0, 0.9f, 0)); s.step(5); };
        auto aim = [&](const vec3& at) { s.look = glm::normalize(at - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) { s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); s.in.hands[h].pos = s.in.head + s.look * 0.5f + vec3(h ? 0.15f : -0.15f, -0.1f, 0); } };
        pad(2);
        check(q.hero == 0, "Regent's pad stays shut until you have earned him");
        pad(0);
        check(q.hero == 1 && s.g.myModel(skin) == MODEL_HERO, "a pad lets you try the hero without buying him");
        pad(0);
        check(q.hero == 0, "and step on again to stop");
        pad(1);
        check(q.hero == 2 && s.g.myModel(skin) == MODEL_POLARITY && s.g.save().polarity == 0, "or Polarity, only out here");
        s.click("console", -0.94f, 0.15f);
        s.click("console", -0.94f, -0.09f);
        for (int i = 0; i < 90 * 8 && q.forge == 0; ++i) s.step(1);
        check(q.forge == 1, "break a world as Polarity and its crust is yours to move");
        s.step(90 * 5);
        s.go({30, 0.9f, 24});
        const vec3 core = rift::Orbit::coreAt();
        for (int k = 0; k < rift::Orbit::kPlates; ++k) {
            aim(q.plates[k].pos);
            s.step(2, false);
            aim(q.plates[k].pos);
            for (int h = 0; h < 2; ++h) s.in.hands[h].squeeze = h == 1;
            s.step(2, false);
            if (k == 0) check(q.held >= 0, "point at a piece, hold grip, and you have it");
            for (int i = 0; i < 90 * 3; ++i) { aim(core); s.in.hands[1].squeeze = 1; s.step(1); }
            s.in.hands[1].squeeze = 0;
            s.step(3, false);
        }
        int n = 0;
        for (const auto& p : q.plates) n += p.home;
        check(n >= 7, "carried to the core it stays there (" + std::to_string(n) + " of 8)");
        for (int k = 0; k < rift::Orbit::kPlates; ++k) q.plates[k].home = true;
        for (int i = 0; i < 90 * 6 && q.forge == 1; ++i) s.step(1);
        check(q.forge == 2 && glm::length(s.in.head - rift::Orbit::newWorld()) < 14, "with all eight back you are set down on the new world");
        s.step(90 * 3);
        check(s.in.head.y > 0.3f && s.g.zone() == Z_ORBIT, "and it holds you up");
        for (int i = 0; i < rift::Orbit::kCracks; ++i) {
            vec3 a, b;
            rift::Orbit::crack(i, a, b);
            if (q.gold[i] >= 1) continue;
            const vec3 m = (a + b) * 0.5f;
            s.go(m + vec3(0, 1.3f, 0.3f));
            s.look = {0, 0, -1};
            s.restHands();
            s.in.hands[1].rot = glm::quat(1, 0, 0, 0);
            s.in.hands[1].pos = m + vec3(0, 0.9f, 0.6f);
            s.in.hands[1].trigger = 1;
            s.step(60, false);
            s.in.hands[1].trigger = 0;
            if (i == 0) check(q.gold[0] > 0.9f && q.poured() < 0.5f, "hold the trigger and gold runs into the crack under your hand");
        }
        for (int i = 0; i < 90 * 2 && q.forge == 2; ++i) s.step(1);
        check(q.forge == 3 && s.g.save().regent == 1, "every crack filled: the world is whole, and Regent is yours");
        for (int i = 0; i < 90 * 12 && s.g.zone() != Z_NEXUS; ++i) s.step(1);
        check(s.g.zone() == Z_NEXUS, "and you are taken to the lobby");
        s.step(90);
        s.click("shopB", -0.78f, -0.86f);
        s.click("shopB", 0.0f, -0.86f);
        s.click("shopB", 0.78f, -0.86f);
        const Save& v = s.g.save();
        check(v.battleHat == 1 && v.regentShirt == 1 && v.ironMask == 1, "the wardrobe has the hat, the shirt and the mask");
        Save b;
        const char* f = "forge_test_save.txt";
        check(storeSave(f, v) && loadSave(f, b) && b.regent == 1 && b.battleHat == 1 && b.regentShirt == 1 && b.ironMask == 1, "and they stay");
        std::remove(f);
        // in a match
        start(s, 0, 0, 0);
        W& w = s.g.rift().war;
        auto quiet = [&] { for (auto& a : w.bots) a.purse = -9999; w.side[0].purse = -9999; w.side[1].purse = -9999; w.side[1].nextHero = 1e9f; w.side[1].nextShot = 1e9f; w.heroes.clear(); w.rockets.clear(); };
        quiet();
        w.armour = 0;
        s.click("shop", -0.2f, -1.05f);
        check(w.hero && w.kind == W::REGENT && s.g.myModel(skin) == MODEL_REGENT, "the shop now offers Regent, for nothing");
        float e = w.energy;
        s.step(90 * 2);
        check(w.energy - e > 15, "he gathers energy twice as fast");
        s.go(vec3(w.homePos().x, 18, w.homePos().z));
        w.fly.on = true;
        aim(w.foePos());
        s.step(2, false);
        aim(w.foePos());
        const float theirs = w.side[1].hp;
        s.in.hands[1].trigger = 1;
        s.step(2, false);
        s.in.hands[1].trigger = 0;
        check(w.rockets.size() == 1 && w.teleCool > 55, "pointing at a world he throws a missile, once a minute");
        for (int i = 0; i < 90 * 6 && !w.rockets.empty(); ++i) s.step(1);
        check(w.side[1].hp < theirs - 10, "and it lands on theirs");
        w.teleCool = 0;
        const float mine = w.side[0].hp;
        w.fly.on = true;
        s.go(vec3(w.homePos().x, 18, w.homePos().z));
        aim(s.in.head - vec3(0, 10, 0.5f));
        s.step(2, false);
        aim(s.in.head - vec3(0, 10, 0.5f));
        s.in.hands[1].trigger = 1;
        s.step(2, false);
        s.in.hands[1].trigger = 0;
        for (int i = 0; i < 90 * 8 && !w.rockets.empty(); ++i) s.step(1);
        check(w.side[0].hp < mine, "or on your own, if that is where you point");
        auto grips = [&] { const float g = w.gap; for (int i = 0; i < 90 * 3; ++i) { w.fly.on = true; s.in.hands[0].squeeze = s.in.hands[1].squeeze = 1; s.step(1); } s.in.hands[0].squeeze = s.in.hands[1].squeeze = 0; s.step(2, false); return w.gap - g; };
        const float apart = grips();
        s.in.lamp = true;
        s.step(2, false);
        s.in.lamp = false;
        const float closer = grips();
        check(apart > 0 && closer < -3, "his mind forces the worlds apart, or brings the end sooner");
    }
    std::printf("Polarity\n");
    {
        Sim s(93);
        start(s, 0, 0, 0);
        W& w = s.g.rift().war;
        auto quiet = [&] { for (auto& a : w.bots) a.purse = -9999; w.side[0].purse = -9999; w.side[1].purse = -9999; w.side[1].nextHero = 1e9f; w.side[1].nextShot = 1e9f; w.heroes.clear(); w.rockets.clear(); };
        quiet();
        w.armour = 0;
        s.g.save().coins = 2999;
        s.click("shop", -0.2f, -0.80f);
        check(!w.hero && s.g.save().polarity == 0 && s.g.save().coins == 2999, "2999 spacecoins are not enough for Polarity");
        s.g.save().coins = 3050;
        s.click("shop", -0.2f, -0.80f);
        check(w.hero && w.kind == W::POLARITY && s.g.save().polarity == 1 && s.g.save().coins == 50, "3000 spacecoins make you Polarity");
        int skin = -1;
        check(s.g.myModel(skin) == MODEL_POLARITY, "and you look like him");
        // the button works for anyone with the energy; only Polarity can lift what comes out
        const vec3 button = W::buttonAt();
        auto touch = [&] { s.step(90); s.in.hands[1].pos = button; s.step(3, false); s.in.hands[1].pos = s.in.head + vec3(0.3f, -0.2f, -0.2f); s.step(3, false); };
        auto grip = [&] { s.in.hands[1].pos = w.bomb.pos; s.in.hands[1].squeeze = 1; s.step(3, false); };
        s.go(button + vec3(0.2f, 0.4f, 0.6f));
        w.energy = 1200;
        touch();
        check(w.bomb.state == 0 && w.energy > 1100, "1200 energy do not buy the bomb");
        w.energy = 1400;
        touch();
        check(w.bomb.state == 1 && w.energy < 200, "1300 do");
        w.hero = false;
        grip();
        check(w.bomb.state == 1, "a robot citizen cannot lift it");
        s.in.hands[1].squeeze = 0;
        s.step(3, false);
        w.becomeHero0(true);
        grip();
        check(w.bomb.state == 2, "Polarity can");
        s.look = {0, 0, 1};
        s.in.hands[1].rot = glm::angleAxis(3.14159f, Y);
        s.in.hands[1].squeeze = 0;
        s.step(3, false);
        check(w.bomb.state == 1 && w.side[1].hp > 99, "thrown the wrong way it comes back to the button");
        s.step(90 * 2);
        grip();
        auto aim = [&](const vec3& at) { s.look = glm::normalize(at - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); };
        aim(w.foePos());
        s.in.hands[1].pos = s.in.head + s.look * 0.5f;
        s.step(3, false);
        w.side[1].shield = 3;
        s.in.hands[1].squeeze = 0;
        for (int i = 0; i < 90 * 6 && w.state == W::FIGHT; ++i) { s.step(1); if (i % 30 == 0) war.look(s); }
        check(w.how == W::WE_WON, "thrown at their world, it destroys it at once, shield or not");
        // turning a missile round
        start(s, 0, 0, 0);
        quiet();
        w.becomeHero0(true);
        w.energy = 150;
        w.flak = 1;
        w.side[1].purse = 60;
        w.side[1].nextShot = 0;
        for (int i = 0; i < 90 * 3 && w.rockets.empty(); ++i) s.step(1);
        w.side[1].nextShot = 1e9f;
        s.step(90 * 2);
        check(!w.rockets.empty() && w.rockets[0].team == 1, "one of theirs is on the way");
        const float mine = w.side[0].hp, theirs = w.side[1].hp;
        auto point = [&] { aim(w.rockets[0].pos); s.in.hands[1].pos = s.in.head + s.look * 0.5f; aim(w.rockets[0].pos); };
        if (!w.rockets.empty()) point();
        s.step(2, false);
        if (!w.rockets.empty()) point();
        s.in.hands[1].trigger = 1;
        s.step(1, false);
        s.in.hands[1].trigger = 0;
        check(!w.rockets.empty() && w.rockets[0].team == 0 && w.rockets[0].turned && w.energy < 100, "for 100 energy it is yours");
        for (int i = 0; i < 90 * 7 && !w.rockets.empty(); ++i) { s.step(1); if (i % 30 == 0) war.look(s); }
        check(w.side[1].hp < theirs && w.side[0].hp == mine, "and it hits where it came from");
        w.heroHp = -5;
        s.step(3);
        check(!w.hero && w.armour > 30, "he can be knocked out, and has to recover");
        Save b;
        const char* f = "polar_test_save.txt";
        s.g.save().polarSkin = 2;
        check(storeSave(f, s.g.save()) && loadSave(f, b) && b.polarity == 1 && b.polarSkin == 2, "he stays yours, in the colours you chose");
        std::remove(f);
    }
    std::printf("Last Stand\n");
    using G = rift::Siege;
    Budget city;
    {   // from the first wave to the last
        Sim s(87);
        s.g.travel(Z_CITY);
        s.step(90 * 2);
        G& q = s.g.rift().siege;
        check(q.bots.size() == 5 && q.state == G::READY, "five robots stand with you");
        const vec3 post = s.g.map().marker("spawn")->pos + Y * 0.8f;
        s.go(post);
        int most = 0;
        for (int i = 0; i < 90 * 600 && q.state < G::FIST; ++i) {
            const G::Foe* best = nullptr;
            for (const auto& f : q.foes) if (!f.dead && (!best || glm::length(f.pos - s.in.head) < glm::length(best->pos - s.in.head))) best = &f;
            if (best) { s.look = glm::normalize(best->pos - s.in.head); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::length(ax) > 1e-4f ? glm::normalize(ax) : Y); }
            for (HandIn& h : s.in.hands) h.trigger = best ? 1.0f : 0.0f;
            if (q.dropped && q.drop.y < 1.2f) s.go(q.drop + vec3(0, 0.1f, 0.2f));
            most = std::max(most, (int)q.foes.size());
            s.step(1);
            if (i % 200 == 0) city.look(s);
            if (q.state == G::LOST) break;
        }
        check(q.shards == 6 && q.state == G::FIST, "five waves and the king: six shards (" + std::to_string((int)q.t) + " s, " + std::to_string(q.kills) + " beaten, down " + std::to_string(q.downs) + " times, beacon " + std::to_string((int)q.core) + ")");
        check(most >= 8 && most <= 31, "at most " + std::to_string(most) + " at once");
        for (HandIn& h : s.in.hands) { h.trigger = 0; h.squeeze = 1; }
        for (int i = 0; i < 90 * 8; ++i) { s.step(1); if (i % 20 == 0) city.look(s); }
        check(q.state == G::WON && q.foes.empty() && s.g.save().lastStands == 1 && s.g.save().coins > 150, "two fists, and they are dust");
        s.step(90 * 12);
        check(s.g.zone() == Z_NEXUS, "home to the station");
    }
    {   // without you
        Sim s(88);
        s.g.travel(Z_CITY);
        s.step(90 * 2);
        s.in.dt = 1 / 30.0f;
        G& q = s.g.rift().siege;
        s.go(s.g.map().marker("spawn")->pos + Y * 0.8f);
        int i = 0;
        for (; i < 30 * 900 && q.state < G::FIST; ++i) { s.step(1); if (i % 300 == 0) city.look(s); }
        check(q.state >= G::FIST, "it comes to an end even if you do nothing (" + std::to_string(i / 30) + " s, wave " + std::to_string(q.wave) + (q.state == G::LOST ? ", lost)" : ", won)"));
        q.state = G::WAVE;
        q.core = -1;
        s.step(3);
        check(q.state == G::LOST, "a dark beacon loses the city");
        s.step(30 * 9);
        check(s.g.zone() == Z_NEXUS, "and you go home");
        s.g.travel(Z_CITY);
        s.step(30 * 3);
        walkThrough(s, "leave");
        check(s.g.zone() == Z_NEXUS, "you may also just leave");
    }
    {   // the palm shield
        Sim s(89);
        s.g.travel(Z_CITY);
        s.step(90 * 2);
        G& q = s.g.rift().siege;
        s.go(s.g.map().marker("spawn")->pos + Y * 0.8f);
        s.in.hands[1].squeeze = 1;
        s.in.hands[1].pos = s.in.head + vec3(0, 0, -0.45f);
        G::Bolt b;
        b.by = -1;
        b.pos = s.in.head + vec3(0, 0, -3);
        b.vel = {0, 0, 11};
        q.bolts.push_back(b);
        s.step(40, false);
        bool mine = false;
        for (const auto& x : q.bolts) mine |= x.by == 0 && x.vel.z < 0;
        check(mine && q.hp == 100, "a closed palm sends a shot back");
        b.pos = s.in.head + vec3(0, 0, -3);
        s.in.hands[1].squeeze = 0;
        q.bolts.push_back(b);
        s.step(40, false);
        check(q.hp < 100, "an open one does not");
    }
    city.report("the city");
}

// ------------------------------------------------------------------------------------------------ the race against the black hole
static void testHorizon() {
    std::printf("Event Horizon\n");
    using H = rift::Horizon;
    const auto& v = H::course();
    Budget race;
    {   // can it be done at all? The real body, the real floor
        Sim s(300);
        const Map& m = s.g.map(Z_HORIZON);
        CollisionWorld w;
        w.setMesh(m.b.cpos, m.b.cidx);
        check(m.markerCount("throw") >= 4 && m.markerCount("throw") == m.markerCount("throwto") && m.markerCount("ring") == 2, "blue plates, and a ring into each new world");
        std::string miss;
        for (int i = 0; i < m.markerCount("throw"); ++i) for (int k = 0; k < 9; ++k) {   // from anywhere on the plate
            const vec3 from = m.marker("throw", i)->pos + vec3((k % 3 - 1) * 0.7f, 0, (k / 3 - 1) * 0.7f), to = m.marker("throwto", i)->pos;
            ArmLocomotion loco(&w);
            const vec3 head(0, 1.2f, 0), hand[2] = {{-0.2f, 1.0f, -0.3f}, {0.2f, 1.0f, -0.3f}};
            loco.reset(head, hand, from);
            for (int n = 0; n < 10; ++n) loco.update(1 / 90.0f, head, hand);
            loco.launch(H::throwTo(loco.headWorld(), to));
            for (int n = 0; n < 90 * 4; ++n) loco.update(1 / 90.0f, head, hand);
            if (loco.headWorld().y < to.y || xzDist(loco.headWorld(), to) > 5) miss += " " + std::to_string(i) + "." + std::to_string(k);
        }
        check(miss.empty(), "every plate throws you onto the next piece" + miss);
        float wide = 0, high = 0;
        for (size_t i = 0; i + 1 < v.size(); ++i) if (!v[i].pad) { const vec3 a = v[i].c + v[i].ahead() * v[i].hz, b = v[i + 1].c - v[i + 1].ahead() * v[i + 1].hz; wide = std::max(wide, xzDist(a, b)); high = std::max(high, b.y - a.y); }
        check(wide < 2.6f && high < 1.0f, "the other gaps can be jumped (" + std::to_string(wide) + " m at most, " + std::to_string(high) + " m up)");
        int hidden = 0;
        for (const vec3& p : H::sparkSpots()) { vec3 push; hidden += w.depenetrate(p, 0.12f, push); }
        check(hidden == 0, "no spark is stuck in something (" + std::to_string(hidden) + ")");
        std::string blocked;   // the line the robots take, at three widths
        for (float lane : {-0.9f, 0.0f, 0.9f}) for (float x = 18; x < H::length() - 7; x += 0.4f) { bool air; int on; const vec3 p = H::pointAt(x, lane, &air, &on); vec3 push; if (!air && w.depenetrate(p + Y * 0.75f, 0.2f, push)) { blocked += " " + std::to_string(on); break; } }
        check(blocked.empty(), "and nothing stands in the robots' way" + blocked);
    }
    auto run = [&](Sim& s, int level, float speed, float until, Budget* look) {   // along the track, hand over hand
        H& q = s.g.rift().horizon;
        s.g.travel(Z_HORIZON);
        s.step(90 * 2);
        q.level = level;
        s.click("console", 0, -0.12f);
        const bool counted = q.state == H::COUNT;
        s.go(H::pointAt(14, 0, nullptr, nullptr) + Y * 0.8f);
        s.step(90 * 3 + 20);
        float x = 14;
        for (int i = 0; i < 90 * 200 && q.state == H::RUN && x < until; ++i) {
            x += speed / 90;
            const vec3 p = H::pointAt(x, 0, nullptr, nullptr) + Y * 0.8f;
            s.look = glm::normalize(flat(H::pointAt(x + 3, 0, nullptr, nullptr) - p) + vec3(0, 0, -1e-3f));
            s.in.head = p;
            s.restHands();
            s.step(1);
            if (look && i % 40 == 0) look->look(s);
        }
        return counted;
    };
    {
        Save v0;
        v0.coins = 10;
        Sim s(301, v0);
        H& q = s.g.rift().horizon;
        s.g.travel(Z_HORIZON);
        s.step(90 * 3);
        check(s.g.zone() == Z_HORIZON && q.state == H::READY && s.saw(GameEvent::Music, MUS_HORIZON), "it waits for you, with music of its own");
        race.look(s);
        check(run(s, 0, 4.2f, 1e9f, &race), "RUN starts the countdown");
        check(q.state == H::WON, "a good runner makes it to the gate");
        check(s.g.save().coins > 110 && s.g.save().horizonWins == 1 && s.g.save().horizonBest[0] > 30, "with spacecoins and a time (" + std::to_string(s.g.save().horizonBest[0]) + " s, " + std::to_string(s.g.save().coins) + " coins)");
        check(q.sparks > 12 && q.dashes == 3, "sparks charge the dash (" + std::to_string(q.sparks) + ")");
        check(std::count(q.torn.begin(), q.torn.end(), 1) > 10, "behind you the road is gone");
        int home = 0, gone = 0;
        for (const auto& r : q.runners) home += r.home, gone += r.gone;
        std::printf("        place %d, %d robots home, %d swallowed\n", q.place, home, gone);
        for (const auto& r : q.runners) std::printf("        robot: %.0f of %.0f m, drive %.2f\n", r.s, H::length(), r.drive);
        float near = 0;
        for (const auto& r : q.runners) near = std::max(near, r.gone ? 0.0f : r.s);
        check(near > H::length() - 25 && gone < 5, "and the robots made a race of it");
        int first = 0;
        for (const auto& r : q.runners) first += r.gone || r.home || r.s > 60;
        check(first == H::kRivals, "in which everybody ran");
        check(!s.g.save().petHole, "no pet for the easy one");
        for (int i = 0; i < 90 * 7; ++i) { s.step(1); if (i % 40 == 0) race.look(s); }
        check(q.state == H::READY && xzDist(s.in.head, v[0].c) < 5 && std::count(q.torn.begin(), q.torn.end(), 1) == 0, "then you are back at the start, and so is the road");
        walkThrough(s, "back");
        check(s.g.zone() == Z_NEXUS, "a portal leads home");
    }
    {
        Sim s(302);
        H& q = s.g.rift().horizon;
        run(s, 2, 5.6f, 1e9f, nullptr);
        check(q.state == H::WON && s.g.save().petHole && s.g.save().petHoleOn, "whoever outruns the fastest one keeps a small one");
        Save w = s.g.save();
        w.clean();
        check(w.petHoleOn && w.horizonBest[2] > 0, "and it is saved");
        const std::string file = "/tmp/oodie_horizon_test.txt";
        Save r;
        check(storeSave(file, w) && loadSave(file, r) && r.petHole && r.petHoleOn && std::fabs(r.horizonBest[2] - w.horizonBest[2]) < 0.1f && r.horizonWins == w.horizonWins, "on disk as well");
        std::remove(file.c_str());
    }
    {   // too slow
        Sim s(303);
        H& q = s.g.rift().horizon;
        run(s, 1, 3.5f, 60, nullptr);
        const vec3 stay = s.in.head;
        bool air = false;
        for (int i = 0; i < 90 * 60 && q.state == H::RUN; ++i) { s.in.head = stay; s.restHands(); s.step(1); if (i % 60 == 0) race.look(s); }
        air = s.g.flying();
        check(q.state == H::CAUGHT && air, "if you stop, it has you");
        const int coins = s.g.save().coins;
        const float d0 = glm::length(q.holeAt() - s.in.head);
        for (int i = 0; i < 90; ++i) { s.step(1); if (i % 20 == 0) race.look(s); }
        check(glm::length(q.holeAt() - s.in.head) < d0 - 1, "and you fall in");
        s.step(90 * 3);
        check(q.state == H::READY && !s.g.flying() && coins > 0 && xzDist(s.in.head, v[0].c) < 6, "but you may try again");
    }
    {   // over the edge, a dash, a plate
        Sim s(304);
        H& q = s.g.rift().horizon;
        run(s, 0, 4.0f, 70, nullptr);
        const int on = q.on;
        s.in.head = v[on].c + vec3(12, -7, 0);
        s.restHands();
        s.step(3);
        check(q.falls == 1 && q.state == H::RUN && s.in.head.y > v[q.on].c.y + 0.2f && s.in.head.z < q.front, "whoever falls is put back on the road, in front of the hole");
        q.dashes = 1;
        s.step(60);
        s.seen.clear();
        s.in.hands[1].trigger = 1;
        s.step(2, false);
        s.in.hands[1].trigger = 0;
        auto launched = [&] { for (const GameEvent& e : s.seen) if (e.type == GameEvent::Launch) return glm::length(e.pos); return 0.0f; };
        check(launched() > 7 && q.dashes == 0, "the right trigger is the dash");
        s.step(120);
        s.seen.clear();
        s.go(s.g.map().marker("throw")->pos + Y * 0.7f);
        s.step(3);
        check(launched() > 5, "and a blue plate throws you");
    }
    race.report("the race");
}

// ------------------------------------------------------------------------------------------------ maps
static void testMaps() {
    std::printf("Maps\n");
    static Sim s;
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
            if (z == Z_HORIZON) {   // the pieces lie at many heights, and you jump from one to the next
                const rift::Horizon::Slab& q = rift::Horizon::course()[r];
                CastHit h;
                if (m.roomAt(q.c) != (int)r || !m.bakeWorld.raycast(q.c + Y * 6.0f, -Y, 9, h) || std::fabs(h.point.y - q.c.y) > 1.6f) ++bad;
                continue;
            }
            if (m.roomAt(p + Y * 0.5f) != (int)r) ++bad;
            const bool blast = z == 0 && !m.rooms[r].safe;   // the airlock doors are shut in the static map
            const vec3 from = blast ? m.nav.nearest({50, 0, 54}) : hub;
            if (!m.nav.connected(from, p) && m.rooms[r].name != "NEW WORLD" && z != Z_HORIZON) { ++cut; names += " " + m.rooms[r].name; }   // the made world is reached by teleport
        }
        check(bad == 0, n + "every room has walkable floor");
        check(cut == 0, n + "every room can be reached" + names);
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
        if (riftZone(z)) {   // out here there is no roof: what counts is that the edge has a rail where people walk
            check(m.nav.walkable(flat(hub)), n + "you arrive on solid ground");
            std::printf("        %zu triangles, %zu lamps, %zu markers\n", m.triangles(), m.lamps.size(), m.markers.size());
            continue;
        }
        for (const Room& R : m.rooms) for (int k = 0; k < 90; ++k) { CastHit h; vec3 p = R.r.mid(); p.y = R.h - 0.45f; if (!m.bakeWorld.raycast(p, g.unit(), 200, h)) ++leak; }
        check(leak == 0, n + "no holes to fall out of (" + std::to_string(leak) + " rays escaped)");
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
            if (z == Z_LOBBY || z == Z_SANDBOX || z == Z_HUB || z == Z_MONK || riftZone(z)) { check(a.bodies().empty() && a.rats() == 0, m.name + " is clean"); continue; }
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
        for (int i = 0; i < SND_COUNT; ++i) if (makeSfx(i).pcm.empty()) check(false, "sound " + std::to_string(i) + " is empty");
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

int runGameTest(const char* group) {
    const std::string g = group;
    if (g.empty() || g == "maps") testMaps();
    if (g.empty() || g == "husk") testHusk();
    if (g.empty() || g == "match") testMatch();
    if (g.empty() || g == "misc") testMisc();
    if (g.empty() || g == "nights") testNights();
    if (g.empty() || g == "hobs") testHobs();
    if (g.empty() || g == "monk") testMonk();
    if (g.empty() || g == "rift") testRift();
    if (g.empty() || g == "horizon") testHorizon();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
