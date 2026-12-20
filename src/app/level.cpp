#include "level.h"
#include "common/log.h"

#include <cmath>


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
