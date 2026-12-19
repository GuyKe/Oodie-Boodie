#include "map_test.h"

#include <array>
#include <chrono>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

#include "level.h"
#include "locomotion/arm_locomotion.h"
#include "map_build.h"
#include "story/ruins.h"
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
    check(model.indices.size() / 3 > 100000, "cave geometry present (>100k triangles with the tunnel and grass)");
    bool idxOk = true;
    for (uint32_t i : model.indices) idxOk &= i < model.vertices.size();
    check(idxOk, "indices in range");
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (auto& v : model.vertices) { lo = glm::min(lo, v.pos); hi = glm::max(hi, v.pos); }
    check(hi.x - lo.x > 65 && hi.z - lo.z > 22 && hi.y > 20.0f, "flower room + chimney + tunnel + court at half size (>65 m long, chimney > 20 m)", hi.x - lo.x, hi.y);
    bool tex = false;
    for (auto& im : model.images) tex |= im.width == 512;
    check(tex, "dark rock texture (512 x 512) replaces the baked cave texture");
    bool rock = false, grass = false, anyColl = false, anyDrawOnly = false;
    for (auto& m : model.materials) { rock |= m.name == "DarkRock"; grass |= m.name == "CourtGrass"; }
    for (auto& p : model.primitives) { anyColl |= p.collide; anyDrawOnly |= !p.collide; }
    check(rock && grass, "dark rock and court grass materials exist");
    {
        bool brick = false, snappyObj = true, anySnappy = false, noTunnelRockLeft = true;
        for (auto& m : model.materials) { brick |= m.name == "StoneBrick"; noTunnelRockLeft &= m.name != "TunnelRock" && m.name != "FlowerRoom"; }
        int objTris = 0;
        for (auto& p : model.primitives)
            if (p.object) { anySnappy = true; snappyObj &= !p.collide; objTris += (int)p.indexCount / 3; }
        check(brick && noTunnelRockLeft, "stone brick material for the training room; no leftover cave materials");
        check(anySnappy && snappyObj && objTris > 5000, "Snappy is in the level as non-colliding object primitives", objTris);
    }
    check(anyColl && anyDrawOnly, "grass and flowers are draw-only, rock is collision");

    std::printf("B. Collision mesh\n");
    CollisionWorld world;
    t0 = clk::now();
    buildMapCollision(model, world);
    std::printf("   BVH build: %.0f ms for %zu triangles\n", msSince(t0), world.mesh().triangleCount());
    glm::vec3 spawn;
    check(findMapSpawn(world, spawn), "found a spawn on open floor");
    std::printf("   spawn floor point: (%.2f, %.2f, %.2f)\n", spawn.x, spawn.y, spawn.z);
    check(spawn.y > -0.6f && spawn.y < 0.8f, "spawn is on the flower-room floor", spawn.y);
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
                if (p.y < lo.y - 0.5f || (p.y < hi.y && (p.x < lo.x - 0.5f || p.x > hi.x + 0.5f || p.z < lo.z - 0.5f || p.z > hi.z + 0.5f)))  // (flying out of the open chimney is fine)
                    { ++leaks; if (std::getenv("OODIE_LEAKLOG")) std::printf("   leak at (%.2f, %.2f, %.2f) probe %d\n", p.x, p.y, p.z, i); break; }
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

    if (std::getenv("OODIE_EDGESCAN")) {
        std::map<std::array<long, 3>, int> weld;
        auto key = [&](const glm::vec3& v) { return std::array<long, 3>{std::lround(v.x * 200), std::lround(v.y * 200), std::lround(v.z * 200)}; };
        std::map<std::pair<int, int>, int> edges;
        std::vector<glm::vec3> idPos;
        auto id = [&](const glm::vec3& v) {
            auto k = key(v);
            auto it = weld.find(k);
            if (it != weld.end()) return it->second;
            int n = (int)idPos.size();
            weld[k] = n;
            idPos.push_back(v);
            return n;
        };
        for (auto& pr : model.primitives) {
            if (!pr.collide || pr.object) continue;
            for (uint32_t i = pr.firstIndex; i + 2 < pr.firstIndex + pr.indexCount; i += 3) {
                int a = id(model.vertices[model.indices[i]].pos), b = id(model.vertices[model.indices[i + 1]].pos), c = id(model.vertices[model.indices[i + 2]].pos);
                if (a == b || b == c || a == c) continue;
                int e[3][2] = {{a, b}, {b, c}, {c, a}};
                for (auto& ed : e) edges[{std::min(ed[0], ed[1]), std::max(ed[0], ed[1])}]++;
            }
        }
        std::map<std::array<long, 3>, int> cells;
        for (auto& [ed, n] : edges)
            if (n == 1) {
                glm::vec3 m = 0.5f * (idPos[ed.first] + idPos[ed.second]);
                cells[{std::lround(m.x / 2), std::lround(m.y / 2), std::lround(m.z / 2)}]++;
                if (std::getenv("OODIE_EDGEDUMP") && m.x > std::atof(std::getenv("OODIE_EDGEDUMP")) && m.x < std::atof(std::getenv("OODIE_EDGEDUMP")) + 1.5f) std::printf("  E (%.2f %.2f %.2f)-(%.2f %.2f %.2f)\n", idPos[ed.first].x, idPos[ed.first].y, idPos[ed.first].z, idPos[ed.second].x, idPos[ed.second].y, idPos[ed.second].z);
            }
        std::printf("EDGESCAN: %zu boundary-edge cells\n", cells.size());
        for (auto& [c, n] : cells) std::printf("  cell(%ld,%ld,%ld)*2m: %d edges\n", c[0], c[1], c[2], n);
    }
    std::printf("B2. Floors under the story's spawn points\n");
    {
        const MapLayout& L = mapLayout();
        const glm::vec3 pts[] = {L.tunnelEnd + glm::vec3(1.0f, 0, 0), L.courtCenter, L.courtCenter + glm::vec3(3.0f, 0, 2.0f), L.snappySpot, L.tunnel2End, L.room2Center, L.room2Center + glm::vec3(-3.0f, 0, 2.0f), L.arenaCenter};
        for (const glm::vec3& p : pts) {
            CastHit h;
            const bool ok = world.sphereCast(p + glm::vec3(0, 0.8f, 0), 0.05f, {0, -1, 0}, 3.0f, h);
            check(ok && std::abs(h.point.y - p.y) < 0.12f, "the floor is where the layout says", ok ? h.point.y - p.y : 99.0f);
        }
    }
    std::printf("B3. The hull is closed (rays from inside every tunnel and room must hit something)\n");
    {
        const MapLayout& L = mapLayout();
        struct Zone { const char* name; glm::vec3 p; };
        std::vector<Zone> zones;
        for (float s : {0.01f, 0.03f, 0.06f, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 0.97f}) zones.push_back({"tunnel 1", tunnelPoint(s) + glm::vec3(0, 0.9f, 0)});
        zones.push_back({"court", L.courtCenter + glm::vec3(0, 1.0f, 0)});
        zones.push_back({"court east", L.courtCenter + glm::vec3(L.courtRadius * 0.8f, 1.0f, 0)});
        zones.push_back({"court west", L.courtCenter + glm::vec3(-L.courtRadius * 0.8f, 1.0f, 0)});
        for (int i = 0; i <= 4; ++i) zones.push_back({"tunnel 2", L.tunnel2Start + glm::vec3(0.8f + 1.0f * i, 0.9f, 0)});
        zones.push_back({"room 2", L.room2Center + glm::vec3(0, 1.0f, 0)});
        zones.push_back({"room 2 east", L.room2Center + glm::vec3(L.room2Radius * 0.7f, 1.0f, 0)});
        for (int i = 0; i <= 3; ++i) zones.push_back({"tunnel 3", L.tunnel3Start + glm::vec3(1.0f + 1.2f * i, 0.9f, 0)});
        for (int i = 0; i < MapLayout::kRuinRooms; ++i) zones.push_back({"ruin room", 0.5f * (L.ruinMin[i] + L.ruinMax[i]) + glm::vec3(0, -1.5f, 0)});
        for (int i = 0; i < LobbyLayout::kRooms; ++i) zones.push_back({"lobby room", 0.5f * (lobbyLayout().min[i] + lobbyLayout().max[i]) + glm::vec3(0, -1.5f, 0)});
        std::mt19937 rng(99);
        std::normal_distribution<float> g(0.0f, 1.0f);
        int bad = 0;
        for (const Zone& z : zones) {
            int escaped = 0;
            for (int i = 0; i < 1500; ++i) {
                glm::vec3 d = glm::normalize(glm::vec3(g(rng), g(rng), g(rng)));
                CastHit h;
                if (!world.sphereCast(z.p, 0.01f, d, 400.0f, h)) {
                    ++escaped;
                    if (escaped <= 2) {
                        CastHit h2;
                        float rr = 0.0f, dist = -1.0f;
                        for (float r : {0.05f, 0.1f, 0.2f, 0.4f}) if (world.sphereCast(z.p, r, d, 400.0f, h2)) { rr = r; dist = h2.distance; break; }
                        const glm::vec3 w = z.p + d * dist;
                        std::printf("   escape from %s (%.1f %.1f %.1f) along (%.2f %.2f %.2f); a %.2f sphere hits near (%.2f %.2f %.2f)\n", z.name, z.p.x, z.p.y, z.p.z, d.x, d.y, d.z, rr, w.x, w.y, w.z);
                    }
                }
            }
            bad += escaped > 0;
        }
        check(bad == 0, "no ray from inside any tunnel or room escapes the level", bad);
    }
    std::printf("B3b. The lobby\n");
    {
        const LobbyLayout& LL = lobbyLayout();
        CastHit h;
        const glm::vec3 c = LL.spawn + glm::vec3(0, 1.0f, 0);
        check(world.sphereCast(c, 0.1f, {0, -1, 0}, 3.0f, h) && std::abs(h.point.y) < 0.05f, "the hub has a floor");
        // every wing is reachable through its doorway: a body-sized sphere runs from the hub into each room without touching anything
        const glm::vec3 targets[3] = {0.5f * (LL.min[1] + LL.max[1]), 0.5f * (LL.min[2] + LL.max[2]), 0.5f * (LL.min[3] + LL.max[3])};
        for (int i = 0; i < 3; ++i) {
            glm::vec3 t = targets[i];
            t.y = 1.0f;
            const glm::vec3 d = t - c;
            check(!world.sphereCast(c, 0.3f, glm::normalize(d), glm::length(d), h), i == 0 ? "the wardrobe's door is open" : i == 1 ? "the mode hall's door is open" : "the gallery's door is open");
        }
        check(world.sphereCast(c, 0.1f, {0, 0, 1}, 30.0f, h) && std::abs(h.point.z - LL.max[0].z) < 0.05f, "the hub's south wall is solid");
    }
    std::printf("B4. The way through the ruins\n");
    {
        const MapLayout& L = mapLayout();
        Ruins ru;
        ru.init(L);
        DecorMesh st;
        ru.buildStatic(st);
        std::vector<glm::vec3> cp;
        std::vector<uint32_t> ci;
        // walk a head+body pair along the middle of the route, as the locomotion would move a free-handed player
        auto walkTo = [&](glm::vec3 from, glm::vec3 to, float* reached) {
            glm::vec3 hs[2] = {from + glm::vec3(0, 0.1f, 0), from + glm::vec3(0, 0.1f, 0)};
            ArmLocomotion loco(&world);
            loco.params().restHeight = 0.75f;
            const glm::vec3 headLocal(0, 1.6f, 0), handsLocal[2] = {{-0.2f, 1.2f, -0.3f}, {0.2f, 1.2f, -0.3f}};
            loco.reset(headLocal, handsLocal, from);
            loco.setFreeHands(true);
            for (int i = 0; i < 2400; ++i) {
                loco.update(1.0f / 72.0f, headLocal, handsLocal);
                glm::vec3 to2 = to - loco.headWorld();
                to2.y = 0;
                if (glm::length(to2) < 0.3f) break;
                loco.walk(glm::normalize(to2) * (2.4f / 72.0f), 1.0f / 72.0f);
            }
            glm::vec3 d = to - loco.headWorld();
            d.y = 0;
            *reached = glm::length(d);
            return glm::length(d) < 0.4f;
        };
        const float z0 = L.tunnel3Start.z;
        // the route: room 2 -> tunnel -> room 3 -> corridor -> room 4 -> corridor -> room 5
        std::vector<glm::vec3> route = {L.room2Center, L.tunnel3Start + glm::vec3(3, 0, 0), 0.5f * (L.ruinMin[0] + L.ruinMax[0]), 0.5f * (L.ruinMin[1] + L.ruinMax[1]), 0.5f * (L.ruinMin[2] + L.ruinMax[2])};
        for (auto& r : route) { r.y = L.tunnel3Start.y; r.z = z0; }
        ru.takeCollision(cp, ci);
        world.setExtraMesh(cp, ci);
        float d;
        check(walkTo(route[0], route[1], &d), "walk from room 2 through the third tunnel", d);
        check(walkTo(route[1], route[2], &d), "walk into room 3", d);
        check(!walkTo(route[2], route[3], &d), "the first gate holds the player back while it is closed");
        // open the gates the way the player would
        {
            HandIn h[2];
            h[1].active = true;
            auto touch = [&](const glm::vec3& p) {
                h[1].pos = p + glm::vec3(0, 0, 0.8f);
                for (int i = 0; i < 6; ++i) ru.update(1.0f / 60.0f, h);
                h[1].pos = p;
                for (int i = 0; i < 6; ++i) ru.update(1.0f / 60.0f, h);
                h[1].pos = p + glm::vec3(0, 0, 0.8f);
                for (int i = 0; i < 40; ++i) ru.update(1.0f / 60.0f, h);
            };
            for (int i : Ruins::kSwitchSolution) touch(ru.switchPos(i));
            HandIn none[2];
            for (int i = 0; i < 240; ++i) ru.update(1.0f / 60.0f, none);
        }
        ru.takeCollision(cp, ci);
        world.setExtraMesh(cp, ci);
        check(walkTo(route[2], route[3], &d), "with the switches solved the player walks through the first door into room 4", d);
        check(!walkTo(route[3], route[4], &d), "the second gate holds the player back while it is closed");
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
        {
            float creep = glm::length(glm::vec2(loco.rig().x - r0.x, loco.rig().z - r0.z));
            check(creep < 0.5f, "settles on the sloping rock without running away (< 0.5 m of drift)", creep);
        }
        std::printf("   locomotion update: %.1f us per frame\n", perUpdate);
        check(perUpdate < 500.0, "locomotion update well inside the frame budget (<0.5 ms)", perUpdate);
    }
    {   // reach the floor with both hands, pull back: the player is carried forward
        const glm::vec3 head(0, 1.7f, 0);
        const float rest = LocoParams{}.restHeight;
        const float floorY = head.y - rest - 0.06f;  // the rock here is bumpy and slopes a little: reach slightly into it
        ArmLocomotion loco(&world);
        glm::vec3 hands[2];
        auto setHands = [&](float y, float z) { hands[0] = {-0.25f, y, z}; hands[1] = {0.25f, y, z}; };
        setHands(1.6f, -0.5f);
        loco.reset(head, hands, spawn);
        for (int i = 0; i < 90; ++i) loco.update(1.0f / 90.0f, head, hands);
        float z0 = loco.rig().z;
        bool both = false;
        for (int i = 0; i < 18; ++i) {
            setHands(1.6f + (floorY - 1.6f) * (i + 1) / 18.0f, -0.5f);
            loco.update(1.0f / 90.0f, head, hands);
            both |= loco.handTouching(0) || loco.handTouching(1);  // the rock here is uneven, so one hand may hover
        }
        check(both, "a hand grips the cave floor");
        for (int i = 0; i < 27; ++i) { setHands(floorY, -0.5f + 0.7f * (i + 1) / 27.0f); loco.update(1.0f / 90.0f, head, hands); }
        check(loco.rig().z - z0 < -0.25f, "pulling the floor moves the player", loco.rig().z - z0);
    }

    std::printf("I. Tunnel and grass court\n");
    {
        // a 0.4 m ball rolled along the tunnel centreline (from inside the cave arm to the court) must never touch anything
        int blocked = 0;
        glm::vec3 prev = glm::vec3(17.5f, tunnelPoint(0).y + 0.7f, -5.9f);
        for (int i = 0; i <= 100; ++i) {
            glm::vec3 p = tunnelPoint(i / 100.0f) + glm::vec3(0, 0.7f, 0);
            CastHit h;
            if (world.sphereCast(prev, 0.25f, glm::normalize(p - prev), glm::length(p - prev), h)) ++blocked;
            prev = p;
        }
        check(blocked == 0, "a 0.25 m ball rolls from the cave arm through the whole tunnel", blocked);
        CastHit h;
        const MapLayout& L = mapLayout();
        check(world.sphereCast(L.courtCenter + glm::vec3(0, 4.0f, 0), 0.1f, {0, -1, 0}, 8.0f, h) && std::abs(h.point.y - L.courtCenter.y) < 0.05f, "the grass court has a floor", h.point.y);
        check(world.sphereCast(L.courtCenter + glm::vec3(0, 1.0f, 0), 0.1f, {0, 1, 0}, 30.0f, h) && h.point.y - L.courtCenter.y > 6.5f && h.point.y - L.courtCenter.y < 12.0f,
              "the court has a rock roof (no sky), well above head height", h.point.y - L.courtCenter.y);
        check(world.sphereCast(L.snappySpot + glm::vec3(0, 1.0f, 0), 0.1f, {0, 1, 0}, 30.0f, h), "...and Snappy's spot is under it");
        check(world.sphereCast(L.arenaCenter + glm::vec3(0, 1.0f, 0), 0.1f, {0, -1, 0}, 3.0f, h) && std::abs(h.point.y - L.arenaCenter.y) < 0.05f, "the stone room has a floor");
        check(world.sphereCast(L.arenaCenter + glm::vec3(0, 1.0f, 0), 0.1f, {0, 1, 0}, 10.0f, h) && std::abs(h.point.y - (L.arenaCenter.y + 2 * L.arenaHalf.y)) < 0.05f, "...and a ceiling");
        check(world.sphereCast(L.arenaCenter + glm::vec3(0, 1.0f, 0), 0.1f, {1, 0, 0}, 20.0f, h) && std::abs(h.point.x - (L.arenaCenter.x + L.arenaHalf.x)) < 0.05f, "...and walls");
        {   // the short second tunnel and its plain room
            check(world.sphereCast(L.room2Center + glm::vec3(0, 1.0f, 0), 0.1f, {0, -1, 0}, 3.0f, h) && std::abs(h.point.y - L.room2Center.y) < 0.1f, "the second room has a floor");
            check(world.sphereCast(L.room2Center + glm::vec3(0, 1.0f, 0), 0.1f, {0, 1, 0}, 30.0f, h) && h.point.y - L.room2Center.y > 4.0f, "...and a roof", h.point.y - L.room2Center.y);
            glm::vec3 a = L.snappySpot + glm::vec3(0, 0.7f, 0), bpt = L.room2Center + glm::vec3(0, 0.7f, 0);
            check(!world.sphereCast(a, 0.25f, glm::normalize(bpt - a), glm::length(bpt - a), h), "a ball rolls from the first court through the short tunnel into the second room unblocked");
            bool flowers = false;
            for (auto& p : model.primitives)
                if (!p.collide && !p.object)
                    for (uint32_t i = p.firstIndex; i < p.firstIndex + p.indexCount; ++i) {
                        glm::vec3 q = model.vertices[model.indices[i]].pos;
                        flowers |= glm::distance(glm::vec2(q.x, q.z), glm::vec2(L.room2Center.x, L.room2Center.z)) < L.room2Radius;
                    }
            check(!flowers, "no flowers or grass blades in the second room");
        }
        int walled = 0, total = 0;
        for (int k = 0; k < 24; ++k) {
            float a = 6.2831853f * k / 24;
            if (std::abs(std::cos(a) + 1.0f) < 0.1f || std::abs(std::cos(a) - 1.0f) < 0.1f) continue;  // the gaps where the tunnels enter
            ++total;
            walled += world.sphereCast(L.courtCenter + glm::vec3(0, 2.0f, 0), 0.2f, {std::cos(a), 0, std::sin(a)}, 40.0f, h) && h.distance < L.courtRadius + 1.0f;
        }
        check(walled == total, "the court is walled in all round except the tunnel", walled, total);
        check(world.sphereCast({L.shaftCenter.x, L.shaftCenter.y + 6.0f, L.shaftCenter.z}, 0.3f, {0, 1, 0}, 50.0f, h) == false, "the chimney is open to the sky", h.distance);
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
        check(g_scatterStats.lanterns > 3 && g_scatterStats.crates + g_scatterStats.signs > 2, "cave props scattered");
        check(decor.vertices.size() < 90000, "decor stays small", (double)decor.vertices.size());
        // the spawn stays free; the desk blocks
        check(world.distance(spawn + glm::vec3(0, 0.35f, 0)) > 0.15f, "spawn still clear of decor", world.distance(spawn + glm::vec3(0, 0.35f, 0)));
        CastHit h;
        check(world.sphereCast(spawn + glm::vec3(0.1f, 0.6f, 0), 0.05f, {0, 0, -1}, 4.0f, h) && h.distance < 2.0f, "the computer desk is solid", h.distance);
        glm::vec3 pad0 = hub.targetCenter(hub.pedestalTarget(COS_CROWN));
        check(world.sphereCast(pad0 + glm::vec3(0, -0.6f, 1.0f), 0.1f, {0, 0, -1}, 3.0f, h) && h.distance < 1.0f, "pedestals are solid", h.distance);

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
        check(hub.mirror().enabled && std::abs(glm::length(hub.mirror().normal) - 1.0f) < 1e-3f && hub.mirror().normal.z < -0.9f, "mirror faces the room (world space)");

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
