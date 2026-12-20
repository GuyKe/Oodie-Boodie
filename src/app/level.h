#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "locomotion/collision_world.h"

// One definition of the gray-box level, used for both drawing and collision.
struct LevelBox {
    glm::vec3 pos, size;
    glm::vec4 color;
    float slip;  // < 0: normal surface; larger = more slippery
};

const std::vector<LevelBox>& levelBoxes();
void buildLevelCollision(CollisionWorld& world);  // floor + every LevelBox

