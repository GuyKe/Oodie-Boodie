#pragma once
#include <glm/glm.hpp>

#include "decor/decor.h"
#include "render/gltf_model.h"

// Where things are in the flower-room map, plus the parts we add to it at load time: the east tunnel is finished
// (the cave arm is opened and a tunnel is grown from it) and ends at an open grass court with a copy of the grass.
struct MapLayout {
    glm::vec3 spawn{0};            // x, z of the player's start (y is found by a cast)
    float lobbyYaw = 1.5707963f;   // the spawn lobby's local +z points along world +x
    glm::vec3 shaftCenter{0};      // base of the chimney the sunlight comes down (y = floor)
    float shaftTop = 45.0f, shaftRadius = 5.6f, poolRadius = 11.0f;
    glm::vec3 tunnelStart{0}, tunnelEnd{0};  // centre of the tunnel floor at both ends
    glm::vec3 courtCenter{0};
    float courtRadius = 15.0f;
};

const MapLayout& mapLayout();
// Cut the arm's dead end open, append the tunnel, the grass court and its rim, and the copy of the grass.
// Everything added is marked in the primitive list; the grass blades and flowers are draw-only (collide = false).
void finishMap(GltfStaticModel& model);
// The lantern beam: an open cone around the chimney for additive blending (vertices only; indices in `solid`).
void buildShaftBeam(DecorMesh& out, float floorY);
// A point on the tunnel's floor centre, s = 0 (arm) .. 1 (court).
glm::vec3 tunnelPoint(float s);
