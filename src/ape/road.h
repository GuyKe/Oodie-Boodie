#pragma once
#include <vector>

#include "ape/geo.h"

// Road to Area 51: a tiny walled town (the safe spot) at the start, then a very long road north through the desert past houses, gas
// stations, farms, diners and secret facilities to Area 51 at the far end. Everything is in zone-local coordinates (the zone origin is
// added by the mode); the way ahead is -z.
struct RoadStation {
    glm::vec3 pos{0};   // on the floor
    glm::vec3 n{0, 0, 1};   // the way it faces
};
struct RoadDisc {
    float x = 0, z = 0, r = 1;
};
enum RoadPoiKind { POI_HOUSE, POI_GAS, POI_FACILITY, POI_FARM, POI_DINER };
struct RoadPoi {
    int kind = POI_HOUSE;
    glm::vec3 pos{0};
    float yaw = 0;
    int guards = 4;         // how many of the dead (or aliens) hang around
    bool aliens = false;
};
struct RoadLoot {
    glm::vec3 pos{0};       // the top of the crate
    int poi = -1;
    int tier = 0;           // 0 plain, 1 good, 2 rich
};

// the Area 51 complex at the end of the road: a walled yard, an atrium, a lab and the core chamber, locked behind three blast doors
struct RaidInfo {
    glm::vec3 nodes[3];                 // power nodes in the yard: destroy them to open door A
    glm::vec3 doorA, doorB, doorC;      // centres on the floor; widths 6, 6, 8
    glm::vec3 reader{0};                // keycard reader beside door B
    RoadStation restock, console;       // the restock bay and the lab's override console
    glm::vec3 coreCentre{0}, wardenAt{0};
    float yardZ0 = -2400, yardZ1 = -2430, atriumZ1 = -2470, labZ1 = -2505, coreZ1 = -2565;
};

struct RoadInfo {
    glm::vec3 truckPos{0, 0, -44.0f};
    float townMinX = -42, townMaxX = 42, townMinZ = -78, townMaxZ = 30;
    RoadStation store, garage, sell, townPump;
    std::vector<RoadStation> pumps;      // every fuel pump on the road (the town one first)
    std::vector<RoadPoi> pois;
    std::vector<RoadLoot> loot;
    std::vector<RoadDisc> obstacles;
    float areaZ = -2400.0f;              // Area 51's gate
    float roadHalf = 6.0f;
    RaidInfo raid;
};

float roadDressing(Geo& g, const glm::vec3& p, Rng& rng, bool solidOnes);   // one random small prop (tyres, hay, bushes ...); returns its avoid-radius
float roadCenterX(float z);               // where the middle of the road is at this z
bool inTown(const RoadInfo& r, float x, float z);
void buildRoadMap(MapData& out, RoadInfo& info);
