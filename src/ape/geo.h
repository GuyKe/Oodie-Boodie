#pragma once
#include <string>
#include <vector>

#include "ape/types.h"
#include "decor/decor.h"

// A light of a map. The renderer can only shade with six at a time, so the game picks the ones nearest to the player.
struct MapLight {
    glm::vec3 pos{0};
    float radius = 8;
    glm::vec3 color{1};
    float intensity = 1;
    float flicker = 0;    // 0 steady .. 1 failing
    int tag = 0;          // lets a mode switch groups of lights
    bool on = true;
};

// Everything one map is made of: the drawn mesh, its collision and its lights. Builders for the common facility parts live here
// so that every map is detailed in the same way.
class Geo {
public:
    explicit Geo(DecorMesh* out) : b(out) {}
    DecorBuilder b;
    std::vector<MapLight> lights;

    // a solid box: drawn once, collided in pieces no longer than 8 m (very long thin triangles trip up sphere casts)
    void solid(const glm::vec3& center, const glm::vec3& half, int color, float yaw = 0, bool glow = false);
    void deco(const glm::vec3& center, const glm::vec3& half, int color, float yaw = 0, bool glow = false) { b.box(center, half, yaw, color, glow, false); }
    void collider(const glm::vec3& center, const glm::vec3& half, float yaw = 0);   // invisible wall / floor

    // an axis-aligned floor / ceiling slab: top surface at y
    void floorSlab(float x0, float z0, float x1, float z1, float y, int color, float thick = 0.4f);
    void ceilingSlab(float x0, float z0, float x1, float z1, float y, int color, float thick = 0.3f);
    // a wall from a to b (on the floor plane), height h, with doorways given as [t0, t1] fractions along it plus a door height
    struct Gap { float t0, t1, h; };
    void wall(const glm::vec3& a, const glm::vec3& b2, float h, float thick, int color, const std::vector<Gap>& gaps = {}, int trim = -1);
    // a pillar with a base and a cap
    void pillar(const glm::vec3& base, float h, float half, int color, int trimColor);
    // props
    void fluorescent(const glm::vec3& pos, float len, float yaw, float radius, float intensity, int tag = 0, float flicker = 0);
    void lamp(const glm::vec3& pos, float radius, const glm::vec3& color, float intensity, int tag = 0, float flicker = 0);
    void pipe(const glm::vec3& a, const glm::vec3& b2, float r, int color = DC_METAL_DK);
    void crate(const glm::vec3& base, float size, float yaw, int color = DC_WOOD, bool collide = true);
    void barrel(const glm::vec3& base, float r, float h, int color);
    void locker(const glm::vec3& base, float yaw, int color = DC_METAL, bool open = false);
    void desk(const glm::vec3& base, float yaw, float w = 1.6f, float d = 0.8f);
    void shelf(const glm::vec3& base, float yaw, float w, float h, int color = DC_METAL_DK, bool loaded = true);
    void monitor(const glm::vec3& pos, float yaw, float w, float h, int screenColor);
    void sign(const glm::vec3& center, const glm::vec3& right, const std::string& text, float pixel, int bg, int fg, bool glow = true);
    void hazardStripe(const glm::vec3& a, const glm::vec3& b2, float width);   // a yellow/black stripe on the floor
    void vent(const glm::vec3& center, float yaw, float w, float h);
    void stairs(const glm::vec3& base, float yaw, float width, float rise, float run, int steps, int color);
    void rubble(const glm::vec3& center, float radius, int n, uint32_t seed, int color = DC_CONCRETE_DK);
    void doorFrame(const glm::vec3& base, float yaw, float w, float h, int color);   // a frame around a doorway in a wall running along yaw

    const std::vector<glm::vec3>& colPos() const { return b.collisionPositions(); }
    const std::vector<uint32_t>& colIdx() const { return b.collisionIndices(); }
};

// What every map provides after it is built (kept by the owner of the map).
struct MapData {
    DecorMesh mesh;
    std::vector<glm::vec3> colPos;
    std::vector<uint32_t> colIdx;
    std::vector<MapLight> lights;
    void take(Geo& g) {
        colPos = g.colPos();
        colIdx = g.colIdx();
        lights = g.lights;
    }
};
