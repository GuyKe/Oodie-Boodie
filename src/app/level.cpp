#include "level.h"

#include <cmath>

#include "map_asset.h"
#include "map_build.h"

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

bool loadMapModel(GltfStaticModel& out, std::string* err) {
    if (!loadStaticGlb(mapGlbData(), mapGlbSize(), out, err)) return false;
    finishMap(out);
    return true;
}

void buildMapCollision(const GltfStaticModel& model, CollisionWorld& world) {
    std::vector<glm::vec3> pos(model.vertices.size());
    for (size_t i = 0; i < pos.size(); ++i) pos[i] = model.vertices[i].pos;
    std::vector<uint32_t> idx;
    for (const GltfPrimitive& p : model.primitives)
        if (p.collide) idx.insert(idx.end(), model.indices.begin() + p.firstIndex, model.indices.begin() + p.firstIndex + p.indexCount);
    world.setMesh(pos, idx);
}

bool findMapSpawn(const CollisionWorld& world, glm::vec3& floorPoint) {
    // The spawn is a fixed spot in the flower room (see map_build); only the floor height comes from the map.
    const glm::vec3 want = mapLayout().spawn;
    CastHit down;
    if (!world.sphereCast({want.x, 6.0f, want.z}, 0.0f, {0, -1, 0}, 20.0f, down) || down.normal.y < 0.9f) return false;
    const glm::vec3 chest(want.x, down.point.y + 1.2f, want.z);
    glm::vec3 push;
    if (world.depenetrate(chest, 0.6f, push)) return false;
    floorPoint = {want.x, down.point.y + 0.15f, want.z};  // the lobby's deck sits 15 cm above the rock
    return true;
}
