#include "ape/warehouse.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/mode.h"

using glm::vec3;

void buildWarehouse(MapData& out, WarehouseInfo& info) {
    out = MapData();
    info = WarehouseInfo();
    const vec3 O = zoneOrigin(Z_WAREHOUSE);
    Geo g(&out.mesh);
    g.b.setTransform(glm::translate(glm::mat4(1.0f), O));
    Rng rng(4242);
    const float X0 = -20, X1 = 20, Z0 = -26, Z1 = 26, H = 9;

    g.floorSlab(X0 - 1, Z0 - 1, X1 + 1, Z1 + 1, 0, DC_CONCRETE_DK, 0.6f);
    // floor decals: lanes, oil stains, cracks
    g.hazardStripe({-2.2f, 0, Z0 + 2}, {-2.2f, 0, Z1 - 4}, 0.2f);
    g.hazardStripe({2.2f, 0, Z0 + 2}, {2.2f, 0, Z1 - 4}, 0.2f);
    for (int i = 0; i < 14; ++i) g.deco({rng.range(X0 + 3, X1 - 3), 0.006f, rng.range(Z0 + 3, Z1 - 3)}, {rng.range(0.4f, 1.6f), 0.004f, rng.range(0.4f, 1.2f)}, DC_BLACK, rng.range(0, 6.28f));
    // outer walls with a roller shutter on the north end (the Hunt exit) and a crooked window band
    g.wall({X0, 0, Z0}, {X1, 0, Z0}, H, 0.6f, DC_CONCRETE, {{0.38f, 0.62f, 5.2f}}, DC_METAL_DK);
    g.wall({X1, 0, Z0}, {X1, 0, Z1}, H, 0.6f, DC_CONCRETE, {}, DC_METAL_DK);
    g.wall({X1, 0, Z1}, {X0, 0, Z1}, H, 0.6f, DC_CONCRETE, {}, DC_METAL_DK);
    g.wall({X0, 0, Z1}, {X0, 0, Z0}, H, 0.6f, DC_CONCRETE, {}, DC_METAL_DK);
    g.sign({0, 6.2f, Z0 + 0.32f}, {1, 0, 0}, "EXIT", 0.12f, DC_BLACK, DC_RED, true);
    // roof, trusses, skylight strips
    g.ceilingSlab(X0 - 1, Z0 - 1, X1 + 1, Z1 + 1, H, DC_CONCRETE_DK, 0.5f);
    for (float z = Z0 + 3; z < Z1; z += 6) g.deco({0, H - 0.4f, z}, {X1, 0.25f, 0.15f}, DC_METAL_DK, 0);
    for (float x = X0 + 4; x < X1; x += 8) g.deco({x, H - 0.4f, 0}, {0.15f, 0.25f, Z1}, DC_METAL_DK, 0);
    int lampI = 0;
    for (float z = Z0 + 5; z < Z1; z += 10)
        for (float x = -12; x <= 12; x += 12) g.fluorescent({x, H - 0.8f, z}, 3.0f, 0, 12.0f, 0.62f, 1, (lampI++ % 3 == 0) ? 0.5f : 0.0f);

    // pillars down the hall
    for (float z = Z0 + 6; z < Z1 - 2; z += 12) for (float x : {-9.5f, 9.5f}) g.pillar({x, 0, z}, H, 0.4f, DC_CONCRETE, DC_METAL_DK);

    // racks: two back-to-back blocks on each side with aisles between
    auto rack = [&](float x, float z0, float z1) {
        for (float z = z0; z < z1 - 0.1f; z += 4.2f) {
            g.shelf({x, 0, z + 2.1f}, 1.5708f, 4.0f, 4.6f, DC_METAL_DK, true);
        }
    };
    rack(-15.0f, -22, -4);
    rack(-12.4f, -22, -4);
    rack(-15.0f, 6, 22);
    rack(15.0f, -22, -8);
    rack(12.4f, -22, -8);
    rack(15.0f, 2, 12);
    // cargo containers at the north-east, stacked
    const int cc[4] = {DC_RUST, DC_NEON_BLUE, DC_SLIME, DC_BRICK};
    for (int i = 0; i < 3; ++i) {
        const float x = 5.5f + i * 3.0f;
        g.solid({x, 1.3f, -16.0f}, {1.25f, 1.3f, 3.0f}, cc[i], 0);
        for (int r = -2; r <= 2; ++r) g.deco({x, 1.3f, -16.0f + r * 1.15f}, {1.27f, 1.3f, 0.025f}, DC_METAL_DK, 0);
    }
    g.solid({8.5f, 3.9f, -16.0f}, {1.25f, 1.3f, 3.0f}, DC_NEON_BLUE, 0);
    g.solid({5.5f, 3.9f, -17.5f}, {1.25f, 1.3f, 1.5f}, DC_BRICK, 0);
    // forklift-ish: pallets and boxes
    for (int i = 0; i < 24; ++i) {
        const float x = rng.range(X0 + 3, X1 - 3), z = rng.range(Z0 + 4, Z1 - 4);
        if (std::fabs(x) < 3.0f) continue;
        if ((x < -11.0f && z < -3) || (x > 11.0f && z < -7) || (x > 10 && z > 12)) continue;
        g.crate({x, 0, z}, rng.range(0.7f, 1.4f), rng.range(0, 6.28f), rng.chance(0.5f) ? DC_WOOD : DC_TAN);
    }
    for (int i = 0; i < 8; ++i) g.barrel({rng.range(-6.0f, 6.0f), 0, rng.range(-12.0f, 18.0f)}, 0.36f, 1.0f, rng.chance(0.5f) ? DC_RUST : DC_NEON_BLUE);

    // the office: a glass-fronted room with desks in the south-east
    {
        const float ox = 11.0f, oz = 18.0f;
        g.wall({ox - 7, 0, oz - 6}, {ox + 7, 0, oz - 6}, 3.4f, 0.3f, DC_WALL_YEL, {{0.1f, 0.3f, 2.4f}, {0.55f, 0.9f, 1.0f}}, DC_METAL_DK);
        g.wall({ox - 7, 0, oz - 6}, {ox - 7, 0, oz + 7}, 3.4f, 0.3f, DC_WALL_YEL, {{0.35f, 0.5f, 2.4f}}, DC_METAL_DK);
        g.ceilingSlab(ox - 7.2f, oz - 6.2f, X1, oz + 7.2f, 3.4f, DC_CONCRETE_DK, 0.3f);
        for (int i = 0; i < 3; ++i) g.desk({ox - 2.0f + i * 3.2f, 0, oz + 1.5f}, 0, 1.8f, 0.9f);
        for (int i = 0; i < 3; ++i) g.monitor({ox - 2.0f + i * 3.2f, 1.0f, oz + 1.5f}, 3.14159f, 0.5f, 0.35f, i == 1 ? DC_RED : DC_CYAN);
        for (int i = 0; i < 4; ++i) g.locker({ox + 5.2f, 0, oz + 3.0f + i * 0.7f}, -1.5708f, DC_NEON_BLUE, i == 2);
        g.lamp({ox, 3.0f, oz}, 8.0f, {1.0f, 0.9f, 0.7f}, 1.0f, 2, 0.35f);
        info.hideSpots.push_back({ox + 4.2f, 0, oz + 5.0f});
        info.hideSpots.push_back({ox - 5.0f, 0, oz + 5.5f});
    }
    // catwalk along the west wall with stairs
    {
        const float y = 4.2f;
        g.solid({-18.2f, y - 0.1f, 1.0f}, {1.4f, 0.1f, 25.0f}, DC_METAL, 0);
        g.deco({-16.8f, y + 0.55f, 1.0f}, {0.04f, 0.5f, 25.0f}, DC_METAL_DK, 0);
        for (float z = -23.5f; z <= 25.5f; z += 3.5f) g.deco({-16.8f, y + 0.5f, z}, {0.05f, 0.5f, 0.05f}, DC_METAL_DK, 0);
        g.stairs({-18.2f, 0, 26.0f}, 3.14159f, 2.0f, y / 22.0f, 0.3f, 22, DC_METAL);
        for (float z = -22.0f; z <= 24.0f; z += 11) g.pillar({-19.4f, 0, z}, y - 0.2f, 0.18f, DC_METAL_DK, DC_METAL);
        g.lamp({-18.0f, y + 2.5f, -8.0f}, 9.0f, {1.0f, 0.8f, 0.55f}, 0.9f, 3, 0.3f);
        g.lamp({-18.0f, y + 2.5f, 14.0f}, 9.0f, {1.0f, 0.8f, 0.55f}, 0.9f, 3);
        for (float z = -20; z <= 24; z += 8) info.catwalk.push_back({-18.2f, y, z});
    }
    // boiler room in the north-west: pipes everywhere
    for (int i = 0; i < 6; ++i) g.pipe({-19.0f + i * 0.0f, 1.2f + i * 0.9f, -25.0f}, {-19.0f, 1.2f + i * 0.9f, -12.0f}, 0.14f, i % 2 ? DC_RUST : DC_METAL_DK);
    g.solid({-17.5f, 1.0f, -22.5f}, {1.2f, 1.0f, 1.2f}, DC_RUST, 0);
    for (int i = 0; i < 6; ++i) g.pipe({-12.0f + i * 1.7f, H - 1.3f, Z0 + 0.4f}, {-12.0f + i * 1.7f, H - 1.3f, Z1 - 0.4f}, 0.12f, DC_METAL_DK);
    // grime: rubble, cables, and splatters left by whatever happened here
    g.rubble({3.0f, 0, 4.0f}, 1.8f, 8, 7, DC_CONCRETE);
    g.rubble({-5.0f, 0, -9.0f}, 1.5f, 6, 9, DC_CONCRETE_DK);
    for (int i = 0; i < 10; ++i) g.deco({rng.range(-9.0f, 9.0f), 0.008f, rng.range(Z0 + 3, Z1 - 3)}, {rng.range(0.3f, 0.9f), 0.004f, rng.range(0.3f, 0.9f)}, DC_BLOOD, rng.range(0, 6.28f));
    g.vent({X1 - 0.32f, 6.5f, -4.0f}, 1.5708f, 1.2f, 0.7f);
    g.vent({X0 + 0.32f, 6.5f, 10.0f}, -1.5708f, 1.2f, 0.7f);

    // spots to hide in: between racks, in lockers, behind containers, in the boiler room, under the catwalk
    for (float z : {-18.0f, -10.0f, 10.0f, 18.0f}) { info.hideSpots.push_back({-13.7f, 0, z}); }
    info.hideSpots.push_back({13.7f, 0, -19.0f});
    info.hideSpots.push_back({11.0f, 0, -9.0f});
    info.hideSpots.push_back({-17.2f, 0, -20.0f});
    info.hideSpots.push_back({-17.2f, 0, 9.0f});
    info.hideSpots.push_back({17.5f, 0, 5.0f});
    info.hideSpots.push_back({6.0f, 0, -21.0f});
    info.hideSpots.push_back({-4.0f, 0, 22.0f});
    // generators for the Hunt
    info.generators = {{-8.0f, 0, -20.0f}, {16.0f, 0, 9.0f}, {-6.0f, 0, 18.0f}};
    for (const vec3& v : info.generators) {
        g.solid(v + vec3(0, 0.55f, 0), {0.9f, 0.55f, 0.5f}, DC_NEON_BLUE, 0);
        g.deco(v + vec3(0, 1.15f, 0), {0.85f, 0.05f, 0.45f}, DC_HAZARD, 0);
        g.lamp(v + vec3(0, 2.2f, 0), 6.0f, {1.0f, 0.5f, 0.3f}, 0.8f, 4, 0.2f);
    }
    info.playerStart = {0, 0, 20};
    info.monsterStart = {0, 0, -14};
    info.exitDoor = {0, 0, Z0 + 1.5f};
    info.lo = O + vec3(X0 + 1, 0, Z0 + 1.5f);
    info.hi = O + vec3(X1 - 1, 0, Z1 - 1.5f);
    for (auto& v : info.hideSpots) v += O;
    for (auto& v : info.generators) v += O;
    for (auto& v : info.catwalk) v += O;
    info.playerStart += O;
    info.monsterStart += O;
    info.exitDoor += O;
    g.b.setTransform(glm::mat4(1.0f));
    for (MapLight& l : g.lights) l.pos += O;
    out.take(g);
}

void warehouseShutter(DecorBuilder& b, const WarehouseInfo& info, float open) {
    const vec3 c = info.exitDoor + vec3(0, 0, -1.5f);   // slightly outside the gap
    const float lift = open * 5.4f;
    b.box(c + vec3(0, 2.7f + lift, 0.9f), {4.0f, 2.7f, 0.08f}, 0, DC_METAL, false);
    for (int i = 0; i < 9; ++i) b.box(c + vec3(0, 0.4f + i * 0.58f + lift, 0.82f), {3.9f, 0.04f, 0.03f}, 0, DC_METAL_DK, false);
    if (open > 0.5f) b.box(c + vec3(0, 2.6f, 2.0f), {4.0f, 2.7f, 0.05f}, 0, DC_SKY, true);   // daylight outside
}

void warehouseShutterCollision(const WarehouseInfo& info, std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx) {
    DecorMesh scratch;
    DecorBuilder b(&scratch);
    b.colliderBox(info.exitDoor + vec3(0, 2.7f, -0.6f), {4.0f, 2.7f, 0.15f}, 0);
    pos = b.collisionPositions();
    idx = b.collisionIndices();
}
