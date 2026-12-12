#include "map_test.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

#include "level.h"
#include "locomotion/arm_locomotion.h"
#include "world/world_decor.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.4f, %.4f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}
double msSince(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }
}  // namespace

int runMapTest() {
    using clk = std::chrono::steady_clock;
    GltfStaticModel model;
    std::string err;
    std::printf("A. Loading\n");
    auto t0 = clk::now();
    bool ok = loadMapModel(model, &err);
    check(ok, "embedded map.glb decodes", 0, 0);
    if (!ok) { std::printf("   %s\n", err.c_str()); return 1; }
    std::printf("   decode: %.0f ms, %zu verts, %zu tris, %zu draws, %zu materials\n", msSince(t0), model.vertices.size(), model.indices.size() / 3, model.primitives.size(), model.materials.size());
    check(model.indices.size() / 3 > 150000, "cave geometry present (>150k triangles)");
    bool idxOk = true;
    for (uint32_t i : model.indices) idxOk &= i < model.vertices.size();
    check(idxOk, "indices in range");
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (auto& v : model.vertices) { lo = glm::min(lo, v.pos); hi = glm::max(hi, v.pos); }
    check(hi.x - lo.x > 70 && hi.z - lo.z > 70 && hi.y - lo.y > 6 && hi.y < -5.0f, "map is roughly 80 x 7 x 80 m (shorter roof)", hi.x - lo.x, hi.y - lo.y);
    bool tex = false;
    for (auto& im : model.images) tex |= im.width == 4096;
    check(tex, "cave texture (4096 x 4096) decoded");
    bool emissive = false;
    for (auto& m : model.materials) emissive |= m.emissive.y > 1.0f;
    check(emissive, "crystal materials carry emissive strength");

    std::printf("B. Collision mesh\n");
    CollisionWorld world;
    t0 = clk::now();
    buildMapCollision(model, world);
    std::printf("   BVH build: %.0f ms for %zu triangles\n", msSince(t0), world.mesh().triangleCount());
    glm::vec3 spawn;
    check(findMapSpawn(world, spawn), "found a spawn on open floor");
    std::printf("   spawn floor point: (%.2f, %.2f, %.2f)\n", spawn.x, spawn.y, spawn.z);
    check(spawn.y < -11.0f && spawn.y > -12.5f, "spawn is on the cave floor", spawn.y);
    {
        CastHit h;
        bool hit = world.sphereCast(spawn + glm::vec3(0, 2.0f, 0), 0.15f, {0, -1, 0}, 5.0f, h);
        check(hit && std::abs(h.point.y - spawn.y) < 0.02f && h.normal.y > 0.95f, "sphere dropped on the floor lands on it, normal up", h.point.y - spawn.y, h.normal.y);
        check(hit && std::abs((2.0f - h.distance) - 0.15f - 0.0f) < 0.03f, "...with the sphere centre one radius above the floor", h.distance);
        glm::vec3 push(0);
        bool pushed = world.depenetrate(spawn + glm::vec3(0, 0.05f, 0), 0.15f, push);
        check(pushed && std::abs(push.y - 0.10f) < 0.02f && std::abs(push.x) < 0.02f, "sphere sunk 0.10 m into the floor is pushed straight up", push.y);
        check(!world.depenetrate(spawn + glm::vec3(0, 0.30f, 0), 0.15f, push), "sphere hovering above the floor does not overlap");
    }

    // Exactness: every cast must stop with the sphere touching (not inside, not floating) what it hit.
    {
        std::mt19937 rng(7);
        std::uniform_real_distribution<float> u(-1.0f, 1.0f);
        int hits = 0, bad = 0, thin = 0;
        double worstIn = 0, worstGap = 0;
        for (int i = 0; i < 4000; ++i) {
            glm::vec3 o = spawn + glm::vec3(u(rng) * 6.0f, 1.0f + u(rng) * 0.8f, u(rng) * 6.0f);
            glm::vec3 d = glm::normalize(glm::vec3(u(rng), u(rng), u(rng)));
            float r = 0.05f + 0.25f * std::abs(u(rng));
            CastHit h;
            glm::vec3 push;
            if (world.depenetrate(o, r, push)) continue;  // started inside geometry: not a valid test case
            if (!world.sphereCast(o, r, d, 30.0f, h)) continue;
            ++hits;
            glm::vec3 c = o + d * h.distance;
            float dist = world.mesh().distance(c, 1.0f);
            if (dist < r - 0.003f) { ++bad; worstIn = std::max(worstIn, (double)(r - dist)); }
            else if (dist > r + 0.01f) { ++thin; worstGap = std::max(worstGap, (double)(dist - r)); }
            if (glm::dot(d, h.normal) >= 0.0f) ++bad;
        }
        std::printf("   %d random casts hit; %d penetrated, %d stopped short (worst in %.4f m, gap %.4f m)\n", hits, bad, thin, worstIn, worstGap);
        check(hits > 2500, "most random casts hit the cave", hits);
        check(bad == 0, "no cast ends with the sphere inside the surface");
        check(thin <= hits / 50, "casts stop on contact (<=2% stop short)", thin, hits);

        // Tunnelling: no motion in many small steps may get through the walls.
        int leaks = 0;
        for (int i = 0; i < 300; ++i) {
            glm::vec3 p = spawn + glm::vec3(0, 1.0f, 0);
            glm::vec3 d = glm::normalize(glm::vec3(u(rng), u(rng) * 0.3f, u(rng)));
            for (int s = 0; s < 600; ++s) {
                CastHit h;
                const float step = 0.1f;
                if (world.sphereCast(p, 0.15f, d, step, h)) {
                    p += d * std::max(h.distance - 0.001f, 0.0f);
                    d = glm::normalize(d - h.normal * glm::dot(d, h.normal) + h.normal * 0.02f);  // slide along it
                } else {
                    p += d * step;
                }
                if (p.y > -5.5f || p.y < -12.6f || std::abs(p.x) > 42.0f || std::abs(p.z) > 42.0f) { ++leaks; break; }
            }
        }
        check(leaks == 0, "300 sliding probes stay inside the cave (no tunnelling)", leaks);

        auto t = clk::now();
        int n = 0;
        for (int i = 0; i < 20000; ++i) {
            CastHit h;
            glm::vec3 o = spawn + glm::vec3(u(rng) * 4.0f, 1.0f, u(rng) * 4.0f);
            n += world.sphereCast(o, 0.05f, glm::normalize(glm::vec3(u(rng), u(rng), u(rng))), 0.6f, h);
        }
        std::printf("   hand-sized cast: %.2f us each (%d hit)\n", msSince(t) * 1000.0 / 20000, n);
    }

    std::printf("C. Locomotion on the mesh\n");
    {
        const glm::vec3 head(0, 1.7f, 0);
        const float rest = LocoParams{}.restHeight;
        ArmLocomotion loco(&world);
        glm::vec3 hands[2] = {{-0.25f, 1.6f, -0.3f}, {0.25f, 1.6f, -0.3f}};
        loco.reset(head, hands, spawn);
        glm::vec3 r0 = loco.rig();
        const glm::vec3 high(0, 2.7f, 0);  // step onto a 1 m stool, then fall
        hands[0].y = hands[1].y = 2.8f;
        auto t = clk::now();
        for (int i = 0; i < 300; ++i) loco.update(1.0f / 90.0f, high, hands);
        double perUpdate = msSince(t) * 1000.0 / 300;
        check(std::abs(loco.headWorld().y - (spawn.y + rest)) < 0.02f, "falls and rests at rest height above the cave floor", loco.headWorld().y - spawn.y);
        check(glm::length(glm::vec2(loco.rig().x - r0.x, loco.rig().z - r0.z)) < 0.02f, "no sideways creep");
        std::printf("   locomotion update: %.1f us per frame\n", perUpdate);
        check(perUpdate < 500.0, "locomotion update well inside the frame budget (<0.5 ms)", perUpdate);
    }
    {   // reach the floor with both hands, pull back: the player is carried forward
        const glm::vec3 head(0, 1.7f, 0);
        const float rest = LocoParams{}.restHeight;
        const float floorY = head.y - rest;
        ArmLocomotion loco(&world);
        glm::vec3 hands[2];
        auto setHands = [&](float y, float z) { hands[0] = {-0.25f, y, z}; hands[1] = {0.25f, y, z}; };
        setHands(1.6f, -0.5f);
        loco.reset(head, hands, spawn);
        for (int i = 0; i < 90; ++i) loco.update(1.0f / 90.0f, head, hands);
        float z0 = loco.rig().z;
        for (int i = 0; i < 18; ++i) { setHands(1.6f + (floorY - 1.6f) * (i + 1) / 18.0f, -0.5f); loco.update(1.0f / 90.0f, head, hands); }
        check(loco.handTouching(0) && loco.handTouching(1), "both hands grip the cave floor");
        for (int i = 0; i < 27; ++i) { setHands(floorY, -0.5f + 0.7f * (i + 1) / 27.0f); loco.update(1.0f / 90.0f, head, hands); }
        check(loco.rig().z - z0 < -0.25f, "pulling the floor moves the player", loco.rig().z - z0);
    }

    std::printf("H. Spawn hub, decor and profile\n");
    {
        Hub hub;
        Profile prof;
        hub.setProfile(prof);
        DecorMesh decor;
        t0 = clk::now();
        buildWorldDecor(world, spawn, lo, hi, hub, decor);
        std::printf("   decor: %.0f ms, %zu verts, %zu tris; %d lanterns, %d arches, %d crate piles, %d signs\n", msSince(t0), decor.vertices.size(),
                    (decor.solid.size() + decor.glow.size()) / 3, g_scatterStats.lanterns, g_scatterStats.arches, g_scatterStats.crates, g_scatterStats.signs);
        bool inRange = true;
        for (uint32_t i : decor.solid) inRange &= i < decor.vertices.size();
        for (uint32_t i : decor.glow) inRange &= i < decor.vertices.size();
        check(inRange, "decor indices in range");
        check(g_scatterStats.lanterns > 30 && g_scatterStats.arches > 10 && g_scatterStats.crates > 5 && g_scatterStats.signs > 5, "cave props scattered");
        check(decor.vertices.size() < 90000, "decor stays small", (double)decor.vertices.size());
        // the spawn stays free; the desk blocks
        check(world.distance(spawn + glm::vec3(0, 0.35f, 0)) > 0.3f, "spawn still clear of decor", world.distance(spawn + glm::vec3(0, 0.35f, 0)));
        CastHit h;
        check(world.sphereCast(spawn + glm::vec3(0, 0.6f, 0.1f), 0.05f, {1, 0, 0}, 4.0f, h) && h.distance < 2.0f, "the computer desk is solid", h.distance);
        glm::vec3 pad0 = hub.targetCenter(hub.pedestalTarget(COS_CROWN));
        check(world.sphereCast(pad0 - glm::vec3(1.0f, 0.6f, 0), 0.1f, {1, 0, 0}, 3.0f, h) && h.distance < 1.0f, "pedestals are solid", h.distance);

        // interaction: keys are dead until the computer is on
        DecorMesh dyn;
        check(hub.takeDynamicMesh(dyn) && !dyn.empty(), "dynamic screen mesh builds");
        check(hub.pokeAt(hub.targetCenter(hub.keyTarget('Q'))) < 0, "keys ignore hands while the computer is off");
        glm::vec3 hands[2] = {hub.targetCenter(hub.powerTarget()), glm::vec3(0, 50, 0)};
        bool act[2] = {true, true};
        int buzz = hub.update(0.016f, hands, act);
        check((buzz & 1) && hub.computerOn(), "poking the power button turns it on and buzzes the hand");
        buzz = hub.update(0.016f, hands, act);
        check(buzz == 0 && hub.computerOn(), "holding the hand there does not re-trigger");
        hub.press(hub.keyTarget('<'));
        for (int i = 0; i < 6; i++) hub.press(hub.keyTarget('<'));
        for (char c : std::string("ZED-9")) hub.press(hub.keyTarget(c));
        hub.press(hub.keyTarget('\n'));
        check(hub.profile().name == "ZED-9" && hub.takeSaveRequest(), "typed name is saved", 0, 0);
        for (int i = 0; i < 20; i++) hub.press(hub.keyTarget('A'));
        hub.press(hub.keyTarget('\n'));
        check(hub.profile().name.size() == kMaxNameLength, "names are capped", (double)hub.profile().name.size());
        hub.press(hub.pedestalTarget(COS_CROWN));
        check(hub.profile().cosmetic == COS_CROWN, "pedestal equips a cosmetic");
        hub.press(hub.modeTarget(MODE_INFECTION));
        check(hub.profile().mode == MODE_FREEPLAY, "unfinished game modes do not change the active mode");
        DecorMesh hats;
        hub.buildHats({0, 0, 0}, 0.3f, hats);
        check(!hats.empty(), "equipped cosmetic builds a hat mesh");
        hub.press(hub.pedestalTarget(COS_NONE));
        hub.buildHats({0, 0, 0}, 0.3f, hats);
        check(hats.empty(), "no cosmetic builds no hat");
        check(hub.mirror().enabled && hub.mirror().normal.x > 0.9f, "mirror faces the room");

        std::string path = std::string(std::getenv("TMPDIR") ? std::getenv("TMPDIR") : "/tmp") + "/oodie_profile_test.txt";
        Profile a;
        a.name = "ROUNDTRIP";
        a.cosmetic = COS_EARS;
        Profile b;
        check(saveProfile(path, a) && loadProfile(path, b) && b.name == "ROUNDTRIP" && b.cosmetic == COS_EARS, "profile saves and loads");
        std::remove(path.c_str());
        check(sanitizeName("a b!c-9xyzabcdefghijkl") == "ABC-9XYZABCD", "names are cleaned and cut");
    }

    std::printf("\n%s (%d failure%s)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail, g_fail == 1 ? "" : "s");
    return g_fail ? 1 : 0;
}

int runMapPlan() {
    GltfStaticModel model;
    std::string err;
    if (!loadMapModel(model, &err)) return 1;
    CollisionWorld world;
    buildMapCollision(model, world);
    glm::vec3 spawn(0);
    findMapSpawn(world, spawn);
    float x0 = -42, z0 = -40, x1 = 42, z1 = 42, step = 1.0f;
    if (const char* e = std::getenv("OODIE_PLAN")) std::sscanf(e, "%f,%f,%f,%f,%f", &x0, &z0, &x1, &z1, &step);
    std::printf("plan x %.1f..%.1f (right), z %.1f..%.1f (down), %.2f m per cell, spawn at (%.1f, %.1f)\n", x0, x1, z0, z1, step, spawn.x, spawn.z);
    for (float z = z0; z <= z1; z += step) {
        std::printf("%6.1f ", z);
        for (float x = x0; x <= x1; x += step) {
            if (std::abs(x - spawn.x) < step * 0.5f && std::abs(z - spawn.z) < step * 0.5f) { std::putchar('S'); continue; }
            CastHit h;
            if (!world.sphereCast({x, -6.0f, z}, 0.0f, {0, -1, 0}, 10.0f, h)) { std::putchar(' '); continue; }
            if (h.point.y > -11.0f) { std::putchar('^'); continue; }  // a ledge or prop top, not the main floor
            glm::vec3 push;
            std::putchar(world.depenetrate({x, h.point.y + 1.0f, z}, 0.5f, push) ? '#' : '.');
        }
        std::putchar('\n');
    }
    if (std::getenv("OODIE_PLAN_WALLS")) {  // wall positions of the tunnel around the spawn, per height above the floor
        std::printf("walls: for z, then heights above the floor 0.3 1 2 3 4 5: west x east x\n");
        for (float z = -4; z <= 13; z += 1.0f) {
            std::printf("z=%5.1f ", z);
            for (float hgt : {0.3f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f}) {
                glm::vec3 o(spawn.x + 0.25f, spawn.y + hgt, z);
                CastHit a, b;
                bool la = world.sphereCast(o, 0.0f, {-1, 0, 0}, 8.0f, a), lb = world.sphereCast(o, 0.0f, {1, 0, 0}, 8.0f, b);
                std::printf("| %5.2f %5.2f ", la ? a.point.x : -99.0f, lb ? b.point.x : -99.0f);
            }
            CastHit up;
            bool lu = world.sphereCast({spawn.x + 0.25f, spawn.y + 0.5f, z}, 0.0f, {0, 1, 0}, 12.0f, up);
            std::printf("| ceil %5.2f\n", lu ? up.point.y - spawn.y : -99.0f);
        }
    }
    return 0;
}
