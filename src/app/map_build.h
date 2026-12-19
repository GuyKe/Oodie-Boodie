#pragma once
#include <glm/glm.hpp>

#include "decor/decor.h"
#include "render/gltf_model.h"

// Where things are in the flower-room map, plus the parts we add to it at load time: the east tunnel is finished
// (the cave arm is opened and a tunnel is grown from it) and ends at an open grass court with a copy of the grass.
// The map is authored for a much bigger player; everything is scaled by this after the tunnel and court are added.
inline constexpr float kMapScale = 0.5f;

struct MapLayout {
    glm::vec3 spawn{0};            // x, z of the player's start (y is found by a cast)
    float spawnLift = 0.0f;        // height of a deck under the spawn (the hub lobby uses 0.15)
    float lobbyYaw = 1.5707963f;   // the spawn lobby's local +z points along world +x
    glm::vec3 shaftCenter{0};      // base of the chimney the sunlight comes down (y = floor)
    float shaftTop = 45.0f, shaftRadius = 5.6f, poolRadius = 11.0f;
    glm::vec3 tunnelStart{0}, tunnelEnd{0};  // centre of the tunnel floor at both ends
    glm::vec3 courtCenter{0};
    float courtRadius = 15.0f;
    glm::vec3 snappySpot{0};       // where Snappy rises out of the court floor
    glm::vec3 tunnel2Start{0}, tunnel2End{0};  // the short tunnel from the court to the second room
    glm::vec3 room2Center{0};
    float room2Radius = 9.5f;
    glm::vec3 snappy2Spot{0};      // where Snappy comes up in the second room
    // The ruins after the tutorial: a short round tunnel from the second room, then three brick rooms (switches, gems, save point)
    // joined by square corridors. Room boxes: min = (x, floor, z), max = (x, ceiling, z).
    glm::vec3 tunnel3Start{0}, tunnel3End{0};
    static constexpr int kRuinRooms = 9;  // 0 switches, 1 gems, 2 save, 3 Warden's Hall, 4 Glowmere, 5 Lanternmother's Lair, 6 the Overlook, 7 Whisper Garden, 8 Throne of Echoes
    glm::vec3 ruinMin[kRuinRooms]{}, ruinMax[kRuinRooms]{};
    float doorHalfW = 2.5f, doorH = 4.4f;        // the square doorways between the rooms
    glm::vec3 arenaCenter{0};      // centre of the stone training room's floor
    glm::vec3 arenaHalf{0};        // half extents of its inside (x, height, z)
    glm::vec3 bossCenter{0};       // the bigger stone arena the boss fights happen in
    glm::vec3 bossHalf{0};
};

// World-space layout (already scaled). authoringLayout() is the same in the map file's own units.
// The lobby: a Core-style hub with a wardrobe to the west, the mode hall to the east and the gallery to the north, far from the caves.
// Everything is in world (scaled) units; floor at y = 0.
struct LobbyLayout {
    static constexpr int kRooms = 4;  // 0 hub, 1 wardrobe, 2 mode hall, 3 gallery
    glm::vec3 min[kRooms]{}, max[kRooms]{};
    glm::vec3 spawn{0};           // floor point under the hub's centre
    float doorHalfW = 1.6f, doorH = 3.4f;
};
const LobbyLayout& lobbyLayout();
const MapLayout& mapLayout();
const MapLayout& authoringLayout();
// Cut the arm's dead end open, append the tunnel, the grass court and its rim, and the copy of the grass.
// Everything added is marked in the primitive list; the grass blades and flowers are draw-only (collide = false).
void finishMap(GltfStaticModel& model);
// The lantern beam: an open cone around the chimney for additive blending (vertices only; indices in `solid`).
void buildShaftBeam(DecorMesh& out, float floorY);
// A point on the tunnel's floor centre, s = 0 (arm) .. 1 (court).
glm::vec3 tunnelPoint(float s);
// Adds a GLB's meshes as movable objects (GltfPrimitive::object), unscaled, in the GLB's own coordinates.
bool appendObject(GltfStaticModel& model, const uint8_t* data, size_t size);
