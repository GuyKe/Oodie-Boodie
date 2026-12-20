#pragma once
#include "ape/geo.h"

// The warehouse used by Be the Monster and Hunt.
struct WarehouseInfo {
    glm::vec3 playerStart{0};
    glm::vec3 lo{0}, hi{0};                      // floor extents (world)
    std::vector<glm::vec3> hideSpots;            // lockers, corners, behind racks
    std::vector<glm::vec3> generators;           // where the hunt's generators stand
    glm::vec3 exitDoor{0};                       // the shutter that opens when the generators run
    glm::vec3 monsterStart{0};
    std::vector<glm::vec3> catwalk;              // nav hints on the upper level
};
// builds into `out` at the warehouse zone's origin
void buildWarehouse(MapData& out, WarehouseInfo& info);
// the roller shutter of the exit: drawn by the mode (open 0..1) and blocked by an extra collision box while closed
void warehouseShutter(DecorBuilder& b, const WarehouseInfo& info, float open);
void warehouseShutterCollision(const WarehouseInfo& info, std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);
