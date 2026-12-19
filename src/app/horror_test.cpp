#include "horror_test.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "locomotion/collision_world.h"
#include "story/horror.h"
#include "story/lobby.h"

namespace {
using glm::vec3;
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.3f, %.3f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}
constexpr float kDt = 1.0f / 60.0f;
const vec3 kEye(0, 1.6f, 0);

struct Run {
    Horror h;
    HandIn hands[2];
    vec3 head;
    vec3 fwd{0, 0, -1};
    int events = 0;
    Run(int mode) {
        h.init();
        DecorMesh unused;
        h.buildStatic(unused);   // (the collision bookkeeping starts with the static build)
        h.begin(mode);
        events += (int)h.takeEvents().size();
        head = h.spawn(mode) + kEye;
        hands[0].active = hands[1].active = true;
        park();
    }
    void park() {
        hands[0].pos = head + vec3(-0.3f, -0.6f, -0.3f);
        hands[1].pos = head + vec3(0.3f, -0.6f, -0.3f);
    }
    void tick() {
        h.update(kDt, head, fwd, hands);
        events += (int)h.takeEvents().size();
    }
    // walk the head to a point in a straight line at `speed` m/s (the floor stays where it is)
    void walkTo(vec3 p, float speed) {
        p.y = head.y;
        for (int i = 0; i < 60 * 120 && h.result() == Horror::R_PLAYING; ++i) {
            vec3 d = p - head;
            const float l = glm::length(d);
            if (l < 0.05f) break;
            head += d / l * std::min(l, speed * kDt);
            park();
            tick();
        }
    }
    void wait(float seconds) { for (int i = 0; i < (int)(seconds * 60) && h.result() == Horror::R_PLAYING; ++i) { park(); tick(); } }
};

// a body-sized sphere runs from a to b at chest height without touching anything
bool passable(const CollisionWorld& w, vec3 a, vec3 b, float r = 0.3f) {
    a.y = b.y = 1.0f;
    const vec3 d = b - a;
    const float l = glm::length(d);
    if (l < 1e-4f) return true;
    CastHit hit;
    return !w.sphereCast(a, r, d / l, l, hit);
}
}  // namespace

int runHorrorTest() {
    std::printf("== horror test ==\n");
    Horror base;
    base.init();
    DecorMesh st;
    base.buildStatic(st);
    CollisionWorld world;
    {
        std::vector<vec3> cp;
        std::vector<uint32_t> ci;
        const bool got = base.takeCollision(cp, ci);
        check(got && !cp.empty(), "the five modes have collision");
        world.setExtraMesh(cp, ci);
    }

    std::printf("1. Geometry and layout\n");
    check(st.vertices.size() > 5000 && st.vertices.size() < 120000, "the static decor of all five modes is a sane size", (double)st.vertices.size());
    for (int m = 0; m < Horror::H_COUNT; ++m) {
        CastHit h;
        const vec3 s = base.spawn(m) + vec3(0, 1.0f, 0);
        const bool floor = world.sphereCast(s, 0.05f, {0, -1, 0}, 3.0f, h) && std::fabs(h.point.y) < 0.05f;
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%s has a floor under its start", Horror::name(m));
        if (!floor) std::printf("    hit: %d y=%.2f n=(%.1f %.1f %.1f)\n", (int)world.sphereCast(s, 0.05f, {0, -1, 0}, 3.0f, h), h.point.y, h.normal.x, h.normal.y, h.normal.z);
        check(floor, buf);
        check(Horror::zoneOf(s) == m && Horror::inside(s) && !Lobby::inside(s), "...and its zone is recognised");
    }
    check(Horror::zoneOf({300, 0, 0}) == -1 && Lobby::inside({300, 0, 0}), "the hub is not a horror zone");

    std::printf("2. The Backrooms\n");
    {
        // every cell can be reached, and every corridor between two cells really is open
        int unreachable = 0, blocked = 0;
        const vec3 from = base.mazeCell(0, 0);
        for (int i = 0; i < Horror::kMaze; ++i)
            for (int j = 0; j < Horror::kMaze; ++j) {
                const auto p = base.mazePath(from, base.mazeCell(i, j));
                if (p.size() < 2 && !(i == 0 && j == 0)) ++unreachable;
                for (size_t k = 1; k < p.size(); ++k)
                    if (!passable(world, p[k - 1], p[k])) ++blocked;
            }
        check(unreachable == 0, "every cell of the maze can be reached", unreachable);
        check(blocked == 0, "every corridor of the maze is walkable (no wall in the way)", blocked);
        Run r(Horror::H_BACKROOMS);
        check(r.events > 0, "starting emits the silence (music off)");
        const auto path = r.h.mazePath(r.h.spawn(Horror::H_BACKROOMS), r.h.exitPos(Horror::H_BACKROOMS));
        for (const vec3& p : path) r.walkTo(p, 4.0f);
        check(r.h.result() == Horror::R_WON, "following the maze to the exit wins", r.h.runTime());
        check(r.h.runTime() < 80.0f, "...in reasonable time", r.h.runTime());
        Run idle(Horror::H_BACKROOMS);
        idle.wait(5.0f);
        check(!idle.h.monsterActive(), "the Smiler is not out for the first seconds");
        idle.wait(200.0f);
        check(idle.h.result() == Horror::R_LOST, "standing still, the Smiler finds you", idle.h.runTime());
        check(idle.h.lostTime() >= 0.0f, "being caught is a state with a clock");
    }

    std::printf("3. The Woods\n");
    {
        Run r(Horror::H_WOODS);
        for (int i = 0; i < Horror::kPages; ++i) {
            for (int k = 0; k < i; ++k) check(r.h.pageTaken(k), "(earlier pages stay taken)");
            r.hands[1].pos = r.h.pagePos(i);
            r.head = r.h.pagePos(i) + vec3(0, 0, 3.0f);
            r.head.y = 1.6f;
            r.tick();
            if (r.h.result() != Horror::R_PLAYING) break;
        }
        check(r.h.pages() == Horror::kPages && r.h.result() == Horror::R_WON, "touching all six pages wins", r.h.pages());
        // the Tall Man: frozen while you look at him
        Run w(Horror::H_WOODS);
        w.head = Horror::origin(Horror::H_WOODS) + vec3(0, 1.6f, 0);
        w.fwd = {0, 0, -1};
        float closest = 1e9f;
        for (int i = 0; i < 60 * 60 && w.h.result() == Horror::R_PLAYING; ++i) {
            w.park();
            w.tick();
            closest = std::min(closest, std::hypot(w.h.monsterPos().x - w.head.x, w.h.monsterPos().z - w.head.z));
        }
        check(w.h.result() == Horror::R_PLAYING && closest > 14.0f, "he never gets close while you keep looking at him", closest);
        w.fwd = {0, 0, 1};
        w.wait(40.0f);
        check(w.h.result() == Horror::R_LOST, "the moment you look away he walks up to you", w.h.runTime());
        Run s(Horror::H_WOODS);
        s.fwd = {0, 0, 1};
        s.wait(120.0f);
        check(s.h.result() == Horror::R_LOST, "never looking at him is fatal too");
    }

    std::printf("4. Night shift\n");
    {
        // the door closes and opens with the buttons, and blocks the doorway while shut
        Run r(Horror::H_NIGHT);
        const vec3 O = Horror::origin(Horror::H_NIGHT);
        {
            std::vector<vec3> cp;
            std::vector<uint32_t> ci;
            r.h.takeCollision(cp, ci);   // (the live copy for this run)
        }
        r.hands[1].pos = r.h.buttonPos(0, 0);
        r.tick();
        r.hands[1].pos = r.head;
        r.tick();
        check(r.h.doorClosed(0) && !r.h.doorClosed(1), "touching a door button shuts that door");
        std::vector<vec3> cp;
        std::vector<uint32_t> ci;
        const bool changed = r.h.takeCollision(cp, ci);
        check(changed, "the closed door changes the collision");
        CollisionWorld w2;
        w2.setExtraMesh(cp, ci);
        check(!passable(w2, O + vec3(-2.5f, 0, 0), O + vec3(-6.0f, 0, 0), 0.2f), "a shut door blocks the doorway");
        check(passable(w2, O + vec3(2.5f, 0, 0), O + vec3(6.0f, 0, 0), 0.2f), "the other doorway is open");
        r.hands[1].pos = r.h.buttonPos(0, 0);
        r.wait(1.0f);
        r.hands[1].pos = r.head;
        r.wait(1.0f);
        r.hands[1].pos = r.h.buttonPos(0, 0);
        r.tick();
        check(!r.h.doorClosed(0), "touching it again opens it");
        // power: shut doors cost more than open ones
        Run a(Horror::H_NIGHT), b(Horror::H_NIGHT);
        b.hands[0].pos = b.h.buttonPos(0, 0);
        b.hands[1].pos = b.h.buttonPos(1, 0);
        b.tick();
        a.wait(30.0f);
        b.hands[0].pos = b.hands[1].pos = b.head;
        b.wait(30.0f);
        check(b.h.power() < a.h.power() - 3.0f, "shut doors drain the power faster", a.h.power() - b.h.power());
        check(a.h.power() < 100.0f && a.h.power() > 90.0f, "the lights alone drain it slowly", a.h.power());
        // never touching a button: the robots get in
        Run idle(Horror::H_NIGHT);
        idle.wait(250.0f);
        check(idle.h.result() == Horror::R_LOST, "doing nothing all night gets you caught", idle.h.runTime());
        // a careful player: shut a door while its robot is at it and open it again afterwards
        Run smart(Horror::H_NIGHT);
        float minPower = 100.0f;
        for (int i = 0; i < 60 * 260 && smart.h.result() == Horror::R_PLAYING; ++i) {
            smart.park();
            for (int s = 0; s < 2; ++s) {
                const bool want = smart.h.botStage(s) >= 3;
                if (want != smart.h.doorClosed(s)) smart.hands[s].pos = smart.h.buttonPos(s, 0);
            }
            smart.tick();
            minPower = std::min(minPower, smart.h.power());
        }
        check(smart.h.result() == Horror::R_WON, "watching the halls and shutting the door in time survives until 6 AM", smart.h.runTime());
        check(smart.h.hour() == 6 && minPower > 0.0f, "...with power left over", minPower);
        // all doors shut all night: the power runs out and they come in anyway
        Run wall(Horror::H_NIGHT);
        for (int i = 0; i < 60 * 300 && wall.h.result() == Horror::R_PLAYING; ++i) {
            wall.park();
            for (int s = 0; s < 2; ++s) if (!wall.h.doorClosed(s) && wall.h.power() > 0) wall.hands[s].pos = wall.h.buttonPos(s, 0);
            wall.tick();
        }
        check(wall.h.result() == Horror::R_LOST && wall.h.power() <= 0.0f, "hiding behind shut doors all night drains the power and loses", wall.h.runTime());
    }

    std::printf("5. The Basement\n");
    {
        // every connection of the keeper's waypoint graph is walkable
        Run r(Horror::H_BASEMENT);
        int blocked = 0;
        const vec3 O = Horror::origin(Horror::H_BASEMENT);
        const auto path = r.h.basementPath(O + vec3(-17.5f, 0, 0), O + vec3(12.0f, 0, 6.5f));
        check(path.size() > 4, "the keeper can walk from the start to the far room", (double)path.size());
        for (size_t k = 1; k < path.size(); ++k)
            if (!passable(world, path[k - 1], path[k])) { ++blocked; std::printf("    blocked: (%.1f %.1f) -> (%.1f %.1f)\n", path[k - 1].x - O.x, path[k - 1].z, path[k].x - O.x, path[k].z); }
        check(blocked == 0, "...and nothing blocks the way", blocked);
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 3; ++k) {
                const auto p = r.h.basementPath(O + vec3(-17.5f, 0, 0), O + vec3(-12.5f + 12.0f * k, 0, side ? 5.0f : -5.0f));
                int bl = 0;
                for (size_t i = 1; i < p.size(); ++i) if (!passable(world, p[i - 1], p[i])) ++bl;
                check(bl == 0 && p.size() > 3, "a room is reachable through its doorway", bl);
            }
        // the fuses: three of them, a box, an exit
        check(!r.h.powerOn() && r.h.fuses() == 0, "nothing is on at the start");
        for (int i = 0; i < 3; ++i) { r.hands[1].pos = r.h.fusePos(i); r.tick(); }
        check(r.h.fuses() == 3 && r.h.result() == Horror::R_PLAYING, "all three fuses can be picked up", r.h.fuses());
        r.hands[1].pos = r.h.fuseBoxPos();
        r.tick();
        check(r.h.powerOn(), "putting them in the box turns the power on");
        r.head = r.h.exitPos(Horror::H_BASEMENT) + vec3(0, 1.6f, 0);
        r.park();
        r.tick();
        check(r.h.result() == Horror::R_WON, "and the exit opens");
        Run locked(Horror::H_BASEMENT);
        locked.head = locked.h.exitPos(Horror::H_BASEMENT) + vec3(0, 1.6f, 0);
        locked.tick();
        check(locked.h.result() == Horror::R_PLAYING, "the exit is shut until the power is on");
        // quiet versus loud
        Run quiet(Horror::H_BASEMENT);
        quiet.wait(20.0f);
        check(quiet.h.noise() < 0.2f && !quiet.h.hunting(), "standing still at the far end is silent, he does not come", quiet.h.noise());
        Run loud(Horror::H_BASEMENT);
        loud.head = Horror::origin(Horror::H_BASEMENT) + vec3(0, 1.6f, 0);
        bool heard = false;
        for (int i = 0; i < 60 * 40 && loud.h.result() == Horror::R_PLAYING; ++i) {   // running back and forth in the corridor
            const float x = std::sin(i * kDt * 3.3f) * 1.6f;
            loud.head.x = Horror::origin(Horror::H_BASEMENT).x + x;
            loud.park();
            loud.tick();
            heard |= loud.h.hunting();
        }
        check(heard, "running makes noise and he comes");
        check(loud.h.result() == Horror::R_LOST, "and finds you", loud.h.runTime());
        // and shutting the box is loud too
        Run gen(Horror::H_BASEMENT);
        for (int i = 0; i < 3; ++i) { gen.hands[1].pos = gen.h.fusePos(i); gen.tick(); }
        gen.head = Horror::origin(Horror::H_BASEMENT) + vec3(-17.5f, 1.6f, 0);
        gen.hands[1].pos = gen.h.fuseBoxPos();
        gen.tick();
        gen.hands[1].pos = gen.head;
        gen.tick();
        check(gen.h.powerOn() && gen.h.hunting(), "the generator is loud: he comes to the box");
    }

    std::printf("6. Don't look back\n");
    {
        Run r(Horror::H_CHASE);
        const vec3 O = Horror::origin(Horror::H_CHASE);
        // each barricade can be passed through its gap and not around it
        int badGap = 0, badWall = 0;
        for (int k = 0; k < 11; ++k) {
            const float z = -12.0f - 9.0f * k, gap = (k % 2 == 0) ? -2.3f : 2.3f;
            if (!passable(world, O + vec3(gap, 0, z + 2.0f), O + vec3(gap, 0, z - 2.0f))) ++badGap;
            if (passable(world, O + vec3(-gap, 0, z + 2.0f), O + vec3(-gap, 0, z - 2.0f), 0.1f)) ++badWall;
        }
        check(badGap == 0, "every barricade has a gap you fit through", badGap);
        check(badWall == 0, "...and is solid everywhere else", badWall);
        // run for it
        float x = 0;
        for (int i = 0; i < 60 * 120 && r.h.result() == Horror::R_PLAYING; ++i) {
            r.head.z -= 5.0f * kDt;
            float tx = 0;
            for (int k = 0; k < 11; ++k) if (std::fabs(r.head.z - (O.z - 12.0f - 9.0f * k)) < 3.0f) tx = (k % 2 == 0) ? -2.3f : 2.3f;
            x += (tx - x) * std::min(1.0f, kDt * 8.0f);
            r.head.x = O.x + x;
            r.park();
            r.tick();
        }
        check(r.h.result() == Horror::R_WON, "running flat out makes it to the exit", r.h.runTime());
        Run idle(Horror::H_CHASE);
        idle.wait(60.0f);
        check(idle.h.result() == Horror::R_LOST && idle.h.runTime() < 30.0f, "standing still, it reaches you", idle.h.runTime());
        Run slow(Horror::H_CHASE);
        for (int i = 0; i < 60 * 100 && slow.h.result() == Horror::R_PLAYING; ++i) { slow.head.z -= 1.5f * kDt; slow.park(); slow.tick(); }
        check(slow.h.result() == Horror::R_LOST, "walking is too slow", slow.h.runTime());
    }

    std::printf("7. Drawing, darkness and the HUD\n");
    for (int m = 0; m < Horror::H_COUNT; ++m) {
        Run r(m);
        r.wait(30.0f);
        DecorMesh dm;
        r.h.buildDynamic(dm, r.head, 1.0f);
        char buf[96];
        std::snprintf(buf, sizeof(buf), "%s: the moving parts fit the dynamic mesh", Horror::name(m));
        check(dm.vertices.size() > 10 && dm.vertices.size() < 40000 && dm.solid.size() + dm.glow.size() < 120000, buf, (double)dm.vertices.size());
        SceneFrame sf;
        const float before = sf.dark;
        r.h.applyLighting(r.head, 1.0f, sf);
        check(before == 0.0f && sf.dark > 0.4f && sf.lights[0].colorIntensity.w > 0.0f, "...and it is dark, with a light on you", sf.dark);
        SceneFrame hub;
        r.h.applyLighting({300, 1.6f, 0}, 1.0f, hub);
        check(hub.dark == 0.0f, "...but the hub is not affected");
        check(!r.h.statusText().empty(), "the HUD has something to say");
    }
    {   // the maw's jumpscare and the dead-body frames stay inside the budget too
        Run r(Horror::H_CHASE);
        r.wait(60.0f);
        DecorMesh dm;
        r.h.buildDynamic(dm, r.head, 1.0f);
        check(r.h.result() == Horror::R_LOST && dm.vertices.size() > 100, "the jumpscare draws", (double)dm.vertices.size());
        for (int i = 0; i < 150; ++i) r.tick();
        check(r.h.lostTime() > 1.5f, "the clock of a lost run keeps going");
    }

    std::printf("%s (%d failed)\n", g_fail ? "HORROR TEST FAILED" : "horror test passed", g_fail);
    return g_fail ? 1 : 0;
}
