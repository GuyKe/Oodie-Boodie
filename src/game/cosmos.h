// What the new game looks like from space: skies, whole planets, portals of sparks, missiles, beams, explosions, heroes' capes.
// Nothing here keeps state: everything is drawn from the time and a few numbers.
#pragma once
#include <vector>

#include "game/map.h"
#include "game/rig.h"

namespace cosmos {
enum Look { LOOK_EARTH, LOOK_LAVA, LOOK_ICE, LOOK_DARK, LOOK_MOON, LOOK_COUNT };
glm::vec3 airOf(int look);

struct SkyStyle {
    glm::vec3 up{0.004f, 0.005f, 0.012f}, down{0.004f, 0.005f, 0.012f};   // overhead, below
    glm::vec3 gasA{0.10f, 0.03f, 0.16f}, gasB{0.02f, 0.08f, 0.13f};       // two clouds of colour between the stars
    float stars = 1, gas = 0.20f, galaxy = 0.7f;
    float air = 0;                                                        // 1: you stand under an atmosphere: `down` is the haze at the horizon and lies over whatever is beyond
    float dip = 0;                                                        // sine of how far below level the horizon lies, from high up
    glm::vec3 sun{0.442f, 0.589f, 0.638f};
    glm::vec3 sunCol{1.0f, 0.93f, 0.72f};
};
void sky(Builder& b, const glm::vec3& eye, float t, const SkyStyle& s);
glm::vec3 skyAt(const SkyStyle& s, const glm::vec3& dir);                 // the light of the air in that direction
// a deck of clouds over a world (c, r: the shell they lie in), blown open round `hole`
void overcast(Builder& b, const glm::vec3& eye, const glm::vec3& c, float r, float t, const SkyStyle& s, float amount, const glm::vec3& hole, float open);

// Things farther away than the far plane are drawn nearer and smaller, so that they look the same from `eye`.
struct Seen { glm::vec3 pos; float k; };
Seen seen(const glm::vec3& eye, const glm::vec3& p);
Seen seenWith(const glm::vec3& eye, const glm::vec3& p, float k);   // something that belongs to a world drawn with that k

struct PlanetDraw {
    glm::vec3 pos{0};
    float r = 10;
    int look = LOOK_EARTH, which = 0;
    float hurt = 0, spin = 0, relief = 1;   // hurt 0..1: glowing cracks
    bool lying = false;                     // its equator is on top instead of a pole
    int detail = 1;                         // 1 finest .. 4
    float halo = 1;                         // how much of its air shines past its edge
    float heat = 0;                         // 0..1: the side towards you burns
    const SkyStyle* through = nullptr;      // seen through this air
    float molten = 0;                       // 0..1: nothing but melted stone
    glm::vec3 hit{0, 1, 0};                 // where something is about to strike it...
    float scorch = 0;                       // ...and how much it burns there already
};
void limb(Builder& b, const glm::vec3& eye, const glm::vec3& c, float r, float thick, const glm::vec3& col, const glm::vec3& sun, float strength);   // air shining past the edge of a ball
Seen planet(Builder& b, const glm::vec3& eye, float t, const PlanetDraw& p, const glm::vec3& sun);

void planetTrue(Builder& b, const PlanetDraw& p, const glm::vec3& sun);   // at its real size and place: a world you are close to

// The end of a world (crash.cpp). Its crust tears into plates, the ones by the blow first; `kBurst` seconds later (times `slow`) the inside goes too.
constexpr float kBurst = 5.2f;
struct Breaking {
    bool small = false;                          // a little picture of it: fewer triangles
    glm::vec3 pos{0};
    float r = 10;
    int look = LOOK_EARTH, which = 0;
    float spin = 0, age = 0, slow = 1;
    bool lying = false, hollow = false;     // hollow: only the plates
    glm::vec3 hit{0, 1, 0};                 // towards what struck it
    glm::vec3 spareAt{0, 1, 0};             // plates nearer than this to that direction (a cosine; -1: none) stay out of the picture: you stand on them
    float spare = -1;
    float k = 0;                            // how it is brought nearer (0: like any planet)
    const SkyStyle* through = nullptr;
};
Seen breaking(Builder& b, const glm::vec3& eye, float t, const Breaking& w, const glm::vec3& sun);
void impact(Builder& b, const glm::vec3& eye, const glm::vec3& mid, const glm::vec3& axis, float R, float k, float age, float slow = 1);   // what flies out from between two worlds
void tide(Builder& b, const glm::vec3& eye, float t, const glm::vec3& p0, float r0, const glm::vec3& p1, float r1, float k, float amount);   // before that: each pulls at the other

// A ring of sparks standing on the floor (its lowest part is cut off by it). `n` = the way it faces.
struct PortalDraw {
    glm::vec3 pos{0}, n{0, 0, 1};           // on the floor, under the middle
    float r = 2.6f, lift = 2.05f;           // of the ring, and how high its middle is
    glm::vec3 hot{1.0f, 0.80f, 0.42f}, cool{1.0f, 0.36f, 0.06f}, inside{0.16f, 0.07f, 0.015f};
    float power = 1;                        // 0..1: how far open
    bool mirror = true;                     // it shines back from the floor
    bool open = false;                      // only the ring: you see what is behind it
    int sparks = 520;
};
void portal(Builder& b, const glm::vec3& eye, float t, const PortalDraw& p);

void smoke(Builder& b, const glm::vec3& eye, const glm::vec3& a, const glm::vec3& c, float w, const glm::vec3& col, float alpha);
void streak(Builder& b, const glm::vec3& eye, const glm::vec3& a, const glm::vec3& c, float w, const glm::vec3& col, float alpha);
void beam(Builder& b, const glm::vec3& eye, const glm::vec3& a, const glm::vec3& c, float w, const glm::vec3& col, float t);
void missile(Builder& b, const glm::vec3& eye, const glm::vec3& p, const glm::vec3& dir, float s, const glm::vec3& team, bool nova, float t);
void blast(Builder& b, const glm::vec3& eye, const glm::vec3& p, float age, float size, const glm::vec3& col);   // age 0..1
void shield(Builder& b, const glm::vec3& eye, const glm::vec3& c, float r, const glm::vec3& col, float a, float t);
void cape(Builder& b, const RigPose& p, const Rig& rig, float yaw, const glm::vec3& vel, int style, float t, float seed);
void shard(Builder& b, const glm::vec3& eye, const glm::vec3& c, float s, int which, float t);   // one of the six star shards
extern const glm::vec3 kShard[6];
extern const char* const kShardNames[6];

// somebody standing on their knuckles, or floating with one fist forward
CharDraw stand(int model, int skin, const glm::vec3& at, float yaw, float scale, float t, RigPose& p, const glm::vec3* lookAt = nullptr);
CharDraw flyer(int model, int skin, const glm::vec3& chest, const glm::vec3& dir, const glm::vec3& aim, bool shooting, float scale, float t, RigPose& p);
void tilt(CharDraw& c, const glm::mat4& m);   // turns a finished character in space
}  // namespace cosmos
