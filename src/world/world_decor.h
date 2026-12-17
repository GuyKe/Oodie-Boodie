#pragma once
#include "decor/decor.h"
#include "hub.h"
#include "locomotion/collision_world.h"

// Builds all procedural scenery (spawn hub, cave props) for the loaded map, registers its collision with `world`
// and returns the static mesh to upload. Pass the world that holds only the map.
// `boundsMin/Max` is the map's bounding box (props are scattered inside it).
void buildWorldDecor(CollisionWorld& world, const glm::vec3& spawnFloor, const glm::vec3& boundsMin, const glm::vec3& boundsMax, Hub& hub, DecorMesh& out);
void mapBounds(const GltfStaticModel& model, glm::vec3& lo, glm::vec3& hi);

struct ScatterStats { int lanterns = 0, arches = 0, crates = 0, signs = 0; };
extern ScatterStats g_scatterStats;  // filled by the last buildWorldDecor (for tests and logs)

// Where the worn cosmetic sits: top of the head for a head at `headWorld` facing horizontal direction `forward`.
void hatFrame(const glm::vec3& headWorld, const glm::vec3& forward, glm::vec3& top, float& yaw);

constexpr uint32_t kDecorDynVertices = 60000, kDecorDynIndices = 180000;
