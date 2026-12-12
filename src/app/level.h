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

// ---- the cave map (assets/map.glb): one GLB for both drawing and collision ----
#include <string>

#include "render/gltf_model.h"

bool loadMapModel(GltfStaticModel& out, std::string* err);                      // decode the embedded GLB
void buildMapCollision(const GltfStaticModel& model, CollisionWorld& world);    // every triangle becomes collision
// A spot on open floor near the middle of the map, found by probing the collision world. Returns the floor point.
bool findMapSpawn(const CollisionWorld& world, glm::vec3& floorPoint);
