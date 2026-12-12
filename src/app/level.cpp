#include "level.h"

#include <cmath>

#include "map_asset.h"

const std::vector<LevelBox>& levelBoxes() {
    static const std::vector<LevelBox> boxes = {
        {{0, 0.5f, -3}, {1.0f, 1.0f, 1.0f}, {0.6f, 0.15f, 0.1f, 1}, -1},         // 1 m cube
        {{-2.5f, 1.0f, -4}, {0.4f, 2.0f, 0.4f}, {0.15f, 0.3f, 0.6f, 1}, -1},     // 2 m pillar
        {{2.5f, 0.75f, -4}, {0.4f, 1.5f, 0.4f}, {0.15f, 0.5f, 0.25f, 1}, -1},
        {{0, 1.5f, -6}, {3.0f, 0.15f, 1.5f}, {0.5f, 0.4f, 0.1f, 1}, -1},         // raised platform
        {{4.5f, 0.25f, -1}, {1.5f, 0.5f, 1.5f}, {0.55f, 0.8f, 0.95f, 1}, 0.6f},  // "ice" block: slippery
    };
    return boxes;
}

void buildLevelCollision(CollisionWorld& world) {
    CollisionBox floor;
    floor.center = {0, -0.5f, 0};
    floor.half = {20, 0.5f, 20};  // top face at y = 0, matches the drawn floor
    world.addBox(floor);
    for (const LevelBox& b : levelBoxes()) {
        CollisionBox c;
        c.center = b.pos;
        c.half = b.size * 0.5f;
        c.slip = b.slip;
        world.addBox(c);
    }
}

bool loadMapModel(GltfStaticModel& out, std::string* err) { return loadStaticGlb(mapGlbData(), mapGlbSize(), out, err); }

void buildMapCollision(const GltfStaticModel& model, CollisionWorld& world) {
    std::vector<glm::vec3> pos(model.vertices.size());
    for (size_t i = 0; i < pos.size(); ++i) pos[i] = model.vertices[i].pos;
    world.setMesh(pos, model.indices);
}

bool findMapSpawn(const CollisionWorld& world, glm::vec3& floorPoint) {
    // Walk outward from the map centre in rings; accept the first spot that is open floor with room to stand
    // and move: floor straight below, free space all around at head height, and a real ceiling overhead.
    constexpr float kProbeTop = -6.0f;  // just under the roof of the cave (it tops out near y = -5.8)
    for (int ring = 0; ring <= 30; ++ring) {
        const float radius = ring * 1.5f;
        const int steps = ring == 0 ? 1 : 8 * ring;
        for (int i = 0; i < steps; ++i) {
            const float a = 6.2831853f * i / steps;
            const float x = radius * std::cos(a), z = radius * std::sin(a);
            CastHit down;
            if (!world.sphereCast({x, kProbeTop, z}, 0.0f, {0, -1, 0}, 40.0f, down)) continue;
            if (down.normal.y < 0.95f || down.point.y > -11.0f) continue;  // want a level floor, not a ledge
            const float floorY = down.point.y;
            const glm::vec3 chest(x, floorY + 1.6f, z);
            glm::vec3 push;
            if (world.depenetrate(chest, 1.0f, push)) continue;  // something within 1 m of standing there (floor excluded)
            bool clear = true;
            for (int k = 0; k < 8 && clear; ++k) {
                const float b = 6.2831853f * k / 8;
                CastHit h;
                clear = !world.sphereCast(chest, 0.3f, {std::cos(b), 0, std::sin(b)}, 2.0f, h);
            }
            CastHit up;
            if (!clear || !world.sphereCast(chest, 0.3f, {0, 1, 0}, 14.0f, up)) continue;  // need a ceiling, not the void
            floorPoint = {x, floorY, z};
            return true;
        }
    }
    return false;
}
