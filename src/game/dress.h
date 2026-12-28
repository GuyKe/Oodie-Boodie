#pragma once
#include <functional>

#include "game/map.h"
#include "game/props.h"

// Room dressing shared by every map.
enum Side { N_, S_, W_, E_ };   // north = low z, west = low x
struct Dresser {
    Map& m;
    int id;
    const Room& R;
    const Rect& r;
    Builder& b;
    Rng& g;
    float loot = 1;             // multiplies the number of loot spots
    int tier = 0;
    std::vector<glm::vec4> taken;   // x, z, radius of free-standing things
    Dresser(Map& map, int room) : m(map), id(room), R(map.rooms[room]), r(R.r), b(map.b), g(map.rng) { m.inRoom(room); }
    float len(int side) const { return side == N_ || side == S_ ? r.w() : r.d(); }
    glm::vec3 wallPos(int side, float t, float out) const;     // t metres along the wall from its low end, `out` from its face
    static float yaw(int side) { return side == N_ ? 0.0f : side == S_ ? 3.14159265f : side == W_ ? 1.5707963f : -1.5707963f; }
    bool doorNear(const glm::vec3& p, float rad) const;
    // something against a wall (skipped when it would block a door)
    bool wall(int side, float t, float halfWidth, float depth, const std::function<void()>& f, float y = 0);
    // free standing (skipped when it would block a door or something else)
    bool at(float x, float z, float rad, float yaw, const std::function<void()>& f);
    void many(int n, float rad, const std::function<void()>& f, bool edge = false);
    void drop(float x, float y, float z, int tier) { m.lootAt({x, y, z}, tier); }
    void floorLoot(int n);
    void webs(int n);
    void details(int bodies, bool hooks = false);   // the second pass: fixtures, litter, the dead
    void trail(std::vector<glm::vec3> path);        // something was dragged here
    void poster(int side, float t, float y, int layer, float size = 0.9f);
};
Style safeStyle();
Style dangerStyle();

namespace dress {
void corridor(Dresser& d);
void cafeteria(Dresser& d);
void kitchen(Dresser& d);
void washroom(Dresser& d);
void offices(Dresser& d);
void servers(Dresser& d);
void labs(Dresser& d);
void containment(Dresser& d);
void medbay(Dresser& d);
void quarters(Dresser& d);
void warehouse(Dresser& d);
void dock(Dresser& d);
void reactor(Dresser& d);
void toyline(Dresser& d);
void vault(Dresser& d);
void tunnel(Dresser& d);
void lair(Dresser& d);
}  // namespace dress
