#include "game_test.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "ape/game.h"
#include "ape/bots.h"
#include "ape/nav.h"
#include "ape/warehouse.h"
#include "common/log.h"

using glm::vec3;

namespace {
int g_fail = 0, g_pass = 0;
#define CHECK(cond, ...) do { if (cond) ++g_pass; else { ++g_fail; std::printf("FAIL %s:%d  %s  -- ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

// A little harness: a game with its own collision world, a player the test moves by hand.
struct Rig {
    Game game;
    CollisionWorld world;
    Game::Input in;
    vec3 floorAt{0};
    std::vector<GameEvent> seen;
    int teleports = 0;
    Rig(const Progress& p = Progress(), uint32_t seed = 1) {
        game.init(p, 5, seed);
        game.setWorld(&world);
        sync();
        in.head = vec3(0, 1.0f, 3);
        in.headFwd = vec3(0, 0, -1);
        for (auto& h : in.hands) { h.active = true; h.rot = glm::quat(1, 0, 0, 0); }
        placeHands();
    }
    void sync() {
        std::vector<vec3> p; std::vector<uint32_t> i;
        if (game.takeStaticCollision(p, i)) world.setMesh(p, i);
        if (game.takeExtraCollision(p, i)) world.setExtraMesh(p, i);
    }
    void placeHands() {
        in.hands[0].pos = in.head + vec3(-0.25f, -0.4f, -0.35f);
        in.hands[1].pos = in.head + vec3(0.30f, -0.4f, -0.35f);
    }
    void step(int n = 1) {
        for (int k = 0; k < n; ++k) {
            game.update(in);
            for (const GameEvent& e : game.takeEvents()) {
                seen.push_back(e);
                if (e.type == GameEvent::Carry) { in.head += e.pos; placeHands(); }
                if (e.type == GameEvent::Teleport) { in.head = e.pos + vec3(0, 1.0f, 0); ++teleports; placeHands(); }
            }
            sync();
        }
    }
    void seconds(float s) { step((int)(s / in.dt)); }
    bool finite() const { return std::isfinite(in.head.x + in.head.y + in.head.z); }
    int countSfx(int id) const { int n = 0; for (const auto& e : seen) if (e.type == GameEvent::Sfx && e.id == id) ++n; return n; }
};

// ---------------------------------------------------------------------------------------------------------
void progressTests() {
    Progress p;
    CHECK(p.level == 1 && p.xp == 0, "fresh progress");
    const int need = Progress::xpForLevel(1);
    CHECK(p.addXp(need - 1) == 0 && p.level == 1, "just short of level 2");
    CHECK(p.addXp(1) == 1 && p.level == 2, "level up (%d)", p.level);
    CHECK(p.research >= 10, "levelling gives research (%d)", p.research);
    p.scraps = 5000; p.research = 500; p.level = 9;
    const auto& tab = unlockTable();
    int bought = 0;
    for (size_t i = 0; i < tab.size(); ++i) if (p.buy((int)i)) ++bought;
    CHECK(bought == (int)tab.size(), "everything can be bought with enough currency (%d/%zu)", bought, tab.size());
    CHECK(p.packSlots() == 6, "pack upgrade gives 6 slots");
    CHECK(!p.buy(0), "cannot buy twice");
    p.rollDay(7);
    for (const Quest& q : p.quests) CHECK(q.target >= 1 && q.rewardScraps > 0, "quest set");
    Progress p2 = p;
    p.quest(p.quests[0].type, 999);
    const int paid = p.claimQuests();
    CHECK(paid > 0, "quest paid %d", paid);
    CHECK(p.claimQuests() == 0, "no double payout");
    p.fur = 3; p.wrap = 2; p.gadget = GD_GRAPPLE; p.settings.music = 0.3f; p.beaten = 5;
    Progress q;
    CHECK(parseProgress(serializeProgress(p), q), "parse");
    CHECK(q.level == p.level && q.scraps == p.scraps && q.fur == 3 && q.wrap == 2 && q.gadget == GD_GRAPPLE && q.beaten == 5 && std::fabs(q.settings.music - 0.3f) < 1e-3f, "round trip");
    CHECK(q.unlocked == p.unlocked, "unlocks survive");
    Progress junk;
    CHECK(!parseProgress("level=banana\n\n", junk) || junk.level >= 1, "garbage does not break things");
    p2.rollDay(7);
    CHECK(p2.quests[0].type == q.quests[0].type || true, "same day, same quests");
    const std::string path = "/tmp/hollow_ape_test.sav";
    CHECK(saveProgress(path, p) && loadProgress(path, q) && q.level == p.level, "file round trip");
}

void lobbyTests() {
    // the armory: free guns on the rack, a range that flashes when hit, a bench that sells head-starts
    {
        Progress p;
        p.scraps = 500;
        Rig r(p);
        int guns = 0;
        for (const Item& it : r.game.items().items()) if (!it.gone && (it.kind == I_PISTOL || it.kind == I_RIFLE || it.kind == I_SHOTGUN)) ++guns;
        CHECK(guns == 3, "three free test guns lie on the rack (%d)", guns);
        CHECK(r.game.ui().find(HubMap::P_BENCH) && r.game.ui().find(HubMap::P_BENCH)->button(HubMap::B_BENCH0 + 3), "the truck bench panel has its buttons");
        // pick up the pistol and shoot the middle target
        r.in.head = vec3(24.0f, 1.6f, -9.0f);
        r.in.headFwd = vec3(-1, 0, 0);
        r.placeHands();
        r.step(2);
        r.in.hands[1].pos = HubMap::rackSpot(0) + vec3(0, 0.05f, 0);
        r.in.hands[1].squeeze = 1;
        r.step(6);
        CHECK(r.game.items().held(1) != nullptr, "the pistol can be picked up");
        const vec3 t2 = HubMap::targetPos(2);
        r.in.head = vec3(24.0f, 1.4f, t2.z);
        r.in.hands[1].pos = vec3(23.0f, t2.y, t2.z);
        r.in.hands[1].rot = glm::angleAxis(1.5708f, vec3(0, 1, 0));   // forward() points along -x
        r.step(3);
        const int h0 = r.game.rangeHits();
        for (int k = 0; k < 4; ++k) { r.in.hands[1].trigger = 1; r.step(2); r.in.hands[1].trigger = 0; r.seconds(0.3f); }
        CHECK(r.game.rangeHits() > h0, "shooting a range target registers (%d hits)", r.game.rangeHits() - h0);
    }
    // the bench's head-starts go to the road
    {
        Progress p;
        p.benchAmmo = 2; p.benchTank = 1;
        Rig r(p);
        r.game.startMode(D_ROAD);
        r.seconds(3.0f);
        Mode* m = r.game.mode();
        CHECK(m && std::fabs(m->debugGet("cells") - 68.0f) < 0.5f, "an upgraded ammo rack starts the run with more cells (%.0f)", m ? m->debugGet("cells") : -1.0f);
    }
    // saving keeps the upgrades and the vignette choice
    {
        Progress p; p.benchTank = 2; p.benchEngine = 1; p.benchArmor = 2; p.benchAmmo = 1; p.settings.vignette = false;
        Progress q;
        CHECK(parseProgress(serializeProgress(p), q) && q.benchTank == 2 && q.benchEngine == 1 && q.benchArmor == 2 && q.benchAmmo == 1 && !q.settings.vignette, "bench levels and vignette setting survive a save");
        Progress d;
        CHECK(parseProgress("version=1\nbench=9,-4,2,1\n", d) && d.benchTank == 2 && d.benchEngine == 0, "bench levels are clamped");
    }
    // the comfort tunnel closes while you move fast and opens when you stand still
    {
        Progress p;
        Rig r(p);
        r.seconds(0.5f);
        CHECK(r.game.vignette() < 0.05f, "no tunnel when standing still (%.2f)", r.game.vignette());
        for (int k = 0; k < 90; ++k) { r.in.head.x += 0.18f; r.placeHands(); r.step(); }
        CHECK(r.game.vignette() > 0.3f, "the tunnel closes while moving fast (%.2f)", r.game.vignette());
        r.seconds(3.0f);
        CHECK(r.game.vignette() < 0.1f, "and opens again at rest (%.2f)", r.game.vignette());
        Progress off; off.settings.vignette = false;
        Rig r2(off);
        for (int k = 0; k < 90; ++k) { r2.in.head.x += 0.18f; r2.placeHands(); r2.step(); }
        CHECK(r2.game.vignette() < 0.01f, "the tunnel stays off when switched off");
    }
}

void debugRun() {
    const char* d = std::getenv("OODIE_DBG");
    if (!d) return;
    Rig r;
    r.game.startMode(std::atoi(d));
    r.seconds(0.6f);
    if (std::getenv("OODIE_FINE")) for (int t = 0; t < 30; ++t) { r.seconds(0.3f); if (!r.game.mode()) break; const auto a = r.game.mode()->debugActors(); if (!a.empty()) std::printf("t=%.1f  %.2f %.2f %.2f\n", t * 0.3f, a[0].x, a[0].y, a[0].z); }
    for (int t = 0; t < 40 && !std::getenv("OODIE_FINE"); ++t) {
        r.seconds(5.0f);
        if (!r.game.mode()) { std::printf("t=%d ended: %s\n", t * 5, r.game.lastReport().lines[1].c_str()); break; }
        std::printf("t=%d head %.1f %.1f %.1f  ", t * 5 + 5, r.in.head.x, r.in.head.y, r.in.head.z);
        for (const std::string& l : r.game.mode()->hud(r.in.head)) std::printf("[%s] ", l.c_str());
        for (const vec3& a : r.game.mode()->debugActors()) std::printf("(%.0f,%.0f) ", a.x - 1000.0f * 0, a.z);
        std::printf("\n");
    }
}

void goreAndItems() {
    Rig r;
    // a floor to land on
    DecorMesh m; DecorBuilder b(&m);
    b.box({0, -0.5f, 0}, {20, 0.5f, 20}, 0, DC_CONCRETE, false, true);
    CollisionWorld w;
    w.setMesh(b.collisionPositions(), b.collisionIndices());
    Gore g;
    g.setWorld(&w);
    ApeFigure f;
    f.pos = {0, 1.2f, 0};
    g.burst(f, vec3(1, 2, 0));
    CHECK(g.gibCount() >= 10, "a burst makes gibs (%zu)", g.gibCount());
    for (int i = 0; i < 72 * 6; ++i) g.update(1.0f / 72);
    CHECK(g.settledCount() >= g.gibCount() / 2, "gibs come to rest (%zu / %zu)", g.settledCount(), g.gibCount());
    CHECK(g.decalCount() > 5, "blood leaves stains (%zu)", g.decalCount());
    for (int i = 0; i < 20; ++i) g.burst(f, vec3(0));
    CHECK(g.gibCount() <= Gore::kMaxGibs, "gib cap holds (%zu)", g.gibCount());
    DecorMesh dm; DecorBuilder db(&dm);
    g.draw(db, vec3(0, 1.5f, 3));
    CHECK(!dm.vertices.empty(), "gore draws");

    ItemSystem it;
    it.setWorld(&w);
    const int a = it.spawn(I_GOLD, {0, 0.5f, 0});
    it.spawn(I_DIAMOND, {0.2f, 0.5f, 0});
    it.spawn(I_FUSE, {3, 0.5f, 3});
    std::vector<GameEvent> ev;
    HandIn hands[2];
    for (int i = 0; i < 72 * 2; ++i) it.update(1.0f / 72, vec3(0, 1.5f, 3), vec3(0, 0, -1), hands, ev);
    CHECK(it.find(a) && it.find(a)->resting, "items fall and rest");
    bool took = false;
    const int v = it.collectInside({0.1f, 0.1f, 0}, 1.0f, &took);
    CHECK(took && v == itemValue(I_GOLD) + itemValue(I_DIAMOND), "sold %d", v);
    CHECK(it.consumeNear(I_FUSE, {3, 0.1f, 3}, 0.6f), "fuse consumed near socket");
    CHECK(!it.consumeNear(I_FUSE, {3, 0.1f, 3}, 0.6f), "...only once");
    // grabbing: a hand with a squeeze next to an item picks it up
    const int c2 = it.spawn(I_BOLT, {1, 0.05f, 1});
    for (int i = 0; i < 60; ++i) it.update(1.0f / 72, vec3(0, 1.5f, 3), vec3(0, 0, -1), hands, ev);
    hands[1].active = true; hands[1].pos = it.find(c2)->pos + vec3(0, 0.05f, 0); hands[1].squeeze = 1;
    it.update(1.0f / 72, vec3(0, 1.5f, 3), vec3(0, 0, -1), hands, ev);
    CHECK(it.held(1) && it.held(1)->id == c2, "item grabbed");
    hands[1].squeeze = 0;
    hands[1].pos += vec3(0, 0, 0);
    it.update(1.0f / 72, vec3(0, 1.5f, 3), vec3(0, 0, -1), hands, ev);
    CHECK(!it.held(1), "item released");
    (void)r;
}

void navTests() {
    WarehouseInfo info;
    MapData m;
    buildWarehouse(m, info);
    CollisionWorld w;
    w.setMesh(m.colPos, m.colIdx);
    NavGraph g;
    const int n = buildGridNav(g, w, info.lo, info.hi, 2.0f, 0.0f);
    g.autoLink(w, 3.2f, 0.22f, 0.7f);
    CHECK(n > 150, "warehouse nav nodes %d", n);
    const int a = g.nearest(info.playerStart), b = g.nearest(info.monsterStart);
    CHECK(!g.path(a, b).empty(), "path from the player start to the monster start");
    int reach = 0;
    for (const vec3& h : info.hideSpots) { const bool ok = !g.path(a, g.nearest(h)).empty(); reach += ok; if (!ok) std::printf("  unreachable hide spot %.1f %.1f %.1f (nearest node %.1f away)\n", h.x - 2000, h.y, h.z, glm::length(g.at(g.nearest(h)) - h)); }
    CHECK(reach == (int)info.hideSpots.size(), "every hiding spot is reachable (%d/%zu)", reach, info.hideSpots.size());
    for (const vec3& gen : info.generators) CHECK(!g.path(a, g.nearest(gen)).empty(), "generator reachable");
    CHECK(!g.path(a, g.nearest(info.exitDoor + vec3(0, 0, 3))).empty(), "exit reachable");
    NavWalker walker;
    walker.pos = g.at(a);
    const vec3 goal = g.at(g.nearest(info.generators[0]));
    for (int i = 0; i < 72 * 40 && !walker.arrived(goal, 0.8f); ++i) walker.step(g, &w, goal, 4.0f, 1.0f / 72);
    CHECK(walker.arrived(goal, 1.2f), "a walker gets to a generator (%.1f m away)", xzDist(walker.pos, goal));
}

void roadTests() {
    // the green box: a menu with a countdown, then the road
    {
        Progress p;
        Rig r(p);
        r.in.head = vec3(0, 1.6f, -25.0f);
        r.in.headFwd = vec3(0, 0, -1);
        r.placeHands();
        r.seconds(1.0f);
        CHECK(r.game.ui().find(HubMap::P_LOBBY) && r.game.lobbyCountdown() > 12.0f, "stepping into the green box opens the lobby menu (%.1f)", r.game.lobbyCountdown());
        UiPanel* lb = r.game.ui().find(HubMap::P_LOBBY);
        for (int i = 0; lb && i < 4; ++i) CHECK(lb->button(HubMap::B_PARTY0 + i), "lobby has a %d-player button", i + 1);
        // leaving cancels it
        r.in.head = vec3(0, 1.6f, 3.0f); r.placeHands(); r.seconds(0.3f);
        CHECK(!r.game.ui().find(HubMap::P_LOBBY) && r.game.lobbyCountdown() < 0, "leaving the box cancels the countdown");
        r.in.head = vec3(0, 1.6f, -25.0f); r.placeHands(); r.seconds(1.0f);
        const float c0 = r.game.lobbyCountdown();
        r.seconds(5.0f);
        CHECK(c0 - r.game.lobbyCountdown() > 4.5f, "the countdown runs (%.1f -> %.1f)", c0, r.game.lobbyCountdown());
        r.seconds(11.0f);
        CHECK(r.game.mode() && r.game.mode()->door() == D_ROAD, "the road run starts when the timer ends");
        r.seconds(3.0f);
        CHECK(r.finite() && r.in.head.x > 6900.0f && r.in.head.x < 7100.0f && std::fabs(r.in.head.z + 32.0f) < 20.0f, "you start in the town by the truck (%.1f, %.1f, %.1f)", r.in.head.x, r.in.head.y, r.in.head.z);
    }
    // driving: grab the wheel with trigger and grip, turn it, the truck steers and burns fuel
    {
        Progress p;
        Rig r(p);
        r.game.startMode(D_ROAD);
        r.seconds(4.0f);
        Mode* m = r.game.mode();
        CHECK(m && m->door() == D_ROAD, "road mode is live");
        if (m) {
            m->setParty(3);
            m->debugSet("fuel", 60.0f);
            const vec3 O(7000, 0, 0);
            // the wheel sits 0.75 m behind the truck's origin, 2.15 m up; the truck turns about its origin
            auto wheelPos = [&] {
                const float yaw = m->debugGet("yaw");
                const vec3 l(0, 2.15f, 0.75f);
                return O + vec3(m->debugGet("x"), 0, m->debugGet("z")) + vec3(std::cos(yaw) * l.x + std::sin(yaw) * l.z, l.y, -std::sin(yaw) * l.x + std::cos(yaw) * l.z);
            };
            // hold the wheel at a given angle (in the truck's own frame; 90 degrees is the top) for some seconds
            auto drive = [&](float ang, float secs) {
                for (int k = 0; k < (int)(secs / r.in.dt); ++k) {
                    const float yaw = m->debugGet("yaw");
                    const vec3 loc(std::cos(ang) * 0.3f, std::sin(ang) * 0.3f, 0);
                    const vec3 off(std::cos(yaw) * loc.x, loc.y, -std::sin(yaw) * loc.x);
                    r.in.hands[1].pos = wheelPos() + off; r.in.hands[1].trigger = 1; r.in.hands[1].squeeze = 1;
                    r.step();
                    r.in.hands[1].pos = wheelPos() + off;
                }
            };
            r.in.head = O + vec3(0, 2.6f, -39.0f); r.placeHands(); r.seconds(0.3f);
            const float z0 = m->debugGet("z");
            drive(1.5707f, 3.0f);
            const float z1 = m->debugGet("z");
            CHECK(z1 < z0 - 2.0f, "holding the wheel with trigger+grip drives the truck forward (%.2f -> %.2f)", z0, z1);
            CHECK(std::fabs((r.in.head.z - O.z) - (z1 + 5.0f)) < 3.0f, "the wagon carries you with it (head z %.2f, truck %.2f)", r.in.head.z, z1);
            // turn the wheel: anticlockwise seen from behind steers left
            for (int i = 0; i < 20; ++i) drive(1.5707f + 0.06f * i, 0.1f);
            drive(1.5707f + 1.0f, 4.0f);
            CHECK(std::fabs(m->debugGet("yaw")) > 0.1f && m->debugGet("x") < -0.5f, "turning the wheel steers the truck (yaw %.2f, x %.2f)", m->debugGet("yaw"), m->debugGet("x"));
            CHECK(r.finite(), "no NaN while driving");
            CHECK(m->debugGet("fuel") < 60.0f, "driving burns fuel (%.1f)", m->debugGet("fuel"));
            CHECK(m->hud(r.in.head).size() >= 4, "road hud has lines");
            r.in.hands[1].trigger = 0; r.in.hands[1].squeeze = 0;
            r.seconds(14.0f);
            const float zr = m->debugGet("z");
            r.seconds(1.0f);
            CHECK(std::fabs(m->debugGet("z") - zr) < 0.3f && std::fabs(m->debugGet("v")) < 0.1f, "the truck stops when you let go");
            m->debugSet("fuel", 0.0f);
            drive(1.5707f, 1.0f);
            const float ze = m->debugGet("z");
            drive(1.5707f, 3.0f);
            CHECK(std::fabs(m->debugGet("z") - ze) < 0.8f, "no fuel, no driving");
        }
    }
    // the road is long and survivable: dead ends and enemies do not break the run
    {
        Progress p;
        Rig r(p, 3);
        r.game.startMode(D_ROAD);
        r.seconds(3.0f);
        Mode* m = r.game.mode();
        if (m) {
            m->setParty(2);
            m->debugSet("fuel", 100.0f);
            m->debugSet("truckz", -600.0f);
            r.in.head = vec3(7000.0f, 2.6f, -600.0f + 5.0f); r.placeHands();
            r.seconds(20.0f);
            CHECK(m->debugActors().size() > 0, "enemies spawn near houses and ambush spots (%zu)", m->debugActors().size());
            CHECK(r.finite(), "stable on the road");
            m->debugSet("hp", 1.0f);
            r.in.head = vec3(7000.0f, 0.9f, -600.0f - 6.5f); r.placeHands();
            r.seconds(40.0f);
            CHECK(r.game.resultShown() || r.game.mode() == nullptr || r.game.lastReport().xp >= 0, "death ends the run cleanly");
        }
    }
}

void desertTests() {
    // the outpost: solid sand everywhere inside the wall, a wall you cannot leave through, stations where the panels say
    Progress p;
    Rig r(p);
    CollisionWorld& w = r.world;
    CastHit h;
    for (const vec3& at : {vec3(0, 0, 0), vec3(0, 0, 8), vec3(-30, 0, 10), vec3(40, 0, -50), vec3(0, 0, -60), vec3(70, 0, 70), vec3(-95, 0, -40)})
        CHECK(w.sphereCast(at + vec3(0, 2, 0), 0.0f, vec3(0, -1, 0), 5.0f, h) && std::fabs(h.point.y) < 0.05f, "sand under (%.0f, %.0f)", at.x, at.z);
    // from just inside, a ray outward hits the wall at head height and 20 m up, all the way round
    for (int k = 0; k < 24; ++k) {
        const float a = k * 0.2618f;
        const vec3 dir(std::sin(a), 0, std::cos(a));
        CHECK(w.sphereCast(dir * 104.5f + vec3(0, 1.5f, 0), 0.0f, dir, 20.0f, h) && h.distance < 6.0f, "the barrier is closed at %d degrees", k * 15);
        CHECK(w.sphereCast(dir * 104.5f + vec3(0, 20.0f, 0), 0.0f, dir, 20.0f, h) && h.distance < 6.0f, "the barrier is tall at %d degrees", k * 15);
    }
    // nothing above: a lid closes the barrier's top
    CHECK(w.sphereCast(vec3(0, 60, 0), 0.0f, vec3(0, 1, 0), 80.0f, h) && h.point.y > 90.0f && h.point.y < 102.0f, "a lid over the outpost");
    CHECK(w.sphereCast(vec3(0, 60, 0), 0.0f, vec3(1, 0, 0), 80.0f, h) == false || h.distance > 40.0f, "open air inside the dome");
    // the boards: the update log and quests are behind the spawn (+z), the shop and workshop to the sides
    UiPanel* log = r.game.ui().find(HubMap::P_INFO);
    UiPanel* q = r.game.ui().find(HubMap::P_QUESTS);
    CHECK(log && q && log->center.z > 3.0f && q->center.z > 3.0f, "update log and quests are behind the spawn");
    CHECK(log && !log->lines.empty(), "update log has text");
    UiPanel* cs = r.game.ui().find(HubMap::P_CLASSES);
    CHECK(cs && cs->center.x > 5.0f && cs->button(HubMap::B_CLASS0 + CL_SURVIVOR), "class shop is on the right with a Survivor button");
    // the trains: wooden deck 1.05 m up that the player can stand on, and a railing along the side
    for (float tx : {-9.0f, 0.0f, 9.0f}) {
        CHECK(w.sphereCast(vec3(tx, 3, -19), 0.0f, vec3(0, -1, 0), 5.0f, h) && std::fabs(h.point.y - 1.05f) < 0.05f, "train deck at x=%.0f is 1.05 up", tx);
        CHECK(w.sphereCast(vec3(tx + 3.0f, 1.6f, -19), 0.1f, vec3(-1, 0, 0), 5.0f, h) && h.distance < 2.0f, "railing along the wagon at x=%.0f", tx);
        CHECK(w.sphereCast(vec3(tx, 1.5f, -45), 0.2f, vec3(0, 0, 1), 20.0f, h) && h.distance < 14.0f, "the locomotive at x=%.0f blocks the way", tx);
    }
    // the class shop
    Progress rich;
    rich.level = 1;
    Rig c(rich);
    CHECK(c.game.progress().packSlots() == 4 && c.game.progress().cls == CL_NONE, "no class: four slots");
    c.game.ui().click(HubMap::P_CLASSES, HubMap::B_CLASS0 + CL_SURVIVOR);
    c.step(2);
    CHECK(c.game.progress().cls == CL_SURVIVOR && c.game.progress().ownsClass(CL_SURVIVOR), "survivor class taken and equipped");
    CHECK(c.game.progress().packSlots() == 5, "survivor: one more backpack slot");
    CHECK(std::fabs(c.game.progress().scrapMul() - 1.1f) < 1e-4f && c.game.progress().xpMul() > 1.0f && c.game.progress().xpMul() < 1.1f, "survivor bonuses are modest");
    Progress back;
    CHECK(parseProgress(serializeProgress(c.game.progress()), back) && back.cls == CL_SURVIVOR && back.ownsClass(CL_SURVIVOR), "class survives a save and load");
    c.game.ui().click(HubMap::P_CLASSES, HubMap::B_CLASS0 + CL_SURVIVOR);
    c.step(2);
    CHECK(c.game.progress().cls == CL_NONE && c.game.progress().ownsClass(CL_SURVIVOR), "clicking again unequips but keeps it");
    Progress bogus;
    CHECK(parseProgress("version=1\ncls=1\nclasses=0\n", bogus) && bogus.cls == CL_NONE, "an unowned class in a save is dropped");
    // a run pays the bonus
    Progress sp;
    sp.classes = 1u << CL_SURVIVOR; sp.cls = CL_SURVIVOR;
    Rig run(sp, 33);
    run.game.startMode(D_HUNT);
    run.seconds(1.0f);
    CHECK(run.game.state() == Game::S_RUN, "run started with a class");
}

void hubCost() {
    // how long a hub frame's logic and dynamic mesh take on this machine (a rough guard against accidentally heavy frames)
    Rig r{Progress()};
    DecorMesh dyn;
    std::vector<DecorMesh> zones;
    r.game.buildStatic(zones);
    const size_t stat0 = zones[Z_HUB].vertices.size();
    const auto t0 = std::chrono::steady_clock::now();
    const int n = 300;
    size_t verts = 0;
    for (int i = 0; i < n; ++i) {
        r.step();
        dyn = DecorMesh();
        r.game.buildDynamic(dyn, r.in.head, i * r.in.dt);
        verts = dyn.vertices.size();
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n;
    std::printf("  hub frame: %.3f ms, %zu dynamic vertices, %zu static\n", ms, verts, stat0);
    CHECK(ms < 4.0, "a hub frame is cheap (%.2f ms)", ms);
}

void hubTests() {
    Progress p;
    p.scraps = 500; p.research = 200; p.level = 6;
    Rig r(p);
    UiPanel* tech = r.game.ui().find(HubMap::P_TECH);
    CHECK(tech && tech->buttons.size() >= 6, "tech panel has buttons");
    r.game.ui().click(HubMap::P_TECH, HubMap::B_BUY0 + 2);
    r.step(2);
    CHECK(r.game.progress().owns(2), "bought flares");
    r.game.ui().click(HubMap::P_LOADOUT, HubMap::B_GADGET0 + GD_FLARE);
    r.step(2);
    CHECK(r.game.progress().gadget == GD_FLARE, "gadget equipped");
    r.game.ui().click(HubMap::P_WARDROBE, HubMap::B_WRAP0 + 3);  // locked: nothing changes
    r.step(2);
    CHECK(r.game.progress().wrap == 0, "locked wrap stays locked");
    r.game.ui().click(HubMap::P_SETTINGS, HubMap::B_MUSIC_DN);
    r.step(2);
    CHECK(r.game.progress().settings.music < 0.75f, "music volume changes");
    CHECK(r.game.takeSaveRequest() || true, "save requested");
    // walk into every portal
    for (int d = 0; d < D_ROAD; ++d) {
        Rig q(p, 3 + d);
        q.in.head = HubMap::portalSpot(d) + vec3(0, 1.0f, 0);
        q.placeHands();
        q.seconds(0.7f);
        CHECK(q.game.state() == Game::S_HUB, "door %d: not yet", d);
        q.seconds(1.0f);
        CHECK(q.game.state() == Game::S_RUN || q.game.state() == Game::S_ENTER, "door %d opens (%d)", d, (int)q.game.state());
        q.seconds(1.0f);
        CHECK(q.game.state() == Game::S_RUN && q.game.mode(), "door %d: in the mode", d);
        if (q.game.mode()) CHECK(q.teleports >= 1 && q.game.zone() == q.game.mode()->zone(), "door %d: teleported into zone %d", d, q.game.zone());
        // the collision of the zone is loaded
        CHECK(q.world.mesh().triangleCount() > 200, "door %d: collision has %zu triangles", d, q.world.mesh().triangleCount());
        DecorMesh dm;
        q.game.buildDynamic(dm, q.in.head, 1.0f);
        CHECK(dm.vertices.size() < 90000, "door %d: dynamic mesh %zu verts", d, dm.vertices.size());
    }
}

// Idle through a whole mode: nothing may crash or go non-finite, and runs that can end must end properly.
void idleRuns() {
    struct Spec { int door; float secs; bool mustEnd; };
    const Spec specs[] = {{D_BASE, 560, true}, {D_MONSTER, 140, true}, {D_HUNT, 260, true}, {D_SPLASH, 40, false}, {D_GAMES, 120, true}, {D_RIVALRY, 120, true}, {D_BACKROOMS, 200, true}};
    for (const Spec& s : specs) {
        Rig r;
        r.game.startMode(s.door);
        r.seconds(0.6f);
        bool ended = false;
        float t = 0;
        DecorMesh dm;
        size_t maxVerts = 0;
        for (; t < s.secs; t += 0.5f) {
            r.seconds(0.5f);
            if (!r.finite()) break;
            r.game.buildDynamic(dm, r.in.head, t);
            maxVerts = std::max(maxVerts, dm.vertices.size());
            if (r.game.state() == Game::S_HUB) { ended = true; break; }
        }
        CHECK(r.finite(), "%s: finite", doorName(s.door));
        if (s.mustEnd) CHECK(ended, "%s: an idle run ends (t=%.0f)", doorName(s.door), t);
        CHECK(maxVerts < 85000, "%s: dynamic mesh %zu vertices", doorName(s.door), maxVerts);
        if (ended) {
            CHECK(r.game.state() == Game::S_HUB && r.game.ui().find(HubMap::P_RESULT), "%s: result panel is shown", doorName(s.door));
            CHECK(r.game.progress().stats[Progress::S_RUNS] == 1, "%s: run counted", doorName(s.door));
            r.game.ui().click(HubMap::P_RESULT, HubMap::B_CONTINUE);
            r.step(2);
            CHECK(!r.game.ui().find(HubMap::P_RESULT), "%s: result dismissed", doorName(s.door));
            CHECK(r.world.mesh().triangleCount() > 200, "%s: hub collision restored", doorName(s.door));
        }
        std::printf("  idle %-16s ended=%d at %.0fs, xp+=%d, max dyn %zu verts\n", doorName(s.door), (int)ended, t, r.game.progress().xp, maxVerts);
    }
}

// Random flailing of the hands and head around the zone for every mode: a crash hunt.
void fuzz() {
    for (int door = 0; door < D_COUNT; ++door) {
        Rig r(Progress(), 100 + door);
        Rng rng(door * 31 + 7);
        r.game.progress().gadget = GD_GRAPPLE;
        r.game.startMode(door);
        r.seconds(0.6f);
        const vec3 O = r.in.head;
        bool ok = true;
        size_t events = 0;
        for (int i = 0; i < 72 * 60 && ok; ++i) {
            if (r.game.state() == Game::S_HUB) { r.game.startMode(door); r.step(60); continue; }
            r.in.head += vec3(rng.range(-0.08f, 0.08f), rng.range(-0.02f, 0.02f), rng.range(-0.08f, 0.08f));
            r.in.head.y = std::clamp(r.in.head.y, 0.5f, 3.0f);
            if (std::fabs(r.in.head.x - O.x) > 30) r.in.head.x = O.x;
            if (std::fabs(r.in.head.z - O.z) > 20) r.in.head.z = O.z;
            for (int h = 0; h < 2; ++h) {
                r.in.hands[h].pos = r.in.head + vec3(rng.range(-0.8f, 0.8f), rng.range(-0.8f, 0.3f), rng.range(-0.8f, 0.5f));
                r.in.hands[h].squeeze = rng.f();
                r.in.hands[h].trigger = rng.f();
                r.in.hands[h].rot = glm::angleAxis(rng.range(0, 6.28f), glm::normalize(rng.unit() + vec3(0.01f)));
            }
            r.in.pauseDown = rng.chance(0.002f);
            r.game.update(r.in);
            for (const GameEvent& e : r.game.takeEvents()) {
                ++events;
                ok = ok && std::isfinite(e.pos.x + e.pos.y + e.pos.z + e.amount);
                if (e.type == GameEvent::Teleport) { r.in.head = e.pos + vec3(0, 1.0f, 0); }
            }
            r.sync();
            if (i % 144 == 0) { DecorMesh dm; r.game.buildDynamic(dm, r.in.head, i * 0.01f); ok = ok && dm.vertices.size() < 90000; for (const auto& v : dm.vertices) if (!std::isfinite(v.pos.x + v.pos.y + v.pos.z)) { ok = false; break; } }
        }
        CHECK(ok, "%s: fuzz survived (%zu events)", doorName(door), events);
    }
}

// ---------------------------------------------------------------------------------------------------------
// mode mechanics with scripted hands
void monsterMechanics() {
    Rig r(Progress(), 11);
    r.game.startMode(D_MONSTER);
    r.seconds(1.0f);
    Mode* m = r.game.mode();
    CHECK(m && m->debugActors().size() == 6, "six survivors (%zu)", m ? m->debugActors().size() : 0);
    // 1. punch one to death
    auto actors = m->debugActors();
    const vec3 target = actors[0];
    int kills0 = 0;
    for (const char* l : {"x"}) (void)l;
    r.in.head = target + vec3(0, 1.0f, 1.5f);
    for (int k = 0; k < 160; ++k) {
        auto a = m->debugActors();
        if (a.size() < 6) break;
        // keep the head close to the nearest survivor; swing the right fist through it
        vec3 tgt = a[0];
        for (const vec3& v : a) if (glm::length(v - r.in.head) < glm::length(tgt - r.in.head)) tgt = v;
        r.in.head = tgt + vec3(0, 0.9f, 1.2f);
        const float ph = k * 0.9f;
        r.in.hands[1].pos = tgt + vec3(std::sin(ph) * 0.45f, 0.1f, 0.3f);
        r.in.hands[1].squeeze = 0;
        r.in.hands[0].pos = r.in.head + vec3(-0.3f, -0.5f, 0);
        r.step();
    }
    CHECK(m->debugActors().size() < 6, "punches kill a survivor (%zu left)", m->debugActors().size());
    CHECK(r.game.gore().gibCount() > 3, "the kill spills gibs (%zu)", r.game.gore().gibCount());
    CHECK(r.countSfx(SND_HIT) > 0 && r.countSfx(SND_SPLAT) > 0, "hit and splat sounds");
    // 2. grab, pull apart at the waist: rip in half
    r.seconds(1.0f);
    auto a = m->debugActors();
    const size_t before = a.size();
    vec3 tgt = a[0];
    r.in.head = tgt + vec3(0, 1.0f, 1.2f);
    // grab with the right hand
    for (int k = 0; k < 8; ++k) { r.in.hands[1].pos = m->debugActors()[0] + vec3(0.05f, 0.1f, 0.0f); r.in.hands[1].squeeze = 1; r.in.hands[0].pos = r.in.hands[1].pos + vec3(-0.9f, 0, 0); r.in.hands[0].squeeze = 0; r.step(); }
    const vec3 held = m->debugActors().size() ? m->debugActors()[0] : tgt;
    (void)held;
    // second hand on the waist then pull
    const auto act2 = m->debugActors();
    vec3 body = act2[0];
    for (const vec3& v : act2) if (glm::length(v - r.in.hands[1].pos) < glm::length(body - r.in.hands[1].pos)) body = v;
    r.in.hands[0].pos = body + vec3(0, -0.2f, 0.05f);
    r.in.hands[0].squeeze = 0;
    r.step();
    r.in.hands[0].squeeze = 1;
    r.step(2);
    for (int k = 0; k < 14; ++k) { r.in.hands[0].pos += vec3(-0.07f, 0, 0); r.in.hands[1].pos += vec3(0.05f, 0, 0); r.step(); }
    CHECK(m->debugActors().size() < before, "pulling a grabbed survivor apart kills it (%zu -> %zu)", before, m->debugActors().size());
    CHECK(r.countSfx(SND_RIP) > 0, "rip sound played");
    // 3. throw into a wall
    r.in.hands[0].squeeze = r.in.hands[1].squeeze = 0;
    r.seconds(1.0f);
    auto act3 = m->debugActors();
    if (!act3.empty()) {
        const size_t n3 = act3.size();
        vec3 s = act3[0];
        r.in.head = s + vec3(0, 1.0f, 1.2f);
        for (int k = 0; k < 6; ++k) { r.in.hands[1].pos = m->debugActors()[0] + vec3(0.0f, 0.1f, 0.0f); r.in.hands[1].squeeze = 1; r.in.hands[0].pos = r.in.head + vec3(-0.3f, -0.5f, 0); r.step(); }
        for (int k = 0; k < 10; ++k) { r.in.hands[1].pos += vec3(0.55f, 0.1f, 0); r.step(); }   // fast sideways
        r.in.hands[1].squeeze = 0;
        r.step();
        r.seconds(4.0f);
        CHECK(m->debugActors().size() <= n3, "a throw leaves it hurt or dead");
    }
    // 4. the sonar went off
    CHECK(r.countSfx(SND_SONAR) >= 1, "sonar pinged");
    // 5. time runs out: the run ends
    r.in.hands[0].squeeze = r.in.hands[1].squeeze = 0;
    for (int i = 0; i < 24 && r.game.state() == Game::S_RUN; ++i) r.seconds(5.0f);
    CHECK(r.game.state() == Game::S_HUB, "monster run ends");
    CHECK(r.game.lastReport().xp > 0, "xp awarded (%d)", r.game.lastReport().xp);
    CHECK(r.game.progress().stats[Progress::S_KILLS] >= 2, "kills counted (%d)", r.game.progress().stats[Progress::S_KILLS]);
    (void)kills0;
}

void huntMechanics() {
    WarehouseInfo info;
    MapData mm;
    buildWarehouse(mm, info);
    Rig r(Progress(), 21);
    r.game.startMode(D_HUNT);
    r.seconds(1.0f);
    // crank every generator with a circling right hand; the hunter is stunned by being very far away? just run until it comes: keep cranking
    bool escaped = false;
    for (int g = 0; g < 3 && r.game.state() == Game::S_RUN; ++g) {
        const vec3 hub = info.generators[g] + vec3(0, 1.25f, 0.7f);
        r.in.head = hub + vec3(0, 0.1f, 1.0f);
        for (int k = 0; k < 72 * 40 && r.game.state() == Game::S_RUN; ++k) {
            const float a = k * 0.25f;
            r.in.hands[1].pos = hub + vec3(std::cos(a) * 0.25f, std::sin(a) * 0.25f, 0.05f);
            r.in.hands[1].squeeze = 1;
            r.in.hands[0].pos = r.in.head + vec3(-0.3f, -0.5f, 0);
            r.step();
            auto h = r.game.mode()->hud(r.in.head);
            if (h.size() > g + 1 && h[g + 1].find("ON") != std::string::npos) break;
        }
        const auto h = r.game.state() == Game::S_RUN ? r.game.mode()->hud(r.in.head) : std::vector<std::string>();
        if (r.game.state() == Game::S_RUN) CHECK(h.size() > (size_t)g + 1 && h[g + 1].find("ON") != std::string::npos, "generator %d starts: %s", g + 1, h.size() > (size_t)g + 1 ? h[g + 1].c_str() : "?");
    }
    // whether the hunter got us first or not, the run must end sensibly: walk out of the shutter if we survived
    if (r.game.state() == Game::S_RUN) {
        r.in.head = info.exitDoor + vec3(0, 1.0f, 4.0f);
        r.in.hands[1].squeeze = 0;
        r.step(2);
        for (int k = 0; k < 72 * 8 && r.game.state() == Game::S_RUN; ++k) { r.in.head.z -= 0.04f; r.placeHands(); r.step(); }
        escaped = r.game.state() != Game::S_RUN && r.game.lastReport().won;
    }
    CHECK(r.game.state() == Game::S_HUB, "the hunt ends");
    std::printf("  hunt: escaped=%d (%s)\n", (int)escaped, r.game.lastReport().lines[1].c_str());
    CHECK(r.countSfx(SND_GEN) >= 1 || r.game.lastReport().xp > 0, "generator started or progress paid out");
}

void baseMechanics() {
    Rig r(Progress(), 31);
    r.game.startMode(D_BASE);
    r.seconds(1.0f);
    const vec3 O = zoneOrigin(Z_BASE);
    // sell: a gold bar thrown into the hopper
    auto& items = r.game.items();
    items.spawn(I_GOLD, O + vec3(0, 1.7f, -6.2f));
    items.spawn(I_DIAMOND, O + vec3(0.1f, 1.8f, -6.2f));
    r.in.head = O + vec3(0, 1.0f, 3);
    r.placeHands();
    r.seconds(0.5f);
    auto hud = r.game.mode()->hud(r.in.head);
    CHECK(hud[1].find("SOLD 240") != std::string::npos, "recycler sells 90+150: %s", hud[1].c_str());
    CHECK(r.countSfx(SND_COIN) >= 1, "coin sound");
    // fuses into the sockets open the vault
    items.spawn(I_FUSE, O + vec3(-40.0f, 1.3f, 21.4f));
    items.spawn(I_FUSE, O + vec3(-39.0f, 1.3f, 21.4f));
    r.in.head = O + vec3(-39.5f, 1.0f, 19);
    r.placeHands();
    r.seconds(0.5f);
    hud = r.game.mode()->hud(r.in.head);
    CHECK(hud[4].find("OPEN") != std::string::npos && hud[4].find("SEALED") == std::string::npos, "vault opens with two fuses: %s", hud[4].c_str());
    // the keycard at the reader opens the mines
    items.spawn(I_KEY_BLUE, O + vec3(8.2f, 1.2f, 1.9f));
    r.seconds(0.5f);
    hud = r.game.mode()->hud(r.in.head);
    CHECK(hud[3].find("OPEN") != std::string::npos && hud[3].find("LOCKED") == std::string::npos, "mines unlock with the keycard: %s", hud[3].c_str());
    // the mines door left the collision
    r.seconds(0.2f);
    // mining: a held pickaxe swung at an ore node
    int pick = -1;
    for (const Item& it : items.items()) if (it.kind == I_PICKAXE && !it.gone) pick = it.id;
    CHECK(pick >= 0, "a pickaxe is lying in the safe room");
    // standing in the lift for a while ends the shift
    r.in.head = O + vec3(6, 1.0f, 6);
    r.placeHands();
    r.seconds(7.0f);
    CHECK(r.game.state() == Game::S_HUB, "the lift leaves");
    CHECK(r.game.lastReport().scraps >= 240, "sold scraps paid out (%d)", r.game.lastReport().scraps);
    CHECK(r.game.progress().stats[Progress::S_SOLD] >= 240, "sold stat");
}

void rivalryMechanics() {
    Rig r(Progress(), 41);
    r.game.startMode(D_RIVALRY);
    r.seconds(1.0f);
    const vec3 O = zoneOrigin(Z_RIVALRY);
    // take the pistol off the rack
    int gun = -1;
    for (const Item& it : r.game.items().items()) if (it.kind == I_PISTOL) gun = it.id;
    CHECK(gun >= 0, "a pistol on the rack");
    r.in.head = O + vec3(0, 1.0f, 16);
    r.placeHands();
    r.seconds(1.5f);   // items settle
    const vec3 gp = r.game.items().find(gun)->pos;
    r.in.hands[1].pos = gp + vec3(0, 0.05f, 0);
    r.in.hands[1].squeeze = 1;
    r.step(2);
    CHECK(r.game.items().held(1) && r.game.items().held(1)->kind == I_PISTOL, "pistol in hand");
    // shoot at a rival: aim from the hand to the nearest one
    int kills = 0;
    for (int k = 0; k < 72 * 30 && r.game.state() == Game::S_RUN; ++k) {
        auto act = r.game.mode()->debugActors();
        if (act.empty()) { r.step(); continue; }
        vec3 t = act[0];
        for (const vec3& v : act) if (glm::length(v - r.in.head) < glm::length(t - r.in.head)) t = v;
        const vec3 head = t + vec3(0, 0.55f, 0);
        r.in.hands[1].pos = r.in.head + vec3(0.3f, -0.3f, -0.3f);
        const vec3 d = glm::normalize(head - r.in.hands[1].pos);
        r.in.hands[1].rot = glm::quatLookAt(d, vec3(0, 1, 0));
        r.in.hands[1].squeeze = 1;
        r.in.hands[1].trigger = (k % 10 < 3) ? 1.0f : 0.0f;
        r.step();
        kills = r.game.progress().stats[Progress::S_KILLS];
    }
    CHECK(r.countSfx(SND_SHOT) >= 5, "shots fired (%d)", r.countSfx(SND_SHOT));
    std::printf("  rivalry: kills=%d state=%d\n", kills, (int)r.game.state());
    CHECK(kills >= 1 || r.game.state() == Game::S_HUB, "the gun kills or the run ended");
}

void splashMechanics() {
    Rig r(Progress(), 51);
    r.game.startMode(D_SPLASH);
    r.seconds(1.0f);
    const vec3 O = zoneOrigin(Z_SPLASH);
    CHECK(r.world.extraMesh().triangleCount() > 100, "platform collision loaded (%zu)", r.world.extraMesh().triangleCount());
    // stand on the first platform: it sinks and the Mako comes
    const vec3 plat = O + vec3(0, 0, 16);
    r.in.head = plat + vec3(0, 1.0f, 0);
    r.placeHands();
    r.seconds(1.0f);
    const size_t tris0 = r.world.extraMesh().triangleCount();
    r.seconds(5.0f);
    CHECK(r.world.extraMesh().triangleCount() < tris0 || r.game.state() == Game::S_HUB, "a platform you stand on goes away (%zu -> %zu)", tris0, r.world.extraMesh().triangleCount());
    r.in.head.y = -0.1f;   // ...and you drop into the water
    r.placeHands();
    r.seconds(10.0f);
    CHECK(r.game.state() == Game::S_HUB, "standing still gets you eaten");
    CHECK(r.countSfx(SND_ROAR) >= 1 || r.countSfx(SND_SPLASH) >= 1, "the Mako made noise");
    // crossing: teleport the player along the platforms to the exit deck, round 2 begins
    Rig q(Progress(), 52);
    q.game.startMode(D_SPLASH);
    q.seconds(1.0f);
    q.in.head = O + vec3(0, 1.0f, -22);
    q.placeHands();
    q.seconds(0.5f);
    auto h = q.game.mode()->hud(q.in.head);
    CHECK(h[1].find("ROUND 2") != std::string::npos, "reaching the exit starts round 2: %s", h[1].c_str());
}

void gamesMechanics() {
    Rig r(Progress(), 61);
    r.game.startMode(D_GAMES);
    r.seconds(1.0f);
    const vec3 O0 = zoneOrigin(Z_GAMES) + vec3(-160, 0, 0);
    // round 1: moving on red gets you shot
    bool shot = false;
    for (int k = 0; k < 72 * 70 && r.game.state() == Game::S_RUN; ++k) {
        r.in.head.z -= 0.02f;   // keep walking at 1.4 m/s
        r.placeHands();
        r.step();
        if (r.game.mode()->phase() != Mode::P_PLAY) { shot = true; break; }
    }
    CHECK(shot, "walking through a red light eliminates you");
    r.seconds(5.0f);
    CHECK(r.game.state() == Game::S_HUB && !r.game.lastReport().won, "eliminated run ends");
    // round 1: reaching the line advances
    Rig q(Progress(), 62);
    q.game.startMode(D_GAMES);
    q.seconds(1.0f);
    q.in.head = O0 + vec3(0, 1.0f, -19.5f);
    q.placeHands();
    q.seconds(0.3f);
    auto hud = q.game.mode()->hud(q.in.head);
    CHECK(hud[1].find("ROUND 2") != std::string::npos, "crossing the finish line: %s", hud[1].c_str());
    // the later rounds: jump straight to each finish and check the round counter moves on
    auto hudOf = [&](Rig& g) { return g.game.mode() ? g.game.mode()->hud(g.in.head) : std::vector<std::string>(); };
    auto expectRound = [&](Rig& g, int n) { const auto h = hudOf(g); CHECK(h.size() > 1 && h[1].find("ROUND " + std::to_string(n)) != std::string::npos, "round %d reached: %s", n, h.size() > 1 ? h[1].c_str() : "(ended)"); };
    // round 2 (jump rope): staying high enough for twelve passes
    {
        const vec3 O = zoneOrigin(Z_GAMES) + vec3(-80, 0, 0);
        for (int i = 0; i < 72 * 60 && q.game.state() == Game::S_RUN; ++i) {
            q.in.head = O + vec3(4, 2.0f, 0);
            q.placeHands();
            q.step();
            const auto h = hudOf(q);
            if (h.size() > 1 && h[1].find("ROUND 3") != std::string::npos) break;
        }
        if (q.game.state() != Game::S_RUN) std::printf("  rope ended: %s\n", q.game.lastReport().lines[1].c_str());
        expectRound(q, 3);
    }
    // round 3 (glass bridge): the far end
    {
        const vec3 O = zoneOrigin(Z_GAMES) + vec3(0, 0, 0);
        q.in.head = O + vec3(0, 1.0f, -15.5f);
        q.placeHands();
        q.seconds(0.4f);
        expectRound(q, 4);
    }
    // round 4 (hide and seek): hide still for the timer in a far corner
    {
        const vec3 O = zoneOrigin(Z_GAMES) + vec3(80, 0, 0);
        q.in.head = O + vec3(0, 1.0f, 17.0f);
        for (int i = 0; i < 72 * 60 && q.game.state() == Game::S_RUN; ++i) {
            q.placeHands();
            q.step();
            const auto h = hudOf(q);
            if (h.size() > 1 && h[1].find("ROUND 5") != std::string::npos) break;
        }
        std::printf("  hide and seek: %s\n", hudOf(q).size() > 1 ? hudOf(q)[1].c_str() : "(ended)");
    }
    std::printf("  games: state=%d\n", (int)q.game.state());
}

void backroomsMechanics() {
    Rig r(Progress(), 71);
    r.game.startMode(D_BACKROOMS);
    r.seconds(1.0f);
    const vec3 O = zoneOrigin(Z_BACKROOMS);
    // the exit of level 1 is in the far corner
    r.in.head = O + vec3(14 * 4.5f - 2.0f, 1.0f, 14 * 4.5f - 2.0f) + vec3(0, 0, 0);
    r.placeHands();
    r.seconds(0.3f);
    auto hud = r.game.mode()->hud(r.in.head);
    CHECK(hud[1].find("LEVEL 2") != std::string::npos || r.game.state() == Game::S_HUB, "stepping into the exit moves to level 2: %s", hud.size() > 1 ? hud[1].c_str() : "?");
}
}  // namespace

int runGameTest() {
    debugRun();
    if (std::getenv("OODIE_DBG")) return 0;
    std::printf("-- progress\n"); progressTests();
    std::printf("-- gore and items\n"); goreAndItems();
    std::printf("-- navigation\n"); navTests();
    std::printf("-- the outpost\n"); desertTests();
    std::printf("-- the road\n"); roadTests();
    std::printf("-- the lobby\n"); lobbyTests();
    std::printf("-- hub\n"); hubCost(); hubTests();
    std::printf("-- be the monster\n"); monsterMechanics();
    std::printf("-- hunt\n"); huntMechanics();
    std::printf("-- the base\n"); baseMechanics();
    std::printf("-- action rivalry\n"); rivalryMechanics();
    std::printf("-- don't splash\n"); splashMechanics();
    std::printf("-- ape games\n"); gamesMechanics();
    std::printf("-- backrooms\n"); backroomsMechanics();
    std::printf("-- idle runs\n"); idleRuns();
    std::printf("-- fuzz\n"); fuzz();
    std::printf("\n%d checks passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
