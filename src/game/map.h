#pragma once
#include <string>
#include <vector>

#include "game/types.h"
#include "locomotion/collision_world.h"
#include "render/build.h"
#include "render/renderer.h"

constexpr float kWall = 0.2f;   // half thickness of every wall: room faces sit this far from the grid line

enum CeilingKind { CEIL_TILES, CEIL_PIPES, CEIL_TRUSS, CEIL_ROCK, CEIL_SPACE };   // SPACE: no floor, no walls, no ceiling; everything is built by hand
enum LampKind { LAMP_TUBE, LAMP_PANEL, LAMP_CAGE, LAMP_HANG, LAMP_NONE };

struct Style {
    Mat floor, wallLow, wallUp, ceil, trim;
    float lowH = 1.1f;             // height of the lower wall material
    glm::vec3 stripe{0.8f, 0.6f, 0.1f};
    float dirt = 0.4f, gore = 0.0f;
    float ribs = 4.0f;             // spacing of the wall ribs, 0 = none
    int ceiling = CEIL_TILES;
    int lamp = LAMP_TUBE;
    glm::vec3 lampCol{1.0f, 0.95f, 0.85f};
    float lampPower = 3.0f, lampStep = 5.0f, lampDead = 0.0f;   // dead: share of lamps that are broken
};

struct Rect { float x0, z0, x1, z1; float w() const { return x1 - x0; } float d() const { return z1 - z0; } glm::vec3 mid() const { return {(x0 + x1) / 2, 0, (z0 + z1) / 2}; } bool in(float x, float z, float m = 0) const { return x > x0 + m && x < x1 - m && z > z0 + m && z < z1 - m; } };
struct Room { std::string name; Rect r; float h = 4; Style s; bool safe = false; };
enum DoorKind { DOOR_OPEN, DOOR_AUTO, DOOR_BLAST, DOOR_SHUT };
struct Door {
    glm::vec3 pos{0};              // floor point in the middle of the opening
    bool alongX = true;            // the wall runs along x
    float w = 1.8f, h = 2.4f;
    int kind = DOOR_OPEN;
    int a = -1, b = -1;            // rooms on both sides
    float open = 1;                // 0 shut .. 1 open
    bool locked = false;
};
struct Lamp { glm::vec3 pos{0}, col{1}; float power = 3, radius = 9; glm::vec3 dir{0, -1, 0}; float cosHalf = -1; float size = 0.3f; };
struct Marker { std::string name; glm::vec3 pos{0}; float yaw = 0; };
struct LootSpot { glm::vec3 pos; int tier; };   // 0 common .. 3 vault

// Walkable cells on a half-metre grid.
class NavGrid {
public:
    void build(const CollisionWorld& w, const struct Map& m);
    bool walkable(const glm::vec3& p) const { const int c = cell(p); return c >= 0 && ok_[c]; }
    std::vector<glm::vec3> path(const glm::vec3& from, const glm::vec3& to) const;   // way points; empty when there is no route
    glm::vec3 nearest(const glm::vec3& p, float maxR = 6) const;
    glm::vec3 random(Rng& r, int room = -1) const;
    bool lineFree(const glm::vec3& a, const glm::vec3& b) const;
    bool connected(const glm::vec3& a, const glm::vec3& b) const;
    size_t cells() const { return count_; }
private:
    int cell(const glm::vec3& p) const;
    glm::vec3 center(int c) const { return {x0_ + (c % nx_ + 0.5f) * 0.5f, 0, z0_ + (c / nx_ + 0.5f) * 0.5f}; }
    int nx_ = 0, nz_ = 0;
    float x0_ = 0, z0_ = 0;
    std::vector<uint8_t> ok_, wide_;
    std::vector<int16_t> room_, comp_;
    size_t count_ = 0;
};

struct Map {
    std::string name, lightFile;
    std::vector<Room> rooms;
    std::vector<Door> doors;
    std::vector<Lamp> lamps;
    std::vector<Marker> markers;
    std::vector<LootSpot> loot;
    MeshData mesh;
    Builder b{&mesh};
    std::vector<Chunk> chunks;
    LightVolume light;
    float lightStep = 0.5f;       // metres between the nodes of the baked light: a whole city has them further apart
    MirrorRect mirror;
    glm::vec4 fog{0.010f, 0.012f, 0.014f, 0.018f};
    float exposure = 1.3f;
    Rng rng{77};
    CollisionWorld bakeWorld;     // static collision, kept for navigation, sight and the light baker
    NavGrid nav;

    // building
    int room(const std::string& name, float x0, float z0, float x1, float z1, float h, const Style& s, bool safe = false);
    void door(float x, float z, bool alongX, float w = 1.8f, float h = 2.4f, int kind = DOOR_OPEN);
    void shell();                 // floors, walls, ceilings, frames, lamps (after rooms and doors)
    void finish();                // sorts geometry into chunks, builds the collision and the nav grid, loads the light volume
    void lampAt(const glm::vec3& p, const glm::vec3& col, float power, float radius = 9, float size = 0.15f) { lamps.push_back({p, col, power, radius, {0, -1, 0}, -1, size}); }
    void spotAt(const glm::vec3& p, const glm::vec3& dir, float cosHalf, const glm::vec3& col, float power, float radius = 12) { lamps.push_back({p, col, power, radius, glm::normalize(dir), cosHalf, 0.1f}); }
    void mark(const std::string& n, const glm::vec3& p, float yaw = 0) { markers.push_back({n, p, yaw}); }
    void lootAt(const glm::vec3& p, int tier) { loot.push_back({p, tier}); }
    void inRoom(int id) { b.roomA = id; b.roomB = -1; }

    // queries
    int roomAt(const glm::vec3& p) const;
    int find(const std::string& name) const { for (size_t i = 0; i < rooms.size(); ++i) if (rooms[i].name == name) return (int)i; return -1; }
    const Marker* marker(const std::string& n, int k = 0) const { for (const Marker& m : markers) if (m.name == n && k-- == 0) return &m; return nullptr; }
    int markerCount(const std::string& n) const { int c = 0; for (const Marker& m : markers) c += m.name == n; return c; }
    bool solidAt(const glm::vec3& p) const;       // inside a wall, the void or a piece of furniture
    void visible(const glm::vec3& eye, const glm::mat4 vp[2], std::vector<uint8_t>& out) const;
    int hops(int a, int b) const;                 // doors between two rooms (99 = no way)
    glm::vec3 lightAt(const glm::vec3& p) const;
    uint32_t checksum() const;
    bool bake(const std::string& file);
    bool loadLight(const Asset& a);
    bool lightFits = false;      // the baked light was made for exactly this map
    ZoneMesh zone() const { return {mesh, chunks, &light}; }
    size_t triangles() const { return (mesh.solid.size() + mesh.blend.size()) / 3; }

private:
    int cellId(int cx, int cz) const { return cx < gx0_ || cz < gz0_ || cx >= gx0_ + gw_ || cz >= gz0_ + gh_ ? -1 : grid_[(cz - gz0_) * gw_ + cx - gx0_]; }
    void wallRun(bool alongX, int line, int from, int to, int side, int room, float s, float e);
    void ceilingOf(int id);
    void doorFrame(const Door& d);
    int gx0_ = 0, gz0_ = 0, gw_ = 0, gh_ = 0;
    std::vector<int> grid_;
};

// A closed or half-open door's leaves (moving geometry) and its collision.
void drawDoor(Builder& b, const Door& d, bool collide);

namespace facility { void build(Map& m); }
namespace hub { constexpr float kSize = 10.0f, kHeight = 4.0f; void build(Map& m); }
namespace btm { constexpr int kMaps = 3, kDens = 3; extern const char* const kDenNames[kDens]; extern const char* const kMapNames[kMaps]; extern const char* const kMapBlurbs[kMaps]; void buildLobby(Map& m); void buildSandbox(Map& m); void buildArena(Map& m, int which); }
